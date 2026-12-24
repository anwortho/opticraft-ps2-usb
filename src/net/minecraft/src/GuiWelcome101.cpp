#include "GuiWelcome101.h"

#include "Minecraft.h"
#include "GameSettings.h"
#include "GuiMainMenu.h"
#include "FontRenderer.h"
#include "RenderEngine.h"
#include "platform/RenderAPI.h"
#include "platform/Storage.h"
#include "legacy/LegacyUiTexture.h"
#include "java/File.h"
#include "pc/lwjgl/Keyboard.h"

#if PLATFORM_PS2 || PLATFORM_WII || PLATFORM_PSP
#include "platform/Input.h"
#endif

#include <algorithm>
#include <cstdio>

namespace
{
bool s_offeredThisSession = false;

std::string markerPath()
{
    File *dir = Minecraft::getMinecraftDir();
    if (dir == nullptr)
        return {};
    return PlatformStorage::join(dir->toString(), "och101_welcome.flag");
}
}

GuiWelcome101::GuiWelcome101(GuiScreen *parent)
    : parentScreen(parent)
    , m_focus(0)
    , m_panel()
    , m_continueButton()
    , m_humButton()
    , m_buttonHeight(0)
{
}

bool GuiWelcome101::hasBeenAcknowledged(Minecraft *minecraft)
{
    if (minecraft == nullptr || minecraft->gameSettings == nullptr)
        return true;
    if (minecraft->gameSettings->welcome101Seen)
        return true;
    const std::string path = markerPath();
    return !path.empty() && PlatformStorage::exists(path);
}

bool GuiWelcome101::tryOffer(Minecraft *minecraft)
{
    if (s_offeredThisSession || hasBeenAcknowledged(minecraft))
        return false;
    s_offeredThisSession = true;
    return true;
}

void GuiWelcome101::dismiss()
{
    if (mc != nullptr && mc->gameSettings != nullptr)
    {
        mc->gameSettings->welcome101Seen = true;
        mc->gameSettings->saveOptions();
    }

    const std::string path = markerPath();
    if (!path.empty())
        PlatformStorage::writeFile(path, "seen", 4);

    if (mc != nullptr)
    {
        if (parentScreen != nullptr)
            mc->displayGuiScreen(parentScreen);
        else
            mc->displayGuiScreen(new GuiMainMenu());
    }
}

void GuiWelcome101::initGui()
{
    m_focus = 0;
    computePanel(width, height);
}

void GuiWelcome101::computePanel(int_t screenWidth, int_t screenHeight)
{
    const int_t panelW = std::max<int_t>(1, std::min<int_t>(screenWidth - 40, 560));
    const int_t panelH = std::max<int_t>(1, std::min<int_t>(screenHeight - 48, 350));
    m_panel = {(screenWidth - panelW) / 2, (screenHeight - panelH) / 2, panelW, panelH};

    m_buttonHeight = panelH < 260 ? 20 : 26;
    const int_t gap = 12;
    const int_t buttonW = std::max<int_t>(1, (panelW - 36 - gap) / 2);
    const int_t buttonY = m_panel.bottom() - m_buttonHeight - 12;
    m_continueButton = {m_panel.x + 12, buttonY, buttonW, m_buttonHeight};
    m_humButton = {m_continueButton.right() + gap, buttonY, buttonW, m_buttonHeight};
}

void GuiWelcome101::updateScreen()
{
#if PLATFORM_PS2 || PLATFORM_WII || PLATFORM_PSP
    if (mc == nullptr)
        return;
    const PlatformTextInputSnapshot pad = platformTextInputSnapshot(platformMenuPad());
    if ((pad.pressed & PLATFORM_TEXT_LEFT) != 0 || (pad.pressed & PLATFORM_TEXT_RIGHT) != 0)
        m_focus = 1 - m_focus;
    if ((pad.pressed & PLATFORM_TEXT_TYPE) != 0)
        dismiss();
#endif
}

void GuiWelcome101::keyTyped(char_t, int_t key)
{
    if (key == lwjgl::Keyboard::KEY_LEFT || key == lwjgl::Keyboard::KEY_RIGHT)
    {
        m_focus = 1 - m_focus;
        return;
    }
    if (key == lwjgl::Keyboard::KEY_RETURN || key == lwjgl::Keyboard::KEY_SPACE)
        dismiss();
}

void GuiWelcome101::mouseClicked(int_t x, int_t y, int_t button)
{
    if (button != 0)
        return;
    computePanel(width, height);
    if (m_continueButton.contains(x, y) || m_humButton.contains(x, y))
        dismiss();
}

void GuiWelcome101::drawFeatureImage(const char *path, const NewMainMenuRect &box)
{
    drawRect(box.x - 1, box.y - 1, box.right() + 1, box.bottom() + 1, 0xff000000);
    if (mc == nullptr || mc->renderEngine == nullptr || path == nullptr || !mc->renderEngine->hasResource(path))
    {
        drawRect(box.x, box.y, box.right(), box.bottom(), 0xff303030);
        return;
    }

    const int_t texture = mc->renderEngine->getTexture(path);
    int_t texW = 0;
    int_t texH = 0;
    if (texture < 0 || !mc->renderEngine->getTextureDimensions(texture, &texW, &texH) || texW <= 0 || texH <= 0)
    {
        drawRect(box.x, box.y, box.right(), box.bottom(), 0xff303030);
        return;
    }

    const float scale = std::min(static_cast<float>(box.w) / static_cast<float>(texW),
                                 static_cast<float>(box.h) / static_cast<float>(texH));
    const int_t drawW = std::max<int_t>(1, static_cast<int_t>(static_cast<float>(texW) * scale));
    const int_t drawH = std::max<int_t>(1, static_cast<int_t>(static_cast<float>(texH) * scale));
    const int_t drawX = box.x + (box.w - drawW) / 2;
    const int_t drawY = box.y + (box.h - drawH) / 2;
    legacyDrawUiTexture(texture, drawX, drawY, drawW, drawH, zLevel);
}

void GuiWelcome101::drawWrappedText(const std::string &text, int_t x, int_t y,
                                    int_t maxWidth, int_t lineHeight, int_t color)
{
    if (fontRenderer == nullptr)
        return;

    std::string line;
    std::string word;
    auto flushWord = [&]()
    {
        if (word.empty())
            return;
        const std::string candidate = line.empty() ? word : line + " " + word;
        if (!line.empty() && fontRenderer->getStringWidth(candidate) > maxWidth)
        {
            fontRenderer->drawString(line, x, y, color);
            y += lineHeight;
            line = word;
        }
        else
        {
            line = candidate;
        }
        word.clear();
    };

    for (char c : text)
    {
        if (c == ' ')
            flushWord();
        else
            word += c;
    }
    flushWord();
    if (!line.empty())
        fontRenderer->drawString(line, x, y, color);
}

void GuiWelcome101::drawScreen(int_t mouseX, int_t mouseY, float_t partialTick)
{
    if (parentScreen != nullptr)
        parentScreen->drawScreen(mouseX, mouseY, partialTick);

    drawGradientRect(0, 0, width, height,
                     static_cast<int_t>(0xa0000000u), static_cast<int_t>(0xc0000000u));

    computePanel(width, height);
    if (mc != nullptr && mc->renderEngine != nullptr &&
        mc->renderEngine->hasResource("/gui/newmainmenu/welcome_panel.png"))
    {
        const int_t panelTexture = mc->renderEngine->getTexture("/gui/newmainmenu/welcome_panel.png");
        legacyDrawUiTextureNineSlice(panelTexture, m_panel.x, m_panel.y,
                                     m_panel.w, m_panel.h, 24, 24, 4, zLevel);
    }
    else
    {
        drawGradientRect(m_panel.x, m_panel.y, m_panel.right(), m_panel.bottom(),
                         0xffb2b2b6, 0xff48484e);
    }

    if (fontRenderer == nullptr)
        return;

    const float titleScale = m_panel.w >= 520 ? 1.75f : 1.2f;
    const std::string title = "Welcome to OCH 112.0!";
    renderPushMatrix();
    renderTranslate(static_cast<float>(m_panel.x + m_panel.w / 2),
                    static_cast<float>(m_panel.y + 12), 0.0f);
    renderScale(titleScale, titleScale, 1.0f);
    fontRenderer->drawString(title,
        -fontRenderer->getStringWidth(title) / 2, 0, 0xffffffff);
    renderPopMatrix();

    const int_t contentTop = m_panel.y + 12 + static_cast<int_t>(8 * titleScale) + 8;
    const int_t contentBottom = m_continueButton.y - 10;
    const int_t rowHeight = std::max<int_t>(1, (contentBottom - contentTop) / 3);
    const int_t imageW = std::min<int_t>(140, std::max<int_t>(48, m_panel.w / 4));
    const int_t imageH = std::max<int_t>(24, rowHeight - 6);
    const int_t imageX = m_panel.x + 12;
    const int_t textX = imageX + imageW + 12;
    const int_t textWidth = std::max<int_t>(1, m_panel.right() - 12 - textX);
    const int_t lineHeight = m_panel.h < 260 ? 8 : 11;

    const char *images[3] = {
        "/gui/newmainmenu/welcome_blocks.png",
        "/gui/newmainmenu/welcome_copper.png",
        "/gui/newmainmenu/welcome_netherite.png"
    };
    const char *texts[3] = {
        "Explore over 300 new blocks in Creative Mode...",
        "...or mine for copper in the deep caverns...",
        "...or descend into the perilous Nether to uncover the mysteries of netherite!"
    };

    for (int_t i = 0; i < 3; ++i)
    {
        const int_t rowY = contentTop + i * rowHeight;
        const NewMainMenuRect imageBox{imageX, rowY + (rowHeight - imageH) / 2, imageW, imageH};
        drawFeatureImage(images[i], imageBox);
        drawWrappedText(texts[i], textX, rowY + 2, textWidth, lineHeight, 0xfff0f0f0);
    }

    const bool continueSelected = m_focus == 0;
    const int_t continueTexture = mc->renderEngine != nullptr
        ? mc->renderEngine->getTexture(continueSelected
            ? "/gui/newmainmenu/button_play.png" : "/gui/newmainmenu/button_exit.png")
        : -1;
    const int_t humTexture = mc->renderEngine != nullptr
        ? mc->renderEngine->getTexture(!continueSelected
            ? "/gui/newmainmenu/button_play.png" : "/gui/newmainmenu/button_exit.png")
        : -1;
    if (continueTexture >= 0)
        legacyDrawUiTextureNineSlice(continueTexture, m_continueButton.x, m_continueButton.y,
                                     m_continueButton.w, m_continueButton.h, 24, 24, 4, zLevel);
    if (humTexture >= 0)
        legacyDrawUiTextureNineSlice(humTexture, m_humButton.x, m_humButton.y,
                                     m_humButton.w, m_humButton.h, 24, 24, 4, zLevel);

    const std::string continueLabel = "Continue";
    const std::string humLabel = "Hum...?";
    fontRenderer->drawString(continueLabel,
        m_continueButton.x + (m_continueButton.w - fontRenderer->getStringWidth(continueLabel)) / 2,
        m_continueButton.y + (m_continueButton.h - 8) / 2,
        continueSelected ? 0xffffffff : 0xff303030);
    fontRenderer->drawString(humLabel,
        m_humButton.x + (m_humButton.w - fontRenderer->getStringWidth(humLabel)) / 2,
        m_humButton.y + (m_humButton.h - 8) / 2,
        continueSelected ? 0xff303030 : 0xffffffff);
}

bool GuiWelcome101::doesGuiPauseGame()
{
    return false;
}
