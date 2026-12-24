#pragma once

#include "java/Type.h"

enum class WorldModeIconKind
{
    Survival = 0,
    Creative = 1,
    Hardcore = 2,
    Other = 3,
};

// Fixed visual block category per game mode so world entries never rotate or
// drift across menus. Hardcore always takes precedence over base gameType.
inline WorldModeIconKind worldModeIconKind(int_t gameType, bool hardcore)
{
    if (hardcore)
        return WorldModeIconKind::Hardcore;
    switch (gameType)
    {
    case 0:
        return WorldModeIconKind::Survival;
    case 1:
        return WorldModeIconKind::Creative;
    default:
        return WorldModeIconKind::Other;
    }
}
