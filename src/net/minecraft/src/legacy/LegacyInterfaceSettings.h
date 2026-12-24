#pragma once

// Settings behind the "User Interface" screen. Kept out of GameSettings.h so
// adding one doesn't rebuild everything that includes it. Saved in options.txt
// by GameSettingsPersistence.cpp.
namespace LegacyInterfaceSettings
{
inline bool displayHud = true;
inline bool displayHand = true;
// Container stick cursor speed, 0..200 percent (Legacy Console's range).
inline int sensitivity = 100;
// Hotbar, hearts and button hints, 0..100 percent.
inline int opacity = 100;
// Hotbar and status bars: 1 small, 2 normal, 3 large.
inline int hudSize = 2;

// Wii Remote free-point box, 10..100: the camera holds still while the pointer
// is inside it (half-width as a fraction of half the screen below).
inline int pointerZone = 45;

inline float pointerZoneHalfX() { return static_cast<float>(pointerZone) / 100.0f * 0.30f; }
inline float pointerZoneHalfY() { float v = pointerZoneHalfX() * 1.33f; return v > 0.9f ? 0.9f : v; }
inline float opacityF() { return static_cast<float>(opacity) / 100.0f; }
inline float hudScale() { return hudSize <= 1 ? 0.75f : (hudSize >= 3 ? 1.5f : 1.0f); }
}
