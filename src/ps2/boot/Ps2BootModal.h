#pragma once

#ifdef PS2_PLATFORM

#include "ps2/boot/Ps2BootRenderer.h"

// Shared classic Legacy modal drawing for the PS2 boot screens (missing
// assets.pak, save location, format card, formatting progress).
//
// The palette and geometry mirror LegacyUiTheme / LegacyOptionsPanel: a light
// gray panel with a dark border, a bright bevel on the top/left edges and a
// dark bevel on the bottom/right edges. Buttons use the vanilla 1.2.5
// /gui/gui.png rows (row 1 normal gray, row 2 selected blue) when the asset is
// available, with a procedural fallback for the boot path that runs before
// assets.pak can be opened.
namespace Ps2BootModal
{

constexpr Ps2BootRenderer::Color kPanelFill   = {198, 198, 198, 0x80};
constexpr Ps2BootRenderer::Color kPanelBorder = {24, 24, 24, 0x80};
constexpr Ps2BootRenderer::Color kPanelHi     = {255, 255, 255, 0x80};
constexpr Ps2BootRenderer::Color kPanelLo     = {85, 85, 85, 0x80};
constexpr Ps2BootRenderer::Color kTextDark    = {38, 38, 38, 0x80};
constexpr Ps2BootRenderer::Color kTextMuted   = {92, 92, 92, 0x80};
constexpr Ps2BootRenderer::Color kWarnRed     = {160, 28, 28, 0x80};
constexpr Ps2BootRenderer::Color kButtonText  = {242, 242, 242, 0x80};
constexpr Ps2BootRenderer::Color kSelectText  = {255, 244, 64, 0x80};
constexpr Ps2BootRenderer::Color kAccent      = {255, 255, 255, 0x80};

void drawPanel(float x, float y, float width, float height, int z);

// Draws a classic button background. `gui` may be invalid (for example on the
// missing-assets screen, where no pak is mounted yet): the function then draws
// a beveled gray/blue button with the same visual language.
void drawButton(const Ps2BootRenderer::Texture &gui,
                float x, float y, float width, float height,
                bool selected, int z);

} // namespace Ps2BootModal

#endif // PS2_PLATFORM
