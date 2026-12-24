#pragma once

#include "GuiScreen.h"
#include "WorldPackReader.h"

class GuiButton;

class GuiConfirmWorldImport : public GuiScreen
{
public:
    GuiConfirmWorldImport(GuiScreen *parent, const WorldPackInfo &world);
    ~GuiConfirmWorldImport() override = default;

    void initGui() override;
    void actionPerformed(GuiButton *button) override;
    void drawScreen(int_t mouseX, int_t mouseY, float_t partialTick) override;
    void keyTyped(char_t c, int_t key) override;
    void handleSpecializedMenuInput() override;
    bool allowsPlatformPointerInput() const override { return true; }

private:
    GuiScreen *parentScreen;
    WorldPackInfo worldInfo;
    std::string statusMessage;
    bool isError = false;
    // PS2 only: the selected destination is USB (mass:) instead of the boot
    // save target. Ignored on platforms that do not have two save devices.
    bool useUsbDestination = false;
};
