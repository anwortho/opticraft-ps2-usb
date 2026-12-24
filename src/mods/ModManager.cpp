#include "ModManager.h"
#include "Minecraft.h"
#include "java/File.h"
#include "platform/Storage.h"
#include "platform/Log.h"
#include "DynamicMod.h"

// Built-in mods
#include "toomanyitems/TooManyItemsMod.h"
#include "reiminimap/ReiMinimapMod.h"
#include "strongholdlocator/StrongholdLocatorMod.h"
#include "villagelocator/VillageLocatorMod.h"
#include "autologin/AutoLoginMod.h"
#include "serverutils/ServerUtilsMod.h"
#include "xray/XRayMod.h"
#if defined(PS2_PLATFORM) || defined(WII_PLATFORM)
#include "oomtest/OomTestMod.h"
#endif
#ifdef PS2_PLATFORM
#include "ps2playlist/Ps2PlaylistMod.h"
#endif

#include <cstdio>
#include <cctype>

namespace
{
std::unique_ptr<IMod> createCompiledMod(const std::string &id)
{
    if (id == "toomanyitems")
        return std::make_unique<TooManyItemsMod>();
    if (id == "reiminimap")
        return std::make_unique<ReiMinimapMod>();
    if (id == "strongholdlocator")
        return std::make_unique<StrongholdLocatorMod>();
    if (id == "villagelocator")
        return std::make_unique<VillageLocatorMod>();
    if (id == "autologin")
        return std::make_unique<AutoLoginMod>();
    if (id == "serverutils")
        return std::make_unique<ServerUtilsMod>();
    if (id == "xray_compiled")
        return std::make_unique<XRayMod>();
#if defined(PS2_PLATFORM) || defined(WII_PLATFORM)
    if (id == "oomtest")
        return std::make_unique<OomTestMod>();
#endif
#ifdef PS2_PLATFORM
    if (id == "ps2playlist")
        return std::make_unique<Ps2PlaylistMod>();
#endif
    return nullptr;
}

const std::vector<std::string> &compiledModIds()
{
    static const std::vector<std::string> ids = {
        "reiminimap", "toomanyitems", "xray_compiled", "strongholdlocator", "villagelocator", "serverutils", "autologin",
#if defined(PS2_PLATFORM) || defined(WII_PLATFORM)
        "oomtest",
#endif
#ifdef PS2_PLATFORM
        "ps2playlist",
#endif
    };
    return ids;
}

bool isAlwaysRegisteredCompiledMod(const std::string &id)
{
    if (id == "strongholdlocator" || id == "serverutils")
        return true;
#if defined(PS2_PLATFORM) || defined(WII_PLATFORM)
    if (id == "oomtest")
        return true;
#endif
#ifdef PS2_PLATFORM
    if (id == "ps2playlist")
        return true;
#endif
    return false;
}
}

ModManager::ModManager()
    : mc(nullptr)
    , initialized(false)
{
}

ModManager::~ModManager()
{
    shutdown();
}

ModManager &ModManager::getInstance()
{
    static ModManager instance;
    return instance;
}

void ModManager::init(Minecraft *mcInstance)
{
    if (initialized)
        return;

    mc = mcInstance;
    initialized = true;

    // Register the whole built-in catalog so every compiled mod is visible in
    // the Mods & Textures menu. Optional mods (the ones the old "Compiled Mods"
    // screen had to add first) start disabled so that opening the game with no
    // mods.txt never enables them behind the player's back; mods.txt then
    // overrides every state below (this is also the old-save migration path).
    for (const std::string &id : compiledModIds())
    {
        if (getMod(id) != nullptr)
            continue;
        std::unique_ptr<IMod> mod = createCompiledMod(id);
        if (mod == nullptr)
            continue;
        if (!isAlwaysRegisteredCompiledMod(id))
            mod->setEnabled(false);
        registerMod(std::move(mod));
    }

    // Scan and load installed .ochpack packages from the persistent game mods directory
    scanAndLoadPacks();

    // Load persisted enabled/disabled state from storage
    load();

    // Initialize all registered mods
    for (auto &mod : mods)
    {
        try
        {
            mod->onInit(mc);
        }
        catch (...)
        {
            MC_LOG_WARN("mods", "Failed to initialize mod: %s\n", mod->getId().c_str());
        }
    }

    MC_LOG_INFO("mods", "ModManager initialized with %u mods.\n", static_cast<unsigned>(mods.size()));
}

void ModManager::shutdown()
{
    if (!initialized)
        return;

    save();
    mods.clear();
    mc = nullptr;
    initialized = false;
}

void ModManager::registerMod(std::unique_ptr<IMod> mod)
{
    if (!mod)
        return;
    mods.push_back(std::move(mod));
}

std::vector<CompiledModInfo> ModManager::getCompiledMods()
{
    std::vector<CompiledModInfo> result;
    result.reserve(compiledModIds().size());
    for (const std::string &id : compiledModIds())
    {
        std::unique_ptr<IMod> metadata = createCompiledMod(id);
        if (metadata == nullptr)
            continue;
        IMod *registered = getMod(id);
        const bool added = registered != nullptr;
        result.push_back({id, metadata->getName(), metadata->getVersion(),
            metadata->getDescription(), metadata->getAuthor(), added,
            added && registered->getPackPath().empty() && !isAlwaysRegisteredCompiledMod(id)});
    }
    return result;
}

bool ModManager::addCompiledMod(const std::string &id)
{
    // Every compiled mod is now permanently in the catalog: "adding" one from
    // the legacy screens simply switches it on.
    IMod *existing = getMod(id);
    if (existing != nullptr)
    {
        if (existing->getPackPath().empty())
        {
            existing->setEnabled(true);
            save();
            return true;
        }
        return false;
    }

    std::unique_ptr<IMod> mod = createCompiledMod(id);
    if (mod == nullptr)
        return false;

    mod->setEnabled(true);
    if (initialized && mc != nullptr)
    {
        try
        {
            mod->onInit(mc);
        }
        catch (...)
        {
            MC_LOG_WARN("mods", "Failed to initialize compiled mod: %s\n", id.c_str());
        }
    }
    registerMod(std::move(mod));
    save();
    return true;
}

bool ModManager::removeCompiledMod(const std::string &id)
{
    // Compiled mods stay in the catalog forever; the legacy remove action maps
    // to disabling the mod instead of unregistering the object.
    if (isAlwaysRegisteredCompiledMod(id))
        return false;

    IMod *mod = getMod(id);
    if (mod == nullptr || !mod->getPackPath().empty() || createCompiledMod(id) == nullptr)
        return false;
    mod->setEnabled(false);
    save();
    return true;
}

IMod *ModManager::getMod(const std::string &id)
{
    for (auto &mod : mods)
    {
        if (mod->getId() == id)
            return mod.get();
    }
    return nullptr;
}

bool ModManager::isModEnabled(const std::string &id)
{
    IMod *mod = getMod(id);
    return mod != nullptr && mod->isEnabled();
}

void ModManager::setModEnabled(const std::string &id, bool enabled)
{
    IMod *mod = getMod(id);
    if (mod != nullptr)
    {
        mod->setEnabled(enabled);
        save();
    }
}

std::string ModManager::getGameModsDir() const
{
    File *dataDir = Minecraft::getMinecraftDir();
    if (dataDir != nullptr)
    {
        return PlatformStorage::join(dataDir->toString(), "mods");
    }
    return "mods";
}

std::string ModManager::getInstalledModVersion(const std::string &id) const
{
    for (const auto &mod : mods)
    {
        if (mod->getId() == id)
            return mod->getVersion();
    }
    return "";
}

void ModManager::scanAndLoadPacks()
{
    std::string modsDir = getGameModsDir();
    PlatformStorage::mkdirs(modsDir);

    auto packs = OchPackReader::scanDirectory(modsDir);
    for (const auto &pack : packs)
    {
        if (pack.type == "texturepack" || pack.type == "texture" || pack.type == "textures")
            continue;

        IMod *existing = getMod(pack.id);
        if (existing != nullptr)
        {
            existing->setPackPath(pack.filePath);
            continue;
        }

        std::unique_ptr<IMod> newMod;
        if (pack.id == "toomanyitems")
        {
            newMod = std::make_unique<TooManyItemsMod>();
        }
        else if (pack.id == "reiminimap")
        {
            newMod = std::make_unique<ReiMinimapMod>();
        }
        else if (pack.id == "strongholdlocator")
        {
            newMod = std::make_unique<StrongholdLocatorMod>();
        }
        else if (pack.id == "autologin")
        {
            newMod = std::make_unique<AutoLoginMod>();
        }
        else
        {
            newMod = std::make_unique<DynamicMod>(pack);
        }

        if (newMod)
        {
            newMod->setPackPath(pack.filePath);
            if (initialized && mc != nullptr)
            {
                try
                {
                    newMod->onInit(mc);
                }
                catch (...)
                {
                }
            }
            registerMod(std::move(newMod));
        }
    }
}

bool ModManager::installModPack(const std::string &sourcePath, std::string &outError)
{
    OchPackInfo info;
    if (!OchPackReader::readInfo(sourcePath, info))
    {
        outError = "Failed to read .ochpack archive or missing mod.info.";
        return false;
    }

    if (info.type == "texturepack" || info.type == "texture" || info.type == "textures")
    {
        outError = "Este paquete es un paquete de texturas (.ochpack) y no un mod de juego.";
        return false;
    }

    std::string modsDir = getGameModsDir();
    if (!PlatformStorage::mkdirs(modsDir))
    {
        outError = "Failed to access/create game mods directory.";
        return false;
    }

    // Destination file name: never inherit the source basename blindly. A
    // QR install arrives as qr-download.tmp, and the boot scan
    // (scanDirectory) only enumerates *.ochpack -- a .tmp name installs
    // fine in-session (the mod is registered from memory) and vanishes on
    // restart, which is exactly the reported symptom (only qr-download.tmp
    // left in mods/). Keep a real .ochpack name; otherwise derive one from
    // the payload id, sanitized FAT-safe.
    std::string destFileName = info.fileName;
    {
        std::string lower = destFileName;
        for (char &c : lower)
            c = static_cast<char>(::tolower(static_cast<unsigned char>(c)));
        const bool hasPackExt = lower.size() >= 8 &&
                                lower.compare(lower.size() - 8, 8, ".ochpack") == 0;
        if (!hasPackExt)
        {
            std::string stem;
            if (!info.id.empty())
                stem = info.id;
            else if (!info.name.empty())
                stem = info.name;
            else
            {
                stem = info.fileName;
                const std::size_t dot = stem.find_last_of('.');
                if (dot != std::string::npos)
                    stem = stem.substr(0, dot);
            }
            std::string safe;
            for (char c : stem)
            {
                if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
                    (c >= '0' && c <= '9') || c == '_' || c == '-' || c == '.')
                    safe += c;
                else if (c == ' ')
                    safe += '_';
            }
            while (!safe.empty() && safe.front() == '.')
                safe.erase(safe.begin());
            if (safe.empty())
                safe = "mod";
            if (safe.size() > 64)
                safe.resize(64);
            destFileName = safe + ".ochpack";
        }
    }
    std::string destPath = PlatformStorage::join(modsDir, destFileName);

    // Read source file data using OchPackReader for full optical disc & candidate support
    std::vector<unsigned char> data;
    if (!OchPackReader::readFileBytes(sourcePath, data))
    {
        if (!info.filePath.empty() && info.filePath != sourcePath)
        {
            OchPackReader::readFileBytes(info.filePath, data);
        }
    }

    if (data.empty())
    {
        outError = "Failed to read package file.";
        return false;
    }

    // Write to destination
    if (!PlatformStorage::writeFile(destPath, data.data(), data.size()))
    {
        outError = "Failed to write package to destination.";
        return false;
    }

    // Update or register mod
    info.filePath = destPath;
    IMod *existing = getMod(info.id);
    if (existing != nullptr)
    {
        existing->setPackPath(destPath);
        existing->setEnabled(true);
    }
    else
    {
        std::unique_ptr<IMod> newMod;
        if (info.id == "toomanyitems")
            newMod = std::make_unique<TooManyItemsMod>();
        else if (info.id == "reiminimap")
            newMod = std::make_unique<ReiMinimapMod>();
        else if (info.id == "strongholdlocator")
            newMod = std::make_unique<StrongholdLocatorMod>();
        else if (info.id == "autologin")
            newMod = std::make_unique<AutoLoginMod>();
        else
            newMod = std::make_unique<DynamicMod>(info);

        if (newMod)
        {
            newMod->setPackPath(destPath);
            newMod->setEnabled(true);
            if (initialized && mc != nullptr)
            {
                try
                {
                    newMod->onInit(mc);
                }
                catch (...)
                {
                }
            }
            registerMod(std::move(newMod));
        }
    }

    save();
    return true;
}

bool ModManager::deleteMod(const std::string &id)
{
    for (auto it = mods.begin(); it != mods.end(); ++it)
    {
        if ((*it)->getId() == id)
        {
            std::string pack = (*it)->getPackPath();
            if (!pack.empty())
            {
                PlatformStorage::removeFile(pack);
                std::remove(pack.c_str());
            }

            mods.erase(it);
            save();
            return true;
        }
    }
    return false;
}

std::string ModManager::getConfigPath() const
{
    File *dataDir = Minecraft::getMinecraftDir();
    if (dataDir != nullptr)
    {
        return PlatformStorage::join(dataDir->toString(), "mods.txt");
    }
    return "mods.txt";
}

void ModManager::load()
{
    std::string path = getConfigPath();
    std::vector<unsigned char> bytes;
    if (!PlatformStorage::readFile(path, bytes) || bytes.empty())
        return;

    std::string content(bytes.begin(), bytes.end());
    size_t start = 0;
    while (start < content.size())
    {
        size_t end = content.find('\n', start);
        std::string line;
        if (end == std::string::npos)
        {
            line = content.substr(start);
            start = content.size();
        }
        else
        {
            line = content.substr(start, end - start);
            start = end + 1;
        }

        while (!line.empty() && (line.back() == '\r' || line.back() == ' ' || line.back() == '\t'))
            line.pop_back();

        if (line.empty() || line[0] == '#')
            continue;

        size_t colon = line.find(':');
        if (colon != std::string::npos)
        {
            std::string id = line.substr(0, colon);
            std::string val = line.substr(colon + 1);
            bool enabled = (val == "true" || val == "1" || val == "ON" || val == "on");

            // Old builds used the short "xray" key while this tree has always
            // persisted the compiled X-Ray as "xray_compiled". Accept both so
            // an existing mods.txt keeps the player's active choice.
            if (id == "xray")
                id = "xray_compiled";

            IMod *mod = getMod(id);
            if (mod == nullptr)
            {
                std::unique_ptr<IMod> compiledMod = createCompiledMod(id);
                if (compiledMod != nullptr)
                {
                    mod = compiledMod.get();
                    registerMod(std::move(compiledMod));
                }
            }
            if (mod != nullptr)
                mod->setEnabled(enabled);
        }
    }
}

void ModManager::save()
{
    std::string path = getConfigPath();
    std::string content;
    content.reserve(256);
    content += "# OptiCraft Mods Configuration\n";
    for (const auto &mod : mods)
    {
        content += mod->getId();
        content += ":";
        content += (mod->isEnabled() ? "true" : "false");
        content += "\n";
    }

    if (!PlatformStorage::writeFile(path, content.data(), content.size()))
    {
        MC_LOG_ERROR("mods", "Failed to write mods config to %s\n", path.c_str());
    }
}

void ModManager::onTick()
{
    for (auto &mod : mods)
    {
        if (mod->isEnabled())
            mod->onTick();
    }
}

void ModManager::onRenderGameOverlay(GuiIngame *gui, int_t screenWidth, int_t screenHeight, float_t partialTick)
{
    for (auto &mod : mods)
    {
        if (mod->isEnabled())
            mod->onRenderGameOverlay(gui, screenWidth, screenHeight, partialTick);
    }
}

void ModManager::onDrawContainer(GuiContainer *container, int_t mouseX, int_t mouseY)
{
    for (auto &mod : mods)
    {
        if (mod->isEnabled())
            mod->onDrawContainer(container, mouseX, mouseY);
    }
}

bool ModManager::onContainerMouseClicked(GuiContainer *container, int_t x, int_t y, int_t button)
{
    for (auto &mod : mods)
    {
        if (mod->isEnabled())
        {
            if (mod->onContainerMouseClicked(container, x, y, button))
                return true;
        }
    }
    return false;
}

bool ModManager::onContainerKeyTyped(char_t c, int_t key)
{
    for (auto &mod : mods)
    {
        if (mod->isEnabled())
        {
            if (mod->onContainerKeyTyped(c, key))
                return true;
        }
    }
    return false;
}

void ModManager::onChatMessageReceived(const std::string &message)
{
    for (auto &mod : mods)
    {
        if (mod->isEnabled())
            mod->onChatMessageReceived(message);
    }
}

void ModManager::openModSettings(Minecraft *mc, const std::string &modId)
{
    IMod *mod = getMod(modId);
    if (mod != nullptr && mod->hasSettings())
        mod->openSettings(mc);
}
