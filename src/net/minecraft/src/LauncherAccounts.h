#pragma once

#include "java/Type.h"

#include <string>

// net.minecraft.src.LauncherAccounts -- offline Microsoft account import
// from another launcher's accounts.json instead of running the device-code
// flow here. PrismLauncher and MultiMC (the same MultiMC-heritage format,
// "formatVersion": 3) keep every account in one file that already carries
// the Minecraft access token and the MSA refresh token -- exactly what this
// port persists in accounts.nbt. Reading it is plain file IO, so the import
// works on every platform: consoles copy the file next to the game, and the
// desktop builds also probe the standard launcher data directories directly.
//
// The token fields are the launcher branch of the same chain
// MicrosoftAccount.cpp implements:
//   msa.token / msa.refresh_token -- login.microsoftonline.com tokens
//   ygg.token                     -- the Minecraft access token (Bearer for
//                                    api.minecraftservices.com, and the
//                                    "token:<token>:<profileId>" session
//                                    string every launcher hands to legacy
//                                    versions).
struct ImportedLauncherAccount
{
	std::string source;        // file it came from ("" when parsed directly)
	std::string username;      // Minecraft profile name
	std::string uuid;          // profile id, undashed
	std::string mcAccessToken; // the ygg token
	long_t mcTokenExpiresMs = 0;
	std::string msaRefreshToken; // empty when the launcher kept none
	std::string msaClientId;     // the client id the tokens were issued to
};

namespace LauncherAccounts
{
	// First existing candidate, in order: <gameDirectory>/accounts.json
	// (the copy console users drop next to the game; gameDirectory may be
	// empty), then the standard PrismLauncher/MultiMC data directories of
	// the desktop OSes (APPDATA, XDG_DATA_HOME, ~/.local/share, macOS
	// Application Support). The PS2 build also probes the memory card and
	// the game folder itself, because there the copy and the saves can
	// easily live on different devices.
	bool findAccountFile(const std::string &gameDirectory, std::string &outPath);
	bool hasCandidateFile(const std::string &gameDirectory);

	// Reads and parses one launcher file. The first usable MSA entry in
	// file order is imported: Offline entries (and MSA entries without a
	// usable Minecraft token) are skipped, the launcher's "active" flag is
	// not consulted.
	bool readAccountFile(const std::string &path, ImportedLauncherAccount &out, std::string &outError);

	// findAccountFile + readAccountFile: the one call the account UI needs.
	bool findAndRead(const std::string &gameDirectory, ImportedLauncherAccount &out, std::string &outError);

	// Parses an accounts.json document (separated for the unit tests).
	bool parseAccountList(const std::string &document, ImportedLauncherAccount &out, std::string &outError);
}
