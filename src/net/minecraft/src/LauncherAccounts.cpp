#include "LauncherAccounts.h"

#include "AuthJson.h"

#include "platform/Storage.h"

#ifdef PS2_PLATFORM
#include "ps2/storage/Ps2Storage.h"
#include "ps2/storage/assets/Ps2AssetLocator.h"
#include "ps2/storage/assets/Ps2Assets.h"
#endif

#include <algorithm>
#include <cstdlib>
#include <utility>
#include <vector>

namespace
{
// The launcher files carry a handful of small accounts (the tokens dominate);
// anything close to this is a wrong file, not an account list.
constexpr std::size_t kMaxAccountFileBytes = 256 * 1024;

// Same policy as the live token cache: stop trusting a token five minutes
// before its announced expiry so a join never races the deadline.
constexpr long_t kTokenSkewMs = 300000;

bool textAt(const AuthJson::Value &object, const char *key, std::string &out)
{
	const AuthJson::Value *value = object.member(key);
	if (value == nullptr || !value->isString())
		return false;
	out = value->text;
	return true;
}

bool boolAt(const AuthJson::Value &object, const char *key)
{
	const AuthJson::Value *value = object.member(key);
	return value != nullptr && value->type == AuthJson::Value::Type::Bool && value->boolean;
}

void appendDataDir(std::vector<std::string> &out, const std::string &base)
{
	if (base.empty())
		return;
	// Both launchers keep accounts.json in their data root; probing both
	// costs one stat call each.
	static const char *const kLaunchers[] = {"PrismLauncher", "MultiMC"};
	for (const char *launcher : kLaunchers)
		out.push_back(PlatformStorage::join(PlatformStorage::join(base, launcher), "accounts.json"));
}

void appendLauncherDataDirs(std::vector<std::string> &out)
{
#if defined(_WIN32)
	const char *appdata = std::getenv("APPDATA");
	if (appdata != nullptr && *appdata)
		appendDataDir(out, appdata);
#elif defined(__APPLE__)
	const char *home = std::getenv("HOME");
	if (home != nullptr && *home)
		appendDataDir(out, PlatformStorage::join(home, "Library/Application Support"));
#else
	// Linux and friends; the console builds have neither variable set, so
	// they only ever use the copy next to the game.
	const char *xdg = std::getenv("XDG_DATA_HOME");
	const char *home = std::getenv("HOME");
	if (xdg != nullptr && *xdg)
		appendDataDir(out, xdg);
	else if (home != nullptr && *home)
		appendDataDir(out, PlatformStorage::join(home, ".local/share"));
#endif
}

#ifdef PS2_PLATFORM
// A console has no launcher folders to scan: accounts.json arrives as a
// manual copy, and it can land in places that do not match where the game
// keeps its saves -- the game folder next to the ELF, the memory card, or
// the conventional game folder on the mass device when the game itself runs
// from a disc or a host filesystem. Probe all of them so the import entry
// never misses the file just because the copy and the saves live apart.
void appendPs2DataDirs(std::vector<std::string> &out)
{
	out.push_back("mc0:/accounts.json");

	const std::string installDir = Ps2Assets::installDir();
	if (!installDir.empty())
		out.push_back(PlatformStorage::join(installDir, "accounts.json"));

	const std::string massRoot = Ps2Storage::massRoot();
	if (!massRoot.empty())
		out.push_back(PlatformStorage::join(
			PlatformStorage::join(massRoot, Ps2AssetLocator::INSTALL_FOLDER), "accounts.json"));
}
#endif
} // namespace

bool LauncherAccounts::parseAccountList(const std::string &document, ImportedLauncherAccount &out,
                                        std::string &outError)
{
	outError.clear();

	AuthJson::Value root;
	if (!AuthJson::parse(document, root))
	{
		outError = "This is not a PrismLauncher/MultiMC accounts.json file";
		return false;
	}
	const AuthJson::Value *accounts = root.member("accounts");
	if (accounts == nullptr || accounts->type != AuthJson::Value::Type::Array)
	{
		outError = "This accounts.json has no account list";
		return false;
	}

	// The import takes the first usable Microsoft entry in file order: the
	// launcher keeps the player's main account at the top of the list, and
	// its "active" flag is deliberately ignored -- it can point at an
	// Offline profile while the MSA account sits right above it (exactly how
	// the PrismLauncher file looks after playing an offline instance).
	ImportedLauncherAccount first;
	bool haveFirst = false;
	for (const AuthJson::Value &entry : accounts->array)
	{
		std::string type;
		if (!textAt(entry, "type", type) || type != "MSA")
			continue; // Offline entries carry no real tokens
		const AuthJson::Value *profile = entry.member("profile");
		if (profile == nullptr || !profile->isObject())
			continue;
		std::string username;
		std::string uuid;
		if (!textAt(*profile, "name", username) || !textAt(*profile, "id", uuid))
			continue;
		// Launchers store the profile id undashed (QUuid::Id128), but older
		// files could carry the dashed form; normalize like the live login.
		uuid.erase(std::remove(uuid.begin(), uuid.end(), '-'), uuid.end());
		if (username.empty() || uuid.empty())
			continue;
		if (const AuthJson::Value *entitlement = entry.member("entitlement"))
		{
			// Only meaningful when the launcher actually recorded the
			// check (a denied account would fail the same way here).
			if (entitlement->isObject() && !boolAt(*entitlement, "ownsMinecraft") &&
			    !boolAt(*entitlement, "canPlayMinecraft"))
				continue;
		}

		// The ygg block is the Minecraft token; without it there is nothing
		// this port could join with, so such entries are not usable.
		const AuthJson::Value *ygg = entry.member("ygg");
		std::string mcAccessToken;
		if (ygg == nullptr || !ygg->isObject() || !textAt(*ygg, "token", mcAccessToken) ||
		    mcAccessToken.empty())
			continue;

		ImportedLauncherAccount candidate;
		candidate.username = username;
		candidate.uuid = uuid;
		candidate.mcAccessToken = mcAccessToken;
		if (const AuthJson::Value *msa = entry.member("msa"))
		{
			if (msa->isObject())
				textAt(*msa, "refresh_token", candidate.msaRefreshToken);
		}
		textAt(entry, "msa-client-id", candidate.msaClientId);

		// "exp" is epoch seconds. Launchers always write it; a hand-edited
		// file without one gets the 24h Minecraft token lifetime measured
		// from the issue time ("iat") when that is present too.
		long long expirySeconds = 0;
		const AuthJson::Value *expiry = ygg->member("exp");
		if (expiry != nullptr && expiry->isNumber())
		{
			expiry->numberAsInteger(expirySeconds);
		}
		else
		{
			long long issuedSeconds = 0;
			const AuthJson::Value *issued = ygg->member("iat");
			if (issued != nullptr && issued->isNumber())
			{
				issued->numberAsInteger(issuedSeconds);
				expirySeconds = issuedSeconds + 24 * 60 * 60;
			}
		}
		if (expirySeconds > 0)
			candidate.mcTokenExpiresMs = static_cast<long_t>(expirySeconds) * 1000L - kTokenSkewMs;

		// First usable Microsoft entry in file order wins; there is nothing
		// to compare against, so the scan can stop right here.
		first = std::move(candidate);
		haveFirst = true;
		break;
	}
	if (!haveFirst)
	{
		outError = "The file has no signed-in Microsoft account with a Minecraft profile";
		return false;
	}
	out = std::move(first);
	return true;
}

bool LauncherAccounts::readAccountFile(const std::string &path, ImportedLauncherAccount &out,
                                       std::string &outError)
{
	std::vector<unsigned char> bytes;
	if (!PlatformStorage::readFile(path, bytes))
	{
		outError = "The launcher account file could not be read";
		return false;
	}
	if (bytes.empty() || bytes.size() > kMaxAccountFileBytes)
	{
		outError = "The launcher account file is empty or unexpectedly large";
		return false;
	}
	const std::string document(bytes.begin(), bytes.end());
	if (!parseAccountList(document, out, outError))
		return false;
	out.source = path;
	return true;
}

bool LauncherAccounts::findAccountFile(const std::string &gameDirectory, std::string &outPath)
{
	std::vector<std::string> candidates;
	if (!gameDirectory.empty())
		candidates.push_back(PlatformStorage::join(gameDirectory, "accounts.json"));
	appendLauncherDataDirs(candidates);
#ifdef PS2_PLATFORM
	appendPs2DataDirs(candidates);
#endif
	for (const std::string &candidate : candidates)
	{
		if (PlatformStorage::exists(candidate))
		{
			outPath = candidate;
			return true;
		}
	}
	return false;
}

bool LauncherAccounts::hasCandidateFile(const std::string &gameDirectory)
{
	std::string path;
	return findAccountFile(gameDirectory, path);
}

bool LauncherAccounts::findAndRead(const std::string &gameDirectory, ImportedLauncherAccount &out,
                                   std::string &outError)
{
	std::string path;
	if (!findAccountFile(gameDirectory, path))
	{
		outError = "No accounts.json was found next to the game or in the usual launcher folders";
		if (!gameDirectory.empty())
			outError += ". Looked for " + PlatformStorage::join(gameDirectory, "accounts.json");
		return false;
	}
	return readAccountFile(path, out, outError);
}
