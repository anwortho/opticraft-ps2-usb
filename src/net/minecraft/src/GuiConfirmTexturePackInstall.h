#pragma once

#include "GuiScreen.h"
#include "GuiLoadTexturePacksList.h"

class GuiButton;

class GuiConfirmTexturePackInstall : public GuiScreen
{
public:
    GuiConfirmTexturePackInstall(GuiScreen *parent, const TexturePackCandidate &pack);
    ~GuiConfirmTexturePackInstall() override = default;

    void initGui() override;
    void actionPerformed(GuiButton *button) override;
    void drawScreen(int_t mouseX, int_t mouseY, float_t partialTick) override;
    void keyTyped(char_t c, int_t key) override;
    void handleSpecializedMenuInput() override;
    bool allowsPlatformPointerInput() const override { return true; }

private:
    GuiScreen *parentScreen;
    TexturePackCandidate packInfo;
    std::string statusMessage;
    bool isError = false;
};
