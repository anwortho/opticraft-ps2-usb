#pragma once

#include "java/Type.h"

#include <cmath>

// Layout of the Legacy Console Edition creative screen, measured on the supplied
// art /legacy/creative/creative.png (565x434). Every "art" number below is a pixel
// of that image; K converts art pixels to GUI units. K matches the crafting screens,
// so the panel is about the size of the crafting panel. One grid slot is about 19
// units apart, which fits the usual 16 unit item icon and 18 unit slot hit box.
namespace CreativeLayout
{
constexpr int_t GRID_COLS = 10;
constexpr int_t GRID_ROWS = 5;
constexpr int_t GRID_SLOTS = GRID_COLS * GRID_ROWS;
constexpr int_t HOTBAR_SLOTS = 9;

constexpr float ART_W = 565.0f;
constexpr float ART_H = 434.0f;
constexpr float K = 232.0f / 578.0f;      // GUI units per art pixel (same as the crafting screens)
constexpr int_t PANEL_W = 227;            // 565 art px
constexpr int_t PANEL_H = 174;            // 434 art px

constexpr float TAB_PITCH = 70.4f;        // tab i starts at art x = 70.4 * i
constexpr float TAB_BODY_H = 60.0f;       // clickable tab height (art px)
constexpr float TAB_ICON_Y = 29.0f;       // icon centre inside a tab (art px)

// Scrollbar: track and thumb travel (art px).
constexpr float SCROLL_X = 533.0f;        // track centre
constexpr float SCROLL_TOP = 124.0f;      // thumb centre at the top of the track
constexpr float SCROLL_BOTTOM = 329.0f;   // thumb centre at the bottom of the track

// Scroll arrows sit above and below the track (art px; the arrow art is 40x21 at
// screenshot scale, drawn here at 0.59).
constexpr float ARROW_X = 533.5f;
constexpr float ARROW_UP_Y = 94.0f;
constexpr float ARROW_DOWN_Y = 361.0f;
constexpr float ARROW_W = 40.0f * 0.59f;
constexpr float ARROW_H = 21.0f * 0.59f;
constexpr float ARROW_HIT = 16.0f;        // half size of the click area (art px)

inline int_t units(float art) { return static_cast<int_t>(std::lround(art * K)); }

// Top-left of a 16 unit item icon so it sits in the middle of the art's slot.
inline int_t gridX(int_t col) { return units(55.5f + 47.44f * static_cast<float>(col)) - 8; }
inline int_t gridY(int_t row) { return units(132.0f + 47.75f * static_cast<float>(row)) - 8; }
inline int_t hotbarX(int_t col) { return units(78.5f + 47.5f * static_cast<float>(col)) - 8; }
inline int_t hotbarY() { return units(389.0f) - 8; }
}
