#pragma once

#include "platform/PlatformConfig.h"
#include "net/minecraft/src/GuiScreen.h"
#include "net/minecraft/src/skin/PlayerGenderConfig.h"
#include "net/minecraft/src/skin/BreastPhysicsState.h"

#include <string>

class GuiButton;
class ModelBiped;

class GuiSkinGenderOptions : public GuiScreen
{
public:
    GuiSkinGenderOptions(GuiScreen *parent, bool isPlayer2 = false, const std::string &skinIdOverride = "");
    ~GuiSkinGenderOptions() override;

    void initGui() override;
    void updateScreen() override;
    void drawScreen(int_t mouseX, int_t mouseY, float_t partialTick) override;
    void keyTyped(char_t c, int_t key) override;
    void mouseClicked(int_t mouseX, int_t mouseY, int_t button) override;
    void mouseMovedOrUp(int_t mouseX, int_t mouseY, int_t button) override;
    void actionPerformed(GuiButton *button) override;
    void onGuiClosed() override;
    bool doesGuiPauseGame() override;

protected:
    bool allowsPlatformPointerInput() const override { return true; }
    void handleSpecializedMenuInput() override;

private:
    PlayerGenderConfig &activeConfig();
    const PlayerGenderConfig &activeConfig() const;
    BreastArmorProfile previewArmorProfile() const;
    void rebuildControls();
    void saveAndClose();
    void cyclePreset();
    void playVoiceTest();

    GuiScreen *parentScreen;
    bool isPlayer2Config;
    std::string skinIdOverride;

    int activeTab; // 0 = Basic, 1 = Physics, 2 = Armor & Audio
    int previewPose; // 0 = Walk, 1 = Sneak, 2 = Attack
    int previewArmorMode; // 0 = None, 1 = Leather, 2 = Iron
    int presetIndex;

    float previewYaw;
    bool draggingPreview;
    int_t lastDragMouseX;
    float previewAgeTicks;
    float walkPos;
    float walkSpeed;
    float attackSwing;
    float jumpImpulse;

    ModelBiped *previewModel;
    ModelBiped *previewArmorModel;
    BreastPhysicsState previewLeftPhys;
    BreastPhysicsState previewRightPhys;

    // Layout rects
    int_t panelX;
    int_t panelY;
    int_t panelW;
    int_t panelH;
    int_t previewX;
    int_t previewY;
    int_t previewW;
    int_t previewH;
    int_t ctrlX;
    int_t ctrlW;
    int_t tabY;
    int_t tabW;
    int_t tabH;
    int_t tabX[3];

#if PLATFORM_PS2
    unsigned short lastPadHeld;
#endif
};
