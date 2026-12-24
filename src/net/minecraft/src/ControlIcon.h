#pragma once
#include "java/Type.h"
#include <string>
class Minecraft;
class FontRenderer;

// PS2/Wii prompts follow the Wii Heritage Reborn layout: 16 px icons anchored
// to the bottom-left corner. The other platforms keep the original 12 px
// centred icons. Every hint row is drawn at CONTROL_HINT_SCALE of its layout
// size around its anchor.
#if defined(PS2_PLATFORM) || defined(WII_PLATFORM)
constexpr int_t CONTROL_ICON_SIZE = 16;
constexpr int_t CONTROL_ICON_LEFT_ALIGN = 20;
#else
constexpr int_t CONTROL_ICON_SIZE = 12;
constexpr int_t CONTROL_ICON_LEFT_ALIGN = -1;
#endif
constexpr float CONTROL_HINT_SCALE = 0.85f;
void beginControlHintScale(float pivotX, float pivotY);
void endControlHintScale();

constexpr int_t CONTROL_ICON_ADVANCE = CONTROL_ICON_SIZE + 3;
constexpr int_t CONTROL_ICON_Y_OFFSET = (CONTROL_ICON_SIZE - 8) / 2;

// Console icons share a 4x4 atlas; desktop icons retain individual textures.
struct ControlIcon
{
    int_t texture = -1;
    int_t cell = 0;
    bool operator!=(const ControlIcon &other) const
    { return texture != other.texture || cell != other.cell; }
};
ControlIcon controlIconTexture(Minecraft *mc, const std::string &label);
void drawControlIcon(Minecraft *mc, ControlIcon icon, int_t x, int_t y);
void drawControlHintRow(Minecraft *mc, int_t width, int_t y,
    const std::string *buttons, const std::string *actions, int_t count);

inline std::string buttonLabelWithoutEllipsis(std::string label)
{
    for (const std::string suffix : {std::string(" (...)"), std::string("(...)"),
            std::string("..."), std::string("\xe2\x80\xa6")})
        if (label.size() >= suffix.size() &&
            label.compare(label.size() - suffix.size(), suffix.size(), suffix) == 0)
            label.erase(label.size() - suffix.size());
    while (!label.empty() && label.back() == ' ') label.pop_back();
    return label;
}
