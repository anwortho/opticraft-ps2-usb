#pragma once

class GameSettings;

// Title-screen style resolution, kept separate from GuiMainMenu so the rule is
// explicit and testable:
//
//   1. legacyUI     -> Legacy console title
//   2. otherwise    -> classic Java-style title
//
// OCH 112.0 retires the New Heritage title. The enum member and the resolver's
// boolean parameter stay for source compatibility, but the resolver never
// returns New: old options.txt files that still say newMainMenu:true are
// forced back to the classic/Legacy title, and no UI exposes the option.
enum class MainMenuStyle
{
    Classic,
    Legacy,
    New
};

MainMenuStyle resolveMainMenuStyle(bool newMainMenu, bool legacyUI);
MainMenuStyle resolveMainMenuStyle(const GameSettings *settings);
