#include "MainMenuStyle.h"

#include "GameSettings.h"

MainMenuStyle resolveMainMenuStyle(bool newMainMenu, bool legacyUI)
{
    // OCH 112.0: the New Heritage title is retired and cannot be re-enabled.
    // The parameter is kept only so old callers/tests still compile.
    (void)newMainMenu;
    if (legacyUI)
        return MainMenuStyle::Legacy;
    return MainMenuStyle::Classic;
}

MainMenuStyle resolveMainMenuStyle(const GameSettings *settings)
{
    if (settings == nullptr)
        return MainMenuStyle::Classic;
    if (settings->legacyUI)
        return MainMenuStyle::Legacy;
    return MainMenuStyle::Classic;
}
