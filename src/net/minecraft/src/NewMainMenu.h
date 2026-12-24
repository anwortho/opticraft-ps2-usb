#pragma once

#include "GuiScreen.h"
#include "NewMainMenuLayout.h"
#include "legacy/LegacyUiTexture.h"

#include <memory>
#include <string>

class ModelBiped;
struct SkinEntry;

// Renderer/controller for the New Heritage title screen. It is deliberately a
// GuiScreen subclass (used as a drawing helper, not registered as currentScreen)
// so the existing Gui drawing primitives and z-level conventions are available.
class NewMainMenu : public GuiScreen
{
public:
    enum class Action
    {
        None,
        Singleplayer,
        Multiplayer,
        Mods,
        Skins,
        Options,
        Play,
        Exit,
        PlayerSettings
    };

    explicit NewMainMenu(Minecraft *minecraft);
    ~NewMainMenu() override;

    void reset();

    void draw(int_t width, int_t height, int_t mouseX, int_t mouseY, float_t partialTick,
              bool legacyPanorama, const std::string &splashText, const std::string &versionLabel);

    Action clickAt(int_t x, int_t y, int_t button);
    Action activateFocused();
    bool keyTyped(int_t key);
    void moveFocus(int_t direction);

private:
    enum class Item
    {
        Play,
        Singleplayer,
        Multiplayer,
        Mods,
        Skins,
        Options,
        Exit,
        PlayerCard,
        Count
    };

    void drawOverlay(bool legacyPanorama);
    void drawLogo();
    void drawSplash(const std::string &splashText);
    void drawPlayerCard();
    void fitPlayerCard();
    void drawCharacter();
    void drawTabBar();
    void drawPlayPanel();
    void drawVersion(const std::string &versionLabel);
    void drawPlayerFace(const NewMainMenuRect &rect);
    void drawTextureRegion(int_t texture, const NewMainMenuRect &rect,
                           float_t u0, float_t v0, float_t u1, float_t v1);
    void drawFocusOutline(const NewMainMenuRect &rect);
    void drawShadow(int_t centerX, int_t groundY, int_t radiusX, int_t radiusY);
    int_t hitTest(int_t x, int_t y) const;
    NewMainMenuRect itemRect(Item item) const;
    Action actionFor(Item item) const;
    bool isTab(Item item) const;

    NewMainMenuLayout m_layout;
    ModelBiped *m_model;
    Item m_focus;
    Item m_hover;
    int_t m_lastWidth;
    int_t m_lastHeight;

    LegacyUiTexture m_logo;
    LegacyUiTexture m_icons;
    LegacyUiTexture m_tabBar;
    LegacyUiTexture m_tabSelected;
    LegacyUiTexture m_playerCard;
    LegacyUiTexture m_playerCardFocus;
    LegacyUiTexture m_playPanel;
    LegacyUiTexture m_playButton;
    LegacyUiTexture m_exitButton;
    LegacyUiTexture m_arrow;
};
