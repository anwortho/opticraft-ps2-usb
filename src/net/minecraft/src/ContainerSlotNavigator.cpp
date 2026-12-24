#include "ContainerSlotNavigator.h"

#if defined(PS2_PLATFORM) || defined(WII_PLATFORM) || defined(CTR_PLATFORM) || defined(PSP_PLATFORM) || PLATFORM_PSP || PLATFORM_PC

#include <algorithm>
#include <cmath>
#include "legacy/LegacyInterfaceSettings.h"

#include "Container.h"
#include "GuiContainer.h"
#include "Slot.h"
#include "Minecraft.h"
#include "SoundManager.h"
#include "pc/lwjgl/Keyboard.h"
#include "platform/ConsoleInputClock.h"
#include "platform/Input.h"
#ifdef WII_PLATFORM
#include "wii/input/WiiContainerStick.h"
#endif

namespace
{
const int_t SLOT_CENTER = 8;
const int_t PERPENDICULAR_WEIGHT = 4;
const int REPEAT_DELAY_MS = 250;
const int REPEAT_INTERVAL_MS = 90;

// Stick cursor. Speed is in GUI units (a slot is 18) per second at full tilt.
const float STICK_SPEED = 300.0f;
const float STICK_DEADZONE = 0.15f;
const int FLICK_MS = 170;          // shorter than this is "move one slot"
const float SNAP_REACH = 13.0f;    // how far from a slot centre still snaps

int_t absInt(int_t value)
{
    return value < 0 ? -value : value;
}
}

ContainerSlotNavigator& ContainerSlotNavigator::instance(int padPort)
{
    static ContainerSlotNavigator s_navigators[2];
    if (padPort < 0)
        padPort = platformMenuPad();
    if (padPort < 0 || padPort >= 2)
        padPort = 0;
    s_navigators[padPort].m_padPort = padPort;
    return s_navigators[padPort];
}

void ContainerSlotNavigator::notifyOpen(GuiContainer *guiContainer, const Layout &guiLayout)
{
    if (guiContainer == nullptr)
        return;

    platformSetContainerNavigationActive(true);
    if (screen != guiContainer)
    {
        screen = guiContainer;
        selected = nullptr;
        pointerSlot = nullptr;
        controllerActive = false;
        pendingPrimary = false;
        pendingSecondary = false;
        pendingShiftMove = false;
        pendingPointerShift = false;
        freeCursor = false;
        stickHeld = false;
        nextRepeatMs = consoleInputNowMs() + REPEAT_DELAY_MS;
    }
    layout = guiLayout;
    repairSelection();
}

void ContainerSlotNavigator::notifyClosed(const GuiContainer *guiContainer)
{
    if (screen != guiContainer)
        return;

    screen = nullptr;
    selected = nullptr;
    pointerSlot = nullptr;
    controllerActive = false;
    ignorePointerMotionOnce = false;
    freeCursor = false;
    stickHeld = false;
    pendingPrimary = false;
    pendingSecondary = false;
    pendingShiftMove = false;
    pendingPointerShift = false;
    nextRepeatMs = 0;
    if (!instance(0).isActive() && !instance(1).isActive())
        platformSetContainerNavigationActive(false);
}

void ContainerSlotNavigator::repairSelection()
{
    if (screen == nullptr || screen->inventorySlots == nullptr)
    {
        selected = nullptr;
        return;
    }

    const std::vector<Slot *> &slots = screen->inventorySlots->slots;
    if (slots.empty())
    {
        selected = nullptr;
        return;
    }

    if (selected != nullptr && std::find(slots.begin(), slots.end(), selected) != slots.end())
        return;

    selected = nullptr;
    for (Slot *slot : slots)
    {
        if (slot != nullptr && screen->isSlotNavigable(slot))
        {
            selected = slot;
            break;
        }
    }
}

void ContainerSlotNavigator::clearControllerSelection()
{
    controllerActive = false;
    freeCursor = false;
    stickHeld = false;
    pendingPrimary = false;
    pendingSecondary = false;
    pendingShiftMove = false;
    pendingPointerShift = false;
}

void ContainerSlotNavigator::notePointerActivity()
{
    // The motion event produced by moveMenuCursorToSelection() is not the
    // player reaching for the pointer.
    if (ignorePointerMotionOnce)
    {
        ignorePointerMotionOnce = false;
        return;
    }
    if (screen != nullptr && screen->suppressesPlatformPointerInput())
        return;
    clearControllerSelection();
}

void ContainerSlotNavigator::moveMenuCursorToSelection()
{
    // Keep the hidden platform pointer on the D-pad slot too. GameCube and
    // Classic can then hand control to the stick without the cursor jumping
    // back to its previous position.
    if (selected == nullptr || layout.screenWidth <= 0 || layout.screenHeight <= 0)
        return;

    const int_t guiX = layout.guiLeft + selected->xDisplayPosition + SLOT_CENTER;
    const int_t guiY = layout.guiTop + selected->yDisplayPosition + SLOT_CENTER;
    ignorePointerMotionOnce = platformMenuPointerActive();
    if (m_padPort == 0)
    {
        platformSetMenuCursor(guiX * layout.displayWidth / layout.screenWidth,
                              guiY * layout.displayHeight / layout.screenHeight);
    }
    Minecraft *mc = Minecraft::getMinecraft();
    if (mc != nullptr)
    {
        mc->setPlayerCursor(m_padPort, static_cast<float>(guiX), static_cast<float>(guiY));
    }
}

void ContainerSlotNavigator::notePointerSlot(Slot *slot)
{
    pointerSlot = slot;
}

void ContainerSlotNavigator::activateControllerSelection()
{
    repairSelection();
    // Taking over from the pointer starts at the slot it is hovering rather
    // than at the first slot of the screen (or wherever the D-pad last was).
    if (!controllerActive && pointerSlot != nullptr)
        selected = pointerSlot;
    controllerActive = selected != nullptr;
}

bool ContainerSlotNavigator::consumePrimaryClick()
{
    const bool value = pendingPrimary;
    pendingPrimary = false;
    return value;
}

bool ContainerSlotNavigator::consumeSecondaryClick()
{
    const bool value = pendingSecondary;
    pendingSecondary = false;
    return value;
}

bool ContainerSlotNavigator::consumePointerShiftMove()
{
    const bool value = pendingPointerShift;
    pendingPointerShift = false;
    return value;
}

bool ContainerSlotNavigator::consumeShiftMoveClick()
{
    const bool value = pendingShiftMove;
    pendingShiftMove = false;
    return value;
}

Slot *ContainerSlotNavigator::pickSlot(int_t originX, int_t originY, int_t dirX, int_t dirY) const
{
    if (screen == nullptr || screen->inventorySlots == nullptr)
        return nullptr;

    const std::vector<Slot *> &slots = screen->inventorySlots->slots;
    Slot *forward = nullptr;
    int_t forwardScore = 0;
    Slot *wrapped = nullptr;
    int_t wrappedScore = 0;

    for (Slot *slot : slots)
    {
        if (slot == nullptr || slot == selected || !screen->isSlotNavigable(slot))
            continue;

        const int_t x = layout.guiLeft + slot->xDisplayPosition + SLOT_CENTER;
        const int_t y = layout.guiTop + slot->yDisplayPosition + SLOT_CENTER;
        const int_t along = (x - originX) * dirX + (y - originY) * dirY;
        const int_t perpendicular = dirX != 0 ? absInt(y - originY) : absInt(x - originX);

        if (along > 0)
        {
            const int_t score = along + perpendicular * PERPENDICULAR_WEIGHT;
            if (forward == nullptr || score < forwardScore)
            {
                forward = slot;
                forwardScore = score;
            }
        }
        else
        {
            const int_t score = (x * dirX + y * dirY) + perpendicular * PERPENDICULAR_WEIGHT;
            if (wrapped == nullptr || score < wrappedScore)
            {
                wrapped = slot;
                wrappedScore = score;
            }
        }
    }

    return forward != nullptr ? forward : wrapped;
}

Slot *ContainerSlotNavigator::slotNear(float x, float y, float reach) const
{
    Slot *best = nullptr;
    float bestDistance = reach;
    for (Slot *slot : screen->inventorySlots->slots)
    {
        if (slot == nullptr || !screen->isSlotNavigable(slot))
            continue;
        const float dx = std::fabs(x - static_cast<float>(layout.guiLeft + slot->xDisplayPosition + SLOT_CENTER));
        const float dy = std::fabs(y - static_cast<float>(layout.guiTop + slot->yDisplayPosition + SLOT_CENTER));
        const float distance = std::max(dx, dy);
        if (distance <= bestDistance)
        {
            best = slot;
            bestDistance = distance;
        }
    }
    return best;
}

void ContainerSlotNavigator::stepSelection(int_t dirX, int_t dirY)
{
    if (selected == nullptr)
        return;
    const int_t originX = layout.guiLeft + selected->xDisplayPosition + SLOT_CENTER;
    const int_t originY = layout.guiTop + selected->yDisplayPosition + SLOT_CENTER;
    Slot *target = screen->getControllerNavigationTarget(selected, dirX, dirY);
    if (target == nullptr)
        target = pickSlot(originX, originY, dirX, dirY);
    if (target != nullptr)
        selected = target;
    moveMenuCursorToSelection();
}

void ContainerSlotNavigator::updateStick()
{
#ifdef WII_PLATFORM
    if (m_padPort != 0)
        return;

    const float x = WiiContainerStick::x;
    const float y = WiiContainerStick::y;
    const float tilt = std::min(1.0f, std::sqrt(x * x + y * y));
    const int now = consoleInputNowMs();

    if (tilt > STICK_DEADZONE)
    {
        const int_t dirX = std::fabs(x) >= std::fabs(y) ? (x > 0.0f ? 1 : -1) : 0;
        const int_t dirY = dirX != 0 ? 0 : (y > 0.0f ? -1 : 1);

        // Screens with no free cursor (villager trading) just step.
        if (screen->suppressesPlatformPointerInput())
        {
            if (!stickHeld || now >= nextRepeatMs)
            {
                nextRepeatMs = now + (stickHeld ? REPEAT_INTERVAL_MS : REPEAT_DELAY_MS);
                stickHeld = true;
                activateControllerSelection();
                stepSelection(dirX, dirY);
            }
            return;
        }

        if (!stickHeld)
        {
            stickHeld = true;
            stickStartMs = now;
            stickLastMs = now - 16;
            if (!freeCursor)
            {
                activateControllerSelection();
                if (selected == nullptr)
                    return;
                freeX = static_cast<float>(layout.guiLeft + selected->xDisplayPosition + SLOT_CENTER);
                freeY = static_cast<float>(layout.guiTop + selected->yDisplayPosition + SLOT_CENTER);
            }
            stickStartSlot = slotNear(freeX, freeY, SNAP_REACH);
            freeCursor = true;
        }
        flickX = dirX;
        flickY = dirY;

        const float seconds = static_cast<float>(std::min(250, std::max(0, now - stickLastMs))) / 1000.0f;
        stickLastMs = now;
        // Gentle near the centre for fine control, fast at full tilt. The time step
        // is capped at a quarter second, not 50 ms: at the Wii's menu frame rates a
        // 50 ms cap made the cursor crawl no matter the sensitivity.
        // Interface Sensitivity; a floor so 0% still moves.
        const float sensitivity = std::max(0.25f, LegacyInterfaceSettings::sensitivity / 100.0f);
        const float speed = STICK_SPEED * sensitivity * (0.35f + 0.65f * tilt);
        freeX = std::max(0.0f, std::min(static_cast<float>(layout.screenWidth - 1), freeX + x * speed * seconds));
        freeY = std::max(0.0f, std::min(static_cast<float>(layout.screenHeight - 1), freeY - y * speed * seconds));
        return;
    }

    if (!stickHeld)
        return;
    stickHeld = false;
    if (!freeCursor)
        return;

    // Let go: a flick moves one slot, otherwise settle into the slot underneath.
    // Away from every slot the cursor stays put, so items can be thrown out.
    if (stickStartSlot != nullptr && now - stickStartMs < FLICK_MS)
    {
        selected = stickStartSlot;
        freeCursor = false;
        controllerActive = true;
        stepSelection(flickX, flickY);
        return;
    }
    Slot *under = slotNear(freeX, freeY, SNAP_REACH);
    if (under != nullptr)
    {
        selected = under;
        freeCursor = false;
        controllerActive = true;
        moveMenuCursorToSelection();
    }
#endif
}

void ContainerSlotNavigator::tick()
{
    if (!isActive() || screen == nullptr || screen->inventorySlots == nullptr || screen->inventorySlots->slots.empty())
        return;

    tickWithInput(platformTextInputSnapshot(m_padPort));
}

void ContainerSlotNavigator::tickWithInput(const PlatformTextInputSnapshot &pad)
{
    if (!isActive() || screen->inventorySlots == nullptr || screen->inventorySlots->slots.empty())
        return;

    repairSelection();
#ifdef WII_PLATFORM
    // Wii exposes pointer ownership explicitly. When a GameCube/Classic left
    // stick takes over, drop the D-pad highlight before consuming A/B so the
    // same frame is routed to the slot under the cursor. PS2 reports its menu
    // pointer as always active, so this handoff is intentionally Wii-only.
    // Screens that hide the pointer (the villager trade screen) never hand over to it.
    if (platformMenuPointerActive() && !(screen != nullptr && screen->suppressesPlatformPointerInput()))
        clearControllerSelection();
#endif

    if (!pad.connected)
        return;

    if (!(Minecraft::getMinecraft() != nullptr && Minecraft::getMinecraft()->isSplitScreenActive()))
        updateStick();

    Minecraft *mc = Minecraft::getMinecraft();
    const bool splitScreen = (mc != nullptr && mc->isSplitScreenActive());

    const unsigned int keyLeft = PLATFORM_TEXT_LEFT;
    const unsigned int keyRight = PLATFORM_TEXT_RIGHT;
    const unsigned int keyUp = PLATFORM_TEXT_UP;
    const unsigned int keyDown = PLATFORM_TEXT_DOWN;

    // In splitscreen, clicks are processed directly in handleSplitscreenPlayerInput()
    // rather than deferred to drawScreen().
    if (!splitScreen)
    {
        const bool pointerOwnsClick = platformMenuPointerActive() && !controllerActive &&
            !(screen != nullptr && screen->suppressesPlatformPointerInput());
        if (!pointerOwnsClick && (pad.pressed & PLATFORM_TEXT_TYPE) != 0)
        {
            if (!freeCursor)
                activateControllerSelection();
            if (freeCursor || controllerSelectionActive())
                pendingPrimary = true;
        }
#ifdef WII_PLATFORM
        // B backs out of the container, like every other screen on the Wii.
        // The secondary click (half stack / place one) moved to the pad's
        // CLOSE bit: Wiimote 1, Classic X, GameCube Y.
        if ((pad.pressed & PLATFORM_TEXT_BACK) != 0)
        {
            if (mc != nullptr && mc->sndManager != nullptr)
                mc->sndManager->playSoundFX("random.back", 1.0f, 1.0f);
            // Same path as Start: an Escape key event that the screen turns
            // into closeScreen() (which also tells a chest's server).
            lwjgl::Keyboard::detail::pushKey(lwjgl::Keyboard::KEY_ESCAPE, true);
            lwjgl::Keyboard::detail::pushKey(lwjgl::Keyboard::KEY_ESCAPE, false);
            return;
        }
        if (!pointerOwnsClick && (pad.pressed & PLATFORM_TEXT_TAKE_HALF) != 0)
        {
            if (!freeCursor)
                activateControllerSelection();
            if (freeCursor || controllerSelectionActive())
                pendingSecondary = true;
        }
#else
        if (!pointerOwnsClick && (pad.pressed & PLATFORM_TEXT_BACK) != 0)
        {
            activateControllerSelection();
            if (controllerSelectionActive())
                pendingSecondary = true;
        }
#endif
        // Quick-move rides the pad's SHIFT bit; screens that never map one
        // simply never set this.
#ifdef WII_PLATFORM
        const unsigned int quickMoveBit = PLATFORM_TEXT_QUICK_MOVE;   // remappable on Wii
#else
        const unsigned int quickMoveBit = PLATFORM_TEXT_SHIFT;
#endif
        // Pointing at a slot (mouse, PS2 stick cursor, or before D-pad): quick-move
        // the hovered slot directly instead of dropping the button press.
        if (pointerOwnsClick && (pad.pressed & quickMoveBit) != 0)
            pendingPointerShift = true;
        if (!pointerOwnsClick && (pad.pressed & quickMoveBit) != 0)
        {
            if (!freeCursor)
                activateControllerSelection();
            if (freeCursor || controllerSelectionActive())
                pendingShiftMove = true;
        }
    }

    int_t dirX = 0;
    int_t dirY = 0;
    if (pad.pressed & keyLeft) dirX = -1;
    else if (pad.pressed & keyRight) dirX = 1;
    else if (pad.pressed & keyUp) dirY = -1;
    else if (pad.pressed & keyDown) dirY = 1;

    const int now = consoleInputNowMs();
    const unsigned int heldDpad = pad.held & (keyLeft | keyRight | keyUp | keyDown);
    if (dirX == 0 && dirY == 0 && heldDpad != 0 && now >= nextRepeatMs)
    {
        if (pad.held & keyLeft) dirX = -1;
        else if (pad.held & keyRight) dirX = 1;
        else if (pad.held & keyUp) dirY = -1;
        else if (pad.held & keyDown) dirY = 1;
        nextRepeatMs = now + REPEAT_INTERVAL_MS;
    }
    else if ((pad.pressed & heldDpad) != 0)
    {
        nextRepeatMs = now + REPEAT_DELAY_MS;
    }

    if (dirX == 0 && dirY == 0)
        return;

    if (freeCursor)
    {
        Slot *nearest = slotNear(freeX, freeY, 10000.0f);
        if (nearest != nullptr)
            selected = nearest;
        freeCursor = false;
        stickHeld = false;
        controllerActive = true;
    }
    activateControllerSelection();
    stepSelection(dirX, dirY);
}

#endif // PS2_PLATFORM || WII_PLATFORM
