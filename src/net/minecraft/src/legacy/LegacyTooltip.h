#pragma once

// Shared look of the item / creative tab tooltips in containers.
constexpr float kTooltipScale = 0.8f;            // 1.0 = old size
constexpr unsigned kTooltipFace = 0xd0606c71u;   // AARRGGBB, slate face
constexpr unsigned kTooltipStrip = 0xd0556067u;  // top shade line

// rect(left, top, right, bottom, color). The frames are drawn as rings, so nothing opaque
// sits behind the translucent face.
template <class Rect>
void drawLegacyTooltipBox(Rect rect, int l, int t, int r, int b)
{
    const int light = static_cast<int>(0xfff0f0f0u), dark = static_cast<int>(0xff4c4c4cu);
    rect(l + 1, t, r - 1, t + 1, light);
    rect(l + 1, b - 1, r - 1, b, light);
    rect(l, t + 1, l + 1, b - 1, light);
    rect(r - 1, t + 1, r, b - 1, light);
    rect(l + 1, t + 1, r - 1, t + 2, dark);
    rect(l + 1, b - 2, r - 1, b - 1, dark);
    rect(l + 1, t + 2, l + 2, b - 2, dark);
    rect(r - 2, t + 2, r - 1, b - 2, dark);
    rect(l + 2, t + 2, r - 2, t + 3, static_cast<int>(kTooltipStrip));
    rect(l + 2, t + 3, r - 2, b - 2, static_cast<int>(kTooltipFace));
}
