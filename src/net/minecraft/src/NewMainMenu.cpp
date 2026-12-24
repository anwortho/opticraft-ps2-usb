#include "NewMainMenu.h"

#include "Minecraft.h"
#include "GameSettings.h"
#include "SoundManager.h"
#include "FontRenderer.h"
#include "RenderEngine.h"
#include "RenderHelper.h"
#include "skin/SkinManager.h"
#include "skin/GuiSkinSelector.h"
#include "ModelBiped.h"
#include "Tessellator.h"
#include "UiStrings.h"
#include "StringTranslate.h"
#include "java/System.h"
#include "MathHelper.h"
#include "platform/RenderAPI.h"
#include "pc/lwjgl/Keyboard.h"

#include <algorithm>
#include <cmath>

NewMainMenu::NewMainMenu(Minecraft *minecraft)
    : m_model(new ModelBiped(0.0f))
    , m_focus(Item::Play)
    , m_hover(Item::Count)
    , m_lastWidth(-1)
    , m_lastHeight(-1)
    , m_logo("/legacy/title.png")
    , m_icons("/gui/newmainmenu/icons.png")
    , m_tabBar("/gui/newmainmenu/tabbar.png")
    , m_tabSelected("/gui/newmainmenu/tab_selected.png")
    , m_playerCard("/gui/newmainmenu/player_card.png")
    , m_playerCardFocus("/gui/newmainmenu/player_card_focus.png")
    , m_playPanel("/gui/newmainmenu/play_panel.png")
    , m_playButton("/gui/newmainmenu/button_play.png")
    , m_exitButton("/gui/newmainmenu/button_exit.png")
    , m_arrow("/gui/newmainmenu/arrow_down.png")
{
    mc = minecraft;
    fontRenderer = minecraft != nullptr ? minecraft->fontRenderer : nullptr;
    zLevel = 0.0f;
}

NewMainMenu::~NewMainMenu()
{
    delete m_model;
    m_model = nullptr;
}

void NewMainMenu::reset()
{
    m_focus = Item::Play;
    m_hover = Item::Count;
    m_lastWidth = -1;
    m_lastHeight = -1;
}

void NewMainMenu::draw(int_t width, int_t height, int_t mouseX, int_t mouseY, float_t,
                       bool legacyPanorama, const std::string &splashText, const std::string &versionLabel)
{
    this->width = width;
    this->height = height;
    if (mc == nullptr)
        return;
    fontRenderer = mc->fontRenderer;
    zLevel = 0.0f;

    if (width != m_lastWidth || height != m_lastHeight)
    {
        m_layout = NewMainMenuLayout::compute(width, height);
        m_lastWidth = width;
        m_lastHeight = height;
    }
    fitPlayerCard();

    m_hover = Item::Count;
    const int_t hover = hitTest(mouseX, mouseY);
    if (hover >= 0)
        m_hover = static_cast<Item>(hover);

    drawOverlay(legacyPanorama);
    drawLogo();
    drawSplash(splashText);
    drawPlayerCard();
    drawCharacter();
    drawTabBar();
    drawPlayPanel();
    drawVersion(versionLabel);
}

void NewMainMenu::drawOverlay(bool legacyPanorama)
{
    if (legacyPanorama)
    {
        // Match the soft Legacy title-screen wash instead of the much darker
        // Java panorama overlay: the legacy image already carries the scene.
        drawGradientRect(0, 0, width, height,
                         static_cast<int_t>(0x18000000u), static_cast<int_t>(0x50000000u));
        return;
    }

    // Darken the cubemap panorama enough for the grey panels and small labels
    // to read, without hiding it.
    drawGradientRect(0, 0, width, height / 2,
                     static_cast<int_t>(0x70000000u), 0x00000000);
    drawGradientRect(0, height / 3, width, height,
                     0x00000000, static_cast<int_t>(0x90000000u));
}

void NewMainMenu::drawLogo()
{
    if (mc == nullptr || mc->renderEngine == nullptr)
        return;
    const int_t texture = m_logo.resolve(mc->renderEngine);
    if (texture >= 0)
    {
        legacyDrawUiTexture(texture, m_layout.logo.x, m_layout.logo.y,
                            m_layout.logo.w, m_layout.logo.h, zLevel);
        return;
    }

    if (fontRenderer != nullptr)
    {
        const float scale = std::max(1.0f, static_cast<float>(m_layout.logo.w) / 330.0f);
        renderPushMatrix();
        renderTranslate(static_cast<float>(m_layout.logo.x + m_layout.logo.w / 2),
                        static_cast<float>(m_layout.logo.y + m_layout.logo.h / 2), 0.0f);
        renderScale(scale, scale, scale);
        fontRenderer->drawString("OPTICRAFT", -fontRenderer->getStringWidth("OPTICRAFT") / 2,
                                           -4, 0xffffffff);
        renderPopMatrix();
    }
}

void NewMainMenu::drawSplash(const std::string &splashText)
{
    if (fontRenderer == nullptr || splashText.empty())
        return;

    const float raw = 1.8f - MathHelper::abs(MathHelper::sin(
        (static_cast<float>(System::currentTimeMillis() % 1000LL) / 1000.0f) * 3.1415927f * 2.0f) * 0.1f);
    float scale = raw * static_cast<float>(m_layout.logo.w) / 620.0f;
    scale = std::max(0.62f, std::min(1.45f, scale));

    const float textWidth = static_cast<float>(fontRenderer->getStringWidth(splashText)) * scale;
    float centerX = static_cast<float>(m_layout.splashX);
    if (centerX + textWidth * 0.5f > static_cast<float>(width - 4))
        centerX = static_cast<float>(width - 4) - textWidth * 0.5f;
    if (centerX - textWidth * 0.5f < 4.0f)
        centerX = 4.0f + textWidth * 0.5f;

    renderPushMatrix();
    renderTranslate(centerX, static_cast<float>(m_layout.splashY + 5), 0.0f);
    renderRotate(-20.0f, 0.0f, 0.0f, 1.0f);
    renderScale(scale, scale, scale);
    fontRenderer->drawStringWithShadow(splashText, -fontRenderer->getStringWidth(splashText) / 2,
                                       -8, 0xffff00);
    renderPopMatrix();
}

void NewMainMenu::fitPlayerCard()
{
    if (fontRenderer == nullptr || mc == nullptr || mc->gameSettings == nullptr)
        return;

    std::string name = mc->gameSettings->playerName.empty() ? "Player" : mc->gameSettings->playerName;
    const int_t baseWidth = m_layout.playerCard.w;
    const int_t desiredWidth = fontRenderer->getStringWidth(name) + 20;
    const int_t maxRight = m_layout.logo.x > m_layout.playerCard.x
        ? m_layout.logo.x - 8 : m_layout.playerCard.right();
    const int_t maxWidth = std::min<int_t>(160, std::max<int_t>(baseWidth, maxRight - m_layout.playerCard.x));
    m_layout.playerCard.w = std::min<int_t>(maxWidth, std::max<int_t>(baseWidth, desiredWidth));
}

void NewMainMenu::drawPlayerCard()
{
    if (mc == nullptr || mc->renderEngine == nullptr)
        return;

    const bool selected = m_focus == Item::PlayerCard || m_hover == Item::PlayerCard;
    const int_t cardTexture = (selected ? m_playerCardFocus : m_playerCard).resolve(mc->renderEngine);
    if (cardTexture >= 0)
        legacyDrawUiTextureNineSlice(cardTexture, m_layout.playerCard.x, m_layout.playerCard.y,
                                     m_layout.playerCard.w, m_layout.playerCard.h, 24, 24, 4, zLevel);
    else
        drawGradientRect(m_layout.playerCard.x, m_layout.playerCard.y,
                         m_layout.playerCard.right(), m_layout.playerCard.bottom(),
                         0xff3a3a40, 0xff1a1a1e);

    drawRect(m_layout.playerFace.x - 1, m_layout.playerFace.y - 1,
             m_layout.playerFace.right() + 1, m_layout.playerFace.bottom() + 1, 0xff101012);
    drawPlayerFace(m_layout.playerFace);

    if (fontRenderer == nullptr)
        return;

    std::string name = "Player";
    if (mc->gameSettings != nullptr && !mc->gameSettings->playerName.empty())
        name = mc->gameSettings->playerName;

    const int_t textX = m_layout.playerCard.x + 5;
    const int_t available = std::max<int_t>(1, m_layout.playerCard.w - 10);
    const int_t nameY = m_layout.playerFace.bottom() + 4;
    const int_t nameWidth = fontRenderer->getStringWidth(name);
    const float scale = nameWidth <= available
        ? 1.0f
        : std::max(0.55f, static_cast<float>(available) / static_cast<float>(nameWidth));

    if (scale >= 0.999f)
    {
        fontRenderer->drawString(name, textX + (available - nameWidth) / 2,
                                 nameY, 0xffffffff);
    }
    else
    {
        const int_t scaledWidth = static_cast<int_t>(static_cast<float>(nameWidth) * scale);
        renderPushMatrix();
        renderTranslate(static_cast<float>(textX + (available - scaledWidth) / 2),
                        static_cast<float>(nameY), 0.0f);
        renderScale(scale, scale, 1.0f);
        fontRenderer->drawString(name, 0, 0, 0xffffffff);
        renderPopMatrix();
    }
}

void NewMainMenu::drawPlayerFace(const NewMainMenuRect &rect)
{
    const SkinEntry *skin = SkinManager::getSkinById(SkinManager::getSelectedSkinId());
    std::string path;
    if (skin != nullptr)
    {
        if (!skin->frontPath.empty())
            path = skin->frontPath;
        else if (!skin->modelPath.empty())
            path = skin->modelPath;
        else
            path = skin->skinPath;
    }

    if (mc == nullptr || mc->renderEngine == nullptr || path.empty())
    {
        drawRect(rect.x, rect.y, rect.right(), rect.bottom(), 0xff333333);
        return;
    }

    const int_t texture = mc->renderEngine->getTexture(path);
    int_t textureWidth = 0;
    int_t textureHeight = 0;
    if (texture < 0 || !mc->renderEngine->getTextureDimensions(texture, &textureWidth, &textureHeight) ||
        textureWidth <= 0 || textureHeight <= 0)
    {
        drawRect(rect.x, rect.y, rect.right(), rect.bottom(), 0xff333333);
        return;
    }

    float u0;
    float v0;
    float u1;
    float v1;
    if (textureWidth == 16)
    {
        // assets/skins/*_Front.png: 16x32, head front at (4,0)..(12,8).
        u0 = 4.0f / 16.0f;
        v0 = 0.0f;
        u1 = 12.0f / 16.0f;
        v1 = 8.0f / static_cast<float>(textureHeight);
    }
    else
    {
        // 64x32 / 64x64 skin sheet: head front at (8,8)..(16,16).
        u0 = 8.0f / static_cast<float>(textureWidth);
        v0 = 8.0f / static_cast<float>(textureHeight);
        u1 = 16.0f / static_cast<float>(textureWidth);
        v1 = 16.0f / static_cast<float>(textureHeight);
    }
    drawTextureRegion(texture, rect, u0, v0, u1, v1);
}

void NewMainMenu::drawCharacter()
{
    if (mc == nullptr || mc->renderEngine == nullptr)
        return;

    const SkinEntry *skin = SkinManager::getSkinById(SkinManager::getSelectedSkinId());
    const int_t centerX = m_layout.character.x + m_layout.character.w / 2;
    drawShadow(centerX, m_layout.characterGroundY,
               std::max<int_t>(6, m_layout.character.w / 3),
               std::max<int_t>(2, m_layout.character.h / 28));

    if (skin == nullptr)
        return;

    std::string path = !skin->modelPath.empty() ? skin->modelPath : skin->skinPath;
    const int_t texture = path.empty() ? -1 : mc->renderEngine->getTexture(path);
    if (texture >= 0 && m_model != nullptr)
    {
        renderClear(RenderClearMask::Depth);
        renderEnable(RenderCapability::DepthTest);
        renderDepthFunc(RenderCompare::LessEqual);
        renderEnable(RenderCapability::RescaleNormal);
        renderDisable(RenderCapability::CullFace);
        renderEnable(RenderCapability::AlphaTest);
        renderAlphaFunc(RenderCompare::Greater, 0.1f);
        renderEnable(RenderCapability::Blend);
        renderBlendFunc(RenderBlendFactor::SrcAlpha, RenderBlendFactor::OneMinusSrcAlpha);

        mc->renderEngine->bindTexture(texture);
        renderColor4f(1.0f, 1.0f, 1.0f, 1.0f);

        const float scale = static_cast<float>(m_layout.character.h) * 0.55f;
        renderPushMatrix();
        renderTranslate(static_cast<float>(centerX), static_cast<float>(m_layout.characterGroundY), 50.0f);
        renderScale(-scale, scale, scale);
        renderRotate(180.0f, 0.0f, 0.0f, 1.0f);
        renderRotate(180.0f, 0.0f, 1.0f, 0.0f);
        renderScale(-1.0f, -1.0f, 1.0f);
        renderTranslate(0.0f, -1.5f, 0.0f);

        renderRotate(135.0f, 0.0f, 1.0f, 0.0f);
        RenderHelper::enableStandardItemLighting();
        renderRotate(-135.0f, 0.0f, 1.0f, 0.0f);

        m_model->isSneak = false;
        m_model->onGround = -9999.0f;
        m_model->render(0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0625f);

        RenderHelper::disableStandardItemLighting();
        renderPopMatrix();

        renderDisable(RenderCapability::Blend);
        renderEnable(RenderCapability::CullFace);
        renderDisable(RenderCapability::RescaleNormal);
        renderDisable(RenderCapability::DepthTest);
        renderColor4f(1.0f, 1.0f, 1.0f, 1.0f);
        return;
    }

    GuiSkinSelector::drawSkinFrontPreview(mc, zLevel, skin,
        static_cast<float>(m_layout.character.x), static_cast<float>(m_layout.character.y),
        static_cast<float>(m_layout.character.w), static_cast<float>(m_layout.character.h), 1.0f);
}

void NewMainMenu::drawTabBar()
{
    if (mc == nullptr || mc->renderEngine == nullptr)
        return;

    const int_t barTexture = m_tabBar.resolve(mc->renderEngine);
    if (barTexture >= 0)
        legacyDrawUiTextureNineSlice(barTexture, m_layout.tabBar.x, m_layout.tabBar.y,
                                     m_layout.tabBar.w, m_layout.tabBar.h, 24, 24, 4, zLevel);
    else
        drawGradientRect(m_layout.tabBar.x, m_layout.tabBar.y,
                         m_layout.tabBar.right(), m_layout.tabBar.bottom(),
                         0xffb0b0b0, 0xff666666);

    const Item tabItems[NewMainMenuLayout::TAB_COUNT] = {
        Item::Singleplayer, Item::Multiplayer, Item::Mods, Item::Skins, Item::Options
    };
    StringTranslate *tr = StringTranslate::getInstance();
    const std::string labels[NewMainMenuLayout::TAB_COUNT] = {
        uiText("Singleplayer"),
        tr != nullptr ? tr->translateKey("menu.multiplayer") : std::string("Multiplayer"),
        uiText("Mods"),
        "Skins",
        uiText("Options")
    };

    // One size for every tab. Scaling each label independently made
    // "Singleplayer" and "Multiplayer" visibly different heights.
    int_t maxLabelWidth = 1;
    int_t minTabWidth = m_layout.tabs[0].w;
    if (fontRenderer != nullptr)
    {
        for (const std::string &label : labels)
            maxLabelWidth = std::max<int_t>(maxLabelWidth, fontRenderer->getStringWidth(label));
    }
    for (int_t i = 1; i < NewMainMenuLayout::TAB_COUNT; ++i)
        minTabWidth = std::min<int_t>(minTabWidth, m_layout.tabs[i].w);
    const int_t labelSpace = std::max<int_t>(1, minTabWidth - 8);
    float labelScale = 1.0f;
    if (maxLabelWidth > labelSpace)
        labelScale = std::max(0.60f, static_cast<float>(labelSpace) / static_cast<float>(maxLabelWidth));

    const int_t iconTexture = m_icons.resolve(mc->renderEngine);
    int_t iconTextureWidth = 0;
    int_t iconTextureHeight = 0;
    const bool iconsAvailable = iconTexture >= 0 &&
        mc->renderEngine->getTextureDimensions(iconTexture, &iconTextureWidth, &iconTextureHeight) &&
        iconTextureWidth > 0 && iconTextureHeight > 0;

    for (int_t i = 0; i < NewMainMenuLayout::TAB_COUNT; ++i)
    {
        const NewMainMenuRect &tab = m_layout.tabs[i];
        const bool selected = m_focus == tabItems[i] || m_hover == tabItems[i];
        if (selected)
        {
            const int_t selectedTexture = m_tabSelected.resolve(mc->renderEngine);
            if (selectedTexture >= 0)
                legacyDrawUiTextureNineSlice(selectedTexture, tab.x + 1, tab.y + 1,
                                             std::max<int_t>(1, tab.w - 2), std::max<int_t>(1, tab.h - 2),
                                             24, 24, 4, zLevel);
        }

        if (iconsAvailable)
        {
            const int_t iconX = tab.x + (tab.w - m_layout.iconSize) / 2;
            const int_t iconPad = (m_layout.iconSize * 10) / 64;
            const int_t iconY = tab.y - m_layout.iconSize + iconPad;
            // icons.png is 512x64: five 96-wide slots, each with a 64x64
            // visual cell at x=16..80. Every icon's opaque content was
            // normalized to the same 44 px height, so this square sample
            // lands all five glyphs on the same optical baseline.
            const float u0 = static_cast<float>(i * 96 + 16) / static_cast<float>(iconTextureWidth);
            const float v0 = 0.0f;
            const float u1 = static_cast<float>(i * 96 + 80) / static_cast<float>(iconTextureWidth);
            const float v1 = 1.0f;
            drawTextureRegion(iconTexture, {iconX, iconY, m_layout.iconSize, m_layout.iconSize},
                              u0, v0, u1, v1);
        }

        if (fontRenderer != nullptr)
        {
            const std::string &label = labels[i];
            const int_t available = std::max<int_t>(1, tab.w - 2);
            const bool fits = static_cast<float>(fontRenderer->getStringWidth(label)) * labelScale
                <= static_cast<float>(available);
            const std::string visible = fits
                ? label
                : fontRenderer->trimStringToWidth(
                    label, static_cast<int_t>(static_cast<float>(available) / labelScale));
            const int_t color = selected ? 0xffffffff : 0xff303030;

            renderPushMatrix();
            renderTranslate(static_cast<float>(tab.x + tab.w / 2),
                            static_cast<float>(tab.y + tab.h / 2), 0.0f);
            renderScale(labelScale, labelScale, 1.0f);
            fontRenderer->drawString(visible, -fontRenderer->getStringWidth(visible) / 2,
                                               -4, color);
            renderPopMatrix();
        }
    }
}

void NewMainMenu::drawPlayPanel()
{
    if (mc == nullptr || mc->renderEngine == nullptr)
        return;

    const int_t panelTexture = m_playPanel.resolve(mc->renderEngine);
    if (panelTexture >= 0)
        legacyDrawUiTextureNineSlice(panelTexture, m_layout.playPanel.x, m_layout.playPanel.y,
                                     m_layout.playPanel.w, m_layout.playPanel.h, 32, 32, 5, zLevel);
    else
        drawGradientRect(m_layout.playPanel.x, m_layout.playPanel.y,
                         m_layout.playPanel.right(), m_layout.playPanel.bottom(),
                         0xff4a4a4a, 0xff161616);

    const bool playSelected = m_focus == Item::Play || m_hover == Item::Play;
    const int_t playTexture = (playSelected ? m_playButton : m_exitButton).resolve(mc->renderEngine);
    if (playTexture >= 0)
        legacyDrawUiTextureNineSlice(playTexture, m_layout.playButton.x, m_layout.playButton.y,
                                     m_layout.playButton.w, m_layout.playButton.h, 24, 24, 4, zLevel);

    if (fontRenderer != nullptr)
    {
        const std::string playLabel = "Play";
        const int_t playColor = playSelected ? 0xffffffff : 0xff303030;
        fontRenderer->drawString(
            playLabel,
            m_layout.playButton.x + (m_layout.playButton.w - fontRenderer->getStringWidth(playLabel)) / 2,
            m_layout.playButton.y + (m_layout.playButton.h - 8) / 2,
            playColor);
    }

    const bool exitSelected = m_focus == Item::Exit || m_hover == Item::Exit;
    const int_t exitTexture = (exitSelected ? m_playButton : m_exitButton).resolve(mc->renderEngine);
    if (exitTexture >= 0)
        legacyDrawUiTextureNineSlice(exitTexture, m_layout.exitButton.x, m_layout.exitButton.y,
                                     m_layout.exitButton.w, m_layout.exitButton.h, 24, 24, 4, zLevel);

    if (fontRenderer != nullptr)
    {
        const std::string exitLabel = "Exit";
        fontRenderer->drawString(
            exitLabel,
            m_layout.exitButton.x + (m_layout.exitButton.w - fontRenderer->getStringWidth(exitLabel)) / 2,
            m_layout.exitButton.y + (m_layout.exitButton.h - 8) / 2,
            exitSelected ? 0xffffffff : 0xff303030);
    }
}

void NewMainMenu::drawVersion(const std::string &versionLabel)
{
    if (fontRenderer == nullptr || versionLabel.empty())
        return;
    const int_t x = width - fontRenderer->getStringWidth(versionLabel) - 6;
    fontRenderer->drawString(versionLabel, x, height - 10, 0xffdddddd);
}

void NewMainMenu::drawTextureRegion(int_t texture, const NewMainMenuRect &rect,
                                    float_t u0, float_t v0, float_t u1, float_t v1)
{
    if (texture < 0 || rect.w <= 0 || rect.h <= 0)
        return;

    renderDisable(RenderCapability::DepthTest);
    renderEnable(RenderCapability::Texture2D);
    renderEnable(RenderCapability::Blend);
    renderBlendFunc(RenderBlendFactor::SrcAlpha, RenderBlendFactor::OneMinusSrcAlpha);
    renderBindTexture(texture);
    renderColor4f(1.0f, 1.0f, 1.0f, 1.0f);

    Tessellator *tessellator = &Tessellator::instance;
    tessellator->startDrawingQuads();
    tessellator->setColorRGBA_F(1.0f, 1.0f, 1.0f, 1.0f);
    tessellator->addVertexWithUV(rect.x, rect.bottom(), zLevel, u0, v1);
    tessellator->addVertexWithUV(rect.right(), rect.bottom(), zLevel, u1, v1);
    tessellator->addVertexWithUV(rect.right(), rect.y, zLevel, u1, v0);
    tessellator->addVertexWithUV(rect.x, rect.y, zLevel, u0, v0);
    tessellator->draw();

    renderDisable(RenderCapability::Blend);
}

void NewMainMenu::drawFocusOutline(const NewMainMenuRect &rect)
{
    const int_t color = static_cast<int_t>(0xff5ac83au);
    drawHorizontalLine(rect.x - 1, rect.right(), rect.y - 1, color);
    drawHorizontalLine(rect.x - 1, rect.right(), rect.bottom(), color);
    drawVerticalLine(rect.x - 1, rect.y - 1, rect.bottom(), color);
    drawVerticalLine(rect.right(), rect.y - 1, rect.bottom(), color);
}

void NewMainMenu::drawShadow(int_t centerX, int_t groundY, int_t radiusX, int_t radiusY)
{
    if (radiusX <= 0 || radiusY <= 0)
        return;
    const int_t outer = static_cast<int_t>(0x55000000u);
    const int_t inner = static_cast<int_t>(0x33000000u);
    drawGradientRect(centerX - radiusX, groundY - radiusY,
                     centerX + radiusX, groundY + radiusY, outer, inner);
}

int_t NewMainMenu::hitTest(int_t x, int_t y) const
{
    for (int_t i = 0; i < NewMainMenuLayout::TAB_COUNT; ++i)
    {
        const NewMainMenuRect &tab = m_layout.tabs[i];
        if (x >= tab.x && x < tab.right() &&
            y >= tab.y - m_layout.iconSize + (m_layout.iconSize * 10) / 64 && y < tab.bottom())
            return static_cast<int_t>(Item::Singleplayer) + i;
    }
    if (m_layout.playButton.contains(x, y))
        return static_cast<int_t>(Item::Play);
    if (m_layout.exitButton.contains(x, y))
        return static_cast<int_t>(Item::Exit);
    if (m_layout.playerCard.contains(x, y))
        return static_cast<int_t>(Item::PlayerCard);
    return -1;
}

NewMainMenuRect NewMainMenu::itemRect(Item item) const
{
    switch (item)
    {
    case Item::Play: return m_layout.playButton;
    case Item::Singleplayer: return m_layout.tabs[0];
    case Item::Multiplayer: return m_layout.tabs[1];
    case Item::Mods: return m_layout.tabs[2];
    case Item::Skins: return m_layout.tabs[3];
    case Item::Options: return m_layout.tabs[4];
    case Item::Exit: return m_layout.exitButton;
    case Item::PlayerCard: return m_layout.playerCard;
    default: return {};
    }
}

NewMainMenu::Action NewMainMenu::actionFor(Item item) const
{
    switch (item)
    {
    case Item::Play: return Action::Play;
    case Item::Singleplayer: return Action::Singleplayer;
    case Item::Multiplayer: return Action::Multiplayer;
    case Item::Mods: return Action::Mods;
    case Item::Skins: return Action::Skins;
    case Item::Options: return Action::Options;
    case Item::Exit: return Action::Exit;
    case Item::PlayerCard: return Action::PlayerSettings;
    default: return Action::None;
    }
}

bool NewMainMenu::isTab(Item item) const
{
    return item >= Item::Singleplayer && item <= Item::Options;
}

NewMainMenu::Action NewMainMenu::clickAt(int_t x, int_t y, int_t button)
{
    if (button != 0)
        return Action::None;
    const int_t hit = hitTest(x, y);
    if (hit < 0)
        return Action::None;
    m_focus = static_cast<Item>(hit);
    return actionFor(m_focus);
}

NewMainMenu::Action NewMainMenu::activateFocused()
{
    return actionFor(m_focus);
}

void NewMainMenu::moveFocus(int_t direction)
{
    if (direction == 0)
        return;
    static const Item order[] = {
        Item::Play, Item::Singleplayer, Item::Multiplayer, Item::Mods,
        Item::Skins, Item::Options, Item::Exit, Item::PlayerCard
    };
    constexpr int_t count = static_cast<int_t>(sizeof(order) / sizeof(order[0]));
    int_t index = 0;
    for (int_t i = 0; i < count; ++i)
        if (order[i] == m_focus)
            index = i;
    index += direction > 0 ? 1 : -1;
    index = std::max<int_t>(0, std::min<int_t>(count - 1, index));
    const Item next = order[index];
    if (next == m_focus)
        return;
    m_focus = next;
    if (mc != nullptr && mc->sndManager != nullptr)
        mc->sndManager->playSoundFX("random.focus", 1.0f, 1.0f);
}

bool NewMainMenu::keyTyped(int_t key)
{
    if (key == lwjgl::Keyboard::KEY_LEFT || key == lwjgl::Keyboard::KEY_UP)
    {
        moveFocus(-1);
        return true;
    }
    if (key == lwjgl::Keyboard::KEY_RIGHT || key == lwjgl::Keyboard::KEY_DOWN)
    {
        moveFocus(1);
        return true;
    }
    if (key == lwjgl::Keyboard::KEY_RETURN || key == lwjgl::Keyboard::KEY_SPACE)
    {
        // The caller reads activateFocused() and performs the action.
        return true;
    }
    return false;
}
