#include "GuiLoadTexturePacksList.h"
#include "GuiSlot.h"
#include "GuiButton.h"
#include "Minecraft.h"
#include "FontRenderer.h"
#include "SoundManager.h"
#include "TexturePackList.h"
#include "GuiConfirmTexturePackInstall.h"
#include "GuiFileBrowser.h"
#include "FileBrowserPaths.h"
#include "mods/OchPackReader.h"
#include "platform/Storage.h"
#include "unzip.h"
#include "platform/PlatformConfig.h"

#if PLATFORM_PC
#include <SDL3/SDL_dialog.h>
#include <SDL3/SDL_error.h>
#include <SDL3/SDL_events.h>
#include <SDL3/SDL_init.h>
#endif

#ifdef PS2_PLATFORM
#include "ps2/storage/assets/Ps2Assets.h"
#endif

#if PLATFORM_PS2 || PLATFORM_WII
#include "platform/Input.h"
#endif

#include <algorithm>
#include <memory>
#include <mutex>

#if PLATFORM_PC
struct GuiTexturePackDialogState
{
    std::mutex mutex;
    bool complete = false;
    std::string filePath;
    std::string error;
};
#endif

namespace
{
void texturePackBrowserSelection(void *userData, const std::string &path)
{
    static_cast<GuiLoadTexturePacksList *>(userData)->acceptBrowserFile(path);
}

#if PLATFORM_PC
bool s_texturePackDialogEventsInitialized = false;

void SDLCALL texturePackDialogCallback(void *userdata, const char *const *fileList, int)
{
    std::unique_ptr<std::shared_ptr<GuiTexturePackDialogState>> holder(
        static_cast<std::shared_ptr<GuiTexturePackDialogState> *>(userdata));
    const std::shared_ptr<GuiTexturePackDialogState> state = *holder;
    std::lock_guard<std::mutex> lock(state->mutex);
    state->complete = true;
    if (fileList == nullptr)
        state->error = SDL_GetError();
    else if (fileList[0] != nullptr)
        state->filePath = fileList[0];
}

std::string texturePackFileName(const std::string &path)
{
    const std::size_t separator = path.find_last_of("/\\");
    return separator == std::string::npos ? path : path.substr(separator + 1);
}
#endif
}

class GuiSlotLoadTexturePacks : public GuiSlot
{
public:
    GuiSlotLoadTexturePacks(GuiLoadTexturePacksList *parentScreen)
        : GuiSlot(parentScreen->mc, parentScreen->width, parentScreen->height, 36, parentScreen->height - 38, 36)
        , parent(parentScreen)
    {
        setShowSelectionBox(true);
    }

    int_t getSize() override
    {
        return static_cast<int_t>(parent->getPacks().size());
    }

    void elementClicked(int_t index, bool doubleClicked) override
    {
        const auto &packs = parent->getPacks();
        if (index >= 0 && index < static_cast<int_t>(packs.size()))
        {
            parent->setSelectedPackIndex(index);

            if (parent->mc != nullptr && parent->mc->sndManager != nullptr)
                parent->mc->sndManager->playSoundFX("random.click", 1.0f, 1.0f);

            if (doubleClicked)
            {
                parent->setPendingConfirmIndex(index);
            }
        }
    }

    bool isSelected(int_t index) override
    {
        return index == parent->getSelectedPackIndex();
    }

    int_t getContentHeight() override
    {
        return getSize() * 36;
    }

    void drawBackground() override
    {
        parent->drawDefaultBackground();
    }

    void drawSlot(int_t index, int_t x, int_t y, int_t height, Tessellator *tess) override
    {
        const auto &packs = parent->getPacks();
        if (index < 0 || index >= static_cast<int_t>(packs.size()))
            return;

        const auto &pack = packs[index];
        FontRenderer *fr = parent->getFont();
        if (fr == nullptr)
            return;

        // Title & Version
        std::string title = pack.name;
        if (!pack.version.empty())
            title += " " + std::string("\xc2\xa7") + "7" + pack.version;
        parent->drawString(fr, title, x + 4, y + 4, 0xFFFFFF);

        // Description & Author
        std::string desc = pack.description;
        if (!pack.author.empty())
            desc += " " + std::string("\xc2\xa7") + "8(" + pack.author + ")";
        parent->drawString(fr, desc, x + 4, y + 18, 0x888888);

        // Badge on right
        int_t btnW = 76;
        int_t btnH = 18;
        int_t btnX = x + 216 - btnW;
        int_t btnY = y + 6;

        bool isInstalled = pack.isInstalled;
        int_t bgColor = isInstalled ? 0x80104510 : 0x80202030;
        int_t borderColor = isInstalled ? 0xFF28A828 : 0xFF405070;

        parent->drawRect(btnX, btnY, btnX + btnW, btnY + btnH, bgColor);
        parent->drawRect(btnX, btnY, btnX + btnW, btnY + 1, borderColor);
        parent->drawRect(btnX, btnY + btnH - 1, btnX + btnW, btnY + btnH, borderColor);
        parent->drawRect(btnX, btnY, btnX + 1, btnY + btnH, borderColor);
        parent->drawRect(btnX + btnW - 1, btnY, btnX + btnW, btnY + btnH, borderColor);

        std::string statusText = isInstalled ? (std::string("\xc2\xa7") + "a[ INSTALLED ]") : (std::string("\xc2\xa7") + "b[ AVAILABLE ]");
        parent->drawCenteredString(fr, statusText, btnX + btnW / 2, btnY + 5, 0xFFFFFF);
    }

private:
    GuiLoadTexturePacksList *parent;
};

GuiLoadTexturePacksList::GuiLoadTexturePacksList(GuiScreen *parent, Source source)
    : parentScreen(parent)
    , loadSource(source)
    , slotList(nullptr)
{
    if (loadSource == Source::Device)
    {
        screenTitle = "Available Texture Packs (Device)";
        emptyMessage1 = "No texture packs found on device.";
        emptyMessage2 = "Place .ochpack or .zip files in the 'texturepacks' folder.";
    }
    else
    {
        screenTitle = "Available Texture Packs (USB Storage)";
        emptyMessage1 = "No texture packs found on USB storage.";
        emptyMessage2 = "Checked: mass:/ and mass:/texturepacks/. Ensure USB is connected.";
    }
#if PLATFORM_PC
    screenTitle = "Load Texture Pack";
#endif
}

GuiLoadTexturePacksList::~GuiLoadTexturePacksList()
{
    delete slotList;
    slotList = nullptr;
}

void GuiLoadTexturePacksList::scanPacks()
{
    availablePacks.clear();
    selectedIndex = -1;
    debugLogs.clear();

    std::vector<std::string> scanDirs;

    if (loadSource == Source::Device)
    {
#ifdef PS2_PLATFORM
        std::string inst = Ps2Assets::installDir();
        debugLogs.push_back("installDir: '" + inst + "'");
        if (!inst.empty())
        {
            scanDirs.push_back(PlatformStorage::join(inst, "texturepacks"));
            scanDirs.push_back(PlatformStorage::join(inst, "TEXTUREPACKS"));
            if (inst.back() == ':')
            {
                scanDirs.push_back(inst + "texturepacks");
                scanDirs.push_back(inst + "/texturepacks");
            }
        }
        scanDirs.push_back("cdrom0:/texturepacks");
        scanDirs.push_back("cdrom0:/TEXTUREPACKS");
        scanDirs.push_back("host:texturepacks");
        scanDirs.push_back("host:/texturepacks");
#endif
        scanDirs.push_back("./texturepacks");
        scanDirs.push_back("texturepacks");
    }
    else
    {
        scanDirs.push_back("mass:/OptiCraftHeritage/texturepacks");
        scanDirs.push_back("mass:/texturepacks");
        scanDirs.push_back("mass:/TEXTUREPACKS");
        scanDirs.push_back("mass0:/OptiCraftHeritage/texturepacks");
        scanDirs.push_back("mass0:/texturepacks");
        scanDirs.push_back("mass:/");
        scanDirs.push_back("mass0:/");
        scanDirs.push_back("usb/texturepacks");
        scanDirs.push_back("./usb/texturepacks");
        scanDirs.push_back("usb");
        scanDirs.push_back("./usb");
    }

    std::string installedDir = mc != nullptr && mc->texturePackList != nullptr
        ? mc->texturePackList->getTexturePackDir()
        : "texturepacks";

    for (const auto &dir : scanDirs)
    {
        std::vector<std::string> entries;
        if (!PlatformStorage::listPathEntries(dir, entries) || entries.empty())
            continue;

        for (const auto &filename : entries)
        {
            std::string lowerName = filename;
            std::transform(lowerName.begin(), lowerName.end(), lowerName.begin(), ::tolower);
            bool isZip = (lowerName.size() >= 4 && lowerName.substr(lowerName.size() - 4) == ".zip");
            bool isOch = (lowerName.size() >= 8 && lowerName.substr(lowerName.size() - 8) == ".ochpack");
            if (!isZip && !isOch)
                continue;

            std::string fullPath = PlatformStorage::join(dir, filename);
            TexturePackCandidate candidate;
            candidate.filePath = fullPath;
            candidate.fileName = filename;

            if (isOch)
            {
                OchPackInfo info;
                if (OchPackReader::readInfo(fullPath, info))
                {
                    candidate.name = info.name;
                    candidate.version = info.version;
                    candidate.author = info.author;
                    candidate.description = info.description;
                    candidate.type = info.type;
                }
                else
                {
                    candidate.name = filename;
                    candidate.version = "1.0";
                    candidate.description = "Texture Pack (.ochpack)";
                    candidate.type = "texturepack";
                }
            }
            else
            {
                candidate.name = filename;
                candidate.version = "1.0";
                candidate.description = "Texture Pack (.zip)";
                candidate.type = "texturepack";
            }

            if (mc != nullptr && mc->texturePackList != nullptr)
            {
                candidate.isInstalled = mc->texturePackList->isPackInstalled(filename);
            }
            else
            {
                std::string destFile = PlatformStorage::join(installedDir, filename);
                candidate.isInstalled = PlatformStorage::exists(destFile);
            }

            bool duplicate = false;
            for (const auto &existing : availablePacks)
            {
                if (existing.fileName == candidate.fileName)
                {
                    duplicate = true;
                    break;
                }
            }
            if (!duplicate)
            {
                availablePacks.push_back(candidate);
                debugLogs.push_back("Found pack: " + candidate.name);
            }
        }
    }
}

void GuiLoadTexturePacksList::setSelectedPackIndex(int_t index)
{
    selectedIndex = index;
    for (auto *btn : controlList)
    {
        if (btn->id == 1) // Install button
        {
            btn->enabled = (selectedIndex >= 0 && selectedIndex < static_cast<int_t>(availablePacks.size()));
        }
    }
}

void GuiLoadTexturePacksList::initGui()
{
#if PLATFORM_PC
    delete slotList;
    slotList = nullptr;
    controlList.clear();
    controlList.push_back(new GuiButton(3, width / 2 - 155, height - 32, 100, 20, "Choose File..."));
    controlList.push_back(new GuiButton(4, width / 2 - 50, height - 32, 100, 20, "Browse Files"));
    controlList.push_back(new GuiButton(2, width / 2 + 55, height - 32, 100, 20, "Back"));
#else
    if (!scanned_)
    {
        scanPacks();
        scanned_ = true;
    }

    delete slotList;
    slotList = nullptr;

    controlList.clear();

    if (!availablePacks.empty())
    {
        slotList = new GuiSlotLoadTexturePacks(this);
        slotList->registerScrollButtons(controlList, 7, 8);

        controlList.push_back(new GuiButton(1, width / 2 - 155, height - 32, 100, 20, "Install Selected"));
        controlList.push_back(new GuiButton(4, width / 2 - 50, height - 32, 100, 20, "Browse Files"));
        controlList.push_back(new GuiButton(2, width / 2 + 55, height - 32, 100, 20, "Back"));
        setSelectedPackIndex(selectedIndex);
    }
    else
    {
        controlList.push_back(new GuiButton(4, width / 2 - 105, height - 36, 100, 20, "Browse Files"));
        controlList.push_back(new GuiButton(2, width / 2 + 5, height - 36, 100, 20, "Back"));
    }
#endif
}

void GuiLoadTexturePacksList::actionPerformed(GuiButton *button)
{
    if (!button->enabled)
        return;

    if (button->id == 4)
    {
        mc->displayGuiScreen(new GuiFileBrowser(this, texturePackBrowserSelection, this,
            {".ochpack", ".zip"}, "Load Texture Pack"));
        return;
    }

#if PLATFORM_PC
    if (button->id == 3)
    {
        choosePackFile();
        return;
    }
#endif

    if (button->id == 1) // Install Selected
    {
        if (selectedIndex >= 0 && selectedIndex < static_cast<int_t>(availablePacks.size()))
        {
            mc->displayGuiScreen(new GuiConfirmTexturePackInstall(this, availablePacks[selectedIndex]));
        }
    }
    else if (button->id == 2) // Back
    {
        mc->displayGuiScreen(parentScreen);
    }
    else if (slotList != nullptr)
    {
        slotList->actionPerformed(button);
    }
}

void GuiLoadTexturePacksList::keyTyped(char_t c, int_t key)
{
    if (key == 1) // ESC
    {
        mc->displayGuiScreen(parentScreen);
        return;
    }
    GuiScreen::keyTyped(c, key);
}

void GuiLoadTexturePacksList::updateScreen()
{
    GuiScreen::updateScreen();
#if PLATFORM_PC
    pollPackFileDialog();
#endif
    if (pendingConfirmIndex >= 0 && pendingConfirmIndex < static_cast<int_t>(availablePacks.size()))
    {
        int_t idx = pendingConfirmIndex;
        pendingConfirmIndex = -1;
        mc->displayGuiScreen(new GuiConfirmTexturePackInstall(this, availablePacks[idx]));
    }
}

void GuiLoadTexturePacksList::acceptBrowserFile(const std::string &path)
{
    if (path.empty())
        return;

    TexturePackCandidate candidate;
    candidate.filePath = path;
    candidate.fileName = FileBrowserPaths::baseName(path);
    std::string lowerName = candidate.fileName;
    std::transform(lowerName.begin(), lowerName.end(), lowerName.begin(),
        [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
    const bool isOch = lowerName.size() >= 8 && lowerName.substr(lowerName.size() - 8) == ".ochpack";
    if (isOch)
    {
        OchPackInfo info;
        if (!OchPackReader::readInfo(path, info))
        {
            fileDialogMessage_ = "Selected file is not a valid .ochpack package.";
            return;
        }
        candidate.name = info.name;
        candidate.version = info.version;
        candidate.author = info.author;
        candidate.description = info.description;
        candidate.type = info.type;
    }
    else
    {
        candidate.name = candidate.fileName;
        candidate.version = "1.0";
        candidate.description = "Texture Pack (.zip)";
        candidate.type = "texturepack";
    }
    candidate.isInstalled = mc != nullptr && mc->texturePackList != nullptr &&
        mc->texturePackList->isPackInstalled(candidate.fileName);

    fileDialogMessage_.clear();
    availablePacks.push_back(candidate);
    pendingConfirmIndex = static_cast<int_t>(availablePacks.size()) - 1;
}

#if PLATFORM_PC
void GuiLoadTexturePacksList::choosePackFile()
{
    if (fileDialogState_ != nullptr)
        return;

    if (!s_texturePackDialogEventsInitialized)
    {
        if (!SDL_InitSubSystem(SDL_INIT_EVENTS))
        {
            fileDialogMessage_ = "File picker failed: " + std::string(SDL_GetError());
            return;
        }
        s_texturePackDialogEventsInitialized = true;
    }

    fileDialogMessage_.clear();
    fileDialogState_ = std::make_shared<GuiTexturePackDialogState>();
    auto *callbackState = new std::shared_ptr<GuiTexturePackDialogState>(fileDialogState_);
    static const SDL_DialogFileFilter filters[] = {
        {"Texture pack archives", "ochpack;zip"}
    };
    const std::string startLocation = mc != nullptr && mc->texturePackList != nullptr
        ? mc->texturePackList->getTexturePackDir() : std::string();
    SDL_ShowOpenFileDialog(texturePackDialogCallback, callbackState, nullptr, filters, 1,
        startLocation.empty() ? nullptr : startLocation.c_str(), false);

    for (GuiButton *control : controlList)
        if (control->id == 3)
            control->enabled = false;
}

void GuiLoadTexturePacksList::pollPackFileDialog()
{
    if (fileDialogState_ == nullptr)
        return;

    SDL_PumpEvents();

    std::string filePath;
    std::string error;
    {
        std::lock_guard<std::mutex> lock(fileDialogState_->mutex);
        if (!fileDialogState_->complete)
            return;
        filePath = fileDialogState_->filePath;
        error = fileDialogState_->error;
    }
    fileDialogState_.reset();
    for (GuiButton *control : controlList)
        if (control->id == 3)
            control->enabled = true;

    if (filePath.empty())
    {
        if (!error.empty())
            fileDialogMessage_ = "File picker failed: " + error;
        return;
    }

    TexturePackCandidate candidate;
    candidate.filePath = filePath;
    candidate.fileName = texturePackFileName(filePath);
    std::string lowerName = candidate.fileName;
    std::transform(lowerName.begin(), lowerName.end(), lowerName.begin(),
        [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
    const bool isOch = lowerName.size() >= 8 && lowerName.substr(lowerName.size() - 8) == ".ochpack";
    if (isOch)
    {
        OchPackInfo info;
        if (OchPackReader::readInfo(filePath, info))
        {
            candidate.name = info.name;
            candidate.version = info.version;
            candidate.author = info.author;
            candidate.description = info.description;
            candidate.type = info.type;
        }
        else
        {
            candidate.name = candidate.fileName;
            candidate.version = "1.0";
            candidate.description = "Texture Pack (.ochpack)";
            candidate.type = "texturepack";
        }
    }
    else
    {
        candidate.name = candidate.fileName;
        candidate.version = "1.0";
        candidate.description = "Texture Pack (.zip)";
        candidate.type = "texturepack";
    }
    candidate.isInstalled = mc != nullptr && mc->texturePackList != nullptr &&
        mc->texturePackList->isPackInstalled(candidate.fileName);

    fileDialogMessage_.clear();
    mc->displayGuiScreen(new GuiConfirmTexturePackInstall(this, candidate));
}
#endif

void GuiLoadTexturePacksList::handleSpecializedMenuInput()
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

void GuiLoadTexturePacksList::drawScreen(int_t mouseX, int_t mouseY, float_t partialTick)
{
    if (slotList != nullptr)
    {
        slotList->drawScreen(mouseX, mouseY, partialTick);
    }
    else
    {
        drawDefaultBackground();
#if PLATFORM_PC
        drawCenteredString(fontRenderer, "Choose an .ochpack or .zip texture pack to install.",
            width / 2, 48, 0xAAAAAA);
        if (!fileDialogMessage_.empty())
            drawCenteredString(fontRenderer,
                fontRenderer->trimStringToWidth(fileDialogMessage_, width - 24), width / 2, 66, 0xFF7777);
#else
        drawCenteredString(fontRenderer, emptyMessage1, width / 2, 45, 0xAAAAAA);
        drawCenteredString(fontRenderer, emptyMessage2, width / 2, 58, 0x777777);

        int_t logY = 74;
        drawString(fontRenderer, std::string("\xc2\xa7") + "6[Diagnostics - Search Log]:", 15, logY, 0xFFAA00);
        logY += 12;
        int_t maxLines = 10;
        for (size_t i = 0; i < debugLogs.size() && (int_t)i < maxLines; ++i)
        {
            drawString(fontRenderer, std::string("\xc2\xa7") + "7" + debugLogs[i], 15, logY, 0x888888);
            logY += 10;
        }
#endif
    }

    drawCenteredString(fontRenderer, screenTitle, width / 2, 10, 0xFFFFFF);
#if PLATFORM_PC
    drawCenteredString(fontRenderer, std::string("\xc2\xa7") + "7Select a texture pack file from your computer", width / 2, 23, 0x888888);
#else
    drawCenteredString(fontRenderer, std::string("\xc2\xa7") + "7Select a texture pack to view details and install", width / 2, 23, 0x888888);
#endif

    GuiScreen::drawScreen(mouseX, mouseY, partialTick);
}
