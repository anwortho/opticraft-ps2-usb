#pragma once

// Raw RGBA sprites extracted from Minecraft 26.3 for the Creative tabs.
namespace Creative26Textures
{
constexpr int kTabWidth = 26;
constexpr int kTabHeight = 32;
constexpr int kScrollerWidth = 12;
constexpr int kScrollerHeight = 15;
extern const unsigned char TopSelected[kTabWidth * kTabHeight * 4];
extern const unsigned char TopUnselected[kTabWidth * kTabHeight * 4];
extern const unsigned char BottomSelected[kTabWidth * kTabHeight * 4];
extern const unsigned char BottomUnselected[kTabWidth * kTabHeight * 4];
extern const unsigned char Scroller[kScrollerWidth * kScrollerHeight * 4];
extern const unsigned char ScrollerDisabled[kScrollerWidth * kScrollerHeight * 4];
}
