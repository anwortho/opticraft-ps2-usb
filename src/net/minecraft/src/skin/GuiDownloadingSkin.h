#pragma once

#include "GuiScreen.h"
#include "SkinDownloader.h"
#include "platform/Thread.h"
#include "platform/Mutex.h"

#include <atomic>
#include <string>

class GuiButton;

class GuiDownloadingSkin : public GuiScreen
{
public:
    GuiDownloadingSkin(GuiScreen *parent, const std::string &username);
    ~GuiDownloadingSkin() override;

    void initGui() override;
    void updateScreen() override;
    void drawScreen(int_t mouseX, int_t mouseY, float_t partialTick) override;
    bool allowsPlatformPointerInput() const override { return true; }

protected:
    void keyTyped(char_t c, int_t key) override;
    void actionPerformed(GuiButton *button) override;
    void handleSpecializedMenuInput() override;

private:
    static void *threadEntry(void *argument);
    void runDownload();

    GuiScreen *parentScreen;
    std::string downloadUsername;
    PlatformThread worker;
    PlatformMutex stateLock;
    bool isRunning = false;
    bool isFinished = false;
    bool installedOnMainThread = false;
    std::string currentProgress;
    SkinDownloadResult result;
    std::atomic_bool cancelled{false};
    int updateCounter = 0;
    GuiButton *actionBtn = nullptr;
};
