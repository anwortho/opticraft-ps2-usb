#include "LegacyMainMenuLayout.h"

#include <algorithm>

#include "platform/PlatformConfig.h"
#include "LegacySceneLayout.h"
#include "LegacyMenuHints.h"
#include "platform/PlatformConfig.h"

namespace
{
// Smallest button the 8 px font still sits comfortably inside. The column budget
// below never shrinks past it; it just starts overflowing the budget instead.
constexpr int_t LEGACY_MENU_MIN_BUTTON_HEIGHT = 16;
}

int_t legacyMainMenuButtonCount(bool hideQuitButton)
{
#if PLATFORM_PSP
    // Play, Mods, Skins, Help & Options (and Quit). Multiplayer is omitted
    // on the PSP; Player Settings and Language live under Help & Options.
    return hideQuitButton ? 4 : 5;
#elif PLATFORM_3DS
    // The shared column plus the 3DS-only QR Download entry
    // (LegacyMainMenu.cpp). Player Settings and Language live under Help &
    // Options, so the column stays at six rows (plus Quit).
    return hideQuitButton ? 6 : 7;
#else
    // Play, Multiplayer, Mods, Skins and Help & Options (plus Quit).
    // Player Settings and Language live under Help & Options.
    return hideQuitButton ? 5 : 6;
#endif
}

LegacyMainMenuLayout legacyMainMenuLayout(int_t screenWidth, int_t screenHeight, int_t buttonCount,
    bool ps2CompactTitleColumn)
{
    LegacyMainMenuLayout layout{};
    // Legacy keeps the menu column near half the screen width and the button height
    // near a twentieth of the screen. Both used to be absolute, which left a 240 px
    // console with buttons 68 % as wide as the screen running down to 90 % of it.
    layout.buttonWidth = std::min<int_t>(232,
        std::max<int_t>(120, std::min<int_t>(screenWidth - 16, screenWidth * 54 / 100)));
    layout.buttonHeight = legacyScaleToScreen(screenHeight, 22, LEGACY_MENU_MIN_BUTTON_HEIGHT, 22);
    bool compactTitleColumn = false;
#if PLATFORM_PS2
    compactTitleColumn = ps2CompactTitleColumn;
    if (compactTitleColumn)
    {
        // PS2 reference build geometry: keep the shared column width (54 % of
        // the canvas, capped at 232 px) and use its 15 px rows with 3 px gaps
        // on a 256 px-high console canvas. This runs before the budget and
        // placement math below, so spacing, column height and centring all key
        // off the final button size.
        layout.buttonHeight = legacyScaleToScreen(screenHeight, 24, 15, 24);
    }
#else
    // The compact title column is a PS2 build decision.
    (void)ps2CompactTitleColumn;
#endif
    // Legacy separates its buttons by about a quarter of their height; the
    // compact title column uses a touch more room so the rows read separately
    // against the panorama, like the console reference.
    layout.buttonSpacing = compactTitleColumn
        ? std::max<int_t>(3, layout.buttonHeight / 5)
        : std::max<int_t>(2, layout.buttonHeight / 4);
    layout.buttonX = (screenWidth - layout.buttonWidth) / 2;

    const int_t safeButtonCount = std::max<int_t>(1, buttonCount);

    // Legacy's column takes a bit over a third of the screen. The compact title
    // column gives the rows the full reference height; the shared screens keep
    // the tighter budget so long option lists still fit. Spacing gives way first
    // and height only after it, which keeps low resolutions as large as they can
    // be instead of running off the bottom or into the hint row.
    const int_t columnBudgetPercent = compactTitleColumn ? 58 : 46;
    const int_t columnBudget = screenHeight * columnBudgetPercent / 100;
    if (safeButtonCount > 1)
    {
        const int_t spacingRoom = (columnBudget - safeButtonCount * layout.buttonHeight) /
            (safeButtonCount - 1);
        layout.buttonSpacing = std::max<int_t>(2, std::min(layout.buttonSpacing, spacingRoom));
    }
    const int_t heightRoom = (columnBudget - (safeButtonCount - 1) * layout.buttonSpacing) /
        safeButtonCount;
    layout.buttonHeight = std::max<int_t>(compactTitleColumn ? 15 : LEGACY_MENU_MIN_BUTTON_HEIGHT,
        std::min(layout.buttonHeight, heightRoom));

    const int_t menuHeight = safeButtonCount * layout.buttonHeight +
        (safeButtonCount - 1) * layout.buttonSpacing;
    const int_t bottomMargin = screenHeight >= 200 ? 8 : 4;
    const int_t maximumFirstY = std::max<int_t>(4, screenHeight - bottomMargin - menuHeight);
    const LegacySceneLayout scene = legacySceneLayout(screenWidth, screenHeight);
    // On short windows, centering against the whole screen places the column too
    // close to the logo because the bottom hint row is not part of the usable menu
    // area. Centre the buttons inside the band between the title and the footer.
    // This keeps 480p/500p layouts lower while preserving the original placement
    // on taller desktop windows.
    const int_t classicFirstY = std::max<int_t>(scene.contentTop,
        screenHeight / 2 - menuHeight / 2 + legacyScaleToScreen(screenHeight, 24, 8, 24));

    const int_t footerGap = legacyScaleToScreen(screenHeight, 18, 8, 18);
    const int_t usableBottom = std::max<int_t>(scene.contentTop + menuHeight,
        legacyHintRowY(screenHeight) - footerGap);
    const int_t lowResFirstY = scene.contentTop +
        std::max<int_t>(0, (usableBottom - scene.contentTop - menuHeight) / 2);

    int_t preferredFirstY = classicFirstY;
    if (screenHeight <= 540)
    {
        preferredFirstY = lowResFirstY;
    }
    else if (screenHeight < 640)
    {
        // Blend over 100 px so resizing the window does not make the menu jump.
        const int_t lowWeight = 640 - screenHeight;
        preferredFirstY = (classicFirstY * (100 - lowWeight) + lowResFirstY * lowWeight) / 100;
    }

    layout.firstButtonY = std::max<int_t>(4, std::min(preferredFirstY, maximumFirstY));

    layout.titleY = scene.titleY;
    layout.titleMaxWidth = scene.titleMaxWidth;
    layout.titleMaxHeight = scene.titleMaxHeight;
    return layout;
}

LegacyUiRect legacyFitTitleRect(int_t screenWidth, int_t y, int_t maxWidth, int_t maxHeight,
    int_t textureWidth, int_t textureHeight)
{
    LegacyUiRect rect{};
    rect.y = y;
    if (textureWidth <= 0 || textureHeight <= 0 || maxWidth <= 0 || maxHeight <= 0)
        return rect;

    const double widthScale = static_cast<double>(maxWidth) / static_cast<double>(textureWidth);
    const double heightScale = static_cast<double>(maxHeight) / static_cast<double>(textureHeight);
    const double scale = std::min(widthScale, heightScale);
    rect.width = std::max<int_t>(1, static_cast<int_t>(static_cast<double>(textureWidth) * scale));
    rect.height = std::max<int_t>(1, static_cast<int_t>(static_cast<double>(textureHeight) * scale));
    rect.x = (screenWidth - rect.width) / 2;
    return rect;
}
