#pragma once

#include "GuiScreen.h"
#include <string>

class GuiButton;
class GuiTextField;

class GuiDownloadSkin : public GuiScreen
{
public:
    explicit GuiDownloadSkin(GuiScreen *parent);
    ~GuiDownloadSkin() override;

    void initGui() override;
    void updateScreen() override;
    void drawScreen(int_t mouseX, int_t mouseY, float_t partialTick) override;
    bool allowsPlatformPointerInput() const override { return true; }
    void onGuiClosed() override;

protected:
    void keyTyped(char_t c, int_t key) override;
    void mouseClicked(int_t x, int_t y, int_t button) override;
    void actionPerformed(GuiButton *button) override;
    void handleSpecializedMenuInput() override;

private:
    GuiScreen *parentScreen;
    GuiTextField *usernameField;
    GuiButton *downloadButton;
    std::string statusMessage;
};
