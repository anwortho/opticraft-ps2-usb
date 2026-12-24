#include "platform/ClientPlatformPolicy.h"

#include "net/minecraft/src/GameSettings.h"
#include "net/minecraft/src/RenderEngine.h"
#include "net/minecraft/src/legacy/LegacyUiTexture.h"
#include "platform/Log.h"
#include "ps2/storage/save/Ps2SaveStorage.h"

namespace ClientPlatformPolicy
{
int initialWidth()
{
    return 640;
}

int initialHeight()
{
    return 448;
}

std::string minecraftDirectory()
{
    return Ps2SaveStorage::root();
}

std::vector<std::string> storageRoots()
{
    return {Ps2SaveStorage::root(), "mass:/", "mass0:/", "cdrom0:/", "host:/"};
}

bool saveConverterUsesSavesSubdirectory()
{
    return false;
}

void applyGameSettingsDefaults(GameSettings* settings)
{
    if (settings == nullptr)
        return;

    settings->ofAnimatedWater = 2;
    settings->ofAnimatedLava = 2;
    settings->ofAnimatedFire = false;
    settings->ofAnimatedPortal = false;
    settings->ofAnimatedRedstone = false;
    settings->ofAnimatedExplosion = false;
    settings->ofAnimatedFlame = false;
    settings->ofAnimatedSmoke = false;
    settings->advancedOpengl = false;
    settings->ofOcclusionFancy = false;
    settings->toggleShift = true;
}

void preloadStartupTextures(RenderEngine* renderEngine)
{
    // PS2 loads UI textures on first use. Preloading them here permanently
    // raised the startup high-water mark and kept menu-only resources resident
    // before the menu actually needed them.
    (void)renderEngine;
}

void releaseWorldEntryAssets(RenderEngine* renderEngine)
{
    if (renderEngine == nullptr)
        return;

    // GuiMainMenu remains alive as the parent of GuiSelectWorld/GuiCreateWorld
    // until after startWorld() returns, so waiting for its destructor keeps the
    // cubemap resident during the heaviest allocation window. Release menu-only
    // textures before the World constructor instead; getTexture() reloads them
    // lazily when the main menu is shown again.
    for (int face = 0; face < 6; ++face)
        renderEngine->releaseTexture(
            "/title/bg/panorama" + std::to_string(face) + ".png");
    renderEngine->releaseTexture("/legacy/panorama.png");
    renderEngine->releaseTexture("/legacy/panorama-night.png");
    renderEngine->releaseTexture("/legacy/title.png");
    renderEngine->releaseTexture("/legacy/title_ps2.png");
    renderEngine->releaseTexture("/legacy/logo1.png");
    renderEngine->releaseTexture("/legacy/logo2.png");
    renderEngine->releaseTexture("/title/mclogo.png");
    renderEngine->releaseTexture("/title/mojang.png");
    renderEngine->releaseTexture("/title/black.png");

    // readTextureImageData() keeps at most one decoded helper image on PS2 for
    // short back-to-back reuse. No decoded helper is needed while constructing
    // a world, so return that last buffer to the heap as well.
    renderEngine->clearDecodedTextureCache();
}

void releaseWorldExitAssets(RenderEngine* renderEngine)
{
    if (renderEngine == nullptr)
        return;

    // The PS2 only has 4 MB of GS VRAM, roughly half of it left after the
    // framebuffers. World textures (mobs, armor, item atlases, particles) and
    // the Legacy GUI panels are reloaded lazily by getTexture(), so returning
    // them on world exit gives the title screen enough room for its panorama
    // and title art instead of leaving the menu on the bare gradient fallback.
    LegacyUiTexture::releaseWithPrefix(renderEngine, "/legacy/");
    static const char* const kPrefixes[] = {
        "/mob/", "/armor/", "/item/", "/environment/", "/art/", "/misc/",
        "/skins/", "/legacy/"
    };
    for (const char* prefix : kPrefixes)
        renderEngine->releaseTexturesWithPrefix(prefix);

    // Large vanilla container panels are only needed while a container screen
    // is open; dropping them too keeps the pool clear for later sessions.
    static const char* const kScreens[] = {
        "/gui/allitems.png", "/gui/container.png", "/gui/crafting.png",
        "/gui/inventory.png", "/gui/furnace.png", "/gui/enchant.png",
        "/gui/alchemy.png", "/gui/trap.png", "/gui/particles.png",
        "/gui/slot.png"
    };
    for (const char* path : kScreens)
        renderEngine->releaseTexture(path);
}

int panoramaSampleGrid()
{
    return 2;
}

void shutdownFlush()
{
    // Nothing to drain on the PS2: the teardown returns through main_ps2.cpp.
}

void shutdownFinalize()
{
    // PLATFORM_EXIT_PROCESS_ON_SHUTDOWN is 0 here, so the shutdown returns
    // to main_ps2.cpp instead of exiting -- this only exists to keep the
    // one-policy-symbol-per-platform contract.
}

void reportCrash(const std::string& description)
{
    MC_LOG_ERROR("crash", "%s\n", description.c_str());
}
}
