#pragma once

#include "java/Type.h"
#include <string>

// Draws one of the 8x8 procedural pixel-art mod icons at (x, y), scaled to
// `size` GUI units, with the same 1 px dark frame the Mods & Textures screen
// uses in the reference build. Unknown ids fall back to a neutral package icon.
void drawModIcon(const std::string &modId, int_t x, int_t y, int_t size);
