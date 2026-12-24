#pragma once
#ifdef PS2_PLATFORM

// Native USB keyboard and mouse for the PS2 port: the ps2kbd and ps2mouse
// drivers, spoken to through the EE-side libkbd/libmouse clients. The USB
// stack itself (usbd.irx) is only brought up when those drivers fail to load
// without it, so a console that already runs it -- any USB boot, where the
// launcher loaded it for mass: -- keeps its live stack untouched, while a
// disc/HDD boot gets it from data/irx on demand.
//
// Both devices are strictly additive to the pad path. The keyboard injects
// ordinary lwjgl key/char events -- the same queue the pad's synthetic keys and
// the on-screen keyboard feed -- while the keys the Controls screen has bound
// (WASD, Space, Shift, E, Q, C) are sent as the action they drive, so keyboard
// play follows the pad's bindings, and T asks for the chat (consumed by
// Minecraft::runTick, like the pad's SELECT + START). The mouse drives exactly
// the two paths the right stick already drives: the Ps2Pointer menu cursor
// while a screen is open, and lwjgl::Mouse motion deltas (the camera, read by
// EntityRenderer) while playing. There is never more than one cursor or one
// camera delta stream, so nothing has to arbitrate between the devices; the
// newest movement simply wins.
//
// The pad-driven screens (legacy UI: main menu, pause, options...) ignore both
// key events and the pointer and read latched pad presses instead, so there
// both devices become a virtual pad -- keyboard arrows/WASD move, Enter or
// Space confirms, Esc goes back, Page Up/Down change pages, and the mouse
// wheel scrolls, its left button confirms and its right one goes back -- using
// the same latch the stick feeds. Text fields and Controls rebinds keep the
// devices fully theirs.
//
// Every failure mode degrades silently into "pad only": missing IRX files, a
// failed RPC bind, or no device plugged in at all.
namespace Ps2UsbInput
{
    // Off the boot-critical path: spawns a low-priority EE thread that loads
    // the IRX modules and binds the two RPC clients. Call once, from
    // Ps2Input::initialize().
    void initialize();

    // Per frame, from Ps2Input::poll. inMenu is true while a GUI screen is
    // open and specializedMenuNavigation for the screens that read latched pad
    // presses (see above). Those screens normally turn both devices into a
    // virtual pad; once the USB mouse takes ownership the mapper switches them
    // to the pointer path until a pad press or nav key hands them back. Never
    // blocks on the devices and is a no-op until the init thread has finished.
    void poll(bool inMenu, bool specializedMenuNavigation);

    // Menu input ownership. The PS2 front end starts in pad mode; moving or
    // clicking the USB mouse hands the menu to the pointer, and any real pad
    // button press hands it back. This is the same last-device-wins rule the
    // Wii uses, exposed so the mapper and GuiScreen can agree on one owner for
    // the whole frame. Returns false when no mouse was detected at boot.
    bool menuPointerActive();
    void notifyMenuPointerActivity();
    void notifyMenuPadActivity();

    // True while a real key press arrived within the last `windowMs`
    // milliseconds. VirtualKeyboard uses it to let a physical keyboard own the
    // focused field without the on-screen panel covering the screen.
    bool keyboardTypedWithin(int windowMs);

    // Boot prompts (the save-location and format screens shown before the game
    // loop): the keyboard and mouse act as a virtual pad there too -- arrows,
    // A/D and the wheel choose, Enter/Space and the left click confirm, Esc
    // cancels, Tab toggles the language. Returns the PS2_PAD_* buttons pressed
    // since the last call. Only reports devices the init thread already
    // brought up: it never loads or binds the drivers itself, so it cannot
    // race the init thread or the asset resolution. Nothing is sent to the
    // game's key or mouse queues.
    unsigned short pollBootButtons();
}

#endif // PS2_PLATFORM
