#include "GuiConfirmWorldImport.h"

#include "GuiImportWorldList.h"
#include "LegacyReadOnlyWorld.h"
#include "java/File.h"
#include "net/minecraft/src/FontRenderer.h"
#include "net/minecraft/src/GuiButton.h"
#include "net/minecraft/src/Minecraft.h"
#include "net/minecraft/src/SoundManager.h"
#include "platform/Log.h"
#include "platform/PlatformConfig.h"
#include "platform/Storage.h"

#if PLATFORM_PS2
#include "ps2/storage/save/MassSavePS2.h"
#include "ps2/storage/save/Ps2SaveStorage.h"
#include "ps2/storage/save/Ps2MemoryCard.h"
#endif

#if PLATFORM_PS2 || PLATFORM_WII
#include "platform/Input.h"
#endif

#include <string>

namespace
{
const std::string SECTION = "\xc2\xa7";

std::string formatWorldSize(std::int64_t bytes)
{
    if (bytes < 0)
        return "unknown";
    if (bytes < 1024)
        return std::to_string(bytes) + " B";
    if (bytes < 1024 * 1024)
        return std::to_string((bytes + 1023) / 1024) + " KB";

    const std::int64_t megabytes = bytes / (1024 * 1024);
    const std::int64_t tenth = ((bytes % (1024 * 1024)) * 10) / (1024 * 1024);
    return std::to_string(megabytes) + "." + std::to_string(tenth) + " MB";
}

#if PLATFORM_PS2
constexpr std::int64_t MEMORY_CARD_USABLE_BYTES = 7LL * 1024LL * 1024LL;

// The card also holds the filesystem/directory overhead, so a world that fits
// "by byte count" against the full 8 MB can still run out mid-extraction. Keep
// the conservative 7 MB ceiling the warning already used, and honour a lower
// free-space report when the card can provide one.
bool worldFitsMemoryCard(std::int64_t worldBytes)
{
    if (worldBytes > MEMORY_CARD_USABLE_BYTES)
        return false;
    const std::int64_t freeBytes = Ps2MemoryCard::getFreeBytes();
    return freeBytes < 0 || worldBytes <= freeBytes;
}

std::string destinationButtonLabel(bool useUsb)
{
    return useUsb ? "Destination: USB Drive (mass:)"
                  : "Destination: Memory Card (mc0:)";
}
#endif
}

GuiConfirmWorldImport::GuiConfirmWorldImport(GuiScreen *parent, const WorldPackInfo &world)
    : parentScreen(parent)
    , worldInfo(world)
{
}

void GuiConfirmWorldImport::initGui()
{
    clearControlList();
    useUsbDestination = false;

#if PLATFORM_PS2
    if (Ps2SaveStorage::target() == Ps2SaveStorage::Target::MemoryCard && ps2_mass_connected())
    {
        // A world that does not fit is unusable on the card, so aim at USB by
        // default. The selector still lets the player put a small world on the
        // card (or deliberately override the recommendation).
        useUsbDestination = !worldFitsMemoryCard(worldInfo.worldBytes);
        controlList.push_back(new GuiButton(3, width / 2 - 155, height - 61, 310, 20,
                                            destinationButtonLabel(useUsbDestination)));
    }
    else if (Ps2SaveStorage::target() == Ps2SaveStorage::Target::MassStorage)
    {
        useUsbDestination = true;
    }
#endif

    const bool canPlayInPlace = worldInfo.directory && worldInfo.saveVersion == 19133;
    if (canPlayInPlace)
    {
        // A world folder can be opened where it is. Import still copies it for
        // players who want it in the active save storage.
        controlList.push_back(new GuiButton(4, width / 2 - 155, height - 35, 100, 20,
                                            "Play Read-Only"));
        controlList.push_back(new GuiButton(1, width / 2 - 50, height - 35, 100, 20,
                                            "Import (Copy)"));
        controlList.push_back(new GuiButton(2, width / 2 + 55, height - 35, 100, 20, "Cancel"));
    }
    else
    {
        controlList.push_back(new GuiButton(1, width / 2 - 155, height - 35, 150, 20,
                                            "Import World"));
        controlList.push_back(new GuiButton(2, width / 2 + 5, height - 35, 150, 20, "Cancel"));
    }
}

void GuiConfirmWorldImport::actionPerformed(GuiButton *button)
{
    if (button == nullptr || !button->enabled)
        return;

    if (button->id == 2)
    {
        mc->displayGuiScreen(parentScreen);
        return;
    }

    if (button->id == 4)
    {
        std::string error;
        if (!LegacyReadOnlyWorld::play(mc, worldInfo.filePath, error))
        {
            isError = true;
            statusMessage = error.empty() ? "This world could not be opened." : error;
        }
        return;
    }

#if PLATFORM_PS2
    if (button->id == 3)
    {
        useUsbDestination = !useUsbDestination;
        button->displayString = destinationButtonLabel(useUsbDestination);
        statusMessage.clear();
        isError = false;
        return;
    }
#endif

    if (button->id != 1)
        return;

#if PLATFORM_PS2
    const Ps2SaveStorage::Target destination =
        useUsbDestination ? Ps2SaveStorage::Target::MassStorage : Ps2SaveStorage::target();
    if (destination == Ps2SaveStorage::Target::MemoryCard && !worldFitsMemoryCard(worldInfo.worldBytes))
    {
        const std::int64_t freeBytes = Ps2MemoryCard::getFreeBytes();
        isError = true;
        if (freeBytes >= 0)
            statusMessage = "Cannot import: World needs " + formatWorldSize(worldInfo.worldBytes) +
                            ", but Memory Card only has " + formatWorldSize(freeBytes) + " free.";
        else
            statusMessage = "Cannot import: World needs " + formatWorldSize(worldInfo.worldBytes) +
                            ", which is too large for the PS2 Memory Card (8 MB). Choose USB Drive.";
        MC_LOG_WARN("worldimport", "Blocked import to mc0: needs %lld, free %lld\n",
                    (long long)worldInfo.worldBytes, (long long)freeBytes);
        return;
    }
    std::string dataDir = Ps2SaveStorage::rootFor(destination);
#else
    std::string dataDir;
    if (Minecraft::getMinecraftDir() != nullptr)
        dataDir = Minecraft::getMinecraftDir()->toString();
#endif
    const std::string savesDir = WorldPackReader::savesDirectory(dataDir);
    const std::string desiredName = worldInfo.levelName.empty() ? worldInfo.name : worldInfo.levelName;

    std::string worldDir;
    std::string error;
    const bool imported = worldInfo.directory
        ? WorldPackReader::importDirectoryTo(worldInfo, savesDir, desiredName, worldDir, error)
        : WorldPackReader::importTo(worldInfo, savesDir, desiredName, worldDir, error);
    if (!imported)
    {
        isError = true;
        statusMessage = error.empty() ? "Could not import the world." : error;
        MC_LOG_ERROR("worldimport", "Import failed for '%s': %s\n",
                     worldInfo.fileName.c_str(), statusMessage.c_str());
        return;
    }

#if PLATFORM_PS2
    if (destination != Ps2SaveStorage::target())
    {
        // Switch the save loader before recording the new target: if the
        // switch fails the game must keep saving to the old device.
        if (!mc->switchSaveStorage(dataDir))
        {
            isError = true;
            statusMessage = "World imported, but the save storage could not be switched.";
            MC_LOG_ERROR("worldimport", "Imported to '%s' but could not switch save storage\n",
                         dataDir.c_str());
            return;
        }
        Ps2SaveStorage::setTarget(destination);
    }
#endif

    if (mc->sndManager != nullptr)
        mc->sndManager->playSoundFX("random.click", 1.0f, 1.0f);

    GuiScreen *target = parentScreen;
    auto *list = dynamic_cast<GuiImportWorldList *>(parentScreen);
    if (list != nullptr && list->getParent() != nullptr)
        target = list->getParent();
    mc->displayGuiScreen(target);
}

void GuiConfirmWorldImport::keyTyped(char_t c, int_t key)
{
    if (key == 1)
    {
        mc->displayGuiScreen(parentScreen);
        return;
    }
    GuiScreen::keyTyped(c, key);
}

void GuiConfirmWorldImport::handleSpecializedMenuInput()
{
#if PLATFORM_PS2 || PLATFORM_WII
    const PlatformTextInputSnapshot pad = platformTextInputSnapshot(platformMenuPad());
    if ((pad.pressed & (PLATFORM_TEXT_BACK | PLATFORM_TEXT_CLOSE)) != 0)
    {
        mc->displayGuiScreen(parentScreen);
        return;
    }
#endif
}

void GuiConfirmWorldImport::drawScreen(int_t mouseX, int_t mouseY, float_t partialTick)
{
    drawDefaultBackground();

    drawCenteredString(fontRenderer, "Import World", width / 2, 12, 0xFFFFFF);

    drawCenteredString(fontRenderer, SECTION + "e" + worldInfo.name, width / 2, 26, 0xFFFFFF);

    const std::string author = worldInfo.author.empty() ? "Unknown" : worldInfo.author;
    drawCenteredString(fontRenderer,
        SECTION + "7By: " + SECTION + "f" + author +
        "   " + SECTION + "7Version: " + SECTION + "f" + worldInfo.version,
        width / 2, 38, 0xAAAAAA);

    const std::string archiveStr = formatWorldSize(worldInfo.archiveSize);
    const std::string neededStr = formatWorldSize(worldInfo.worldBytes);
    const std::string sourceLabel = worldInfo.directory ? "Folder: " : "Package: ";
    const std::string sizeLabel = worldInfo.directory
        ? "  " + SECTION + "7(" + neededStr + ")"
        : "  " + SECTION + "7(" + archiveStr + " -> " + neededStr + ")";
    drawCenteredString(fontRenderer,
        SECTION + "f" + sourceLabel + SECTION + "a" + worldInfo.fileName + sizeLabel,
        width / 2, 50, 0xFFFFFF);

    bool isMemoryCard = false;
    bool usingUsb = false;
    std::string destLabel = "Save Storage";
    std::int64_t freeBytes = -1;

#if PLATFORM_PS2
    const Ps2SaveStorage::Target destination =
        useUsbDestination ? Ps2SaveStorage::Target::MassStorage : Ps2SaveStorage::target();
    if (destination == Ps2SaveStorage::Target::MemoryCard)
    {
        isMemoryCard = true;
        destLabel = "Memory Card (mc0:)";
        freeBytes = Ps2MemoryCard::getFreeBytes();
    }
    else if (destination == Ps2SaveStorage::Target::MassStorage)
    {
        usingUsb = true;
        destLabel = "USB Mass Storage (mass:)";
    }
#endif

    std::string destDetail = SECTION + "7Target: " + SECTION + (isMemoryCard ? "e" : "a") + destLabel;
    if (freeBytes >= 0)
        destDetail += "  " + SECTION + "7Free: " + SECTION + "f" + formatWorldSize(freeBytes);
    drawCenteredString(fontRenderer, destDetail, width / 2, 62, 0xFFFFFF);

    // Warning section
    if (isMemoryCard)
    {
        const bool tooLarge = worldInfo.worldBytes > (7LL * 1024LL * 1024LL) ||
                              (freeBytes >= 0 && worldInfo.worldBytes > freeBytes);
        if (tooLarge)
        {
            drawCenteredString(fontRenderer,
                SECTION + "c[WARNING: LIMITED MEMORY CARD STORAGE]",
                width / 2, 78, 0xFF5555);
            drawCenteredString(fontRenderer,
                SECTION + "eThis world requires ~" + neededStr + " uncompressed (PS2 Memory Card has 8 MB).",
                width / 2, 90, 0xFFFF55);
            drawCenteredString(fontRenderer,
                SECTION + "eImporting to Memory Card may fail, corrupt, or exhaust storage.",
                width / 2, 102, 0xFFFF55);
            std::string hint = "Choose the USB Drive destination above (mass:) to keep this world.";
#if PLATFORM_PS2
            if (!ps2_mass_connected())
                hint = "Connect a USB drive, then reopen Import World to use it.";
#endif
            drawCenteredString(fontRenderer, SECTION + "b" + hint, width / 2, 114, 0x55FFFF);
        }
        else
        {
            drawCenteredString(fontRenderer,
                SECTION + "eNotice: This world requires approximately " + neededStr + " of storage.",
                width / 2, 80, 0xFFFF55);
            drawCenteredString(fontRenderer,
                SECTION + "7Ensure sufficient free storage is available on your Memory Card.",
                width / 2, 94, 0x888888);
            drawCenteredString(fontRenderer,
                SECTION + "7Existing worlds are never overwritten.",
                width / 2, 108, 0x888888);
        }
    }
    else
    {
        drawCenteredString(fontRenderer,
            SECTION + "aStorage device: " + destLabel,
            width / 2, 80, 0x55FF55);
#if PLATFORM_PS2
        const bool tooLargeForCard = usingUsb && worldInfo.worldBytes > MEMORY_CARD_USABLE_BYTES;
#else
        const bool tooLargeForCard = false;
#endif
        if (tooLargeForCard)
            drawCenteredString(fontRenderer,
                SECTION + "eThis world is too large for a Memory Card, so it will be saved to USB.",
                width / 2, 94, 0xFFFF55);
        else
            drawCenteredString(fontRenderer,
                SECTION + "7Ensure sufficient free storage is available (~" + neededStr + ").",
                width / 2, 94, 0x888888);
        drawCenteredString(fontRenderer,
            SECTION + "7Existing worlds are never overwritten.",
            width / 2, 108, 0x888888);
    }

    if (!statusMessage.empty())
    {
        drawCenteredString(fontRenderer,
            fontRenderer->trimStringToWidth(statusMessage, width - 24),
            width / 2, 128, isError ? 0xFF5555 : 0x55FF55);
    }

    GuiScreen::drawScreen(mouseX, mouseY, partialTick);
}
