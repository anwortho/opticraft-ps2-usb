#include "GuiSkinGenderOptions.h"

#include "SkinManager.h"
#include "GuiButton.h"
#include "Minecraft.h"
#include "FontRenderer.h"
#include "GameSettings.h"
#include "RenderEngine.h"
#include "RenderHelper.h"
#include "SoundManager.h"
#include "StringTranslate.h"
#include "ModelBiped.h"
#include "ModelRenderer.h"
#include "net/minecraft/src/ControlIcon.h"
#include "net/minecraft/src/UiStrings.h"
#include "platform/RenderAPI.h"
#include "platform/PlatformCompat.h"
#include "pc/lwjgl/Keyboard.h"

#if PLATFORM_PS2 || PLATFORM_WII
#include "platform/Input.h"
#endif

#ifdef PS2_PLATFORM
#include "ps2/input/Ps2PadState.h"
#include "ps2/input/Ps2PadKeyCodes.h"
#endif

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <functional>
#include <string>

namespace
{
enum ButtonIds : int_t
{
    BTN_TAB_BASE = 100,
    BTN_JUMP_TEST = 110,
    BTN_PREVIEW_ARMOR = 111,
    BTN_PREVIEW_POSE = 112,
    BTN_DONE = 113,

    // Tab 0: Basic
    BTN_GENDER = 200,
    BTN_SLIDER_SIZE = 201,
    BTN_SLIDER_X = 202,
    BTN_SLIDER_Y = 203,
    BTN_SLIDER_Z = 204,
    BTN_SLIDER_CLEAVAGE = 205,
    BTN_RESET_BASIC = 206,

    // Tab 1: Physics
    BTN_PHYSICS_ENABLED = 210,
    BTN_UNIBOOB = 211,
    BTN_SLIDER_BOUNCE = 212,
    BTN_SLIDER_FLOPPY = 213,
    BTN_BREATHING = 214,

    // Tab 2: Armor & Audio
    BTN_SHOW_IN_ARMOR = 220,
    BTN_OVERRIDE_ARMOR_PHYS = 221,
    BTN_HURT_SOUNDS = 222,
    BTN_SLIDER_PITCH = 223,
    BTN_TEST_VOICE = 224,
    BTN_OTHER_PLAYERS = 225,
    BTN_PRESET = 226
};

inline bool isSpanishUi()
{
    StringTranslate *tr = StringTranslate::getInstance();
    return tr != nullptr && tr->getCurrentLanguage().rfind("es_", 0) == 0;
}

std::string formatFloat2(float v, const char *suffix = "")
{
    char buf[32];
    std::snprintf(buf, sizeof(buf), "%.2f%s", v, suffix);
    return std::string(buf);
}

std::string formatPercent(int pct)
{
    char buf[24];
    std::snprintf(buf, sizeof(buf), "%d%%", pct);
    return std::string(buf);
}

std::string genderLabel(PlayerGender g, bool isEs)
{
    switch (g)
    {
        case PlayerGender::Female: return isEs ? "Femenino" : "Female";
        case PlayerGender::Other:  return isEs ? "Otro" : "Other";
        case PlayerGender::Male:
        default:                   return isEs ? "Masculino" : "Male";
    }
}

// Inline slider bound directly to a callback so gender controls do not pollute EnumOptions.
class GenderConfigSlider : public GuiButton
{
public:
    using Formatter = std::function<std::string(float norm)>;
    using Updater = std::function<void(float norm)>;

    GenderConfigSlider(int_t id_, int_t x, int_t y, int_t w, int_t h,
                       float initialNorm, Formatter fmt, Updater onChange)
        : GuiButton(id_, x, y, w, h, "")
        , sliderValue(std::max(0.0f, std::min(1.0f, initialNorm)))
        , dragging(false)
        , formatter(std::move(fmt))
        , updater(std::move(onChange))
    {
        updateLabel();
    }

    int_t getHoverState(bool hovered) override
    {
        (void)hovered;
        return 0;
    }

    void mouseDragged(Minecraft *mc, int_t mouseX, int_t mouseY) override
    {
        (void)mc;
        (void)mouseY;
        if (!enabled2)
            return;

        if (dragging && mouseX > -1000 && width > 8)
        {
            const float nextVal = std::max(0.0f, std::min(1.0f,
                static_cast<float>(mouseX - (xPosition + 4)) / static_cast<float>(width - 8)));
            applyNormalized(nextVal);
        }

        renderColor4f(1.0f, 1.0f, 1.0f, 1.0f);
        const int_t knobX = xPosition + static_cast<int_t>(sliderValue * static_cast<float>(width - 8));
        drawTexturedModalRect(knobX,     yPosition, 0,   66, 4, height);
        drawTexturedModalRect(knobX + 4, yPosition, 196, 66, 4, height);
    }

    bool mousePressed(Minecraft *mc, int_t mouseX, int_t mouseY) override
    {
        if (GuiButton::mousePressed(mc, mouseX, mouseY))
        {
            if (width > 8)
            {
                const float nextVal = std::max(0.0f, std::min(1.0f,
                    static_cast<float>(mouseX - (xPosition + 4)) / static_cast<float>(width - 8)));
                applyNormalized(nextVal);
            }
            dragging = true;
            return true;
        }
        return false;
    }

    void mouseReleased(int_t mouseX, int_t mouseY) override
    {
        (void)mouseX;
        (void)mouseY;
        dragging = false;
    }

    bool adjustKeyboard(Minecraft *mc, int_t direction) override
    {
        (void)mc;
        if (direction == 0)
            return false;
        const float step = direction < 0 ? -0.05f : 0.05f;
        const float nextVal = std::max(0.0f, std::min(1.0f, sliderValue + step));
        if (nextVal == sliderValue)
            return false;
        applyNormalized(nextVal);
        return true;
    }

private:
    void applyNormalized(float v)
    {
        sliderValue = v;
        if (updater)
            updater(sliderValue);
        updateLabel();
    }

    void updateLabel()
    {
        if (formatter)
            displayString = formatter(sliderValue);
    }

    float sliderValue;
    bool dragging;
    Formatter formatter;
    Updater updater;
};

void drawPanelFrame(Gui *gui, int_t left, int_t top, int_t right, int_t bottom, int_t fillColor, bool beveled)
{
    (void)gui;
    Gui::drawRect(left, top, right, bottom, fillColor);
    const int_t tl = beveled ? 0x50FFFFFF : 0xFF000000;
    const int_t br = beveled ? 0xFF000000 : 0x35FFFFFF;
    Gui::drawRect(left, top, right, top + 1, tl);
    Gui::drawRect(left, top, left + 1, bottom, tl);
    Gui::drawRect(left, bottom - 1, right, bottom, br);
    Gui::drawRect(right - 1, top, right, bottom, br);
}
} // namespace

GuiSkinGenderOptions::GuiSkinGenderOptions(GuiScreen *parent, bool isPlayer2, const std::string &skinOverride)
    : parentScreen(parent)
    , isPlayer2Config(isPlayer2)
    , skinIdOverride(skinOverride)
    , activeTab(0)
    , previewPose(0)
    , previewArmorMode(0)
    , presetIndex(0)
    , previewYaw(25.0f)
    , draggingPreview(false)
    , lastDragMouseX(0)
    , previewAgeTicks(0.0f)
    , walkPos(0.0f)
    , walkSpeed(0.0f)
    , attackSwing(0.0f)
    , jumpImpulse(0.0f)
    , previewModel(nullptr)
    , previewArmorModel(nullptr)
    , panelX(0), panelY(0), panelW(0), panelH(0)
    , previewX(0), previewY(0), previewW(0), previewH(0)
    , ctrlX(0), ctrlW(0)
    , tabY(0), tabW(0), tabH(16)
#if PLATFORM_PS2
    , lastPadHeld(0)
#endif
{
#if PLATFORM_PS2
    lastPadHeld = ps2PadGetSnapshot(platformMenuPad()).held;
#endif
    tabX[0] = tabX[1] = tabX[2] = 0;

    previewModel = new ModelBiped(0.0f);
    previewArmorModel = new ModelBiped(1.0f);
    previewArmorModel->configureBreastBoxes(true);
    previewArmorModel->bipedHead->showModel = false;
    previewArmorModel->bipedHeadwear->showModel = false;
    previewArmorModel->bipedRightLeg->showModel = false;
    previewArmorModel->bipedLeftLeg->showModel = false;

    const PlayerGenderConfig &cfg = activeConfig();
    previewLeftPhys.reset(cfg.canHaveBreasts() ? cfg.breastSize : 0.0f);
    previewRightPhys.reset(cfg.canHaveBreasts() ? cfg.breastSize : 0.0f);
}

GuiSkinGenderOptions::~GuiSkinGenderOptions()
{
    delete previewModel;
    previewModel = nullptr;
    delete previewArmorModel;
    previewArmorModel = nullptr;
}

PlayerGenderConfig &GuiSkinGenderOptions::activeConfig()
{
    if (mc != nullptr && mc->gameSettings != nullptr)
        return isPlayer2Config ? mc->gameSettings->genderConfigP2 : mc->gameSettings->genderConfigP1;

    static PlayerGenderConfig s_fallback;
    return s_fallback;
}

const PlayerGenderConfig &GuiSkinGenderOptions::activeConfig() const
{
    if (mc != nullptr && mc->gameSettings != nullptr)
        return isPlayer2Config ? mc->gameSettings->genderConfigP2 : mc->gameSettings->genderConfigP1;

    static PlayerGenderConfig s_fallback;
    return s_fallback;
}

BreastArmorProfile GuiSkinGenderOptions::previewArmorProfile() const
{
    if (previewArmorMode == 1)
        return PlayerGenderConfig::armorProfileForMaterial(EnumArmorMaterial::CLOTH);
    if (previewArmorMode == 2)
        return PlayerGenderConfig::armorProfileForMaterial(EnumArmorMaterial::IRON);
    return BreastArmorProfile{};
}

void GuiSkinGenderOptions::initGui()
{
    const bool isLowRes = (height <= 240);
    panelW = std::min<int_t>(width - 16, 444);
    panelH = isLowRes ? (height - 26) : std::min<int_t>(height - 32, 224);
    panelX = (width - panelW) / 2;
    panelY = isLowRes ? 4 : 8;

    previewW = std::max<int_t>(112, (panelW * 32) / 100);
    previewX = panelX + 6;
    previewY = panelY + 20;
    previewH = panelH - (isLowRes ? 64 : 70);

    ctrlX = previewX + previewW + 8;
    ctrlW = panelX + panelW - ctrlX - 6;

    tabW = (ctrlW - 8) / 3;
    tabH = isLowRes ? 15 : 17;
    tabY = panelY + 6;
    for (int i = 0; i < 3; ++i)
        tabX[i] = ctrlX + i * (tabW + 4);

    rebuildControls();
}

void GuiSkinGenderOptions::rebuildControls()
{
    clearControlList();

    const bool isEs = isSpanishUi();
    const bool isLowRes = (height <= 240);
    const int_t btnH = isLowRes ? 16 : 18;
    const int_t rowStep = isLowRes ? 18 : 21;
    PlayerGenderConfig &cfg = activeConfig();
    cfg.clamp();

    // Top 3 category tabs (clickable)
    const char *tabNamesEs[3] = { "Basico", "Fisica", "Armad/Voz" };
    const char *tabNamesEn[3] = { "Basic", "Physics", "Armor/SFX" };
    for (int i = 0; i < 3; ++i)
    {
        auto *tabBtn = new GuiButton(BTN_TAB_BASE + i, tabX[i], tabY, tabW, tabH,
                                     isEs ? tabNamesEs[i] : tabNamesEn[i]);
        tabBtn->enabled = (activeTab != i);
        controlList.push_back(tabBtn);
    }

    // Left-column preview controls
    const int_t pBtnY1 = previewY + previewH + 4;
    const int_t halfW = (previewW - 4) / 2;
    controlList.push_back(new GuiButton(BTN_JUMP_TEST, previewX, pBtnY1, halfW, btnH,
                                        isEs ? "Salto" : "Jump"));
    const char *poseLbl = (previewPose == 0) ? (isEs ? "Caminar" : "Walk")
                        : (previewPose == 1) ? (isEs ? "Agach." : "Sneak")
                                             : (isEs ? "Atacar" : "Attack");
    controlList.push_back(new GuiButton(BTN_PREVIEW_POSE, previewX + halfW + 4, pBtnY1, halfW, btnH, poseLbl));

    const int_t pBtnY2 = pBtnY1 + btnH + 2;
    std::string armorLbl = isEs ? "Armad: " : "Armor: ";
    armorLbl += (previewArmorMode == 0) ? (isEs ? "No" : "None")
              : (previewArmorMode == 1) ? (isEs ? "Cuero" : "Leather")
                                        : (isEs ? "Hierro" : "Iron");
    controlList.push_back(new GuiButton(BTN_PREVIEW_ARMOR, previewX, pBtnY2, previewW, btnH, armorLbl));

    // Right-column tab body
    int_t y = tabY + tabH + (isLowRes ? 5 : 7);

    if (activeTab == 0)
    {
        const std::string gTxt = (isEs ? std::string("Genero: ") : std::string("Gender: ")) + genderLabel(cfg.gender, isEs);
        controlList.push_back(new GuiButton(BTN_GENDER, ctrlX, y, ctrlW, btnH, gTxt));
        y += rowStep;

        auto makeNorm = [](float val, float lo, float hi) {
            return (val - lo) / (hi - lo);
        };

        controlList.push_back(new GenderConfigSlider(
            BTN_SLIDER_SIZE, ctrlX, y, ctrlW, btnH,
            makeNorm(cfg.breastSize, PlayerGenderConfig::kMinBreastSize, PlayerGenderConfig::kMaxBreastSize),
            [isEs](float norm) {
                const float v = PlayerGenderConfig::kMinBreastSize + norm * (PlayerGenderConfig::kMaxBreastSize - PlayerGenderConfig::kMinBreastSize);
                const int pct = static_cast<int>(std::round(v * 100.0f));
                return (isEs ? std::string("Tamano: ") : std::string("Size: ")) + formatPercent(pct);
            },
            [&cfg](float norm) {
                cfg.breastSize = PlayerGenderConfig::kMinBreastSize + norm * (PlayerGenderConfig::kMaxBreastSize - PlayerGenderConfig::kMinBreastSize);
            }));
        y += rowStep;

        controlList.push_back(new GenderConfigSlider(
            BTN_SLIDER_X, ctrlX, y, ctrlW, btnH,
            makeNorm(cfg.xOffset, PlayerGenderConfig::kMinOffsetXY, PlayerGenderConfig::kMaxOffsetXY),
            [isEs](float norm) {
                const float v = PlayerGenderConfig::kMinOffsetXY + norm * (PlayerGenderConfig::kMaxOffsetXY - PlayerGenderConfig::kMinOffsetXY);
                return (isEs ? std::string("Separacion X: ") : std::string("Separation X: ")) + formatFloat2(v);
            },
            [&cfg](float norm) {
                cfg.xOffset = PlayerGenderConfig::kMinOffsetXY + norm * (PlayerGenderConfig::kMaxOffsetXY - PlayerGenderConfig::kMinOffsetXY);
            }));
        y += rowStep;

        controlList.push_back(new GenderConfigSlider(
            BTN_SLIDER_Y, ctrlX, y, ctrlW, btnH,
            makeNorm(cfg.yOffset, PlayerGenderConfig::kMinOffsetXY, PlayerGenderConfig::kMaxOffsetXY),
            [isEs](float norm) {
                const float v = PlayerGenderConfig::kMinOffsetXY + norm * (PlayerGenderConfig::kMaxOffsetXY - PlayerGenderConfig::kMinOffsetXY);
                return (isEs ? std::string("Altura Y: ") : std::string("Height Y: ")) + formatFloat2(v);
            },
            [&cfg](float norm) {
                cfg.yOffset = PlayerGenderConfig::kMinOffsetXY + norm * (PlayerGenderConfig::kMaxOffsetXY - PlayerGenderConfig::kMinOffsetXY);
            }));
        y += rowStep;

        controlList.push_back(new GenderConfigSlider(
            BTN_SLIDER_Z, ctrlX, y, ctrlW, btnH,
            makeNorm(cfg.zOffset, PlayerGenderConfig::kMinOffsetZ, PlayerGenderConfig::kMaxOffsetZ),
            [isEs](float norm) {
                const float v = PlayerGenderConfig::kMinOffsetZ + norm * (PlayerGenderConfig::kMaxOffsetZ - PlayerGenderConfig::kMinOffsetZ);
                return (isEs ? std::string("Profundidad Z: ") : std::string("Depth Z: ")) + formatFloat2(v);
            },
            [&cfg](float norm) {
                cfg.zOffset = PlayerGenderConfig::kMinOffsetZ + norm * (PlayerGenderConfig::kMaxOffsetZ - PlayerGenderConfig::kMinOffsetZ);
            }));
        y += rowStep;

        controlList.push_back(new GenderConfigSlider(
            BTN_SLIDER_CLEAVAGE, ctrlX, y, ctrlW, btnH,
            makeNorm(cfg.cleavage, PlayerGenderConfig::kMinCleavage, PlayerGenderConfig::kMaxCleavage),
            [isEs](float norm) {
                const float v = norm * PlayerGenderConfig::kMaxCleavage;
                const int deg = static_cast<int>(std::round(v * 100.0f));
                return (isEs ? std::string("Angulo: ") : std::string("Rotation: ")) + std::to_string(deg) + " deg";
            },
            [&cfg](float norm) {
                cfg.cleavage = norm * PlayerGenderConfig::kMaxCleavage;
            }));
        y += rowStep;

        const int_t splitW = (ctrlW - 4) / 2;
        controlList.push_back(new GuiButton(BTN_RESET_BASIC, ctrlX, y, splitW, btnH,
                                            isEs ? "Restablecer" : "Reset"));
        controlList.push_back(new GuiButton(BTN_DONE, ctrlX + splitW + 4, y, splitW, btnH,
                                            isEs ? "Guardar/Volver" : "Save & Back"));
    }
    else if (activeTab == 1)
    {
        auto onOff = [isEs](bool v) { return v ? (isEs ? "Si" : "ON") : (isEs ? "No" : "OFF"); };
        controlList.push_back(new GuiButton(BTN_PHYSICS_ENABLED, ctrlX, y, ctrlW, btnH,
            (isEs ? std::string("Fisica de pecho: ") : std::string("Breast Physics: ")) + onOff(cfg.physicsEnabled)));
        y += rowStep;

        controlList.push_back(new GuiButton(BTN_UNIBOOB, ctrlX, y, ctrlW, btnH,
            (isEs ? std::string("Modo fisica: ") : std::string("Physics Mode: "))
            + (cfg.uniboob ? (isEs ? "Unificada" : "Unified") : (isEs ? "Dual Independ." : "Dual-Physics"))));
        y += rowStep;

        controlList.push_back(new GenderConfigSlider(
            BTN_SLIDER_BOUNCE, ctrlX, y, ctrlW, btnH,
            cfg.bounceMultiplier / PlayerGenderConfig::kMaxBounce,
            [isEs](float norm) {
                const int pct = static_cast<int>(std::round(norm * 100.0f));
                return (isEs ? std::string("Intensidad: ") : std::string("Intensity: ")) + formatPercent(pct);
            },
            [&cfg](float norm) {
                cfg.bounceMultiplier = norm * PlayerGenderConfig::kMaxBounce;
            }));
        y += rowStep;

        controlList.push_back(new GenderConfigSlider(
            BTN_SLIDER_FLOPPY, ctrlX, y, ctrlW, btnH,
            (cfg.floppiness - PlayerGenderConfig::kMinFloppiness) / (PlayerGenderConfig::kMaxFloppiness - PlayerGenderConfig::kMinFloppiness),
            [isEs](float norm) {
                const float v = PlayerGenderConfig::kMinFloppiness + norm * (PlayerGenderConfig::kMaxFloppiness - PlayerGenderConfig::kMinFloppiness);
                const int pct = static_cast<int>(std::round(v * 100.0f));
                return (isEs ? std::string("Inercia: ") : std::string("Momentum: ")) + formatPercent(pct);
            },
            [&cfg](float norm) {
                cfg.floppiness = PlayerGenderConfig::kMinFloppiness + norm * (PlayerGenderConfig::kMaxFloppiness - PlayerGenderConfig::kMinFloppiness);
            }));
        y += rowStep;

        controlList.push_back(new GuiButton(BTN_BREATHING, ctrlX, y, ctrlW, btnH,
            (isEs ? std::string("Respiracion: ") : std::string("Breathing: ")) + onOff(cfg.breathingAnimation)));
        y += rowStep;

        controlList.push_back(new GuiButton(BTN_DONE, ctrlX, y + rowStep / 2, ctrlW, btnH,
                                            isEs ? "Guardar y Volver" : "Save & Back"));
    }
    else
    {
        auto onOff = [isEs](bool v) { return v ? (isEs ? "Si" : "ON") : (isEs ? "No" : "OFF"); };
        controlList.push_back(new GuiButton(BTN_SHOW_IN_ARMOR, ctrlX, y, ctrlW, btnH,
            (isEs ? std::string("Mostrar en armadura: ") : std::string("Show in Armor: ")) + onOff(cfg.showInArmor)));
        y += rowStep;

        controlList.push_back(new GuiButton(BTN_OVERRIDE_ARMOR_PHYS, ctrlX, y, ctrlW, btnH,
            (isEs ? std::string("Fisica libre en armad.: ") : std::string("Armor Physics Override: ")) + onOff(cfg.overrideArmorPhysics)));
        y += rowStep;

        const int_t voiceW = (ctrlW * 64) / 100;
        const int_t testW = ctrlW - voiceW - 4;
        controlList.push_back(new GuiButton(BTN_HURT_SOUNDS, ctrlX, y, voiceW, btnH,
            (isEs ? std::string("Voz dano fem: ") : std::string("Female Hurt SFX: ")) + onOff(cfg.femaleHurtSounds)));
        controlList.push_back(new GuiButton(BTN_TEST_VOICE, ctrlX + voiceW + 4, y, testW, btnH,
            isEs ? "Probar" : "Test"));
        y += rowStep;

        controlList.push_back(new GenderConfigSlider(
            BTN_SLIDER_PITCH, ctrlX, y, ctrlW, btnH,
            (cfg.voicePitch - PlayerGenderConfig::kMinVoicePitch) / (PlayerGenderConfig::kMaxVoicePitch - PlayerGenderConfig::kMinVoicePitch),
            [isEs](float norm) {
                const float v = PlayerGenderConfig::kMinVoicePitch + norm * (PlayerGenderConfig::kMaxVoicePitch - PlayerGenderConfig::kMinVoicePitch);
                const int pct = static_cast<int>(std::round(v * 100.0f));
                return (isEs ? std::string("Tono de voz: ") : std::string("Voice Pitch: ")) + formatPercent(pct);
            },
            [&cfg](float norm) {
                cfg.voicePitch = PlayerGenderConfig::kMinVoicePitch + norm * (PlayerGenderConfig::kMaxVoicePitch - PlayerGenderConfig::kMinVoicePitch);
            }));
        y += rowStep;

        if (!isPlayer2Config)
        {
            controlList.push_back(new GuiButton(BTN_OTHER_PLAYERS, ctrlX, y, ctrlW, btnH,
                (isEs ? std::string("Otros jugadores: ") : std::string("Other Players: "))
                + (cfg.applyToOtherPlayers ? (isEs ? "Aplicar perfil" : "Mirror Profile") : (isEs ? "Estandar" : "Vanilla"))));
            y += rowStep;
        }

        const int_t splitW = (ctrlW - 4) / 2;
        const char *presetLbl = (presetIndex == 0) ? (isEs ? "Preset: Estandar" : "Preset: Default")
                              : (presetIndex == 1) ? (isEs ? "Preset: Sutil" : "Preset: Subtle")
                                                   : (isEs ? "Preset: Grande" : "Preset: Large");
        controlList.push_back(new GuiButton(BTN_PRESET, ctrlX, y, splitW, btnH, presetLbl));
        controlList.push_back(new GuiButton(BTN_DONE, ctrlX + splitW + 4, y, splitW, btnH,
                                            isEs ? "Guardar/Volver" : "Save & Back"));
    }
}

void GuiSkinGenderOptions::cyclePreset()
{
    PlayerGenderConfig &cfg = activeConfig();
    presetIndex = (presetIndex + 1) % 3;
    cfg.gender = PlayerGender::Female;
    if (presetIndex == 0)
    {
        cfg.breastSize = 0.60f;
        cfg.xOffset = 0.0f;
        cfg.yOffset = 0.0f;
        cfg.zOffset = 0.0f;
        cfg.cleavage = 0.0f;
    }
    else if (presetIndex == 1)
    {
        cfg.breastSize = 0.42f;
        cfg.xOffset = -0.05f;
        cfg.yOffset = 0.05f;
        cfg.zOffset = -0.15f;
        cfg.cleavage = 0.03f;
    }
    else
    {
        cfg.breastSize = 0.78f;
        cfg.xOffset = 0.05f;
        cfg.yOffset = -0.05f;
        cfg.zOffset = 0.0f;
        cfg.cleavage = 0.05f;
    }
    cfg.clamp();
    rebuildControls();
}

void GuiSkinGenderOptions::playVoiceTest()
{
    if (mc != nullptr && mc->sndManager != nullptr)
    {
        const PlayerGenderConfig &cfg = activeConfig();
        const std::string snd = cfg.femaleHurtSounds ? "damage.femalehurt" : "damage.hurtflesh";
        mc->sndManager->playSoundFX(snd, 1.0f, cfg.voicePitch);
    }
}

void GuiSkinGenderOptions::saveAndClose()
{
    if (mc != nullptr && mc->gameSettings != nullptr)
        mc->gameSettings->saveOptions();
    if (mc != nullptr && mc->sndManager != nullptr)
        mc->sndManager->playSoundFX("random.back", 1.0f, 1.0f);
    if (mc != nullptr)
        mc->displayGuiScreen(parentScreen);
}

void GuiSkinGenderOptions::onGuiClosed()
{
    if (mc != nullptr && mc->gameSettings != nullptr)
        mc->gameSettings->saveOptions();
}

bool GuiSkinGenderOptions::doesGuiPauseGame()
{
    return true;
}

void GuiSkinGenderOptions::handleSpecializedMenuInput()
{
#if PLATFORM_PS2
    const PlatformTextInputSnapshot pad = platformTextInputSnapshot(platformMenuPad());
    if (!pad.connected)
        return;

    const Ps2PadSnapshot &ps2Pad = ps2PadGetSnapshot(platformMenuPad());
    const unsigned short held = ps2Pad.held;
    const unsigned short pressed = held & ~lastPadHeld;
    lastPadHeld = held;

    if ((pressed & PS2_PAD_CIRCLE) != 0)
    {
        saveAndClose();
        return;
    }
    if ((pressed & PS2_PAD_L1) != 0)
    {
        activeTab = (activeTab + 2) % 3;
        rebuildControls();
        return;
    }
    if ((pressed & PS2_PAD_R1) != 0)
    {
        activeTab = (activeTab + 1) % 3;
        rebuildControls();
        return;
    }
    if ((pressed & PS2_PAD_SQUARE) != 0)
    {
        jumpImpulse = 0.45f;
        return;
    }
    if ((held & PS2_PAD_L2) != 0)
        previewYaw -= 3.5f;
    if ((held & PS2_PAD_R2) != 0)
        previewYaw += 3.5f;
#endif
}

void GuiSkinGenderOptions::updateScreen()
{
    GuiScreen::updateScreen();

    previewAgeTicks += 1.0f;
    if (previewPose == 0)
    {
        walkSpeed += (0.35f - walkSpeed) * 0.35f;
        walkPos += walkSpeed * 0.9f;
        attackSwing = 0.0f;
    }
    else if (previewPose == 1)
    {
        walkSpeed *= 0.6f;
        attackSwing = 0.0f;
    }
    else
    {
        walkSpeed *= 0.6f;
        attackSwing += 0.08f;
        if (attackSwing >= 1.0f)
            attackSwing = 0.0f;
    }

    const PlayerGenderConfig &cfg = activeConfig();
    previewLeftPhys.tickPreview(cfg, jumpImpulse, walkPos, walkSpeed, attackSwing, previewPose == 1, false);
    if (cfg.uniboob)
        previewRightPhys = previewLeftPhys;
    else
        previewRightPhys.tickPreview(cfg, jumpImpulse, walkPos, walkSpeed, attackSwing, previewPose == 1, true);

    jumpImpulse *= 0.35f;
    if (std::fabs(jumpImpulse) < 0.01f)
        jumpImpulse = 0.0f;
}

void GuiSkinGenderOptions::keyTyped(char_t c, int_t key)
{
    if (key == 1 || key == lwjgl::Keyboard::KEY_ESCAPE)
    {
        saveAndClose();
        return;
    }
    if (key == lwjgl::Keyboard::KEY_TAB)
    {
        activeTab = (activeTab + 1) % 3;
        rebuildControls();
        return;
    }
    if (key == lwjgl::Keyboard::KEY_SPACE)
    {
        jumpImpulse = 0.45f;
        return;
    }
    GuiScreen::keyTyped(c, key);
}

void GuiSkinGenderOptions::mouseClicked(int_t mouseX, int_t mouseY, int_t button)
{
    GuiScreen::mouseClicked(mouseX, mouseY, button);
    if (button == 0 && mouseX >= previewX && mouseX <= previewX + previewW &&
        mouseY >= previewY && mouseY <= previewY + previewH)
    {
        draggingPreview = true;
        lastDragMouseX = mouseX;
    }
}

void GuiSkinGenderOptions::mouseMovedOrUp(int_t mouseX, int_t mouseY, int_t button)
{
    GuiScreen::mouseMovedOrUp(mouseX, mouseY, button);
    if (draggingPreview && button == 0)
        draggingPreview = false;
}

void GuiSkinGenderOptions::actionPerformed(GuiButton *button)
{
    if (button == nullptr || !button->enabled)
        return;

    PlayerGenderConfig &cfg = activeConfig();
    const int_t id = button->id;

    if (id >= BTN_TAB_BASE && id < BTN_TAB_BASE + 3)
    {
        activeTab = id - BTN_TAB_BASE;
        rebuildControls();
        return;
    }
    if (id == BTN_DONE)
    {
        saveAndClose();
        return;
    }
    if (id == BTN_JUMP_TEST)
    {
        jumpImpulse = 0.48f;
        return;
    }
    if (id == BTN_PREVIEW_POSE)
    {
        previewPose = (previewPose + 1) % 3;
        attackSwing = 0.0f;
        rebuildControls();
        return;
    }
    if (id == BTN_PREVIEW_ARMOR)
    {
        previewArmorMode = (previewArmorMode + 1) % 3;
        rebuildControls();
        return;
    }

    switch (id)
    {
        case BTN_GENDER:
            cfg.gender = static_cast<PlayerGender>((static_cast<int_t>(cfg.gender) + 1) % 3);
            rebuildControls();
            break;
        case BTN_RESET_BASIC:
            cfg.resetToDefaults();
            rebuildControls();
            break;
        case BTN_PHYSICS_ENABLED:
            cfg.physicsEnabled = !cfg.physicsEnabled;
            rebuildControls();
            break;
        case BTN_UNIBOOB:
            cfg.uniboob = !cfg.uniboob;
            rebuildControls();
            break;
        case BTN_BREATHING:
            cfg.breathingAnimation = !cfg.breathingAnimation;
            rebuildControls();
            break;
        case BTN_SHOW_IN_ARMOR:
            cfg.showInArmor = !cfg.showInArmor;
            rebuildControls();
            break;
        case BTN_OVERRIDE_ARMOR_PHYS:
            cfg.overrideArmorPhysics = !cfg.overrideArmorPhysics;
            rebuildControls();
            break;
        case BTN_HURT_SOUNDS:
            cfg.femaleHurtSounds = !cfg.femaleHurtSounds;
            rebuildControls();
            playVoiceTest();
            break;
        case BTN_TEST_VOICE:
            playVoiceTest();
            break;
        case BTN_OTHER_PLAYERS:
            cfg.applyToOtherPlayers = !cfg.applyToOtherPlayers;
            rebuildControls();
            break;
        case BTN_PRESET:
            cyclePreset();
            break;
        default:
            break;
    }
}

void GuiSkinGenderOptions::drawScreen(int_t mouseX, int_t mouseY, float_t partialTick)
{
    if (draggingPreview)
    {
        previewYaw += static_cast<float>(mouseX - lastDragMouseX) * 1.4f;
        lastDragMouseX = mouseX;
    }

    drawDefaultBackground();

    const bool isEs = isSpanishUi();
    const bool isLowRes = (height <= 240);

    // Outer panel
    drawPanelFrame(this, panelX, panelY, panelX + panelW, panelY + panelH, 0xD0121212, true);
    // Preview viewport box
    drawPanelFrame(this, previewX, previewY, previewX + previewW, previewY + previewH, 0xE00A0A0A, false);

    // Header label above preview
    std::string header = isEs ? "Personalizar Skin" : "Skin Gender Options";
    if (isPlayer2Config)
        header += " [P2]";
    drawCenteredString(fontRenderer, header, previewX + previewW / 2, panelY + 8, isPlayer2Config ? 0x55FFFF : 0xFFFFAA);

    // Resolve active skin texture
    const std::string targetSkinId = !skinIdOverride.empty()
        ? skinIdOverride
        : (isPlayer2Config ? SkinManager::getSelectedSkinIdP2() : SkinManager::getSelectedSkinId());
    const SkinEntry *skin = SkinManager::getSkinById(targetSkinId);
    if (skin == nullptr)
        skin = SkinManager::getSkin(0, 0);

    if (skin != nullptr && mc != nullptr && mc->renderEngine != nullptr && previewModel != nullptr)
    {
        int texId = -1;
        if (!skin->modelPath.empty())
            texId = mc->renderEngine->getTexture(skin->modelPath);
        if (texId < 0 && !skin->skinPath.empty())
            texId = mc->renderEngine->getTexture(skin->skinPath);

        if (texId >= 0)
        {
            renderClear(RenderClearMask::Depth);
            renderEnable(RenderCapability::DepthTest);
            renderDepthFunc(RenderCompare::LessEqual);
            renderEnable(RenderCapability::RescaleNormal);
            renderDisable(RenderCapability::CullFace);
            renderEnable(RenderCapability::AlphaTest);
            renderAlphaFunc(RenderCompare::Greater, 0.1f);

            const PlayerGenderConfig &cfg = activeConfig();
            const BreastArmorProfile armorProf = previewArmorProfile();
            const bool chestOccupied = (previewArmorMode != 0);

            previewModel->isChild = false;
            previewModel->isSneak = (previewPose == 1);
            previewModel->onGround = (previewPose == 2) ? attackSwing : -9999.0f;
            previewModel->setGenderFromConfig(&cfg, &previewLeftPhys, &previewRightPhys,
                                              partialTick, false, chestOccupied);

            const float modelScale = static_cast<float>(std::min<int_t>(previewH - 18, 120)) * 0.44f;
            const float centerX = static_cast<float>(previewX + previewW / 2);
            const float groundY = static_cast<float>(previewY + previewH - 10);

            mc->renderEngine->bindTexture(texId);
            renderColor4f(1.0f, 1.0f, 1.0f, 1.0f);

            renderPushMatrix();
            renderTranslate(centerX, groundY, 90.0f);
            renderScale(-modelScale, modelScale, modelScale);
            renderRotate(180.0f, 0.0f, 0.0f, 1.0f);
            renderRotate(180.0f + previewYaw, 0.0f, 1.0f, 0.0f);
            renderScale(-1.0f, -1.0f, 1.0f);
            renderTranslate(0.0f, -1.5f, 0.0f);

            renderRotate(135.0f, 0.0f, 1.0f, 0.0f);
            RenderHelper::enableStandardItemLighting();
            renderRotate(-135.0f, 0.0f, 1.0f, 0.0f);

            const float wPos = (previewPose == 0) ? walkPos : 0.0f;
            const float wSpd = (previewPose == 0) ? walkSpeed : 0.0f;
            const float ageRender = previewAgeTicks + partialTick;
            previewModel->render(wPos, wSpd, ageRender, 0.0f, 0.0f, 0.0625f);

            if (chestOccupied && previewArmorModel != nullptr && armorProf.coversBreasts)
            {
                const char *armorPath = (previewArmorMode == 1) ? "/armor/cloth_1.png" : "/armor/iron_1.png";
                const int armorTex = mc->renderEngine->getTexture(armorPath);
                if (armorTex >= 0)
                {
                    mc->renderEngine->bindTexture(armorTex);
                    previewArmorModel->isChild = false;
                    previewArmorModel->isSneak = (previewPose == 1);
                    previewArmorModel->onGround = (previewPose == 2) ? attackSwing : -9999.0f;
                    previewArmorModel->setGenderFromConfig(&cfg, &previewLeftPhys, &previewRightPhys,
                                                           partialTick, true, true);
                    previewArmorModel->render(wPos, wSpd, ageRender, 0.0f, 0.0f, 0.0625f);
                    previewArmorModel->clearGenderParams();
                }
            }

            RenderHelper::disableStandardItemLighting();
            renderPopMatrix();

            previewModel->clearGenderParams();
            renderDisable(RenderCapability::DepthTest);
            renderDisable(RenderCapability::Lighting);
            renderDisable(RenderCapability::RescaleNormal);
            renderEnable(RenderCapability::CullFace);
        }
    }

    // Bottom controller hint bar
    const int_t footerY = height - (isLowRes ? 11 : 13);
#if PLATFORM_PS2
    const std::string buttons[] = { "Cross", "Circle", "Square", "L1/R1", "L2/R2" };
    const std::string actions[] = {
        uiText("Select"),
        isEs ? "Guardar" : "Save",
        isEs ? "Salto" : "Jump",
        isEs ? "Pest." : "Tab",
        isEs ? "Girar" : "Rotate"
    };
    drawControlHintRow(mc, width, footerY, buttons, actions, 5);
#else
    const std::string buttons[] = { "Enter", "Esc", "Space", "Tab" };
    const std::string actions[] = {
        uiText("Select"),
        isEs ? "Guardar" : "Save",
        isEs ? "Salto" : "Jump",
        isEs ? "Pest." : "Tab"
    };
    drawControlHintRow(mc, width, footerY, buttons, actions, 4);
#endif

    GuiScreen::drawScreen(mouseX, mouseY, partialTick);
}
