#include "platform/Input.h"

#include "platform/Log.h"

#include <SDL3/SDL_error.h>
#include <SDL3/SDL_events.h>
#include <SDL3/SDL_gamepad.h>
#include <SDL3/SDL_init.h>
#include <SDL3/SDL_joystick.h>

#include "pc/lwjgl/Display.h"
#include "pc/lwjgl/Keyboard.h"
#include "pc/lwjgl/Mouse.h"

#include <chrono>
#include <cmath>
#include <cstdint>
#include <mutex>

// PC gamepad through SDL3 -- and ONLY through SDL3's gamepad/joystick
// subsystems (etapa 3 of the 2026-10 migration). Window, GL context and
// keyboard/mouse stay on GLFW; audio stays on OpenAL; networking moved to
// SDL3_net. SDL_INIT_GAMEPAD is the only subsystem ever initialised here,
// so no SDL video/audio/event-loop piece can leak back in.
//
// Design mirrors the console backends' cooked/raw split:
//
//   * platformGamepadSnapshot()    -- deadzone+rescale cooked axes, the same
//     0.20 gate and linear rescale InputBackend_3DS/InputBackend_PS2 apply
//     (Ps2AnalogFilter), so MovementInputFromOptions, the direct pad camera
//     and GuiScreen's own +-0.20 menu threshold behave identically.
//   * platformRawGamepadSnapshot() -- unfiltered, for GuiDeadzoneSettings
//     calibration and any future tuning UI.
//
// Axis convention matches the consoles: down-positive (stick up reads
// negative), which is also SDL's own gamepad convention and the
// raw-joystick contract MovementInputFromOptions negates into "forward".
//
// Polling, not events: every snapshot call pumps (SDL_PumpEvents feeds the
// hotplug watcher, SDL_UpdateJoysticks refreshes state) under one mutex,
// opens the first available gamepad, and re-opens on disconnect. Unknown
// controllers get SDL's fallback mapping, so any twin-stick USB pad works;
// exotic devices are best-effort. Rescans while padless are throttled to
// ~500 ms so an idle menu doesn't allocate a joystick list every frame.
//
// Buttons are polled separately by platformPollGamepad(), called once per game
// tick. Rather than teaching every screen about gamepads, that poller turns
// button edges into the same synthetic LWJGL key/mouse events the console
// backends produce: D-pad -> arrows, A -> Return/jump, B -> Escape/sneak, and
// so on. SDL's standard gamepad mapping means an Xbox Series X/S pad, an Xbox
// 360 pad and any PlayStation/Switch pad SDL recognises all share this map.

namespace
{
constexpr float kPcStickDeadzone = 0.20f;
constexpr std::chrono::milliseconds kPadlessRescanInterval(500);

// Trigger axes report 0..32767. A quarter pull is well clear of the resting
// noise SDL leaves on some Xbox-compatible pads without delaying a real pull.
constexpr int kTriggerPressThreshold = 8192;

// Synthetic-key auto-repeat (ticks, one poll per game tick): a held D-pad
// starts moving the menu selection after a short delay, then repeats quickly
// enough to feel like a console cursor. Hotbar scroll repeats on a shorter
// cadence because it is a wheel action.
constexpr int kMenuRepeatDelay = 8;
constexpr int kMenuRepeatRate = 3;
constexpr int kScrollRepeatDelay = 6;
constexpr int kScrollRepeatRate = 2;

float applyStickDeadzone(float value)
{
    if (value > -kPcStickDeadzone && value < kPcStickDeadzone)
        return 0.0f;
    const float sign = value < 0.0f ? -1.0f : 1.0f;
    float magnitude = (std::abs(value) - kPcStickDeadzone) / (1.0f - kPcStickDeadzone);
    if (magnitude < 0.0f)
        magnitude = 0.0f;
    if (magnitude > 1.0f)
        magnitude = 1.0f;
    return magnitude * sign;
}

float normalizeAxis(Sint16 value)
{
    float out = value >= 0 ? static_cast<float>(value) / 32767.0f
                           : static_cast<float>(value) / 32768.0f;
    if (out < -1.0f)
        out = -1.0f;
    if (out > 1.0f)
        out = 1.0f;
    return out;
}

std::mutex s_padMutex;
SDL_Gamepad *s_pad = nullptr;
bool s_gamepadInitTried = false;
bool s_gamepadInitOk = false;
// Set whenever pollGamepadLocked() closes a pad. Both the snapshot and the
// button poll can be the first caller to notice a disconnect, so the flag is
// consumed by platformPollGamepad() on its next run rather than at the close
// site.
bool s_padLost = false;
std::chrono::steady_clock::time_point s_lastPadlessScan{};

void ensureGamepadInitLocked()
{
    if (s_gamepadInitTried)
        return;
    s_gamepadInitTried = true;
    // GAMEPAD implies JOYSTICK (and EVENTS for hotplug); nothing else.
    if (!SDL_InitSubSystem(SDL_INIT_GAMEPAD))
    {
        MC_LOG_WARN("input", "PC gamepad disabled: SDL gamepad init failed: %s\n",
            SDL_GetError());
        return;
    }
    s_gamepadInitOk = true;
}

void pollGamepadLocked()
{
    SDL_PumpEvents();
    SDL_UpdateJoysticks();

    if (s_pad != nullptr && !SDL_GamepadConnected(s_pad))
    {
        SDL_CloseGamepad(s_pad);
        s_pad = nullptr;
        s_padLost = true;
    }
    if (s_pad != nullptr)
        return;

    // A fresh pad may take the disconnected one's slot in the same poll; the
    // next open is still gated by the rescan interval so hotplug churn cannot
    // turn into an allocation per frame.
    const auto now = std::chrono::steady_clock::now();
    if (now - s_lastPadlessScan < kPadlessRescanInterval)
        return;
    s_lastPadlessScan = now;

    int count = 0;
    SDL_JoystickID *ids = SDL_GetJoysticks(&count);
    if (ids == nullptr)
        return;
    for (int i = 0; i < count && s_pad == nullptr; ++i)
        s_pad = SDL_OpenGamepad(ids[i]);
    SDL_free(ids);
}

PlatformGamepadSnapshot readPadSnapshot(bool cooked)
{
    PlatformGamepadSnapshot out;
    std::lock_guard<std::mutex> guard(s_padMutex);
    ensureGamepadInitLocked();
    if (!s_gamepadInitOk)
        return out;
    pollGamepadLocked();
    if (s_pad == nullptr)
        return out;

    out.connected = true;
    const float lx = normalizeAxis(SDL_GetGamepadAxis(s_pad, SDL_GAMEPAD_AXIS_LEFTX));
    const float ly = normalizeAxis(SDL_GetGamepadAxis(s_pad, SDL_GAMEPAD_AXIS_LEFTY));
    const float rx = normalizeAxis(SDL_GetGamepadAxis(s_pad, SDL_GAMEPAD_AXIS_RIGHTX));
    const float ry = normalizeAxis(SDL_GetGamepadAxis(s_pad, SDL_GAMEPAD_AXIS_RIGHTY));
    if (cooked)
    {
        out.leftX = applyStickDeadzone(lx);
        out.leftY = applyStickDeadzone(ly);
        out.rightX = applyStickDeadzone(rx);
        out.rightY = applyStickDeadzone(ry);
    }
    else
    {
        out.leftX = lx;
        out.leftY = ly;
        out.rightX = rx;
        out.rightY = ry;
    }
    return out;
}

enum class PadActionKind : std::uint8_t
{
    None,
    Key,
    MouseButton,
    Wheel,
};

struct PadAction
{
    PadActionKind kind = PadActionKind::None;
    int code = 0;
    bool repeat = false;
    // Context the action was chosen in. A held button keeps its original
    // mapping until release, so a screen opening under a held D-pad cannot
    // leave an arrow key stuck or start scrolling the hotbar; repeats,
    // however, stop as soon as the context they belong to goes away.
    bool menuContext = false;
};

constexpr int kTrackedButtons = static_cast<int>(SDL_GAMEPAD_BUTTON_COUNT);
constexpr int kTrackedTriggers = 2;

PadAction keyAction(int key, bool repeat = false)
{
    PadAction action;
    action.kind = PadActionKind::Key;
    action.code = key;
    action.repeat = repeat;
    return action;
}

PadAction mouseAction(int button)
{
    PadAction action;
    action.kind = PadActionKind::MouseButton;
    action.code = button;
    return action;
}

PadAction wheelAction(int delta)
{
    PadAction action;
    action.kind = PadActionKind::Wheel;
    action.code = delta;
    action.repeat = true;
    return action;
}

PadAction menuActionForButton(int button)
{
    switch (button)
    {
    case SDL_GAMEPAD_BUTTON_SOUTH:          return keyAction(lwjgl::Keyboard::KEY_RETURN);
    case SDL_GAMEPAD_BUTTON_EAST:           return keyAction(lwjgl::Keyboard::KEY_ESCAPE);
    case SDL_GAMEPAD_BUTTON_BACK:           return keyAction(lwjgl::Keyboard::KEY_ESCAPE);
    case SDL_GAMEPAD_BUTTON_START:          return keyAction(lwjgl::Keyboard::KEY_ESCAPE);
    case SDL_GAMEPAD_BUTTON_DPAD_UP:        return keyAction(lwjgl::Keyboard::KEY_UP, true);
    case SDL_GAMEPAD_BUTTON_DPAD_DOWN:      return keyAction(lwjgl::Keyboard::KEY_DOWN, true);
    case SDL_GAMEPAD_BUTTON_DPAD_LEFT:      return keyAction(lwjgl::Keyboard::KEY_LEFT, true);
    case SDL_GAMEPAD_BUTTON_DPAD_RIGHT:     return keyAction(lwjgl::Keyboard::KEY_RIGHT, true);
    case SDL_GAMEPAD_BUTTON_LEFT_SHOULDER:  return keyAction(lwjgl::Keyboard::KEY_PRIOR, true);
    case SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER: return keyAction(lwjgl::Keyboard::KEY_NEXT, true);
    default:                                return PadAction();
    }
}

PadAction gameplayActionForButton(int button)
{
    switch (button)
    {
    // Xbox face buttons in SDL's positional names: SOUTH=A, EAST=B, WEST=X,
    // NORTH=Y. This is also what a PlayStation/Switch pad reports, so the same
    // layout works regardless of the labels printed on the pad.
    case SDL_GAMEPAD_BUTTON_SOUTH:          return keyAction(lwjgl::Keyboard::KEY_SPACE); // jump
    case SDL_GAMEPAD_BUTTON_EAST:           return keyAction(lwjgl::Keyboard::KEY_LSHIFT); // sneak
    case SDL_GAMEPAD_BUTTON_WEST:           return keyAction(lwjgl::Keyboard::KEY_E); // inventory
    case SDL_GAMEPAD_BUTTON_NORTH:          return keyAction(lwjgl::Keyboard::KEY_Q); // drop
    case SDL_GAMEPAD_BUTTON_BACK:           return keyAction(lwjgl::Keyboard::KEY_TAB); // player list
    case SDL_GAMEPAD_BUTTON_START:          return keyAction(lwjgl::Keyboard::KEY_ESCAPE); // pause
    case SDL_GAMEPAD_BUTTON_RIGHT_STICK:    return keyAction(lwjgl::Keyboard::KEY_F5); // perspective
    // LB/RB and D-pad left/right step the hotbar. Mouse wheel delta is
    // inverted later by InventoryPlayer::changeCurrentItem, so +1 is the
    // previous slot and -1 the next one.
    case SDL_GAMEPAD_BUTTON_LEFT_SHOULDER:  return wheelAction(1);
    case SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER: return wheelAction(-1);
    case SDL_GAMEPAD_BUTTON_DPAD_LEFT:      return wheelAction(1);
    case SDL_GAMEPAD_BUTTON_DPAD_RIGHT:     return wheelAction(-1);
    default:                                return PadAction();
    }
}

PadAction menuActionForTrigger(int trigger)
{
    return keyAction(trigger == 0 ? lwjgl::Keyboard::KEY_PRIOR : lwjgl::Keyboard::KEY_NEXT, true);
}

PadAction gameplayActionForTrigger(int trigger)
{
    // RT (index 1) attacks with the left mouse button, LT (index 0) uses or
    // places with the right one, matching the console editions. Triggers only
    // act in game; in a menu they page tabs cleanly.
    return mouseAction(trigger == 1 ? 0 : 1);
}

std::uint32_t textBitsForTrigger(int trigger)
{
    return trigger == 0 ? PLATFORM_TEXT_PREV_PAGE : PLATFORM_TEXT_NEXT_PAGE;
}

// Raw menu mapping for the shared GUI helpers (ContainerSlotNavigator and the
// console-style GUIs). This is deliberately independent of the synthetic
// key/mouse events above: a container reads slot navigation from these bits so
// the D-pad moves the highlighted slot exactly once, instead of also driving
// Java UI keyboard navigation through the synthesized arrow keys.
std::uint32_t textBitsForButton(int button)
{
    switch (button)
    {
    case SDL_GAMEPAD_BUTTON_SOUTH:          return PLATFORM_TEXT_TYPE;       // A
    case SDL_GAMEPAD_BUTTON_EAST:           return PLATFORM_TEXT_CLOSE;      // B
    case SDL_GAMEPAD_BUTTON_WEST:           return PLATFORM_TEXT_BACK;       // X
    case SDL_GAMEPAD_BUTTON_NORTH:          return PLATFORM_TEXT_SHIFT;      // Y
    case SDL_GAMEPAD_BUTTON_BACK:           return PLATFORM_TEXT_CLOSE;
    case SDL_GAMEPAD_BUTTON_START:          return PLATFORM_TEXT_ENTER;
    case SDL_GAMEPAD_BUTTON_DPAD_UP:        return PLATFORM_TEXT_UP;
    case SDL_GAMEPAD_BUTTON_DPAD_DOWN:      return PLATFORM_TEXT_DOWN;
    case SDL_GAMEPAD_BUTTON_DPAD_LEFT:      return PLATFORM_TEXT_LEFT;
    case SDL_GAMEPAD_BUTTON_DPAD_RIGHT:     return PLATFORM_TEXT_RIGHT;
    case SDL_GAMEPAD_BUTTON_LEFT_SHOULDER:  return PLATFORM_TEXT_PREV_PAGE;
    case SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER: return PLATFORM_TEXT_NEXT_PAGE;
    default:                                return 0;
    }
}

bool isScrollAction(const PadAction &action)
{
    return action.kind == PadActionKind::Wheel;
}

int repeatDelayFor(const PadAction &action)
{
    return isScrollAction(action) ? kScrollRepeatDelay : kMenuRepeatDelay;
}

int repeatRateFor(const PadAction &action)
{
    return isScrollAction(action) ? kScrollRepeatRate : kMenuRepeatRate;
}

bool s_prevButton[kTrackedButtons] = {};
bool s_prevTrigger[kTrackedTriggers] = {};
PadAction s_heldButton[kTrackedButtons];
PadAction s_heldTrigger[kTrackedTriggers];
int s_buttonRepeat[kTrackedButtons] = {};
int s_triggerRepeat[kTrackedTriggers] = {};
bool s_hadPad = false;

// Raw menu bits for platformTextInputSnapshot(). Held is recomputed every
// poll; pressed is an edge accumulator that the snapshot consumes once, so a
// container sees each button press exactly once even if the GUI polls twice
// in a tick.
std::uint32_t s_textHeld = 0;
std::uint32_t s_textPressed = 0;

void emitPressLocked(const PadAction &action)
{
    switch (action.kind)
    {
    case PadActionKind::Key:
        lwjgl::Keyboard::detail::pushKey(action.code, true, false, 0);
        break;
    case PadActionKind::MouseButton:
        lwjgl::Mouse::detail::pushButton(action.code, true, 0, 0);
        break;
    case PadActionKind::Wheel:
        lwjgl::Mouse::detail::pushWheel(action.code, 0, 0);
        break;
    case PadActionKind::None:
        break;
    }
}

void emitReleaseLocked(const PadAction &action)
{
    switch (action.kind)
    {
    case PadActionKind::Key:
        lwjgl::Keyboard::detail::pushKey(action.code, false, false, 0);
        break;
    case PadActionKind::MouseButton:
        lwjgl::Mouse::detail::pushButton(action.code, false, 0, 0);
        break;
    case PadActionKind::Wheel:
    case PadActionKind::None:
        break;
    }
}

void clearTrackedStateLocked()
{
    s_textHeld = 0;
    s_textPressed = 0;
    for (int i = 0; i < kTrackedButtons; ++i)
    {
        s_prevButton[i] = false;
        s_heldButton[i] = PadAction();
        s_buttonRepeat[i] = 0;
    }
    for (int i = 0; i < kTrackedTriggers; ++i)
    {
        s_prevTrigger[i] = false;
        s_heldTrigger[i] = PadAction();
        s_triggerRepeat[i] = 0;
    }
}

void releaseAllBindingsLocked()
{
    for (int i = 0; i < kTrackedButtons; ++i)
        emitReleaseLocked(s_heldButton[i]);
    for (int i = 0; i < kTrackedTriggers; ++i)
        emitReleaseLocked(s_heldTrigger[i]);
    clearTrackedStateLocked();
}

void processEdgeLocked(bool down, bool wasDown, PadAction &held, int &repeatTicks,
                       const PadAction &target, bool menuContext)
{
    if (down && !wasDown)
    {
        held = target;
        held.menuContext = menuContext;
        repeatTicks = held.repeat ? repeatDelayFor(held) : 0;
        emitPressLocked(held);
        return;
    }

    if (!down && wasDown)
    {
        emitReleaseLocked(held);
        held = PadAction();
        repeatTicks = 0;
        return;
    }

    if (down && wasDown && held.kind != PadActionKind::None && held.repeat &&
        held.menuContext == menuContext)
    {
        if (repeatTicks > 0)
            --repeatTicks;
        if (repeatTicks == 0)
        {
            emitPressLocked(held);
            repeatTicks = repeatRateFor(held);
        }
    }
}
} // namespace

PlatformTextInputSnapshot platformTextInputSnapshot(int port)
{
    PlatformTextInputSnapshot out;
    if (port != 0)
        return out;

    std::lock_guard<std::mutex> guard(s_padMutex);
    out.connected = s_pad != nullptr && s_hadPad;
    out.held = s_textHeld;
    out.pressed = s_textPressed;
    // One consumer per tick: the container navigator is the only PC caller
    // today, and it must see each edge exactly once.
    s_textPressed = 0;
    return out;
}

PlatformGamepadSnapshot platformGamepadSnapshot(int port)
{
    if (port != 0)
        return {};
    return readPadSnapshot(true);
}

PlatformGamepadSnapshot platformRawGamepadSnapshot(int port)
{
    if (port != 0)
        return {};
    return readPadSnapshot(false);
}

void platformPollGamepad(bool menuContext)
{
    std::lock_guard<std::mutex> guard(s_padMutex);
    ensureGamepadInitLocked();
    if (!s_gamepadInitOk)
        return;

    pollGamepadLocked();
    // Both this poller and the axis snapshot call pollGamepadLocked(), so a
    // disconnect may have been spotted between ticks by either one. Consume
    // the shared flag before touching the (possibly already replaced) pad.
    const bool padLost = s_padLost;
    s_padLost = false;
    if (padLost && s_hadPad)
    {
        // The pad that owned these synthetic events went away (possibly with a
        // different one taking its slot in the same poll): release everything
        // before the new pad's state is read, then start its edges from "up".
        releaseAllBindingsLocked();
        s_hadPad = false;
    }

    if (s_pad == nullptr)
    {
        if (s_hadPad)
            releaseAllBindingsLocked();
        s_hadPad = false;
        return;
    }

    // On a fresh connection (or the first poll) adopt the pad's current state
    // without emitting edges: a button already held during the handshake must
    // not fire a phantom jump/menu action. Its later release is a no-op.
    const bool freshPad = !s_hadPad;
    if (freshPad)
    {
        clearTrackedStateLocked();
        s_hadPad = true;
    }

    s_textHeld = 0;
    s_textPressed = 0;
    for (int i = 0; i < kTrackedButtons; ++i)
    {
        const bool down = SDL_GetGamepadButton(
            s_pad, static_cast<SDL_GamepadButton>(i)) != 0;
        const std::uint32_t textBits = down ? textBitsForButton(i) : 0;
        s_textHeld |= textBits;
        if (!freshPad && down && !s_prevButton[i])
            s_textPressed |= textBits;
        if (!freshPad)
        {
            const PadAction target = menuContext ? menuActionForButton(i)
                                                 : gameplayActionForButton(i);
            processEdgeLocked(down, s_prevButton[i], s_heldButton[i],
                              s_buttonRepeat[i], target, menuContext);
        }
        s_prevButton[i] = down;
    }

    const int triggerAxes[kTrackedTriggers] = {
        SDL_GAMEPAD_AXIS_LEFT_TRIGGER,
        SDL_GAMEPAD_AXIS_RIGHT_TRIGGER,
    };
    for (int i = 0; i < kTrackedTriggers; ++i)
    {
        const bool down = SDL_GetGamepadAxis(
            s_pad, static_cast<SDL_GamepadAxis>(triggerAxes[i])) >= kTriggerPressThreshold;
        if (menuContext)
        {
            const std::uint32_t textBits = down ? textBitsForTrigger(i) : 0;
            s_textHeld |= textBits;
            if (!freshPad && down && !s_prevTrigger[i])
                s_textPressed |= textBits;
        }
        if (!freshPad)
        {
            const PadAction target = down
                ? (menuContext ? menuActionForTrigger(i) : gameplayActionForTrigger(i))
                : PadAction();
            processEdgeLocked(down, s_prevTrigger[i], s_heldTrigger[i],
                              s_triggerRepeat[i], target, menuContext);
        }
        s_prevTrigger[i] = down;
    }
}

int platformMenuPad()
{
    return 0;
}

bool platformMenuPointerActive()
{
    return true;
}

bool platformMenuCursorVisible()
{
    return false;
}

void platformSetMenuCursor(int x, int y)
{
    // The GUI helpers work in top-left framebuffer pixels; LWJGL mouse
    // coordinates are bottom-left, so flip Y before handing it to the mouse
    // layer (which converts the framebuffer point back to window coordinates
    // for HiDPI displays).
    lwjgl::Mouse::setCursorPosition(x, lwjgl::Display::getHeight() - y - 1);
}

const PlatformKeyboardHints& platformKeyboardHints()
{
    static const PlatformKeyboardHints hints;
    return hints;
}

const char* platformInputDebugLine()
{
    return "";
}
