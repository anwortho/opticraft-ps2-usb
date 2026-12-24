#pragma once

#include "java/Type.h"

inline int_t legacyHudBottomInset(bool splitScreen = false)
{
    // Wii / Legacy Console Edition: the hotbar sits 36 units above the
    // bottom edge of the 240-unit canvas (15% of the height), lifting the
    // status rows with it. Split screen keeps the tighter inset.
    return splitScreen ? 16 : 36;
}

inline int_t legacyHudTooltipStripHeight()
{
    return 34;
}

// FPS / coordinates overlay geometry (GuiIngame::renderFpsOverlay and
// renderCoordinatesOverlay). Shared with LegacyPlayerIndicator so the corner
// character can move below whichever of those overlays is currently visible.
#if defined(PS2_PLATFORM) || defined(WII_PLATFORM)
constexpr int_t legacyHudInfoSafeX = 12;
constexpr int_t legacyHudInfoSafeY = 12;
#else
constexpr int_t legacyHudInfoSafeX = 2;
constexpr int_t legacyHudInfoSafeY = 2;
#endif
constexpr int_t legacyHudInfoFontHeight = 9;
constexpr int_t legacyHudInfoPadX = 4;
constexpr int_t legacyHudInfoPadY = 2;
constexpr int_t legacyHudInfoBoxHeight = legacyHudInfoFontHeight + legacyHudInfoPadY * 2;
constexpr int_t legacyHudInfoRowStep = legacyHudInfoFontHeight + 3;

// Bottom edge (GUI units) of the active FPS/Position overlay cluster, or 0
// when neither is shown. Position drops one row when FPS is enabled too.
inline int_t legacyHudInfoOverlayBottom(bool showFps, bool showCoordinates)
{
    if (!showFps && !showCoordinates)
        return 0;
    const int_t startY = legacyHudInfoSafeY +
        ((showFps && showCoordinates) ? legacyHudInfoRowStep : 0);
    return startY + legacyHudInfoBoxHeight;
}

// Horizontal HUD stretch used by the Wii/LCE layout (about 3 art pixels on
// the 182-pixel hotbar). Scaling is always centred on the screen width, so it
// is safe on both 4:3 and 16:9 canvases.
inline float_t legacyHudStretchX()
{
    return 185.0f / 182.0f;
}

// Opacity of the empty hotbar slot interiors. The PS2 swizzled texture path
// stores only 1-bit alpha, so the slot alpha has to be applied as a vertex
// colour; 50% matches the translucent Legacy Console hotbar.
inline float_t legacyHotbarSlotOpacity()
{
    return 0.5f;
}
