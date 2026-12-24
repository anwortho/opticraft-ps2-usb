#pragma once

#include <string>

bool legacyUiDefaultEnabled();
const char *legacyUiTitleResourcePath();
// Alternate title shown when the "Original Logo" option is enabled: the
// Minecraft PlayStation 2 Edition logo instead of the OptiCraft Heritage title.
const char *legacyUiOriginalTitleResourcePath();
std::string legacyUiOptionLabel(bool enabled);
