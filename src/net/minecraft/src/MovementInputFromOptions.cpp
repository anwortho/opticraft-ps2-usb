#include "MovementInputFromOptions.h"
#include "platform/Log.h"

#include "GameSettings.h"
#include "KeyBinding.h"
#include "Minecraft.h"
#include "MathHelper.h"
#include "World.h"
#include "EntityPlayer.h"

#include "platform/Input.h"
#include "platform/PlatformConfig.h"
#include "platform/PlatformTuning.h"

#include "GuiScreen.h"

#ifdef PS2_PLATFORM
#include "ps2/input/Ps2PadState.h"
#endif

#include <cmath>

namespace
{
float clampMovement(float value)
{
    if (value < -1.0f) return -1.0f;
    if (value > 1.0f) return 1.0f;
    return value;
}

#ifdef WII_PLATFORM
#include <gccore.h>
#include <wiiuse/wpad.h>

// Reads the left-stick of the Nunchuk or Classic Controller attached to the
// second Wii Remote (WPAD_CHAN_1), mirroring WiiRemote::readJoystick().
static bool readWiiPad2Stick(u32 expType, const WPADData &wd, float &outX, float &outY)
{
    outX = 0.0f;
    outY = 0.0f;
    const joystick_t *js = nullptr;
    if (expType == WPAD_EXP_NUNCHUK)
        js = &wd.exp.nunchuk.js;
    else if (expType == WPAD_EXP_CLASSIC)
        js = &wd.exp.classic.ljs;
    if (js == nullptr)
        return false;

    const float magnitude = js->mag > 1.0f ? 1.0f : js->mag;
    if (magnitude > 0.0f && std::isfinite(magnitude) && std::isfinite(js->ang))
    {
        const float radians = js->ang * 0.017453292519943295f;
        outX = std::sin(radians) * magnitude;
        outY = std::cos(radians) * magnitude;
        return true;
    }

    const int centerX = js->center.x;
    const int centerY = js->center.y;
    if (centerX == 0 && centerY == 0)
        return false;

    const float rangeX = js->max.x > js->min.x ? (js->max.x - js->min.x) * 0.5f : 100.0f;
    const float rangeY = js->max.y > js->min.y ? (js->max.y - js->min.y) * 0.5f : 100.0f;

    outX = (static_cast<float>(js->pos.x) - static_cast<float>(centerX)) / rangeX;
    outY = (static_cast<float>(js->pos.y) - static_cast<float>(centerY)) / rangeY;

    if (outX > 1.0f) outX = 1.0f; else if (outX < -1.0f) outX = -1.0f;
    if (outY > 1.0f) outY = 1.0f; else if (outY < -1.0f) outY = -1.0f;
    return true;
}

static float applyStickDeadzone(float value, float deadzone)
{
    if (value > -deadzone && value < deadzone)
        return 0.0f;
    const float sign = value < 0.0f ? -1.0f : 1.0f;
    float output = sign * ((std::fabs(value) - deadzone) / (1.0f - deadzone));
    if (output > 1.0f) output = 1.0f;
    if (output < -1.0f) output = -1.0f;
    return output;
}
#endif // WII_PLATFORM
}

MovementInputFromOptions::MovementInputFromOptions(GameSettings *gamesettings, int port)
    : gameSettings(gamesettings), padPort(port), toggleSneakLatched(false), toggleSneakRawHeld(false)
{
}

void MovementInputFromOptions::checkKeyForMovementInput(int i, bool flag)
{
    if (padPort == 0)
        KeyBinding::setKeyBindState(i, flag);
}

void MovementInputFromOptions::resetKeyState()
{
    if (padPort == 0)
        KeyBinding::unPressAllKeys();
    toggleSneakLatched = false;
    toggleSneakRawHeld = false;
}

void MovementInputFromOptions::updatePlayerMoveState(EntityPlayer *entityplayer)
{
    moveStrafe = 0.0f;
    moveForward = 0.0f;

    Minecraft *minecraft = Minecraft::getMinecraft();

    if (padPort == 0)
    {
        if (minecraft != nullptr && minecraft->isPlayerScreenActive(0))
        {
            jump = false;
            sneak = false;
        }
        else
        {
            if (gameSettings->keyBindForward->pressed) moveForward++;
            if (gameSettings->keyBindBack->pressed) moveForward--;
            if (gameSettings->keyBindLeft->pressed) moveStrafe++;
            if (gameSettings->keyBindRight->pressed) moveStrafe--;
            jump = gameSettings->keyBindJump->pressed;
            sneak = gameSettings->keyBindSneak->pressed;
        }
    }
    else
    {
#ifdef PS2_PLATFORM
        const Ps2PadSnapshot &ps2Snap = ps2PadGetSnapshot(1);
        if (ps2Snap.connected && !(minecraft != nullptr && minecraft->isPlayerScreenActive(1)))
        {
            jump = (ps2Snap.held & PS2_PAD_CROSS) != 0;
            sneak = (ps2Snap.held & (PS2_PAD_L3 | PS2_PAD_R3)) != 0;
        }
        else
        {
            jump = false;
            sneak = false;
        }
#elif defined(WII_PLATFORM)
        {
            WPADData *wd2 = WPAD_Data(WPAD_CHAN_1);
            u32 expType = WPAD_EXP_NONE;
            bool connected = false;
            if (wd2 != nullptr)
            {
                if (WPAD_Probe(WPAD_CHAN_1, &expType) != WPAD_ERR_NONE)
                    expType = WPAD_EXP_NONE;
                if (expType == WPAD_EXP_NONE)
                    expType = (u32)wd2->exp.type;
                connected = (wd2->err == WPAD_ERR_NONE);
            }
            if (connected && !(minecraft != nullptr && minecraft->isPlayerScreenActive(1)))
            {
                float stickX = 0.0f, stickY = 0.0f;
                if (readWiiPad2Stick(expType, *wd2, stickX, stickY))
                {
                    // Match WiiRemote's proven convention for P1: stickY > 0
                    // moves forward, stickX > 0 moves right (positive strafe-left
                    // is Minecraft's left, hence the negation on X only).
                    moveStrafe += -stickX * 1.0f;
                    moveForward += stickY * 1.0f;
                    moveStrafe = clampMovement(moveStrafe);
                    moveForward = clampMovement(moveForward);
                }
                // Nunchuk C = jump, Nunchuk Z = sneak (bare Wii Remote has neither).
                jump = (wd2->btns_h & WPAD_NUNCHUK_BUTTON_C) != 0;
                sneak = (wd2->btns_h & WPAD_NUNCHUK_BUTTON_Z) != 0;
            }
            else
            {
                jump = false;
                sneak = false;
            }
        }
#else
        jump = false;
        sneak = false;
#endif
    }

    const bool rawSneak = sneak;
    if (gameSettings != nullptr && gameSettings->toggleShift)
    {
        // Rising edge of the raw sneak input (key press, R3 press, SELECT
        // hold) flips the latch; the latch outlives the press itself.
        if (rawSneak && !toggleSneakRawHeld)
            toggleSneakLatched = !toggleSneakLatched;
        toggleSneakRawHeld = rawSneak;
        sneak = toggleSneakLatched;
    }
    else
    {
        toggleSneakLatched = false;
        toggleSneakRawHeld = rawSneak;
    }

#if PLATFORM_DIRECT_ANALOG_MOVEMENT
    const PlatformGamepadSnapshot pad = platformGamepadSnapshot(padPort);
    bool gameplayInput = true;
    if (minecraft != nullptr && minecraft->isPlayerScreenActive(padPort))
    {
        gameplayInput = false;
    }
    else if (minecraft != nullptr && minecraft->currentScreen != nullptr)
    {
        if (minecraft->currentScreen->doesGuiPauseGame())
        {
            gameplayInput = false;
        }
        else
        {
            if (padPort == 0 && !minecraft->isScreenOwnedByPlayer2())
                gameplayInput = false;
            else if (padPort == 1 && minecraft->isScreenOwnedByPlayer2())
                gameplayInput = false;
        }
    }

    if (pad.connected && gameplayInput)
    {
        // PlatformGamepadSnapshot normalizes axes. Minecraft wants positive
        // forward and positive strafe-left, matching the W/A/S/D states.
        moveStrafe += -pad.leftX * PLATFORM_ANALOG_MOVE_SCALE;
        moveForward += -pad.leftY * PLATFORM_ANALOG_MOVE_SCALE;
        moveStrafe = clampMovement(moveStrafe);
        moveForward = clampMovement(moveForward);

#if MC_LOG_LEVEL >= 2
        if (pad.leftX != 0.0f || pad.leftY != 0.0f)
        {
            static int moveLogFrames = 0;
            if (++moveLogFrames >= 30)
            {
                moveLogFrames = 0;
                MC_LOG_DEBUG("input", "move input (pad %d) L=%.3f,%.3f -> strafe=%.3f forward=%.3f jump=%d sneak=%d\n",
                             padPort, pad.leftX, pad.leftY, moveStrafe, moveForward, jump ? 1 : 0, sneak ? 1 : 0);
            }
        }
#endif
    }
#endif

    if (sneak)
    {
        moveStrafe *= 0.29999999999999999;
        moveForward *= 0.29999999999999999;
    }
}
