#include "GuiImportWorldList.h"

#include "GuiConfirmWorldImport.h"
#include "GuiFileBrowser.h"
#include "GuiSlot.h"
#include "java/File.h"
#include "net/minecraft/src/FontRenderer.h"
#include "net/minecraft/src/GuiButton.h"
#include "net/minecraft/src/Minecraft.h"
#include "net/minecraft/src/SoundManager.h"
#include "net/minecraft/src/WorldModeIconRenderer.h"
#include "platform/PlatformConfig.h"
#include "platform/Storage.h"

#if PLATFORM_PC
#include <SDL3/SDL_dialog.h>
#include <SDL3/SDL_error.h>
#include <SDL3/SDL_events.h>
#include <SDL3/SDL_init.h>
#endif

#if PLATFORM_PS2 || PLATFORM_WII
#include "platform/Input.h"
#endif

#if PLATFORM_PS2
#include "ps2/storage/Ps2Storage.h"
#endif

#include <algorithm>
#include <cstdio>
#include <memory>
#include <mutex>
#include <string>

#if PLATFORM_PC
struct GuiImportWorldDialogState
{
    std::mutex mutex;
    bool complete = false;
    std::string filePath;
    std::string error;
};
#endif

namespace
{
const std::string SECTION = "\xc2\xa7";

void worldBrowserSelection(void *userData, const std::string &path)
{
    static_cast<GuiImportWorldList *>(userData)->acceptBrowserFile(path);
}

std::string initialImportRoot()
{
#if PLATFORM_PS2
    // The PS2 importer exists for worlds on the USB drive; start there.
    return Ps2Storage::massRoot();
#else
    return std::string();
#endif
}

#if PLATFORM_PC
bool s_fileDialogEventsInitialized = false;

void SDLCALL worldFileDialogCallback(void *userdata, const char *const *fileList, int)
{
    std::unique_ptr<std::shared_ptr<GuiImportWorldDialogState>> holder(
        static_cast<std::shared_ptr<GuiImportWorldDialogState> *>(userdata));
    const std::shared_ptr<GuiImportWorldDialogState> state = *holder;
    std::lock_guard<std::mutex> lock(state->mutex);
    state->complete = true;
    if (fileList == nullptr)
        state->error = SDL_GetError();
    else if (fileList[0] != nullptr)
        state->filePath = fileList[0];
}
#endif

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
}

class GuiSlotImportWorlds : public GuiSlot
{
public:
    explicit GuiSlotImportWorlds(GuiImportWorldList *parentScreen)
        : GuiSlot(parentScreen->mc, parentScreen->width, parentScreen->height,
                  36, parentScreen->height - 38, 42)
        , parent(parentScreen)
    {
        setShowSelectionBox(true);
    }

    int_t getSize() override
    {
        return static_cast<int_t>(parent->getWorlds().size());
    }

    void elementClicked(int_t index, bool doubleClicked) override
    {
        const auto &worlds = parent->getWorlds();
        if (index < 0 || index >= static_cast<int_t>(worlds.size()))
            return;

        parent->setSelectedWorldIndex(index);
        if (parent->mc != nullptr && parent->mc->sndManager != nullptr)
            parent->mc->sndManager->playSoundFX("random.click", 1.0f, 1.0f);

        if (doubleClicked && worlds[index].valid)
            parent->setPendingConfirmIndex(index);
    }

    bool isSelected(int_t index) override
    {
        return index == parent->getSelectedWorldIndex();
    }

    int_t getContentHeight() override
    {
        return getSize() * 42;
    }

    void drawBackground() override
    {
        parent->drawDefaultBackground();
    }

    void drawSlot(int_t index, int_t x, int_t y, int_t height, Tessellator *tess) override
    {
        (void)height;
        (void)tess;

        const auto &worlds = parent->getWorlds();
        if (index < 0 || index >= static_cast<int_t>(worlds.size()))
            return;

        const WorldPackInfo &world = worlds[index];
        FontRenderer *font = parent->getFont();
        if (font == nullptr)
            return;

        std::string title = world.name;
        if (!world.version.empty())
            title += " " + SECTION + "7" + world.version;
        const int_t textX = world.valid ? (x + 24) : (x + 4);
        const int_t titleMaxW = world.valid ? 132 : 150;
        const int_t bodyMaxW = world.valid ? 192 : 212;
        if (world.valid)
        {
            drawWorldModeIconTile(parent->mc, world.gameType, world.hardcore,
                                  x + 4, y + 10, 0.0f, 16);
        }
        parent->drawString(font, font->trimStringToWidth(title, titleMaxW), textX, y + 3, 0xFFFFFF);

        std::string description = world.description;
        if (!world.author.empty() && world.author != "Unknown")
            description += " " + SECTION + "8(" + world.author + ")";
        parent->drawString(font, font->trimStringToWidth(description, bodyMaxW), textX, y + 15, 0x888888);

        std::string detail;
        if (!world.valid)
        {
            detail = SECTION + "c" + world.error;
        }
        else
        {
            const std::string levelName = world.levelName.empty() ? world.name : world.levelName;
            detail = SECTION + "7Level: " + SECTION + "f" + levelName +
                     "  " + SECTION + "7Size: " + SECTION + "f" + formatWorldSize(world.worldBytes);
        }
        parent->drawString(font, font->trimStringToWidth(detail, bodyMaxW), textX, y + 27, 0x808080);

        const int_t badgeWidth = 56;
        const int_t badgeHeight = 14;
        const int_t badgeX = x + 160;
        const int_t badgeY = y + 4;
        const bool ready = world.valid;
        const int_t fill = ready ? 0x80204510 : 0x80301010;
        const int_t border = ready ? 0xFF28A828 : 0xFFA82828;

        parent->drawRect(badgeX, badgeY, badgeX + badgeWidth, badgeY + badgeHeight, fill);
        parent->drawRect(badgeX, badgeY, badgeX + badgeWidth, badgeY + 1, border);
        parent->drawRect(badgeX, badgeY + badgeHeight - 1, badgeX + badgeWidth, badgeY + badgeHeight, border);
        parent->drawRect(badgeX, badgeY, badgeX + 1, badgeY + badgeHeight, border);
        parent->drawRect(badgeX + badgeWidth - 1, badgeY, badgeX + badgeWidth, badgeY + badgeHeight, border);
        parent->drawCenteredString(font, ready ? (SECTION + "aREADY") : (SECTION + "cINVALID"),
            badgeX + badgeWidth / 2, badgeY + 3, 0xFFFFFF);
    }

private:
    GuiImportWorldList *parent;
};

GuiImportWorldList::GuiImportWorldList(GuiScreen *parent)
    : parentScreen(parent)
{
    screenTitle = "Import World";
    emptyMessage1 = "No world packages found.";
    emptyMessage2 = "Place packages/world folders in 'impworlds', mass:/worlds or mass:/saves, or use Browse Files.";
}

GuiImportWorldList::~GuiImportWorldList()
{
    delete slotList;
    slotList = nullptr;
}

void GuiImportWorldList::scanWorlds()
{
    availableWorlds.clear();
    selectedIndex = -1;
    debugLogs.clear();

    std::string dataDir;
    if (Minecraft::getMinecraftDir() != nullptr)
        dataDir = Minecraft::getMinecraftDir()->toString();

    WorldPackReader::ensureImportDirectories(dataDir);
    availableWorlds = WorldPackReader::scan(dataDir, &debugLogs);

    const std::string savesDir = WorldPackReader::savesDirectory(dataDir);
    debugLogs.push_back("Save target: " + (savesDir.empty() ? std::string("(unavailable)") : savesDir));
}

void GuiImportWorldList::setSelectedWorldIndex(int_t index)
{
    selectedIndex = index;
    for (GuiButton *button : controlList)
    {
        if (button->id == 1)
        {
            button->enabled = selectedIndex >= 0 &&
                selectedIndex < static_cast<int_t>(availableWorlds.size()) &&
                availableWorlds[selectedIndex].valid;
        }
    }
}

void GuiImportWorldList::initGui()
{
#if PLATFORM_PC
    delete slotList;
    slotList = nullptr;
    clearControlList();
    controlList.push_back(new GuiButton(3, width / 2 - 155, height - 32, 100, 20, "Choose File..."));
    controlList.push_back(new GuiButton(4, width / 2 - 50, height - 32, 100, 20, "Browse Files"));
    controlList.push_back(new GuiButton(2, width / 2 + 55, height - 32, 100, 20, "Back"));
#else
    if (!scanned)
    {
        scanWorlds();
        scanned = true;
    }

    delete slotList;
    slotList = nullptr;
    clearControlList();

    if (!availableWorlds.empty())
    {
        slotList = new GuiSlotImportWorlds(this);
        slotList->registerScrollButtons(controlList, 7, 8);

        controlList.push_back(new GuiButton(1, width / 2 - 155, height - 32, 100, 20,
                                            "Import Selected"));
        controlList.push_back(new GuiButton(4, width / 2 - 50, height - 32, 100, 20, "Browse Files"));
        controlList.push_back(new GuiButton(2, width / 2 + 55, height - 32, 100, 20, "Back"));
        setSelectedWorldIndex(selectedIndex);
    }
    else
    {
        controlList.push_back(new GuiButton(4, width / 2 - 105, height - 36, 100, 20, "Browse Files"));
        controlList.push_back(new GuiButton(2, width / 2 + 5, height - 36, 100, 20, "Back"));
    }
#endif
}

void GuiImportWorldList::actionPerformed(GuiButton *button)
{
    if (button == nullptr || !button->enabled)
        return;

    if (button->id == 4)
    {
        mc->displayGuiScreen(new GuiFileBrowser(this, worldBrowserSelection, this,
            {".ochworld", ".zip"}, "Import World",
            FileBrowserMode::WorldsAndPackages, initialImportRoot()));
        return;
    }

#if PLATFORM_PC
    if (button->id == 3)
    {
        chooseWorldFile();
        return;
    }
#endif

    if (button->id == 1)
    {
        if (selectedIndex >= 0 && selectedIndex < static_cast<int_t>(availableWorlds.size()) &&
            availableWorlds[selectedIndex].valid)
        {
            mc->displayGuiScreen(new GuiConfirmWorldImport(this, availableWorlds[selectedIndex]));
        }
        return;
    }
    if (button->id == 2)
    {
        mc->displayGuiScreen(parentScreen);
        return;
    }
    if (slotList != nullptr)
        slotList->actionPerformed(button);
}

void GuiImportWorldList::keyTyped(char_t c, int_t key)
{
    if (key == 1)
    {
        mc->displayGuiScreen(parentScreen);
        return;
    }
    GuiScreen::keyTyped(c, key);
}

void GuiImportWorldList::updateScreen()
{
    GuiScreen::updateScreen();
#if PLATFORM_PC
    pollWorldFileDialog();
#endif
    if (pendingConfirmIndex >= 0 &&
        pendingConfirmIndex < static_cast<int_t>(availableWorlds.size()) &&
        availableWorlds[pendingConfirmIndex].valid)
    {
        const int_t index = pendingConfirmIndex;
        pendingConfirmIndex = -1;
        mc->displayGuiScreen(new GuiConfirmWorldImport(this, availableWorlds[index]));
    }
}

void GuiImportWorldList::acceptBrowserFile(const std::string &path)
{
    if (path.empty())
        return;

    WorldPackInfo world;
    const bool isDirectory = PlatformStorage::pathIsDirectory(path);
    const bool read = isDirectory ? WorldPackReader::readDirectoryInfo(path, world)
                                  : WorldPackReader::readInfo(path, world);
    if (!read)
    {
        fileDialogMessage = world.error.empty()
            ? (isDirectory ? "Selected folder is not a Minecraft world."
                           : "Selected file is not a valid world package.")
            : world.error;
        return;
    }

    fileDialogMessage.clear();
    availableWorlds.push_back(world);
    pendingConfirmIndex = static_cast<int_t>(availableWorlds.size()) - 1;
}

#if PLATFORM_PC
void GuiImportWorldList::chooseWorldFile()
{
    if (fileDialogState != nullptr)
        return;

    if (!s_fileDialogEventsInitialized)
    {
        if (!SDL_InitSubSystem(SDL_INIT_EVENTS))
        {
            fileDialogMessage = "File picker failed: " + std::string(SDL_GetError());
            return;
        }
        s_fileDialogEventsInitialized = true;
    }

    fileDialogMessage.clear();
    fileDialogState = std::make_shared<GuiImportWorldDialogState>();
    auto *callbackState = new std::shared_ptr<GuiImportWorldDialogState>(fileDialogState);
    static const SDL_DialogFileFilter filters[] = {
        {"OptiCraft world packages", "ochworld;zip"}
    };

    std::string startLocation;
    if (Minecraft::getMinecraftDir() != nullptr)
        startLocation = Minecraft::getMinecraftDir()->toString();
    SDL_ShowOpenFileDialog(worldFileDialogCallback, callbackState, nullptr, filters, 1,
        startLocation.empty() ? nullptr : startLocation.c_str(), false);

    for (GuiButton *control : controlList)
        if (control->id == 3)
            control->enabled = false;
}

void GuiImportWorldList::pollWorldFileDialog()
{
    if (fileDialogState == nullptr)
        return;

    SDL_PumpEvents();

    std::string filePath;
    std::string error;
    {
        std::lock_guard<std::mutex> lock(fileDialogState->mutex);
        if (!fileDialogState->complete)
            return;
        filePath = fileDialogState->filePath;
        error = fileDialogState->error;
    }
    fileDialogState.reset();
    for (GuiButton *control : controlList)
        if (control->id == 3)
            control->enabled = true;

    if (filePath.empty())
    {
        if (!error.empty())
            fileDialogMessage = "File picker failed: " + error;
        return;
    }

    WorldPackInfo world;
    if (!WorldPackReader::readInfo(filePath, world))
    {
        fileDialogMessage = world.error.empty() ? "Selected file is not a valid world package." : world.error;
        return;
    }

    fileDialogMessage.clear();
    mc->displayGuiScreen(new GuiConfirmWorldImport(this, world));
}
#endif

void GuiImportWorldList::handleSpecializedMenuInput()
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

void GuiImportWorldList::drawScreen(int_t mouseX, int_t mouseY, float_t partialTick)
{
    if (slotList != nullptr)
    {
        slotList->drawScreen(mouseX, mouseY, partialTick);
    }
    else
    {
        drawDefaultBackground();
#if PLATFORM_PC
        drawCenteredString(fontRenderer, "Choose a .ochworld or .zip world package to import.",
            width / 2, 58, 0xAAAAAA);
        if (!fileDialogMessage.empty())
            drawCenteredString(fontRenderer, fontRenderer->trimStringToWidth(fileDialogMessage, width - 24),
                width / 2, 76, 0xFF7777);
#else
        drawCenteredString(fontRenderer, emptyMessage1, width / 2, 45, 0xAAAAAA);
        drawCenteredString(fontRenderer,
            fontRenderer->trimStringToWidth(emptyMessage2, width - 24),
            width / 2, 58, 0x777777);

        int_t logY = 76;
        drawString(fontRenderer, SECTION + "6[Search paths]:", 15, logY, 0xFFAA00);
        logY += 12;
        for (std::size_t i = 0; i < debugLogs.size() && i < 12; ++i)
        {
            drawString(fontRenderer, SECTION + "7" + fontRenderer->trimStringToWidth(debugLogs[i], width - 30),
                15, logY, 0x888888);
            logY += 10;
        }
#endif
    }

    drawCenteredString(fontRenderer, screenTitle, width / 2, 10, 0xFFFFFF);
#if PLATFORM_PC
    drawCenteredString(fontRenderer, "Select a world package from your computer",
        width / 2, 23, 0x888888);
#else
    drawCenteredString(fontRenderer,
        SECTION + "7Select a world package to install into your save storage",
        width / 2, 23, 0x888888);
#endif

    GuiScreen::drawScreen(mouseX, mouseY, partialTick);
}
