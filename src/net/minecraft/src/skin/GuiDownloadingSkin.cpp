#include "GuiDownloadingSkin.h"
#include "GuiSkinSelector.h"
#include "SkinManager.h"
#include "GuiButton.h"
#include "Minecraft.h"
#include "FontRenderer.h"
#include "SoundManager.h"
#include "platform/Log.h"

#ifdef PS2_PLATFORM
#include "ps2/system/Ps2ThreadPriority.h"
#endif

#if PLATFORM_PS2 || PLATFORM_WII
#include "platform/Input.h"
#endif

#include <mutex>

GuiDownloadingSkin::GuiDownloadingSkin(GuiScreen *parent, const std::string &username)
    : parentScreen(parent)
    , downloadUsername(username)
{
}

GuiDownloadingSkin::~GuiDownloadingSkin()
{
    cancelled.store(true);
    if (worker.joinable() && !worker.isCurrent())
        worker.join();
}

void *GuiDownloadingSkin::threadEntry(void *argument)
{
    auto *self = static_cast<GuiDownloadingSkin *>(argument);
    self->runDownload();
    return nullptr;
}

void GuiDownloadingSkin::runDownload()
{
    SkinDownloadResult res = SkinDownloader::downloadSkin(
        downloadUsername,
        [this](const std::string &msg) {
            std::lock_guard<PlatformMutex> lock(stateLock);
            currentProgress = msg;
        }
    );
    std::lock_guard<PlatformMutex> lock(stateLock);
    result = std::move(res);
    isFinished = true;
    isRunning = false;
}

void GuiDownloadingSkin::initGui()
{
    controlList.clear();

    const int_t btnW = 200;
    const int_t btnH = 20;
    const int_t centerX = width / 2 - btnW / 2;
    const int_t startY = height / 4 + 90;

    actionBtn = new GuiButton(0, centerX, startY, btnW, btnH, isFinished ? "Back" : "Cancel");
    controlList.push_back(actionBtn);

    if (!isRunning && !isFinished)
    {
        isRunning = true;
        currentProgress = "Starting download worker...";
#ifdef PS2_PLATFORM
        constexpr int kPriority = Ps2ThreadPriority::kNetwork;
#else
        constexpr int kPriority = 64;
#endif
        worker.start(&GuiDownloadingSkin::threadEntry, this, 64 * 1024, kPriority);
    }
}

void GuiDownloadingSkin::updateScreen()
{
    updateCounter++;

    std::lock_guard<PlatformMutex> lock(stateLock);
    if (isFinished && !installedOnMainThread)
    {
        if (result.success && !result.pngData.empty() && !cancelled.load())
        {
            currentProgress = "Installing to storage...";
            std::string installError;
            bool ok = SkinManager::installCustomSkinFromMemory(
                result.pngData.data(), result.pngData.size(), result.skinName, installError);

            if (!ok)
            {
                result.success = false;
                result.errorMessage = installError.empty() ? "Failed to save skin." : installError;
                installedOnMainThread = true;
            }
            else
            {
                installedOnMainThread = true;
                if (mc != nullptr && mc->sndManager != nullptr)
                    mc->sndManager->playSoundFX("random.click", 1.0f, 1.0f);

                SkinManager::init();
                SkinManager::setSelectedPackIndex(1);

                GuiSkinSelector *selector = dynamic_cast<GuiSkinSelector *>(parentScreen);
                if (selector == nullptr)
                {
                    selector = new GuiSkinSelector(nullptr);
                }
                selector->switchPack(1);
                const auto &custom = SkinManager::getCustomSkins();
                for (size_t i = 0; i < custom.size(); ++i)
                {
                    if (custom[i].name == result.skinName || custom[i].id == result.skinName ||
                        custom[i].id == "custom_" + result.skinName)
                    {
                        selector->setSelectedSkinIndex(static_cast<int>(i));
                        break;
                    }
                }
                mc->displayGuiScreen(selector);
                return;
            }
        }
        else if (!result.success)
        {
            installedOnMainThread = true;
        }

        if (actionBtn != nullptr)
        {
            actionBtn->displayString = "Back";
        }
    }
}

void GuiDownloadingSkin::keyTyped(char_t c, int_t key)
{
    if (key == 1) // ESC
    {
        cancelled.store(true);
        mc->displayGuiScreen(parentScreen);
    }
}

void GuiDownloadingSkin::actionPerformed(GuiButton *button)
{
    if (!button->enabled)
        return;

    if (button->id == 0) // Cancel or Back
    {
        cancelled.store(true);
        if (mc != nullptr && mc->sndManager != nullptr)
            mc->sndManager->playSoundFX("random.click", 1.0f, 1.0f);

        mc->displayGuiScreen(parentScreen);
    }
}

void GuiDownloadingSkin::handleSpecializedMenuInput()
{
#if PLATFORM_PS2 || PLATFORM_WII
    const PlatformTextInputSnapshot pad = platformTextInputSnapshot(platformMenuPad());
    if ((pad.pressed & (PLATFORM_TEXT_BACK | PLATFORM_TEXT_CLOSE)) != 0)
    {
        cancelled.store(true);
        mc->displayGuiScreen(parentScreen);
        return;
    }
#endif
}

void GuiDownloadingSkin::drawScreen(int_t mouseX, int_t mouseY, float_t partialTick)
{
    drawDefaultBackground();

    std::lock_guard<PlatformMutex> lock(stateLock);
    if (!isFinished)
    {
        std::string dots = "...";
        int dotCount = (updateCounter / 6) % 4;
        dots = dots.substr(0, dotCount);

        drawCenteredString(fontRenderer, "Downloading skin for '" + downloadUsername + "'" + dots, width / 2, height / 4 + 20, 0xFFFFFF);

        std::string prog = currentProgress.empty() ? "Connecting to server..." : currentProgress;
        drawCenteredString(fontRenderer, std::string("\xc2\xa7") + "e" + prog, width / 2, height / 4 + 45, 0xFFFF55);
        drawCenteredString(fontRenderer, std::string("\xc2\xa7") + "8HTTP Port 80 - crafthead.net / minotar.net", width / 2, height / 4 + 65, 0x888888);
    }
    else
    {
        if (result.success)
        {
            drawCenteredString(fontRenderer, std::string("\xc2\xa7") + "aSkin Downloaded Successfully!", width / 2, height / 4 + 25, 0x55FF55);
            drawCenteredString(fontRenderer, std::string("\xc2\xa7") + "7Installed to Custom Skins tab.", width / 2, height / 4 + 50, 0xCCCCCC);
        }
        else
        {
            drawCenteredString(fontRenderer, std::string("\xc2\xa7") + "cDownload Failed", width / 2, height / 4 + 20, 0xFF5555);
            drawCenteredString(fontRenderer, std::string("\xc2\xa7") + "c" + result.errorMessage, width / 2, height / 4 + 45, 0xFFAAAA);
            if (!currentProgress.empty())
            {
                drawCenteredString(fontRenderer, std::string("\xc2\xa7") + "8Last step: " + currentProgress, width / 2, height / 4 + 65, 0x888888);
            }
        }
    }

    GuiScreen::drawScreen(mouseX, mouseY, partialTick);
}
