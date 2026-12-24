#ifdef PS2_PLATFORM

#include "ps2/input/Ps2Input.h"
#include "ps2/input/Ps2PadRuntime.h"
#include "ps2/input/Ps2InputMapper.h"
#include "ps2/input/Ps2Pointer.h"
#include "ps2/input/Ps2UsbInput.h"

namespace Ps2Input {
void initialize()
{
    Ps2PadRuntime::initialize();
    // USB keyboard/mouse come up on their own thread: the pad path never waits
    // for them (see Ps2UsbInput).
    Ps2UsbInput::initialize();
}
bool waitUntilReady() { return Ps2PadRuntime::waitUntilReady(); }
void poll(bool inMenu, bool specializedMenuNavigation)
{
    Ps2PadRuntime::poll();
    // Feed the USB devices before the mapper so their events, the menu cursor
    // and the virtual-pad latches land in the same frame as the pad's.
    Ps2UsbInput::poll(inMenu, specializedMenuNavigation);
    Ps2InputMapper::update(inMenu, specializedMenuNavigation);
}
void setMenuCursor(int x, int y) { Ps2Pointer::setPosition(x, y); }
}

#endif
