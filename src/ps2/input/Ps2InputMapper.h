#pragma once
#ifdef PS2_PLATFORM
namespace Ps2InputMapper
{
    void update(bool inMenu, bool specializedMenuNavigation);

    // Chat open request: the pad's SELECT + START combo and the USB
    // keyboard's T key set it, and Minecraft::runTick consumes it once a tick
    // (always consumed, so a request made outside a multiplayer world or
    // while a screen is open does not linger).
    void requestChat();
    bool consumeChatRequest();

    // Hidden game-mode toggle request: SELECT+TRIANGLE and L1+R1 set it,
    // and Minecraft::runTick consumes it once a tick (always consumed).
    // Deliberately NOT synthesized as F3 key events: a real F3 press edge
    // would open the debug screen (Legacy) or toggle the overlay off.
    void requestDebugModeToggle();
    bool consumeDebugModeToggleRequest();
}
#endif
