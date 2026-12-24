#ifdef PS2_PLATFORM

#include "platform/Log.h"
#include "ps2/input/Ps2InputMapper.h"
#include "ps2/input/Ps2PadState.h"
#include "ps2/input/Ps2AnalogFilter.h"
#include "ps2/input/Ps2Pointer.h"
#include "ps2/input/Ps2UsbInput.h"
#include "net/minecraft/src/XRayMode.h"
#include "ps2/render/Ps2Tuning.h"
#include "platform/Input.h"
#include "ps2/input/Ps2PadKeyCodes.h"
#include "lwjgl/Keyboard.h"
#include "lwjgl/Mouse.h"
#include <libpad.h>
#include <stdio.h>

namespace {
static const float MENU_SCROLL_THRESHOLD = 0.18f;
static const float CAM_SCALE = 14.0f;
static const int CAMERA_WARMUP_FRAMES = 18;
static bool s_gameplayKeyDown[256] = {};
static bool s_previousMenu = false;
// Circle is both the menu back button and the gameplay drop key. After leaving
// any screen, swallow Circle until it is physically released so the same press
// that closed the Creative/inventory screen cannot drop the held item.
static bool s_circleMenuExitLatch = false;
static int s_cameraWarmup = 0;
static int s_menuAnalogDirection = 0;
static float s_menuAnalogRepeat = 0.0f;
static int s_menuInputLogFrames = 0;

static const float MENU_NAV_ENTER_THRESHOLD = 0.60f;
static const float MENU_NAV_RELEASE_THRESHOLD = 0.35f;
static const float MENU_NAV_REPEAT_DELAY = 0.30f;
static const float MENU_NAV_REPEAT_INTERVAL = 0.11f;

float deadzone(float v, float dz) { return (v > -dz && v < dz) ? 0.0f : v; }
float deadzoneScaled(float v, float dz) {
    if (v > -dz && v < dz) return 0.0f;
    const float sign = v < 0.0f ? -1.0f : 1.0f;
    float out = ((v * sign) - dz) / (1.0f - dz);
    if (out < 0.0f) out = 0.0f;
    if (out > 1.0f) out = 1.0f;
    return out * sign;
}
void setKey(int key, bool down) {
    if (key < 0 || key >= 256 || s_gameplayKeyDown[key] == down) return;
    s_gameplayKeyDown[key] = down;
    lwjgl::Keyboard::detail::pushKey(key, down);
}
void releaseGameplayKeys() {
    setKey(PS2_KEY_DPAD_UP, false);   setKey(PS2_KEY_DPAD_DOWN, false);
    setKey(PS2_KEY_DPAD_LEFT, false); setKey(PS2_KEY_DPAD_RIGHT, false);
    setKey(PS2_KEY_CROSS, false);     setKey(PS2_KEY_CIRCLE, false);
    setKey(PS2_KEY_TRIANGLE, false);  setKey(PS2_KEY_SQUARE, false);
    setKey(PS2_KEY_L1, false);        setKey(PS2_KEY_R1, false);
    setKey(PS2_KEY_L2, false);        setKey(PS2_KEY_R2, false);
    setKey(PS2_KEY_L3, false);        setKey(PS2_KEY_R3, false);
}

int menuPadPort()
{
    int owner = ps2GetMenuOwnerPad();
    if (owner < 0)
        owner = ps2GetMenuPad();
    if (owner == 1 && ps2PadGetSnapshot(1).connected)
        return 1;
    return 0;
}

const Ps2PadSnapshot& menuPad(const Ps2PadSnapshot& primary)
{
    return menuPadPort() == 1 ? ps2PadGetSnapshot(1) : primary;
}

unsigned short menuAnalogDirectionMask(int direction)
{
    switch (direction)
    {
        case 1: return PAD_UP;
        case 2: return PAD_DOWN;
        case 3: return PAD_LEFT;
        case 4: return PAD_RIGHT;
        default: return 0;
    }
}

float absoluteValue(float value)
{
    return value < 0.0f ? -value : value;
}

int menuAnalogDirection(float x, float y)
{
    const float absX = absoluteValue(x);
    const float absY = absoluteValue(y);
    if (absX < MENU_NAV_ENTER_THRESHOLD && absY < MENU_NAV_ENTER_THRESHOLD)
        return 0;
    if (absY >= absX)
        return y < 0.0f ? 1 : 2;
    return x < 0.0f ? 3 : 4;
}

unsigned short updateMenuAnalogNavigation(const Ps2PadSnapshot& pad, float dt, bool active)
{
    if (!active)
    {
        s_menuAnalogDirection = 0;
        s_menuAnalogRepeat = 0.0f;
        return 0;
    }

    const float x = Ps2AnalogFilter::apply(pad.leftX);
    const float y = Ps2AnalogFilter::apply(pad.leftY);

    if (s_menuAnalogDirection != 0)
    {
        const bool vertical = s_menuAnalogDirection <= 2;
        const float activeAxis = vertical ? absoluteValue(y) : absoluteValue(x);
        if (activeAxis <= MENU_NAV_RELEASE_THRESHOLD)
        {
            s_menuAnalogDirection = 0;
            s_menuAnalogRepeat = 0.0f;
        }
    }

    if (s_menuAnalogDirection == 0)
    {
        const int direction = menuAnalogDirection(x, y);
        if (direction == 0)
            return 0;
        s_menuAnalogDirection = direction;
        s_menuAnalogRepeat = MENU_NAV_REPEAT_DELAY;
        return menuAnalogDirectionMask(direction);
    }

    s_menuAnalogRepeat -= dt;
    if (s_menuAnalogRepeat > 0.0f)
        return 0;

    s_menuAnalogRepeat = MENU_NAV_REPEAT_INTERVAL;
    return menuAnalogDirectionMask(s_menuAnalogDirection);
}

// Buttons a Controls-menu binding can learn. Start/Select are deliberately
// left out -- see Ps2PadKeyCodes.h.
const struct { unsigned mask; int code; } kRemappableButtons[] = {
    { PAD_CROSS, PS2_KEY_CROSS },       { PAD_CIRCLE, PS2_KEY_CIRCLE },
    { PAD_TRIANGLE, PS2_KEY_TRIANGLE }, { PAD_SQUARE, PS2_KEY_SQUARE },
    { PAD_L1, PS2_KEY_L1 },             { PAD_R1, PS2_KEY_R1 },
    { PAD_L2, PS2_KEY_L2 },             { PAD_R2, PS2_KEY_R2 },
    { PAD_L3, PS2_KEY_L3 },             { PAD_R3, PS2_KEY_R3 },
    { PAD_UP, PS2_KEY_DPAD_UP },        { PAD_DOWN, PS2_KEY_DPAD_DOWN },
    { PAD_LEFT, PS2_KEY_DPAD_LEFT },    { PAD_RIGHT, PS2_KEY_DPAD_RIGHT },
};

// Fixed chat chord: SELECT + START. SELECT alone keeps its old job (F3), but
// now fires when SELECT is RELEASED without a combo, so holding SELECT to
// press START does not also open the F3 overlay. The triggers were rejected
// (L2/R2 are Use and Attack by default, and using-while-attacking is ordinary
// play) and so were the shoulders: L1+R1 would have to surrender the hotbar
// wheel and two remappable keys for as long as it is held. SELECT + START
// touches no playing button, so it asks for the chat directly instead of
// synthesizing a key tap -- Minecraft::runTick consumes the request. The USB
// keyboard's T key uses the same request (see Ps2UsbInput), which also keeps
// the letter out of the chat it just opened.
static bool s_selectArmed = false;
static bool s_selectComboUsed = false;
static bool s_selectDebugComboUsed = false;
static bool s_shouldersBothHeld = false;
static bool s_startSuppressed = false;
static bool s_chatRequested = false;
static bool s_debugModeToggleRequested = false;

void resetChatCombo() {
    s_selectArmed = false;
    s_selectComboUsed = false;
    s_selectDebugComboUsed = false;
    s_debugModeToggleRequested = false;
    s_startSuppressed = false;
}

void updateMenu(const Ps2PadSnapshot& primary, bool specializedMenuNavigation) {
    if (platformTextInputExclusive())
    {
        MC_LOG_DEBUG("input", "[PS2] menu input blocked by text entry\n");
        return;
    }
    const Ps2PadSnapshot& p = menuPad(primary);

    // Last-device-wins menu ownership: a real pad press takes the menu back
    // from the USB mouse. The mouse side raises its flag in Ps2UsbInput before
    // this runs, so both paths agree for the whole frame. Without a mouse the
    // helper stays false and the legacy pad-only behavior is unchanged.
    if (p.pressed != 0)
        Ps2UsbInput::notifyMenuPadActivity();
    const bool usePadNavigation =
        specializedMenuNavigation && !Ps2UsbInput::menuPointerActive();

    if (platformPadRebindExclusive()) {
        // GuiControls is listening for a new binding. Suspend the normal
        // confirm/cancel/scroll synthesis below and report exactly one
        // pressed button as a synthetic key-down event -- GuiControls'
        // existing keyTyped() capture stores it unchanged, exactly like it
        // would a real keyboard key.
        for (const auto &entry : kRemappableButtons) {
            if (p.pressed & entry.mask) {
                lwjgl::Keyboard::detail::pushKey(entry.code, true);
                lwjgl::Keyboard::detail::pushKey(entry.code, false);
                break;
            }
        }
        return;
    }
    const float dt = Ps2Pointer::beginMenuFrame();
    const float dpadSpeed = 300.0f, analogSpeed = 420.0f;
    const bool r3 = (p.held & PAD_R3) != 0;
    const bool slotNav = platformContainerNavigationActive();

    if (usePadNavigation)
    {
        const unsigned short analogPressed = updateMenuAnalogNavigation(p, dt, true);
        if (analogPressed != 0)
            ps2PadLatchPressed(menuPadPort(), analogPressed);
    }
    else
    {
        updateMenuAnalogNavigation(p, dt, false);
        float dx = 0.0f, dy = 0.0f;
        if (!r3 && !slotNav && (p.held & PAD_UP)) dy -= dpadSpeed * dt;
        if (!r3 && !slotNav && (p.held & PAD_DOWN)) dy += dpadSpeed * dt;
        if (!slotNav && (p.held & PAD_LEFT)) dx -= dpadSpeed * dt;
        if (!slotNav && (p.held & PAD_RIGHT)) dx += dpadSpeed * dt;
        const float menuX = Ps2AnalogFilter::apply(p.leftX);
        const float menuY = Ps2AnalogFilter::apply(p.leftY);
        // Ps2AnalogFilter already applies the player's configured deadzone.
        // Applying the old 0.70 menu threshold after it made the cursor appear
        // unresponsive until the stick was almost fully deflected.
        dx += menuX * analogSpeed * dt;
        dy += menuY * analogSpeed * dt;
        Ps2Pointer::move(dx, dy);
        Ps2Pointer::publish();
#if MC_LOG_LEVEL >= 2
        if ((menuX != 0.0f || menuY != 0.0f) && ++s_menuInputLogFrames >= 30)
        {
            s_menuInputLogFrames = 0;
            MC_LOG_DEBUG("input", "[PS2] menu stick raw=%.3f,%.3f filtered=%.3f,%.3f delta=%.2f,%.2f cursor=%d,%d slotNav=%d\n",
                         p.leftX, p.leftY, menuX, menuY, dx, dy,
                         Ps2Pointer::x(), Ps2Pointer::y(), slotNav ? 1 : 0);
        }
#endif
    }
    const int cx = Ps2Pointer::x(), cy = Ps2Pointer::y();

    static float scrollRepeat = 0.0f;
    if (r3 && (p.held & (PAD_UP | PAD_DOWN))) {
        bool fire = (p.pressed & (PAD_UP | PAD_DOWN)) != 0;
        scrollRepeat -= dt;
        if (scrollRepeat <= 0.0f) { fire = true; scrollRepeat = 0.12f; }
        if (fire) lwjgl::Mouse::detail::pushWheel((p.held & PAD_UP) ? 1 : -1, cx, cy);
    } else scrollRepeat = 0.0f;

    static float stickScroll = 0.0f;
    const float rsv = deadzone(Ps2AnalogFilter::apply(p.rightY), MENU_SCROLL_THRESHOLD);
    if (rsv != 0.0f) {
        const float mag = rsv < 0.0f ? -rsv : rsv;
        const float interval = 0.20f - 0.16f * mag;
        stickScroll -= dt;
        if (stickScroll <= 0.0f) { stickScroll = interval; lwjgl::Mouse::detail::pushWheel(rsv < 0.0f ? 1 : -1, cx, cy); }
    } else stickScroll = 0.0f;

    static float bumperScroll = 0.0f;
    if (p.held & (PAD_L1 | PAD_R1)) {
        bool fire = (p.pressed & (PAD_L1 | PAD_R1)) != 0;
        bumperScroll -= dt;
        if (bumperScroll <= 0.0f) { fire = true; bumperScroll = 0.15f; }
        if (fire) lwjgl::Mouse::detail::pushWheel((p.held & PAD_L1) ? 1 : -1, cx, cy);
    } else bumperScroll = 0.0f;

    if (!usePadNavigation)
    {
        if (p.pressed & PAD_CROSS) lwjgl::Mouse::detail::pushButton(0, true, cx, cy);
        if (p.released & PAD_CROSS) lwjgl::Mouse::detail::pushButton(0, false, cx, cy);
        if (p.pressed & PAD_SQUARE) lwjgl::Mouse::detail::pushButton(1, true, cx, cy);
        if (p.released & PAD_SQUARE) lwjgl::Mouse::detail::pushButton(1, false, cx, cy);
    }
    if (!usePadNavigation)
    {
        if (p.pressed & PAD_CIRCLE) lwjgl::Keyboard::detail::pushKey(lwjgl::Keyboard::KEY_ESCAPE, true);
        if (p.released & PAD_CIRCLE) lwjgl::Keyboard::detail::pushKey(lwjgl::Keyboard::KEY_ESCAPE, false);
        if (p.pressed & PAD_START) lwjgl::Keyboard::detail::pushKey(lwjgl::Keyboard::KEY_RETURN, true);
        if (p.released & PAD_START) lwjgl::Keyboard::detail::pushKey(lwjgl::Keyboard::KEY_RETURN, false);
    }
    if (p.pressed & PAD_SELECT) lwjgl::Keyboard::detail::pushKey(lwjgl::Keyboard::KEY_TAB, true);
    if (p.released & PAD_SELECT) lwjgl::Keyboard::detail::pushKey(lwjgl::Keyboard::KEY_TAB, false);
}

void updateGameplay(const Ps2PadSnapshot& p) {
    if (s_cameraWarmup > 0) { --s_cameraWarmup; lwjgl::Mouse::clearDeltas(); }
#if !PS2_DIRECT_PAD_CAMERA
    else {
        float camX = Ps2AnalogFilter::apply(p.rightX);
        float camY = Ps2AnalogFilter::apply(p.rightY);
        int dx = (int)(camX * CAM_SCALE), dy = (int)(camY * CAM_SCALE);
        if (dx > -2 && dx < 2) dx = 0;
        if (dy > -2 && dy < 2) dy = 0;
        if (dx || dy) lwjgl::Mouse::detail::pushMotion(0, 0, dx, dy);
    }
#endif
    // Every remappable button gets its own synthetic key state unconditionally.
    // Which of these codes actually drives an action (Jump, Sneak, Forward...)
    // is entirely up to what GameSettings has bound it to -- Ps2InputMapper no
    // longer hardcodes "Cross means jump" anywhere.
#if PS2_DIRECT_PAD_MOVEMENT
    setKey(PS2_KEY_DPAD_UP, (p.held & PAD_UP) != 0);
    setKey(PS2_KEY_DPAD_DOWN, (p.held & PAD_DOWN) != 0);
    setKey(PS2_KEY_DPAD_LEFT, (p.held & PAD_LEFT) != 0);
    setKey(PS2_KEY_DPAD_RIGHT, (p.held & PAD_RIGHT) != 0);
#else
    const float moveX = Ps2AnalogFilter::apply(p.leftX);
    const float moveY = Ps2AnalogFilter::apply(p.leftY);
    setKey(PS2_KEY_DPAD_UP, moveY < -0.05f || (p.held & PAD_UP));
    setKey(PS2_KEY_DPAD_DOWN, moveY >  0.05f || (p.held & PAD_DOWN));
    setKey(PS2_KEY_DPAD_LEFT, moveX < -0.05f || (p.held & PAD_LEFT));
    setKey(PS2_KEY_DPAD_RIGHT, moveX >  0.05f || (p.held & PAD_RIGHT));
#endif
    setKey(PS2_KEY_CROSS, (p.held & PAD_CROSS) != 0);
    setKey(PS2_KEY_CIRCLE, !s_circleMenuExitLatch && (p.held & PAD_CIRCLE) != 0);
    setKey(PS2_KEY_TRIANGLE, (p.held & PAD_TRIANGLE) != 0);
    setKey(PS2_KEY_SQUARE, (p.held & PAD_SQUARE) != 0);
    // X-Ray chord: the four shoulder buttons. While it is held, do not also
    // fire hotbar scrolling, attack/use or remapped shoulder actions. The
    // XRayMod reads the same raw held mask and toggles on its press edge.
    const bool xrayChord = XRayMode::comboEnabled() &&
        (p.held & (PAD_L1 | PAD_R1 | PAD_L2 | PAD_R2)) == (PAD_L1 | PAD_R1 | PAD_L2 | PAD_R2);
    setKey(PS2_KEY_L1, !xrayChord && (p.held & PAD_L1) != 0);
    setKey(PS2_KEY_R1, !xrayChord && (p.held & PAD_R1) != 0);
    setKey(PS2_KEY_L2, !xrayChord && (p.held & PAD_L2) != 0);
    setKey(PS2_KEY_R2, !xrayChord && (p.held & PAD_R2) != 0);
    setKey(PS2_KEY_L3, (p.held & PAD_L3) != 0);
    setKey(PS2_KEY_R3, (p.held & PAD_R3) != 0);

    // SELECT + L2 + R2 opens the PS2 music player. SELECT is held while the
    // two triggers are pressed, so suppress their synthetic attack/use edges
    // for that deliberate chord; normal L2/R2 play (without SELECT) is
    // untouched. Releases are always forwarded so a press sent before SELECT
    // can never leave a mouse button stuck.
    if (p.pressed & PAD_SELECT) { s_selectArmed = true; s_selectComboUsed = false; s_selectDebugComboUsed = false; }

    const bool selectHeld = (p.held & PAD_SELECT) != 0;
    const bool musicChord = selectHeld &&
        (p.held & (PAD_L2 | PAD_R2)) == (PAD_L2 | PAD_R2);
    if (musicChord)
        s_selectComboUsed = true;

    if ((p.pressed & PAD_R2) && !selectHeld && !xrayChord) lwjgl::Mouse::detail::pushButton(0, true, 0, 0);
    if (p.released & PAD_R2) lwjgl::Mouse::detail::pushButton(0, false, 0, 0);
    if ((p.pressed & PAD_L2) && !selectHeld && !xrayChord) lwjgl::Mouse::detail::pushButton(1, true, 0, 0);
    if (p.released & PAD_L2) lwjgl::Mouse::detail::pushButton(1, false, 0, 0);
    if ((p.pressed & PAD_START) && (p.held & PAD_SELECT) && s_selectArmed) {
        // SELECT + START: ask Minecraft::runTick to open the chat, and swallow
        // this START so it does not also open the pause menu.
        s_chatRequested = true;
        s_selectComboUsed = true;
        s_startSuppressed = true;
    } else if (p.pressed & PAD_START) {
        ps2SetMenuPad(0); ps2SetMenuOwnerPad(0);
        lwjgl::Keyboard::detail::pushKey(lwjgl::Keyboard::KEY_ESCAPE, true);
    }
    if (p.released & PAD_START) {
        if (s_startSuppressed) s_startSuppressed = false;
        else lwjgl::Keyboard::detail::pushKey(lwjgl::Keyboard::KEY_ESCAPE, false);
    }
    // SELECT+TRIANGLE: hidden game-mode toggle, requested on SELECT release
    // (no synthesized F3 edge: that would open the debug screen in Legacy).
    // The plain SELECT tap keeps its F3 pulse.
    if (selectHeld && (p.pressed & PAD_TRIANGLE))
    {
        s_selectDebugComboUsed = true;
        s_selectComboUsed = true;
    }
    // L1+R1 together: same hidden game-mode toggle request, on the moment
    // both are held (the X-Ray four-shoulder chord still wins by excluding
    // triggers).
    {
        const bool shouldersBoth = !xrayChord && (p.held & PAD_L1) != 0 && (p.held & PAD_R1) != 0;
        if (shouldersBoth && !s_shouldersBothHeld)
            s_debugModeToggleRequested = true;
        s_shouldersBothHeld = shouldersBoth;
    }
    if (p.pressed & (PAD_SQUARE | PAD_TRIANGLE)) ps2SetMenuPad(0);
    if (!xrayChord && (p.pressed & PAD_R1)) lwjgl::Mouse::detail::pushWheel(-1, 0, 0);
    if (!xrayChord && (p.pressed & PAD_L1)) lwjgl::Mouse::detail::pushWheel(1, 0, 0);
    if (p.pressed & PAD_R3) lwjgl::Keyboard::detail::pushKey(lwjgl::Keyboard::KEY_F5, true);
    if (p.released & PAD_R3) lwjgl::Keyboard::detail::pushKey(lwjgl::Keyboard::KEY_F5, false);
    if (p.released & PAD_SELECT) {
        if (s_selectArmed && s_selectDebugComboUsed) {
            s_debugModeToggleRequested = true;
        } else if (s_selectArmed && !s_selectComboUsed) {
            // F3 only when SELECT did not take part in a combo; the tap
            // (down+up in one frame) is exactly what toggles the overlay.
            lwjgl::Keyboard::detail::pushKey(lwjgl::Keyboard::KEY_F3, true);
            lwjgl::Keyboard::detail::pushKey(lwjgl::Keyboard::KEY_F3, false);
        }
        s_selectArmed = false;
        s_selectComboUsed = false;
        s_selectDebugComboUsed = false;
    }

    // Gameplay does not use text/menu latches. Clear them so they do not leak into menus.
    ps2PadClearLatchedPressed(0);
}
}

namespace Ps2InputMapper {
void requestChat() { s_chatRequested = true; }

bool consumeChatRequest() {
    const bool requested = s_chatRequested;
    s_chatRequested = false;
    return requested;
}

void requestDebugModeToggle() { s_debugModeToggleRequested = true; }

bool consumeDebugModeToggleRequest() {
    const bool requested = s_debugModeToggleRequested;
    s_debugModeToggleRequested = false;
    return requested;
}

void update(bool inMenu, bool specializedMenuNavigation) {
    const Ps2PadSnapshot& primary = ps2PadGetSnapshot(0);
    if (inMenu && !s_previousMenu) {
        resetChatCombo();
        releaseGameplayKeys();
        ps2PadClearLatchedPressed(0);
        Ps2Pointer::enterMenu();
        MC_LOG_DEBUG("input", "[PS2] menu entered: specialized=%d pad=%d\n",
                     specializedMenuNavigation ? 1 : 0, primary.connected ? 1 : 0);
    }
    if (!inMenu && s_previousMenu) {
        resetChatCombo();
        s_cameraWarmup = CAMERA_WARMUP_FRAMES;
        lwjgl::Mouse::clearDeltas();
        ps2PadClearLatchedPressed(0);
        Ps2Pointer::leaveMenu();
        // The press that closed the screen is still held on this frame (or the
        // next one). Do not let it become a Circle/drop key in gameplay.
        s_circleMenuExitLatch = (primary.held & PAD_CIRCLE) != 0;
        MC_LOG_INFO("input", "[PS2] camera warmup: dropping stale mouse deltas\n");
    }
    if ((primary.held & PAD_CIRCLE) == 0)
        s_circleMenuExitLatch = false;
    s_previousMenu = inMenu;
    if (!primary.connected) { if (!inMenu) releaseGameplayKeys(); return; }
    if (inMenu) updateMenu(primary, specializedMenuNavigation); else updateGameplay(primary);
}
}

#endif
