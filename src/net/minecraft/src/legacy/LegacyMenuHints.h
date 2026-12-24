#pragma once

#include "java/Type.h"

class Minecraft;

// Legacy keeps its prompts on a single row along the bottom edge. The menus and
// the in-game HUD share these so both sit on the same line.
constexpr int_t LEGACY_HINT_MARGIN = 8;
constexpr int_t LEGACY_HINT_GAP = 6;

inline int_t legacyHintRowY(int_t screenHeight, bool splitScreen = false)
{
    // One height for every hint row in the game: the skin menu's footer line
    // (997/1080 of the screen, minus 4), so menus, inventory, crafting, the
    // title and the in-game HUD prompts all sit exactly level.
    return splitScreen ? (screenHeight - 12) : (screenHeight * 997 / 1080 - 4);
}

void drawLegacyMenuHints(Minecraft *mc, int_t screenWidth, int_t screenHeight, bool showBack);
