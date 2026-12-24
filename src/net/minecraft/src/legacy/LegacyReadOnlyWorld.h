#pragma once

#include <string>

class Minecraft;

// Opens a Minecraft save in place, without copying it into the active save
// storage and without writing to it. The save format is built read-only, so
// the session lock, level.dat, region files and map storage are all skipped on
// the write side.
//
// This is the console path for worlds that live on a USB drive or memory card:
// a 1.2.5 Anvil world can be played where it already is, even when the active
// save target is a different device. Only 19133 (Anvil, 1.2.5) saves are
// accepted; converting an older save would require writing to the source.
namespace LegacyReadOnlyWorld
{
    // Validates `worldPath` (a directory that contains level.dat) and starts
    // the world. Returns false and fills `outError` when the folder is not a
    // readable 1.2.5 save. On success the current menu screen has been left and
    // gameplay owns the display.
    bool play(Minecraft *mc, const std::string &worldPath, std::string &outError);

    // Checks the same conditions without changing screens. Used by pickers to
    // explain why a folder cannot be opened before they act on it.
    bool isPlayable(const std::string &worldPath, std::string &outWorldName,
                    std::string &outError);
}
