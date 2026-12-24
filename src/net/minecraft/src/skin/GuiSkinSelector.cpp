#include "GuiSkinSelector.h"
#include "GuiLoadSkinsMenu.h"
#include "GuiDownloadSkin.h"
#include "GuiSkinGenderOptions.h"
#include "SkinManager.h"
#include "GuiButton.h"
#include "Minecraft.h"
#include "FontRenderer.h"
#include "GameSettings.h"
#include "StringTranslate.h"
#include "EntityPlayerSP.h"
#include "RenderEngine.h"
#include "RenderHelper.h"
#include "SoundManager.h"
#include "Tessellator.h"
#include "ModelBiped.h"
#include "platform/RenderAPI.h"
#include "platform/PlatformCompat.h"
#include "net/minecraft/src/ControlIcon.h"
#include "net/minecraft/src/UiStrings.h"

#include "pc/lwjgl/Keyboard.h"

#if PLATFORM_PS2 || PLATFORM_WII
#include "platform/Input.h"
#endif

#ifdef PS2_PLATFORM
#include "ps2/input/Ps2PadState.h"
#include "ps2/input/Ps2PadKeyCodes.h"
#endif

#if PLATFORM_3DS
#include "3ds/input/DsPadKeyCodes.h"
#endif

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

namespace
{
constexpr int_t BUTTON_ID_PLAYER2 = 10;
constexpr int_t BUTTON_ID_LOAD_SKINS = 11;
constexpr int_t BUTTON_ID_DELETE_SKIN = 12;
constexpr int_t BUTTON_ID_DOWNLOAD_SKIN = 13;
constexpr int_t BUTTON_ID_POSE = 20;
constexpr int_t BUTTON_ID_GENDER_OPTIONS = 21;

const char *const poseNamesEn[3] = { "Walk", "Sneak", "Attack" };
const char *const poseNamesEs[3] = { "Caminar", "Agacharse", "Atacar" };

std::string toUpperString(const std::string &str)
{
    std::string result = str;
    for (char &c : result)
        c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    return result;
}
}

GuiSkinSelector::GuiSkinSelector(GuiScreen *parent, bool isPlayer2)
    : parentScreen(parent)
    , isPlayer2Skin(isPlayer2)
    , initializedSelection(false)
    , currentPackIndex(0)
    , currentSkinIndex(0)
    , scrollOffset(0.0f)
    , currentPose(0)
    , walkSpeed(0.0f)
    , walkPos(0.0f)
    , attackSwing(0.0f)
    , previewAgeTicks(0.0f)
    , previewModel(nullptr)
    , dialogLeft(0)
    , dialogTop(0)
    , dialogWidth(0)
    , dialogHeight(0)
    , carouselCenterX(0)
    , carouselGroundY(0)
    , nameplateX(0)
    , nameplateY(0)
    , nameplateWidth(0)
    , nameplateHeight(0)
    , tabW(0)
    , tabH(0)
    , buttonPose(nullptr)
    , buttonPlayer2Skin(nullptr)
    , buttonLoadSkins(nullptr)
    , buttonDownloadSkin(nullptr)
    , buttonDeleteSkin(nullptr)
    , buttonGenderOptions(nullptr)
#if PLATFORM_PS2
    , ps2ActionReleaseLatch(true)
    , stickNavLatched(false)
    , dpadRepeatTimer(0)
    , stickRepeatTimer(0)
    , lastPadHeld(0)
#endif
{
#if PLATFORM_PS2
    lastPadHeld = ps2PadGetSnapshot(platformMenuPad()).held;
#endif
    SkinManager::init();
    currentPackIndex = SkinManager::getSelectedPackIndex();
    currentSkinIndex = SkinManager::getSelectedIndex();

    for (int i = 0; i < 7; ++i)
    {
        slotRot[i] = getRestRot(i);
        slotRotFrom[i] = slotRot[i];
        slotRotTo[i] = slotRot[i];
        slotAnimFrame[i] = 15;
    }

    tabX[0] = tabX[1] = tabX[2] = 0;
    tabY[0] = tabY[1] = tabY[2] = 0;

    previewModel = new ModelBiped(0.0f);
}

GuiSkinSelector::~GuiSkinSelector()
{
    delete previewModel;
    previewModel = nullptr;
}

float GuiSkinSelector::getRestRot(int k) const
{
    switch (k)
    {
        case 0: return -48.0f;
        case 1: return -38.0f;
        case 2: return -25.0f;
        case 3: return 0.0f;
        case 4: return 25.0f;
        case 5: return 38.0f;
        case 6: return 48.0f;
        default: return 0.0f;
    }
}

int GuiSkinSelector::positionIdx(int k) const
{
    const int total = SkinManager::getSkinCountForPack(currentPackIndex);
    if (total <= 0)
        return -1;

    static const int order[7] = { 3, 4, 2, 5, 1, 6, 0 };
    int shown[7];
    int ns = 0;
    for (int o = 0; o < 7; ++o)
    {
        int pos = order[o];
        int idx = ((currentSkinIndex + pos - 3) % total + total) % total;
        bool dup = false;
        for (int j = 0; j < ns; ++j)
        {
            if (shown[j] == idx)
            {
                dup = true;
                break;
            }
        }
        if (pos == k)
            return (dup || total == 0) ? -1 : idx;
        if (!dup)
            shown[ns++] = idx;
    }
    return -1;
}

void GuiSkinSelector::initGui()
{
    controlList.clear();

    StringTranslate *tr = StringTranslate::getInstance();
    const bool isEs = (tr != nullptr && tr->getCurrentLanguage().rfind("es_", 0) == 0);

    if (!initializedSelection)
    {
        if (isPlayer2Skin)
        {
            std::string p2Skin = "TennisSteve";
            if (mc != nullptr && mc->gameSettings != nullptr && !mc->gameSettings->selectedSkinP2.empty())
                p2Skin = mc->gameSettings->selectedSkinP2;
            else
                p2Skin = SkinManager::getSelectedSkinIdP2();

            const SkinEntry *entry = SkinManager::getSkinById(p2Skin);
            if (entry != nullptr && entry->isCustom)
            {
                currentPackIndex = 1;
                currentSkinIndex = SkinManager::getIndexById(p2Skin);
            }
            else
            {
                currentPackIndex = 0;
                currentSkinIndex = SkinManager::getIndexById(p2Skin);
            }
        }
        else
        {
            if (mc != nullptr && mc->gameSettings != nullptr && !mc->gameSettings->selectedSkin.empty())
            {
                SkinManager::setSelectedSkinId(mc->gameSettings->selectedSkin);
                currentPackIndex = SkinManager::getSelectedPackIndex();
                currentSkinIndex = SkinManager::getSelectedIndex();
            }
        }
        initializedSelection = true;
    }

    if (currentPackIndex >= SkinManager::getPackCount())
        currentPackIndex = 0;

    const int totalInPack = SkinManager::getSkinCountForPack(currentPackIndex);
    if (totalInPack > 0)
    {
        if (currentSkinIndex < 0 || currentSkinIndex >= totalInPack)
            currentSkinIndex = 0;
    }

    // Dialog layout sizing
    const bool isLowRes = (height <= 240);
    dialogWidth = std::min<int_t>(width - 16, 420);
    dialogHeight = isLowRes ? 150 : std::min<int_t>(height - 48, 185);
    dialogLeft = (width - dialogWidth) / 2;
    dialogTop = isLowRes ? 6 : 12;

    carouselCenterX = width / 2;
    nameplateHeight = isLowRes ? 26 : 30;
    nameplateWidth = std::min<int_t>(dialogWidth - 40, 260);
    nameplateX = carouselCenterX - nameplateWidth / 2;
    nameplateY = dialogTop + dialogHeight - nameplateHeight - (isLowRes ? 4 : 6);
    carouselGroundY = nameplateY - 8;

    // Top 3-Pack Tabs
    tabW = std::min<int_t>(dialogWidth / 3 - 6, 126);
    tabH = isLowRes ? 16 : 18;
    tabX[1] = carouselCenterX - tabW / 2;
    tabX[0] = tabX[1] - tabW - 4;
    tabX[2] = tabX[1] + tabW + 4;
    tabY[0] = dialogTop + 6;
    tabY[1] = dialogTop + 3; // Center tab is elevated
    tabY[2] = dialogTop + 6;

    // Bottom action buttons
    const int_t btnY = dialogTop + dialogHeight + (isLowRes ? 3 : 4);
    const int_t btnH = isLowRes ? 16 : 18;

    std::string poseText = isEs ? (std::string("Pose: ") + poseNamesEs[currentPose]) : (std::string("Pose: ") + poseNamesEn[currentPose]);
    buttonPose = new GuiButton(BUTTON_ID_POSE, 0, btnY, isLowRes ? 56 : 62, btnH, poseText);

    if (currentPackIndex == 1 && !SkinManager::getCustomSkins().empty())
    {
        buttonDeleteSkin = new GuiButton(BUTTON_ID_DELETE_SKIN, 0, btnY, isLowRes ? 48 : 54, btnH, isEs ? "Elimin." : "Delete");
    }
    else
    {
        buttonDeleteSkin = nullptr;
    }

    buttonDownloadSkin = new GuiButton(BUTTON_ID_DOWNLOAD_SKIN, 0, btnY, isLowRes ? 56 : 62, btnH, isEs ? "Descarg." : "Download");
    buttonLoadSkins = new GuiButton(BUTTON_ID_LOAD_SKINS, 0, btnY, isLowRes ? 56 : 62, btnH, isEs ? "Cargar" : "Load USB");

    if (!isPlayer2Skin)
    {
#if defined(CTR_PLATFORM)
        buttonPlayer2Skin = nullptr;
#else
        buttonPlayer2Skin = new GuiButton(BUTTON_ID_PLAYER2, 0, btnY, isLowRes ? 46 : 52, btnH, isEs ? "Skin P2" : "P2 Skin");
#endif
    }
    else
    {
        buttonPlayer2Skin = nullptr;
    }

    buttonGenderOptions = new GuiButton(BUTTON_ID_GENDER_OPTIONS, 0, btnY, isLowRes ? 54 : 60, btnH, isEs ? "Opciones" : "Gender");

    // Lay out bottom row buttons centered
    std::vector<GuiButton*> rowButtons;
    rowButtons.push_back(buttonPose);
    rowButtons.push_back(buttonGenderOptions);
    if (buttonDeleteSkin != nullptr) rowButtons.push_back(buttonDeleteSkin);
    rowButtons.push_back(buttonDownloadSkin);
    rowButtons.push_back(buttonLoadSkins);
    if (buttonPlayer2Skin != nullptr) rowButtons.push_back(buttonPlayer2Skin);

    int totalButtonsWidth = 0;
    for (auto *btn : rowButtons)
        totalButtonsWidth += btn->getButtonWidth() + 4;
    totalButtonsWidth -= 4;

    int curX = carouselCenterX - totalButtonsWidth / 2;
    for (auto *btn : rowButtons)
    {
        btn->xPosition = curX;
        btn->yPosition = btnY;
        curX += btn->getButtonWidth() + 4;
        controlList.push_back(btn);
    }
}

void GuiSkinSelector::setSelectedSkinIndex(int index)
{
    const int count = SkinManager::getSkinCountForPack(currentPackIndex);
    if (count > 0)
    {
        currentSkinIndex = std::max(0, std::min(index, count - 1));
        if (!isPlayer2Skin)
        {
            SkinManager::setSelectedPackIndex(currentPackIndex);
            SkinManager::setSelectedIndex(currentSkinIndex);
        }
        scrollOffset = 0.0f;
    }
}

void GuiSkinSelector::switchPack(int newPackIndex)
{
    if (newPackIndex == currentPackIndex)
        return;

    if (newPackIndex == 1 && SkinManager::getCustomSkins().empty())
        return;

    currentPackIndex = newPackIndex;
    if (!isPlayer2Skin)
        SkinManager::setSelectedPackIndex(currentPackIndex);
    currentSkinIndex = 0;
    scrollOffset = 0.0f;

    for (int i = 0; i < 7; ++i)
    {
        slotRot[i] = getRestRot(i);
        slotRotFrom[i] = slotRot[i];
        slotRotTo[i] = slotRot[i];
        slotAnimFrame[i] = 15;
    }

    if (mc != nullptr && mc->sndManager != nullptr)
        mc->sndManager->playSoundFX("random.click", 1.0f, 1.1f);

    initGui();
}

void GuiSkinSelector::cyclePose()
{
    currentPose = (currentPose + 1) % 3;
    attackSwing = 0.0f;
    if (buttonPose != nullptr)
    {
        StringTranslate *tr = StringTranslate::getInstance();
        const bool isEs = (tr != nullptr && tr->getCurrentLanguage().rfind("es_", 0) == 0);
        buttonPose->displayString = isEs ? (std::string("Pose: ") + poseNamesEs[currentPose]) : (std::string("Pose: ") + poseNamesEn[currentPose]);
    }
    if (mc != nullptr && mc->sndManager != nullptr)
        mc->sndManager->playSoundFX("random.click", 1.0f, 1.2f);
}

void GuiSkinSelector::deleteCurrentCustomSkin()
{
    if (currentPackIndex != 1)
        return;

    const auto &customs = SkinManager::getCustomSkins();
    if (customs.empty() || currentSkinIndex < 0 || currentSkinIndex >= static_cast<int>(customs.size()))
        return;

    std::string skinId = customs[currentSkinIndex].id;
    bool deleted = SkinManager::deleteCustomSkin(skinId);
    if (!deleted)
        return;

    if (mc != nullptr && mc->sndManager != nullptr)
        mc->sndManager->playSoundFX("random.break", 1.0f, 1.0f);

    if (SkinManager::getCustomSkins().empty())
    {
        cancelAndReturn();
        return;
    }

    if (currentSkinIndex >= static_cast<int>(SkinManager::getCustomSkins().size()))
        currentSkinIndex = static_cast<int>(SkinManager::getCustomSkins().size()) - 1;

    initGui();
}

void GuiSkinSelector::handleSpecializedMenuInput()
{
#if PLATFORM_PS2 || PLATFORM_WII
    const PlatformTextInputSnapshot pad = platformTextInputSnapshot(platformMenuPad());
    if (!pad.connected)
        return;

#if PLATFORM_PS2
    const Ps2PadSnapshot &ps2Pad = ps2PadGetSnapshot(platformMenuPad());
    const unsigned short held = ps2Pad.held;
    unsigned short pressed = held & ~lastPadHeld;
    lastPadHeld = held;

    if (ps2ActionReleaseLatch)
    {
        pressed &= ~PS2_PAD_CROSS;
        if ((held & PS2_PAD_CROSS) == 0)
            ps2ActionReleaseLatch = false;
    }

    // Circle: Cancel / Return
    if ((pressed & PS2_PAD_CIRCLE) != 0)
    {
        cancelAndReturn();
        return;
    }

    // Square: Cycle Pose
    if ((pressed & PS2_PAD_SQUARE) != 0)
    {
        cyclePose();
        return;
    }

    // Triangle: Open Load Skins screen (from USB)
    if ((pressed & PS2_PAD_TRIANGLE) != 0)
    {
        if (mc != nullptr && mc->sndManager != nullptr)
            mc->sndManager->playSoundFX("random.click", 1.0f, 1.0f);
        mc->displayGuiScreen(new GuiLoadSkinsMenu(this));
        return;
    }

    // Select: Toggle Player 1 / Player 2
    if ((pressed & PS2_PAD_SELECT) != 0)
    {
        if (mc != nullptr && mc->sndManager != nullptr)
            mc->sndManager->playSoundFX("random.click", 1.0f, 1.0f);
        if (!isPlayer2Skin)
            mc->displayGuiScreen(new GuiSkinSelector(this, true));
        else
            cancelAndReturn();
        return;
    }

    // Start: Open skin gender / model options
    if ((pressed & PS2_PAD_START) != 0)
    {
        if (mc != nullptr && mc->sndManager != nullptr)
            mc->sndManager->playSoundFX("random.click", 1.0f, 1.0f);
        const SkinEntry *centerSkin = SkinManager::getSkin(currentPackIndex, currentSkinIndex);
        mc->displayGuiScreen(new GuiSkinGenderOptions(this, isPlayer2Skin, centerSkin != nullptr ? centerSkin->id : ""));
        return;
    }

    // L2 / R2: Switch between skin packs (tabs)
    if ((pressed & (PS2_PAD_L2 | PS2_PAD_R2)) != 0)
    {
        if (SkinManager::getPackCount() > 1)
        {
            switchPack(1 - currentPackIndex);
            return;
        }
    }

    // L1 / R1: Navigate carousel skins
    bool movedLeft = false;
    bool movedRight = false;

    if ((pressed & PS2_PAD_L1) != 0)
    {
        movedLeft = true;
        dpadRepeatTimer = 0;
    }
    else if ((held & PS2_PAD_L1) != 0)
    {
        dpadRepeatTimer++;
        if (dpadRepeatTimer > 15 && (dpadRepeatTimer % 5) == 0)
            movedLeft = true;
    }

    if ((pressed & PS2_PAD_R1) != 0)
    {
        movedRight = true;
        dpadRepeatTimer = 0;
    }
    else if ((held & PS2_PAD_R1) != 0)
    {
        dpadRepeatTimer++;
        if (dpadRepeatTimer > 15 && (dpadRepeatTimer % 5) == 0)
            movedRight = true;
    }

    if (movedLeft) prevSkin();
    if (movedRight) nextSkin();

    // Confirm selection (Cross) - ONLY when pointer is NOT hovering over an active GUI button
    if ((pressed & PS2_PAD_CROSS) != 0)
    {
        int mx = 0, my = 0;
        PlatformCompat::getMouseState(&mx, &my);
        int mouseX = (mc != nullptr && mc->displayWidth > 0) ? (mx * width) / mc->displayWidth : 0;
        int mouseY = (mc != nullptr && mc->displayHeight > 0) ? (my * height) / mc->displayHeight : 0;
        bool overButton = false;
        for (GuiButton *btn : controlList)
        {
            if (btn != nullptr && btn->enabled && btn->mousePressed(mc, mouseX, mouseY))
            {
                overButton = true;
                break;
            }
        }
        if (!overButton)
        {
            while (lwjgl::Mouse::next()) {}
            selectAndConfirm();
            return;
        }
    }

#elif PLATFORM_WII
    // Wii Classic Controller / GameCube / Wiimote
    if ((pad.pressed & (PLATFORM_TEXT_BACK | PLATFORM_TEXT_CLOSE)) != 0)
    {
        cancelAndReturn();
        return;
    }

    if ((pad.pressed & PLATFORM_TEXT_LEFT) != 0)
        prevSkin();
    else if ((pad.pressed & PLATFORM_TEXT_RIGHT) != 0)
        nextSkin();

    if ((pad.pressed & (PLATFORM_TEXT_UP | PLATFORM_TEXT_DOWN)) != 0 && SkinManager::getPackCount() > 1)
    {
        switchPack(1 - currentPackIndex);
        return;
    }

    if ((pad.pressed & PLATFORM_TEXT_TYPE) != 0)
    {
        selectAndConfirm();
        return;
    }
#endif
#endif
}

void GuiSkinSelector::updateScreen()
{
    GuiScreen::updateScreen();

    // Smoothly dampen carousel scrolling transition
    if (std::fabs(scrollOffset) > 0.001f)
    {
        scrollOffset *= 0.65f;
        if (std::fabs(scrollOffset) < 0.002f)
            scrollOffset = 0.0f;
    }

    // Update slot rotation animations
    for (int i = 0; i < 7; ++i)
    {
        if (slotAnimFrame[i] < 15)
        {
            slotAnimFrame[i]++;
            float progress = static_cast<float>(slotAnimFrame[i]) / 15.0f;
            progress = progress * progress * (3.0f - 2.0f * progress);
            slotRot[i] = slotRotFrom[i] + (slotRotTo[i] - slotRotFrom[i]) * progress;
        }
    }

    // Pose animations
    walkSpeed += (0.1f - walkSpeed) * 0.4f;
    walkPos += walkSpeed * 0.8f;

    if (currentPose == 2) // Attack pose
    {
        attackSwing += 0.07f;
        if (attackSwing >= 1.0f)
            attackSwing = 0.0f;
    }
    else
    {
        attackSwing = 0.0f;
    }

    previewAgeTicks += 1.0f;
    if (mc != nullptr && mc->gameSettings != nullptr)
    {
        const PlayerGenderConfig &cfg = isPlayer2Skin ? mc->gameSettings->genderConfigP2 : mc->gameSettings->genderConfigP1;
        previewLeftPhys.tickPreview(cfg, 0.0f, walkPos, walkSpeed, attackSwing, currentPose == 1, false);
        if (cfg.uniboob)
            previewRightPhys = previewLeftPhys;
        else
            previewRightPhys.tickPreview(cfg, 0.0f, walkPos, walkSpeed, attackSwing, currentPose == 1, true);
    }
}

void GuiSkinSelector::keyTyped(char_t c, int_t key)
{
    if (key == 1 || key == lwjgl::Keyboard::KEY_ESCAPE) // ESC
    {
        cancelAndReturn();
        return;
    }
    if (key == lwjgl::Keyboard::KEY_RETURN || key == lwjgl::Keyboard::KEY_NUMPADENTER)
    {
        selectAndConfirm();
        return;
    }

    if (key == lwjgl::Keyboard::KEY_LEFT || key == lwjgl::Keyboard::KEY_A)
    {
        prevSkin();
        return;
    }

    if (key == lwjgl::Keyboard::KEY_RIGHT || key == lwjgl::Keyboard::KEY_D)
    {
        nextSkin();
        return;
    }

    if (key == lwjgl::Keyboard::KEY_TAB || key == lwjgl::Keyboard::KEY_UP || key == lwjgl::Keyboard::KEY_DOWN)
    {
        if (SkinManager::getPackCount() > 1)
            switchPack(1 - currentPackIndex);
        return;
    }

    if (key == lwjgl::Keyboard::KEY_SPACE || key == lwjgl::Keyboard::KEY_P || key == lwjgl::Keyboard::KEY_X)
    {
        cyclePose();
        return;
    }

    if (key == lwjgl::Keyboard::KEY_DELETE)
    {
        deleteCurrentCustomSkin();
        return;
    }

    if (key == lwjgl::Keyboard::KEY_O || key == lwjgl::Keyboard::KEY_G)
    {
        const SkinEntry *centerSkin = SkinManager::getSkin(currentPackIndex, currentSkinIndex);
        mc->displayGuiScreen(new GuiSkinGenderOptions(this, isPlayer2Skin, centerSkin != nullptr ? centerSkin->id : ""));
        return;
    }

#if PLATFORM_3DS
    if (key == DS_KEY_L || key == DS_KEY_R)
    {
        if (SkinManager::getPackCount() > 1)
            switchPack(1 - currentPackIndex);
        return;
    }
#endif

    GuiScreen::keyTyped(c, key);
}

bool GuiSkinSelector::handleJavaUiNavigationKey(int_t key)
{
    if (isJavaUiKeyboardNavigationEnabled())
    {
        if (key == lwjgl::Keyboard::KEY_RETURN || key == lwjgl::Keyboard::KEY_NUMPADENTER)
        {
            selectAndConfirm();
            return true;
        }
        if (key == lwjgl::Keyboard::KEY_LEFT)
        {
            prevSkin();
            return true;
        }
        if (key == lwjgl::Keyboard::KEY_RIGHT)
        {
            nextSkin();
            return true;
        }
    }
    return GuiScreen::handleJavaUiNavigationKey(key);
}

void GuiSkinSelector::nextSkin()
{
    const int total = SkinManager::getSkinCountForPack(currentPackIndex);
    if (total <= 0)
        return;

    currentSkinIndex = (currentSkinIndex + 1) % total;
    scrollOffset -= 1.0f;
    if (scrollOffset < -1.5f)
        scrollOffset = -1.5f;

    for (int i = 0; i < 7; ++i)
    {
        slotRotFrom[i] = slotRot[i];
        slotRotTo[i] = getRestRot(i);
        slotAnimFrame[i] = 0;
    }

    if (mc != nullptr && mc->sndManager != nullptr)
        mc->sndManager->playSoundFX("random.click", 1.0f, 1.2f);
}

void GuiSkinSelector::prevSkin()
{
    const int total = SkinManager::getSkinCountForPack(currentPackIndex);
    if (total <= 0)
        return;

    currentSkinIndex = ((currentSkinIndex - 1) % total + total) % total;
    scrollOffset += 1.0f;
    if (scrollOffset > 1.5f)
        scrollOffset = 1.5f;

    for (int i = 0; i < 7; ++i)
    {
        slotRotFrom[i] = slotRot[i];
        slotRotTo[i] = getRestRot(i);
        slotAnimFrame[i] = 0;
    }

    if (mc != nullptr && mc->sndManager != nullptr)
        mc->sndManager->playSoundFX("random.click", 1.0f, 1.2f);
}

void GuiSkinSelector::selectAndConfirm()
{
    const SkinEntry *skin = SkinManager::getSkin(currentPackIndex, currentSkinIndex);
    if (skin != nullptr)
    {
        if (isPlayer2Skin)
        {
            SkinManager::setSelectedSkinIdP2(skin->id);
            if (mc != nullptr && mc->gameSettings != nullptr)
            {
                mc->gameSettings->selectedSkinP2 = skin->id;
                mc->gameSettings->saveOptions();
            }
            if (mc != nullptr && mc->thePlayer2 != nullptr)
            {
                mc->thePlayer2->setEntityTexture(skin->modelPath);
                mc->thePlayer2->skinUrl = "";
            }
        }
        else
        {
            SkinManager::setSelectedPackIndex(currentPackIndex);
            SkinManager::setSelectedSkinId(skin->id);
            if (mc != nullptr && mc->gameSettings != nullptr)
            {
                mc->gameSettings->selectedSkin = skin->id;
                mc->gameSettings->saveOptions();
            }
            if (mc != nullptr && mc->thePlayer != nullptr)
            {
                mc->thePlayer->setEntityTexture(skin->modelPath);
                mc->thePlayer->skinUrl = "";
            }
        }
    }

    if (mc != nullptr && mc->sndManager != nullptr)
        mc->sndManager->playSoundFX("random.action", 1.0f, 1.0f);

    mc->displayGuiScreen(parentScreen);
}

void GuiSkinSelector::cancelAndReturn()
{
    if (mc != nullptr && mc->sndManager != nullptr)
        mc->sndManager->playSoundFX("random.back", 1.0f, 1.0f);

    mc->displayGuiScreen(parentScreen);
}

void GuiSkinSelector::mouseClicked(int_t mouseX, int_t mouseY, int_t button)
{
    GuiScreen::mouseClicked(mouseX, mouseY, button);

    if (button != 0)
        return;

    // If an active button was clicked, don't trigger carousel actions
    for (GuiButton *btn : controlList)
    {
        if (btn != nullptr && btn->enabled && btn->mousePressed(mc, mouseX, mouseY))
            return;
    }

    const int numPacks = SkinManager::getPackCount();
    if (numPacks > 1)
    {
        if (mouseX >= tabX[0] && mouseX <= tabX[0] + tabW &&
            mouseY >= tabY[0] && mouseY <= tabY[0] + tabH)
        {
            switchPack((currentPackIndex - 1 + numPacks) % numPacks);
            return;
        }

        if (mouseX >= tabX[2] && mouseX <= tabX[2] + tabW &&
            mouseY >= tabY[2] && mouseY <= tabY[2] + tabH)
        {
            switchPack((currentPackIndex + 1) % numPacks);
            return;
        }

        if (mouseX >= tabX[1] && mouseX <= tabX[1] + tabW &&
            mouseY >= tabY[1] && mouseY <= tabY[1] + tabH + 3)
        {
            switchPack((currentPackIndex + 1) % numPacks);
            return;
        }
    }

    // Click on nameplate confirms
    if (mouseY >= nameplateY && mouseY <= nameplateY + nameplateHeight &&
        mouseX >= nameplateX && mouseX <= nameplateX + nameplateWidth)
    {
        selectAndConfirm();
        return;
    }

    // Click on center character confirms
    if (mouseX >= carouselCenterX - 32 && mouseX <= carouselCenterX + 32 &&
        mouseY >= carouselGroundY - 80 && mouseY <= carouselGroundY)
    {
        selectAndConfirm();
        return;
    }

    // Click on left skins in carousel moves to left
    if (mouseX >= dialogLeft && mouseX < carouselCenterX - 32 &&
        mouseY >= carouselGroundY - 80 && mouseY <= carouselGroundY)
    {
        prevSkin();
        return;
    }

    // Click on right skins in carousel moves to right
    if (mouseX > carouselCenterX + 32 && mouseX <= dialogLeft + dialogWidth &&
        mouseY >= carouselGroundY - 80 && mouseY <= carouselGroundY)
    {
        nextSkin();
        return;
    }
}

void GuiSkinSelector::actionPerformed(GuiButton *button)
{
    if (!button->enabled)
        return;

    if (button->id == BUTTON_ID_POSE)
    {
        cyclePose();
    }
    else if (button->id == BUTTON_ID_PLAYER2)
    {
        if (mc != nullptr && mc->sndManager != nullptr)
            mc->sndManager->playSoundFX("random.click", 1.0f, 1.0f);
        mc->displayGuiScreen(new GuiSkinSelector(this, true));
    }
    else if (button->id == BUTTON_ID_LOAD_SKINS)
    {
        if (mc != nullptr && mc->sndManager != nullptr)
            mc->sndManager->playSoundFX("random.click", 1.0f, 1.0f);
        mc->displayGuiScreen(new GuiLoadSkinsMenu(this));
    }
    else if (button->id == BUTTON_ID_DOWNLOAD_SKIN)
    {
        if (mc != nullptr && mc->sndManager != nullptr)
            mc->sndManager->playSoundFX("random.click", 1.0f, 1.0f);
        mc->displayGuiScreen(new GuiDownloadSkin(this));
    }
    else if (button->id == BUTTON_ID_DELETE_SKIN)
    {
        deleteCurrentCustomSkin();
    }
    else if (button->id == BUTTON_ID_GENDER_OPTIONS)
    {
        if (mc != nullptr && mc->sndManager != nullptr)
            mc->sndManager->playSoundFX("random.click", 1.0f, 1.0f);
        const SkinEntry *centerSkin = SkinManager::getSkin(currentPackIndex, currentSkinIndex);
        mc->displayGuiScreen(new GuiSkinGenderOptions(this, isPlayer2Skin, centerSkin != nullptr ? centerSkin->id : ""));
    }
}

bool GuiSkinSelector::doesGuiPauseGame()
{
    return true;
}

// ----------------------------------------------------------------------------
// Visual Drawing Helpers
// ----------------------------------------------------------------------------

void GuiSkinSelector::drawBeveledPanel(int_t left, int_t top, int_t right, int_t bottom, int_t fillColor)
{
    drawRect(left, top, right, bottom, fillColor);
    drawRect(left, top, right, top + 1, 0x50FFFFFF);
    drawRect(left, top, left + 1, bottom, 0x50FFFFFF);
    drawRect(left, bottom - 1, right, bottom, 0xFF000000);
    drawRect(right - 1, top, right, bottom, 0xFF000000);
}

void GuiSkinSelector::drawInsetPanel(int_t left, int_t top, int_t right, int_t bottom, int_t fillColor)
{
    drawRect(left, top, right, bottom, fillColor);
    drawRect(left, top, right, top + 1, 0xFF000000);
    drawRect(left, top, left + 1, bottom, 0xFF000000);
    drawRect(left, bottom - 1, right, bottom, 0x30FFFFFF);
    drawRect(right - 1, top, right, bottom, 0x30FFFFFF);
}

void GuiSkinSelector::drawFeetShadow(float centerX, float groundY, float radiusX, float radiusY, float alpha)
{
    renderEnable(RenderCapability::Blend);
    renderDisable(RenderCapability::Texture2D);
    renderBlendFunc(RenderBlendFactor::SrcAlpha, RenderBlendFactor::OneMinusSrcAlpha);

    int a = static_cast<int>(alpha * 110.0f);
    if (a < 0) a = 0;
    if (a > 255) a = 255;
    int color = (a << 24) | 0x000000;

    int_t x1 = static_cast<int_t>(centerX - radiusX);
    int_t x2 = static_cast<int_t>(centerX + radiusX);
    int_t y1 = static_cast<int_t>(groundY - radiusY);
    int_t y2 = static_cast<int_t>(groundY + radiusY);

    drawRect(x1 + 3, y1, x2 - 3, y2, color);
    drawRect(x1 + 1, y1 + 1, x2 - 1, y2 - 1, color);
    renderDisable(RenderCapability::Blend);
}

void GuiSkinSelector::drawSkinFrontPreview(Minecraft *mc, float zLevel, const SkinEntry *skin,
    float x, float y, float w, float h, float alpha)
{
    if (skin == nullptr || mc == nullptr || mc->renderEngine == nullptr)
        return;

    if (!skin->isCustom && !skin->frontPath.empty())
    {
        int texId = mc->renderEngine->getTexture(skin->frontPath);
        if (texId >= 0)
        {
            mc->renderEngine->bindTexture(texId);
            renderEnable(RenderCapability::Texture2D);
            renderEnable(RenderCapability::Blend);
            renderBlendFunc(RenderBlendFactor::SrcAlpha, RenderBlendFactor::OneMinusSrcAlpha);
            renderColor4f(alpha, alpha, alpha, alpha);

            Tessellator &tess = Tessellator::instance;
            tess.startDrawingQuads();
            tess.addVertexWithUV(x,     y + h, zLevel, 0.0f, 1.0f);
            tess.addVertexWithUV(x + w, y + h, zLevel, 1.0f, 1.0f);
            tess.addVertexWithUV(x + w, y,     zLevel, 1.0f, 0.0f);
            tess.addVertexWithUV(x,     y,     zLevel, 0.0f, 0.0f);
            tess.draw();
            renderColor4f(1.0f, 1.0f, 1.0f, 1.0f);
            return;
        }
    }

    int texId = -1;
    if (!skin->frontPath.empty())
        texId = mc->renderEngine->getTexture(skin->frontPath);

    if (texId < 0 && !skin->skinPath.empty())
        texId = mc->renderEngine->getTexture(skin->skinPath);

    if (texId < 0 && !skin->modelPath.empty())
        texId = mc->renderEngine->getTexture(skin->modelPath);

    if (texId < 0)
        return;

    mc->renderEngine->bindTexture(texId);
    renderEnable(RenderCapability::Texture2D);
    renderEnable(RenderCapability::Blend);
    renderBlendFunc(RenderBlendFactor::SrcAlpha, RenderBlendFactor::OneMinusSrcAlpha);
    renderColor4f(alpha, alpha, alpha, alpha);

    int_t tw = 64, th = 32;
    mc->renderEngine->getTextureDimensions(texId, &tw, &th);
    if (th <= 0) th = 32;

    if (tw == 16 && th == 32)
    {
        Tessellator &tess = Tessellator::instance;
        tess.startDrawingQuads();
        tess.addVertexWithUV(x,     y + h, zLevel, 0.0f, 1.0f);
        tess.addVertexWithUV(x + w, y + h, zLevel, 1.0f, 1.0f);
        tess.addVertexWithUV(x + w, y,     zLevel, 1.0f, 0.0f);
        tess.addVertexWithUV(x,     y,     zLevel, 0.0f, 0.0f);
        tess.draw();
        renderColor4f(1.0f, 1.0f, 1.0f, 1.0f);
        return;
    }

    const float uScale = 1.0f / 64.0f;
    const float vScale = 1.0f / static_cast<float>(th);
    const float unitW = w / 16.0f;
    const float unitH = h / 32.0f;

    Tessellator &tess = Tessellator::instance;
    tess.startDrawingQuads();

    auto drawQuad = [&](float qx, float qy, float qw, float qh, float su0, float sv0, float su1, float sv1) {
        tess.addVertexWithUV(qx,      qy + qh, zLevel, su0, sv1);
        tess.addVertexWithUV(qx + qw, qy + qh, zLevel, su1, sv1);
        tess.addVertexWithUV(qx + qw, qy,      zLevel, su1, sv0);
        tess.addVertexWithUV(qx,      qy,      zLevel, su0, sv0);
    };

    drawQuad(x + 4.0f * unitW, y, 8.0f * unitW, 8.0f * unitH, 8.0f * uScale, 8.0f * vScale, 16.0f * uScale, 16.0f * vScale);
    drawQuad(x + 3.5f * unitW, y - 0.5f * unitH, 9.0f * unitW, 9.0f * unitH, 40.0f * uScale, 8.0f * vScale, 48.0f * uScale, 16.0f * vScale);
    drawQuad(x + 4.0f * unitW, y + 8.0f * unitH, 8.0f * unitW, 12.0f * unitH, 20.0f * uScale, 20.0f * vScale, 28.0f * uScale, 32.0f * vScale);
    drawQuad(x, y + 8.0f * unitH, 4.0f * unitW, 12.0f * unitH, 44.0f * uScale, 20.0f * vScale, 48.0f * uScale, 32.0f * vScale);

    if (th == 64)
        drawQuad(x + 12.0f * unitW, y + 8.0f * unitH, 4.0f * unitW, 12.0f * unitH, 36.0f * uScale, 52.0f * vScale, 40.0f * uScale, 64.0f * vScale);
    else
        drawQuad(x + 12.0f * unitW, y + 8.0f * unitH, 4.0f * unitW, 12.0f * unitH, 48.0f * uScale, 20.0f * vScale, 44.0f * uScale, 32.0f * vScale);

    drawQuad(x + 4.0f * unitW, y + 20.0f * unitH, 4.0f * unitW, 12.0f * unitH, 4.0f * uScale, 20.0f * vScale, 8.0f * uScale, 32.0f * vScale);

    if (th == 64)
        drawQuad(x + 8.0f * unitW, y + 20.0f * unitH, 4.0f * unitW, 12.0f * unitH, 20.0f * uScale, 52.0f * vScale, 24.0f * uScale, 64.0f * vScale);
    else
        drawQuad(x + 8.0f * unitW, y + 20.0f * unitH, 4.0f * unitW, 12.0f * unitH, 8.0f * uScale, 20.0f * vScale, 4.0f * uScale, 32.0f * vScale);

    tess.draw();
    renderColor4f(1.0f, 1.0f, 1.0f, 1.0f);
}

void GuiSkinSelector::drawScreen(int_t mouseX, int_t mouseY, float_t partialTick)
{
    (void)partialTick;

    // 1. Darkened background
    drawDefaultBackground();

    StringTranslate *tr = StringTranslate::getInstance();
    const bool isEs = (tr != nullptr && tr->getCurrentLanguage().rfind("es_", 0) == 0);
    const bool isLowRes = (height <= 240);
    const float guiScale = std::min<float>(static_cast<float>(width) / 480.0f, static_cast<float>(height) / 272.0f);

    // 2. Center frame panel
    drawInsetPanel(dialogLeft, dialogTop, dialogLeft + dialogWidth, dialogTop + dialogHeight, 0xD0101010);

    // Decorative horizontal bands (console framing)
    drawRect(dialogLeft + 2, tabY[0] + tabH + 2, dialogLeft + dialogWidth - 2, tabY[0] + tabH + 4, 0x50555555);
    drawRect(dialogLeft + 2, carouselGroundY + 1, dialogLeft + dialogWidth - 2, carouselGroundY + 3, 0x50555555);

    // 3. 3-Pack Top Navigation Bar
    const int numPacks = SkinManager::getPackCount();
    const int prevPack = (currentPackIndex - 1 + numPacks) % numPacks;
    const int nextPack = (currentPackIndex + 1) % numPacks;

    if (numPacks > 1)
    {
        // Left tab (Previous pack)
        drawInsetPanel(tabX[0], tabY[0], tabX[0] + tabW, tabY[0] + tabH, 0x80222222);
        std::string prevName = SkinManager::getPackName(prevPack);
        drawCenteredString(fontRenderer, prevName, tabX[0] + tabW / 2, tabY[0] + 4, 0x888888);

        // Right tab (Next pack)
        drawInsetPanel(tabX[2], tabY[2], tabX[2] + tabW, tabY[2] + tabH, 0x80222222);
        std::string nextName = SkinManager::getPackName(nextPack);
        drawCenteredString(fontRenderer, nextName, tabX[2] + tabW / 2, tabY[2] + 4, 0x888888);
    }

    // Center tab (Current pack: elevated and highlighted)
    drawBeveledPanel(tabX[1], tabY[1], tabX[1] + tabW, tabY[1] + tabH + 3, 0xD02E2E2E);
    std::string currentName = SkinManager::getPackName(currentPackIndex);
    if (isPlayer2Skin)
        currentName += isEs ? " (Jugador 2)" : " (Player 2)";
    const int currentTabCol = isPlayer2Skin ? 0x55FFFF : 0xFFFFAA;
    drawCenteredString(fontRenderer, currentName, tabX[1] + tabW / 2, tabY[1] + 5, currentTabCol);

    // P2 Title indicator when selecting Player 2
    if (isPlayer2Skin)
    {
        std::string p2Title = isEs ? "[ SELECTOR DE SKIN: JUGADOR 2 ]" : "[ PLAYER 2 SKIN SELECTOR ]";
        drawCenteredString(fontRenderer, p2Title, width / 2, dialogTop - 11, 0x55FFFF);
    }

    const int totalSkins = SkinManager::getSkinCountForPack(currentPackIndex);

    // 4. 7-Slot Perspective Carousel
    if (totalSkins > 0)
    {
        renderClear(RenderClearMask::Depth);
        renderEnable(RenderCapability::DepthTest);
        renderDepthFunc(RenderCompare::LessEqual);
        renderEnable(RenderCapability::RescaleNormal);
        renderDisable(RenderCapability::CullFace);
        renderEnable(RenderCapability::AlphaTest);
        renderAlphaFunc(RenderCompare::Greater, 0.1f);
        renderEnable(RenderCapability::Blend);
        renderBlendFunc(RenderBlendFactor::SrcAlpha, RenderBlendFactor::OneMinusSrcAlpha);

        static const int drawOrder[7] = { 0, 6, 1, 5, 2, 4, 3 };
        for (int o = 0; o < 7; ++o)
        {
            int k = drawOrder[o];
            int skinIdx = positionIdx(k);
            if (skinIdx < 0)
                continue;

            const SkinEntry *skin = SkinManager::getSkin(currentPackIndex, skinIdx);
            if (skin == nullptr)
                continue;

            float t = static_cast<float>(k - 3) - scrollOffset;
            float absT = std::fabs(t);
            if (absT > 3.4f)
                continue;

            const float baseScale = isLowRes ? 32.0f : 38.0f;
            float scale = baseScale * (1.0f - 0.165f * absT);
            if (scale < 14.0f) scale = 14.0f;

            float alpha = 1.0f - 0.15f * absT;
            if (alpha < 0.35f) alpha = 0.35f;

            float spacing = static_cast<float>(dialogWidth) * 0.185f;
            float slotCenterX = static_cast<float>(carouselCenterX) + t * spacing;
            float groundCurve = absT * absT * 2.2f * guiScale;
            float slotGroundY = static_cast<float>(carouselGroundY) - groundCurve;

            float rotDeg = slotRot[k];
            if (k == 3 && std::fabs(scrollOffset) > 0.01f)
            {
                rotDeg = scrollOffset * 22.0f;
            }

            // Soft shadow under character feet
            drawFeetShadow(slotCenterX, slotGroundY, 14.0f * (scale / baseScale), 3.5f * guiScale, alpha);

            float zOffset = (3.5f - absT) * 15.0f;

            int texId = -1;
            if (!skin->modelPath.empty())
                texId = mc->renderEngine->getTexture(skin->modelPath);
            if (texId < 0 && !skin->skinPath.empty())
                texId = mc->renderEngine->getTexture(skin->skinPath);

            if (texId >= 0 && previewModel != nullptr)
            {
                mc->renderEngine->bindTexture(texId);
                renderColor4f(alpha, alpha, alpha, alpha);

                renderPushMatrix();
                renderTranslate(slotCenterX, slotGroundY, 50.0f + zOffset);
                renderScale(-scale, scale, scale);
                renderRotate(180.0f, 0.0f, 0.0f, 1.0f);
                renderRotate(180.0f + rotDeg, 0.0f, 1.0f, 0.0f);
                renderScale(-1.0f, -1.0f, 1.0f);
                renderTranslate(0.0f, -1.5f, 0.0f);

                renderRotate(135.0f, 0.0f, 1.0f, 0.0f);
                RenderHelper::enableStandardItemLighting();
                renderRotate(-135.0f, 0.0f, 1.0f, 0.0f);

                const bool isCenter = (k == 3);
                previewModel->isChild = false;
                if (isCenter && mc != nullptr && mc->gameSettings != nullptr)
                {
                    const PlayerGenderConfig &gCfg = isPlayer2Skin ? mc->gameSettings->genderConfigP2 : mc->gameSettings->genderConfigP1;
                    previewModel->setGenderFromConfig(&gCfg, &previewLeftPhys, &previewRightPhys, partialTick, false, false);
                }
                else
                {
                    previewModel->clearGenderParams();
                }

                if (isCenter && currentPose == 1) // Sneak
                {
                    previewModel->isSneak = true;
                    previewModel->onGround = -9999.0f;
                    previewModel->render(0.0f, 0.0f, previewAgeTicks + partialTick, 0.0f, 0.0f, 0.0625f);
                }
                else if (isCenter && currentPose == 2) // Attack
                {
                    previewModel->isSneak = false;
                    previewModel->onGround = attackSwing;
                    previewModel->render(0.0f, 0.0f, previewAgeTicks + partialTick, 0.0f, 0.0f, 0.0625f);
                }
                else // Walk / Idle
                {
                    previewModel->isSneak = false;
                    previewModel->onGround = -9999.0f;
                    float s = isCenter ? walkSpeed : walkSpeed * 0.5f;
                    float p = isCenter ? walkPos : walkPos * 0.5f;
                    previewModel->render(p, s, previewAgeTicks + partialTick, 0.0f, 0.0f, 0.0625f);
                }
                previewModel->clearGenderParams();

                RenderHelper::disableStandardItemLighting();
                renderPopMatrix();
                renderColor4f(1.0f, 1.0f, 1.0f, 1.0f);
            }
            else
            {
                // Fallback 2D front preview
                float fw = 16.0f * (scale / 18.0f);
                float fh = 32.0f * (scale / 18.0f);
                drawSkinFrontPreview(mc, zLevel + zOffset * 0.01f, skin, slotCenterX - fw * 0.5f, slotGroundY - fh, fw, fh, alpha);
            }
        }

        renderDisable(RenderCapability::DepthTest);
        renderDisable(RenderCapability::Lighting);
        renderDisable(RenderCapability::RescaleNormal);
        renderEnable(RenderCapability::CullFace);
    }

    // 5. Center "Selected" Badge (when center skin matches active player skin)
    const SkinEntry *centerSkin = SkinManager::getSkin(currentPackIndex, currentSkinIndex);
    const std::string activeSkinId = isPlayer2Skin ? SkinManager::getSelectedSkinIdP2() : SkinManager::getSelectedSkinId();
    if (centerSkin != nullptr && centerSkin->id == activeSkinId)
    {
        const int badgeW = 96;
        const int badgeH = 13;
        const int badgeX = carouselCenterX - badgeW / 2;
        const int badgeY = nameplateY - badgeH - 3;
        drawBeveledPanel(badgeX, badgeY, badgeX + badgeW, badgeY + badgeH, 0xD01C461C);
        drawCenteredString(fontRenderer, isEs ? "[ SELECCIONADO ]" : "[ SELECTED ]", carouselCenterX, badgeY + 3, 0x55FF55);
    }

    // 6. Recessed Nameplate Box
    drawInsetPanel(nameplateX, nameplateY, nameplateX + nameplateWidth, nameplateY + nameplateHeight, 0xD0121212);
    if (centerSkin != nullptr)
    {
        std::string displayName = toUpperString(centerSkin->name);
        if (isPlayer2Skin) displayName += " [P2]";
        drawCenteredString(fontRenderer, displayName, carouselCenterX, nameplateY + (isLowRes ? 4 : 5), isPlayer2Skin ? 0x88FFFF : 0xFFFFFF);

        std::string origin = SkinManager::getPackName(currentPackIndex);
        if (centerSkin->isCustom)
        {
            origin = isEs ? "Skin Personalizada" : "Custom Skin";
        }
        drawCenteredString(fontRenderer, origin, carouselCenterX, nameplateY + (isLowRes ? 15 : 17), 0xAAAAAA);

        if (totalSkins > 0)
        {
            std::string countStr = std::to_string(currentSkinIndex + 1) + " / " + std::to_string(totalSkins);
            int_t countW = fontRenderer->getStringWidth(countStr);
            drawString(fontRenderer, countStr, nameplateX + nameplateWidth - countW - 8, nameplateY + (isLowRes ? 4 : 5), 0x888888);
        }
    }
    else
    {
        std::string noSkins = isEs ? "Sin skins" : "No skins";
        drawCenteredString(fontRenderer, noSkins, carouselCenterX, nameplateY + (isLowRes ? 8 : 10), 0x888888);
    }

    // 7. Controller HUD hints
    const int_t footerY = height - (isLowRes ? 11 : 13);
#if PLATFORM_PS2
    const std::string buttons[] = {"Cross", "Circle", "Square", "Triangle", "Select"};
    const std::string actions[] = {uiText("Select"), uiText("Back"), "Pose", uiText("Load"), "P1/P2"};
    drawControlHintRow(mc, width, footerY - 14, buttons, actions, 5);
    const std::string navigation[] = {"L1/R1", "L2/R2", "Start"};
    const std::string navigationActions[] = {uiText("Skin"), uiText("Tab"), isEs ? "Opciones" : "Options"};
    drawControlHintRow(mc, width, footerY, navigation, navigationActions, 3);
#elif PLATFORM_WII
    const std::string buttons[] = {"A", "B", "1", "2"};
    const std::string actions[] = {uiText("Select"), uiText("Back"), "Pose", uiText("Tab")};
    drawControlHintRow(mc, width, footerY, buttons, actions, 4);
#else
    const std::string buttons[] = {"Enter", "Esc", "Space", "Left/Right", "Tab"};
    const std::string actions[] = {uiText("Select"), uiText("Back"), "Pose", uiText("Skin"), uiText("Tab")};
    drawControlHintRow(mc, width, footerY, buttons, actions, 5);
#endif

    // 8. Draw standard GUI controls (buttons, tabs, cursor)
    GuiScreen::drawScreen(mouseX, mouseY, partialTick);
}
