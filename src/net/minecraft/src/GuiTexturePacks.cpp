#include "GuiTexturePacks.h"

#include "ControlIcon.h"
#include "FontRenderer.h"
#include "Gui.h"
#include "GuiButton.h"
#include "GuiYesNo.h"
#include "Minecraft.h"
#include "RenderEngine.h"
#include "SoundManager.h"
#include "StringTranslate.h"
#include "TexturePackBase.h"
#include "TexturePackList.h"
#include "Tessellator.h"
#include "platform/RenderAPI.h"
#include "platform/Input.h"
#include "pc/lwjgl/Keyboard.h"

#include "legacy/LegacyGuiButton.h"
#include "legacy/LegacyMenuHints.h"
#include "legacy/LegacyPanorama.h"
#include "legacy/LegacySceneState.h"
#include "legacy/LegacyUiTexture.h"
#include "legacy/LegacyUiTheme.h"

#include <algorithm>

namespace
{
LegacyUiTexture g_packTickBox("/legacy/tickbox.png");
LegacyUiTexture g_packTickBoxHovered("/legacy/tickbox_hovered.png");
LegacyUiTexture g_packTick("/legacy/tick.png");

// Minimal Modrinth browser shell opened by Square / Download from the internet.
// It mirrors the reference header, tabs and hints; the actual network browser
// is not wired on this tree, so it reports the unavailable state in place.
class GuiTexturePackDownload : public GuiScreen
{
public:
    explicit GuiTexturePackDownload(GuiScreen *parent)
        : parent(parent)
    {
    }

    void initGui() override
    {
        clearControlList();
        const std::string labels[5] = {
            "For 1.5.2", "Popular", "Newest", "Updated", "Followed"
        };
        int_t x = 12;
        for (int_t i = 0; i < 5; ++i)
        {
            LegacyGuiButton *button = new LegacyGuiButton(300 + i, x, 12,
                fontRenderer->getStringWidth(labels[i]) + 12, 14, labels[i]);
            button->setSelected(i == 0);
            button->enabled2 = false;
            controlList.push_back(button);
            x += button->displayString.size() * 4 + 20;
        }
    }

    void drawScreen(int_t mouseX, int_t mouseY, float_t partialTick) override
    {
        drawBackground();
        const int_t px = 4;
        const int_t py = 5;
        const int_t pw = width - 8;
        const int_t ph = height - 28;
        drawLegacyPanel(px, py, pw, ph);
        fontRenderer->drawString("Modrinth texture packs (1.5.2)", px + 8, py + 6, 0xff3f3f3f);
        const std::string page = "Page 1/1";
        fontRenderer->drawString(page, px + pw - 8 - fontRenderer->getStringWidth(page), py + 6, 0xff3f3f3f);
        const std::string message = isSpanish()
            ? "No se pudo conectar con Modrinth."
            : "Unable to connect to Modrinth.";
        drawCenteredString(fontRenderer, message, width / 2, height / 2 - 4, 0xff3f3f3f);

        const char *buttons[3] = {"L1/R1", "D-Pad", "Circle"};
        const std::string b[3] = {buttons[0], buttons[1], buttons[2]};
        std::string actions[3] = {
            isSpanish() ? "Listas" : "Lists",
            isSpanish() ? "Izq/Der: pagina" : "Left/Right: page",
            isSpanish() ? "Volver" : "Back"
        };
        drawControlHintRow(mc, width, legacyHintRowY(height), b, actions, 3);
        GuiScreen::drawScreen(mouseX, mouseY, partialTick);
    }

    void keyTyped(char_t c, int_t key) override
    {
        if (key == 1)
        {
            mc->displayGuiScreen(parent);
            return;
        }
        GuiScreen::keyTyped(c, key);
    }

    void handleSpecializedMenuInput() override
    {
#if PLATFORM_PS2 || PLATFORM_WII || PLATFORM_PSP
        if (platformTextInputExclusive())
            return;
        const PlatformTextInputSnapshot pad = platformTextInputSnapshot(platformMenuPad());
        if ((pad.pressed & PLATFORM_TEXT_CLOSE) != 0)
        {
            if (mc != nullptr && mc->sndManager != nullptr)
                mc->sndManager->playSoundFX("random.back", 1.0f, 1.0f);
            mc->displayGuiScreen(parent);
        }
#endif
    }

private:
    bool isSpanish() const
    {
        return StringTranslate::getInstance()->getCurrentLanguage().rfind("es", 0) == 0;
    }

    void drawLegacyPanel(int_t left, int_t top, int_t w, int_t h)
    {
        const LegacyUiTheme &theme = legacyUiTheme();
        const int_t right = left + w;
        const int_t bottom = top + h;
        const int_t cut = theme.panelCornerCut;
        const auto roundedFill = [cut](int_t l, int_t t, int_t r, int_t b, int_t color)
        {
            Gui::drawRect(l + cut, t, r - cut, b, color);
            Gui::drawRect(l, t + cut, r, b - cut, color);
            Gui::drawRect(l + 1, t + 1, r - 1, t + cut, color);
            Gui::drawRect(l + 1, b - cut, r - 1, b - 1, color);
        };
        roundedFill(left + 2, top + 2, right + 2, bottom + 2, theme.panelDropShadowColor);
        roundedFill(left - 1, top - 1, right + 1, bottom + 1, theme.panelBorderColor);
        roundedFill(left, top, right, bottom, static_cast<int_t>(0xffc4c4c4u));
        Gui::drawRect(left + 2, top + 1, right - 2, top + 2, theme.panelHighlightColor);
        Gui::drawRect(left + 1, top + 2, left + 2, bottom - 2, theme.panelHighlightColor);
        Gui::drawRect(left + 2, bottom - 2, right - 2, bottom - 1, theme.panelShadowColor);
        Gui::drawRect(right - 2, top + 2, right - 1, bottom - 2, theme.panelShadowColor);
    }

    void drawBackground()
    {
        bool drewPanorama = false;
        if (mc != nullptr && mc->renderEngine != nullptr)
        {
            const char *path = legacyPanoramaResourcePath(mc->renderEngine);
            if (!mc->renderEngine->isTextureFailed(path))
                drewPanorama = legacyDrawPanorama(mc, width, height,
                    legacyScenePanoramaTimer(), 0.0f, zLevel);
        }
        if (drewPanorama)
            drawGradientRect(0, 0, width, height, 0x14000000, 0x3c000000);
        else
            drawDefaultBackground();
    }

    GuiScreen *parent;
};
}

GuiTexturePacks::GuiTexturePacks(GuiScreen *guiscreen)
    : guiScreen(guiscreen)
{
}

GuiTexturePacks::~GuiTexturePacks()
{
    packs.clear();
}

bool GuiTexturePacks::isSpanish() const
{
    return StringTranslate::getInstance()->getCurrentLanguage().rfind("es", 0) == 0;
}

std::string GuiTexturePacks::tr(const char *english, const char *spanish) const
{
    return isSpanish() ? spanish : english;
}

void GuiTexturePacks::reloadPacks()
{
    packs.clear();
    if (mc != nullptr && mc->texturePackList != nullptr)
    {
        mc->texturePackList->updateAvailableTexturePacks();
        packs = mc->texturePackList->getAvailableTexturePacks();
    }
    if (packs.empty())
        selectedIndex = -1;
    else
        selectedIndex = std::max<int_t>(0, std::min<int_t>(selectedIndex,
            static_cast<int_t>(packs.size()) - 1));
    if (selectedIndex >= 0 && selectedIndex < static_cast<int_t>(packs.size()) &&
        mc != nullptr && mc->texturePackList != nullptr)
    {
        TexturePackBase *active = mc->texturePackList->getSelectedTexturePack();
        for (int_t i = 0; i < static_cast<int_t>(packs.size()); ++i)
        {
            if (packs[static_cast<std::size_t>(i)] == active)
            {
                selectedIndex = i;
                break;
            }
        }
    }
    scrollRow = 0;
    clampSelection();
}

void GuiTexturePacks::initGui()
{
    clearControlList();
    downloadButton = new LegacyGuiButton(201, 0, 0, 200, 18,
        tr("Download from the internet", "Descargar de internet"));
    controlList.push_back(downloadButton);
    reloadPacks();
    updateControls(computeLayout());
}

void GuiTexturePacks::clampSelection()
{
    if (packs.empty())
    {
        selectedIndex = -1;
        scrollRow = 0;
        return;
    }
    if (selectedIndex < 0)
        selectedIndex = 0;
    if (selectedIndex >= static_cast<int_t>(packs.size()))
        selectedIndex = static_cast<int_t>(packs.size()) - 1;
    const int_t visible = std::min<int_t>(static_cast<int_t>(packs.size()), 4);
    const int_t maxScroll = std::max<int_t>(0, static_cast<int_t>(packs.size()) - visible);
    scrollRow = std::max<int_t>(0, std::min<int_t>(scrollRow, maxScroll));
}

GuiTexturePacks::Layout GuiTexturePacks::computeLayout() const
{
    Layout l;
    const int_t count = std::max<int_t>(1, static_cast<int_t>(packs.size()));
    l.visibleRows = std::min<int_t>(count, 4);
    l.rowPitch = 24;
    l.rowH = 24;
    l.contentH = l.visibleRows * l.rowPitch;
    l.panelW = std::min<int_t>(width - 32, 424);
    l.panelX = (width - l.panelW) / 2;
    l.panelH = 104 + l.contentH;
    const int_t usableH = height - 18;
    l.panelY = std::max<int_t>(0, (usableH - l.panelH) / 2);
    l.titleY = l.panelY + 6;
    l.listX = l.panelX + 9;
    l.listY = l.panelY + 20;
    l.listW = l.panelW - 25;
    l.buttonW = 200;
    l.buttonH = 18;
    l.buttonX = width / 2 - l.buttonW / 2;
    l.buttonY = l.panelY + l.panelH - 27;
    return l;
}

void GuiTexturePacks::updateControls(const Layout &layout)
{
    if (downloadButton != nullptr)
    {
        downloadButton->xPosition = layout.buttonX;
        downloadButton->yPosition = layout.buttonY;
        downloadButton->setButtonSize(layout.buttonW, layout.buttonH);
    }
}

void GuiTexturePacks::setSelectedPackIndex(int_t index)
{
    if (packs.empty())
    {
        selectedIndex = -1;
        return;
    }
    selectedIndex = std::max<int_t>(0, std::min<int_t>(index,
        static_cast<int_t>(packs.size()) - 1));
}

void GuiTexturePacks::applySelectedPack()
{
    if (mc == nullptr || mc->texturePackList == nullptr ||
        selectedIndex < 0 || selectedIndex >= static_cast<int_t>(packs.size()))
        return;
    TexturePackBase *pack = packs[static_cast<std::size_t>(selectedIndex)];
    if (mc->texturePackList->getSelectedTexturePack() == pack)
        return;
    mc->texturePackList->setTexturePack(pack);
    mc->refreshResources();
    if (mc->sndManager != nullptr)
        mc->sndManager->playSoundFX("random.click", 1.0f, 1.0f);
}

void GuiTexturePacks::selectIndex(int_t index, bool ensureVisible)
{
    if (packs.empty())
    {
        selectedIndex = -1;
        return;
    }
    const int_t count = static_cast<int_t>(packs.size());
    index = ((index % count) + count) % count;
    selectedIndex = index;
    if (!ensureVisible)
        return;
    const int_t visible = std::min<int_t>(count, 4);
    if (selectedIndex < scrollRow)
        scrollRow = selectedIndex;
    else if (selectedIndex >= scrollRow + visible)
        scrollRow = selectedIndex - visible + 1;
    const int_t maxScroll = std::max<int_t>(0, count - visible);
    scrollRow = std::max<int_t>(0, std::min<int_t>(scrollRow, maxScroll));
}

void GuiTexturePacks::deleteSelected()
{
    if (selectedIndex < 0 || selectedIndex >= static_cast<int_t>(packs.size()))
        return;
    TexturePackBase *pack = packs[static_cast<std::size_t>(selectedIndex)];
    if (pack == nullptr || pack->isDefault())
        return;
    if (mc != nullptr && mc->sndManager != nullptr)
        mc->sndManager->playSoundFX("random.click", 1.0f, 1.0f);
    mc->displayGuiScreen(new GuiYesNo(this,
        tr("Delete this texture pack?", "Borrar este texture pack?"),
        pack->texturePackFileName,
        tr("Delete", "Eliminar"), tr("Cancel", "Cancelar"), 1));
}

void GuiTexturePacks::openDownload()
{
    if (mc != nullptr && mc->sndManager != nullptr)
        mc->sndManager->playSoundFX("random.click", 1.0f, 1.0f);
    mc->displayGuiScreen(new GuiTexturePackDownload(this));
}

void GuiTexturePacks::closeScreen()
{
    if (mc != nullptr && mc->sndManager != nullptr)
        mc->sndManager->playSoundFX("random.back", 1.0f, 1.0f);
    mc->displayGuiScreen(guiScreen);
}

void GuiTexturePacks::actionPerformed(GuiButton *guibutton)
{
    if (guibutton == nullptr || !guibutton->enabled || !guibutton->enabled2)
        return;
    if (guibutton->id == 201)
        openDownload();
}

void GuiTexturePacks::confirmClicked(bool confirmed, int_t id)
{
    if (confirmed && id == 1 && mc != nullptr && mc->texturePackList != nullptr &&
        selectedIndex >= 0 && selectedIndex < static_cast<int_t>(packs.size()))
    {
        TexturePackBase *pack = packs[static_cast<std::size_t>(selectedIndex)];
        if (pack != nullptr && !pack->isDefault())
        {
            mc->texturePackList->deleteTexturePack(pack);
            mc->refreshResources();
            selectedIndex = 0;
            reloadPacks();
        }
    }
    mc->displayGuiScreen(this);
}

void GuiTexturePacks::updateScreen()
{
    GuiScreen::updateScreen();
    clampSelection();
    updateControls(computeLayout());
}

void GuiTexturePacks::keyTyped(char_t c, int_t key)
{
    if (key == 1)
    {
        closeScreen();
        return;
    }
    if (key == lwjgl::Keyboard::KEY_UP)
    {
        selectIndex(selectedIndex - 1, true);
        if (mc != nullptr && mc->sndManager != nullptr)
            mc->sndManager->playSoundFX("random.focus", 1.0f, 1.0f);
        return;
    }
    if (key == lwjgl::Keyboard::KEY_DOWN)
    {
        selectIndex(selectedIndex + 1, true);
        if (mc != nullptr && mc->sndManager != nullptr)
            mc->sndManager->playSoundFX("random.focus", 1.0f, 1.0f);
        return;
    }
    if (key == lwjgl::Keyboard::KEY_RETURN || key == lwjgl::Keyboard::KEY_SPACE)
    {
        applySelectedPack();
        return;
    }
    if (key == lwjgl::Keyboard::KEY_T || key == lwjgl::Keyboard::KEY_DELETE)
    {
        deleteSelected();
        return;
    }
    if (key == lwjgl::Keyboard::KEY_Q)
    {
        openDownload();
        return;
    }
    GuiScreen::keyTyped(c, key);
}

void GuiTexturePacks::handleSpecializedMenuInput()
{
#if PLATFORM_PS2 || PLATFORM_WII || PLATFORM_PSP
    if (platformTextInputExclusive())
        return;
    const PlatformTextInputSnapshot pad = platformTextInputSnapshot(platformMenuPad());
    if (pad.pressed == 0)
        return;
    const std::uint32_t pressed = pad.pressed;
    if ((pressed & PLATFORM_TEXT_CLOSE) != 0)
    {
        closeScreen();
        return;
    }
    if ((pressed & PLATFORM_TEXT_UP) != 0 && !packs.empty())
    {
        selectIndex(selectedIndex - 1, true);
        if (mc != nullptr && mc->sndManager != nullptr)
            mc->sndManager->playSoundFX("random.focus", 1.0f, 1.0f);
    }
    if ((pressed & PLATFORM_TEXT_DOWN) != 0 && !packs.empty())
    {
        selectIndex(selectedIndex + 1, true);
        if (mc != nullptr && mc->sndManager != nullptr)
            mc->sndManager->playSoundFX("random.focus", 1.0f, 1.0f);
    }
    if ((pressed & PLATFORM_TEXT_TYPE) != 0)
        applySelectedPack();
    if ((pressed & PLATFORM_TEXT_BACK) != 0)
    {
        openDownload();
        return;
    }
    if ((pressed & PLATFORM_TEXT_SHIFT) != 0)
    {
        deleteSelected();
        return;
    }
#endif
}

void GuiTexturePacks::mouseClicked(int_t x, int_t y, int_t button)
{
    for (GuiButton *control : controlList)
    {
        if (control != nullptr && control->mousePressed(mc, x, y))
        {
            GuiScreen::mouseClicked(x, y, button);
            return;
        }
    }
    const Layout layout = computeLayout();
    for (int_t slot = 0; slot < layout.visibleRows; ++slot)
    {
        const int_t packIndex = scrollRow + slot;
        if (packIndex < 0 || packIndex >= static_cast<int_t>(packs.size()))
            break;
        const int_t rowY = layout.listY + slot * layout.rowPitch;
        if (x >= layout.listX && x < layout.listX + layout.listW &&
            y >= rowY && y < rowY + layout.rowH)
        {
            selectIndex(packIndex, false);
            if (x >= layout.listX + layout.listW - 16)
                applySelectedPack();
            else if (mc != nullptr && mc->sndManager != nullptr)
                mc->sndManager->playSoundFX("random.click", 1.0f, 1.0f);
            return;
        }
    }
}

std::string GuiTexturePacks::fitText(const std::string &text, int_t maxWidth) const
{
    if (fontRenderer == nullptr || maxWidth <= 0)
        return "";
    if (fontRenderer->getStringWidth(text) <= maxWidth)
        return text;
    const std::string ellipsis = "...";
    const int_t ellipsisWidth = fontRenderer->getStringWidth(ellipsis);
    if (maxWidth <= ellipsisWidth)
        return "";
    std::string trimmed = fontRenderer->trimStringToWidth(text, maxWidth - ellipsisWidth);
    while (!trimmed.empty() && fontRenderer->getStringWidth(trimmed) + ellipsisWidth > maxWidth)
        trimmed.pop_back();
    return trimmed + ellipsis;
}

void GuiTexturePacks::drawEmbossed(const std::string &text, int_t x, int_t y, int_t color) const
{
    if (fontRenderer == nullptr || text.empty())
        return;
    fontRenderer->drawString(text, x + 1, y + 1, static_cast<int_t>(0xff2a2a2au));
    fontRenderer->drawString(text, x, y, color);
}

void GuiTexturePacks::drawBackgroundScreen(float_t partialTick)
{
    bool drewPanorama = false;
    if (mc != nullptr && mc->renderEngine != nullptr)
    {
        const char *path = legacyPanoramaResourcePath(mc->renderEngine);
        if (!mc->renderEngine->isTextureFailed(path))
        {
            drewPanorama = legacyDrawPanorama(mc, width, height,
                legacyScenePanoramaTimer(), partialTick, zLevel);
        }
    }
    if (drewPanorama)
        drawGradientRect(0, 0, width, height, static_cast<int_t>(0x14000000u),
            static_cast<int_t>(0x3c000000u));
    else
        drawDefaultBackground();
}

void GuiTexturePacks::drawPanelFrame(const Layout &layout) const
{
    const LegacyUiTheme &theme = legacyUiTheme();
    const int_t left = layout.panelX;
    const int_t top = layout.panelY;
    const int_t right = left + layout.panelW;
    const int_t bottom = top + layout.panelH;
    const int_t cut = theme.panelCornerCut;
    const auto roundedFill = [cut](int_t l, int_t t, int_t r, int_t b, int_t color)
    {
        Gui::drawRect(l + cut, t, r - cut, b, color);
        Gui::drawRect(l, t + cut, r, b - cut, color);
        Gui::drawRect(l + 1, t + 1, r - 1, t + cut, color);
        Gui::drawRect(l + 1, b - cut, r - 1, b - 1, color);
    };
    roundedFill(left + 2, top + 2, right + 2, bottom + 2, theme.panelDropShadowColor);
    roundedFill(left - 1, top - 1, right + 1, bottom + 1, theme.panelBorderColor);
    roundedFill(left, top, right, bottom, static_cast<int_t>(0xffc4c4c4u));
    Gui::drawRect(left + 2, top + 1, right - 2, top + 2, theme.panelHighlightColor);
    Gui::drawRect(left + 1, top + 2, left + 2, bottom - 2, theme.panelHighlightColor);
    Gui::drawRect(left + 2, bottom - 2, right - 2, bottom - 1, theme.panelShadowColor);
    Gui::drawRect(right - 2, top + 2, right - 1, bottom - 2, theme.panelShadowColor);
}

void GuiTexturePacks::drawRow(const Layout &layout, int_t slot, int_t packIndex, bool selected)
{
    if (packIndex < 0 || packIndex >= static_cast<int_t>(packs.size()) || mc == nullptr)
        return;
    TexturePackBase *pack = packs[static_cast<std::size_t>(packIndex)];
    if (pack == nullptr)
        return;
    const int_t x = layout.listX;
    const int_t y = layout.listY + slot * layout.rowPitch;
    const int_t w = layout.listW;
    const int_t h = layout.rowH;

    drawRect(x, y, x + w, y + h, static_cast<int_t>(0xff000000u));
    if (selected)
    {
        drawGradientRect(x + 1, y + 1, x + w - 1, y + h - 1,
            static_cast<int_t>(0xff858ba4u), static_cast<int_t>(0xff727995u));
        drawRect(x + 1, y + 1, x + w - 1, y + 2, static_cast<int_t>(0xffc7cbdeu));
        drawRect(x + 1, y + 1, x + 2, y + h - 1, static_cast<int_t>(0xffb0b6d2u));
        drawRect(x + 1, y + h - 2, x + w - 1, y + h - 1, static_cast<int_t>(0xff575e7du));
        drawRect(x + w - 2, y + 1, x + w - 1, y + h - 1, static_cast<int_t>(0xff575e7du));
    }
    else
    {
        drawRect(x + 1, y + 1, x + w - 1, y + h - 1, static_cast<int_t>(0xff6a6a6au));
        drawRect(x + 1, y + 1, x + w - 1, y + 2, static_cast<int_t>(0xffa8a8a8u));
        drawRect(x + 1, y + 1, x + 2, y + h - 1, static_cast<int_t>(0xffa8a8a8u));
        drawRect(x + 1, y + h - 2, x + w - 1, y + h - 1, static_cast<int_t>(0xff515151u));
        drawRect(x + w - 2, y + 1, x + w - 1, y + h - 1, static_cast<int_t>(0xff515151u));
    }

    // 16x16 pack thumbnail
    const int_t thumbX = x + 5;
    const int_t thumbY = y + (h - 16) / 2;
    pack->bindThumbnailTexture(mc);
    renderColor4f(1.0f, 1.0f, 1.0f, 1.0f);
    Tessellator *tess = &Tessellator::instance;
    tess->startDrawingQuads();
    tess->setColorOpaque_I(0xffffff);
    tess->addVertexWithUV(thumbX, thumbY + 16, 0.0, 0.0, 1.0);
    tess->addVertexWithUV(thumbX + 16, thumbY + 16, 0.0, 1.0, 1.0);
    tess->addVertexWithUV(thumbX + 16, thumbY, 0.0, 1.0, 0.0);
    tess->addVertexWithUV(thumbX, thumbY, 0.0, 0.0, 0.0);
    tess->draw();

    const int_t boxX = x + w - 16;
    const int_t boxY = y + (h - 12) / 2;
    const int_t textX = x + 28;
    const int_t maxTextW = std::max<int_t>(8, boxX - textX - 4);
    const int_t titleColor = selected ? static_cast<int_t>(0xffffff00u)
                                      : static_cast<int_t>(0xfff0f0f0u);
    const int_t descColor = selected ? static_cast<int_t>(0xffe8e8e8u)
                                     : static_cast<int_t>(0xffc7c7c7u);
    const int_t titleY = y + 3;
    const int_t descY = y + 13;
    drawEmbossed(fitText(pack->texturePackFileName, maxTextW), textX, titleY, titleColor);
    drawEmbossed(fitText(pack->firstDescriptionLine, maxTextW), textX, descY, descColor);

    const bool active = mc->texturePackList != nullptr &&
        mc->texturePackList->getSelectedTexturePack() == pack;
    const int_t tickBoxTex = (selected ? g_packTickBoxHovered : g_packTickBox).resolve(mc->renderEngine);
    if (tickBoxTex >= 0)
        legacyDrawUiTexture(tickBoxTex, boxX, boxY, 12, 12, zLevel);
    else
    {
        drawRect(boxX, boxY, boxX + 12, boxY + 12, static_cast<int_t>(0xff303030u));
        drawRect(boxX + 1, boxY + 1, boxX + 11, boxY + 11,
            selected ? static_cast<int_t>(0xff7f87bfu) : static_cast<int_t>(0xff878787u));
        drawRect(boxX + 1, boxY + 10, boxX + 11, boxY + 11, static_cast<int_t>(0xfff0f0f0u));
    }
    if (active)
    {
        const int_t tickTex = g_packTick.resolve(mc->renderEngine);
        if (tickTex >= 0)
            legacyDrawUiTexture(tickTex, boxX - 1, boxY - 3, 16, 14, zLevel);
        else
        {
            drawRect(boxX + 2, boxY + 4, boxX + 4, boxY + 6, static_cast<int_t>(0xffffff00u));
            drawRect(boxX + 4, boxY + 5, boxX + 6, boxY + 8, static_cast<int_t>(0xffffff00u));
            drawRect(boxX + 6, boxY + 2, boxX + 8, boxY + 7, static_cast<int_t>(0xffffff00u));
        }
    }
}

void GuiTexturePacks::drawScrollBar(const Layout &layout, int_t totalRows, int_t scrolledRow) const
{
    if (totalRows <= layout.visibleRows)
        return;
    const int_t x = layout.listX + layout.listW + 3;
    const int_t y = layout.listY;
    const int_t trackH = layout.visibleRows * layout.rowPitch - 2;
    const int_t totalContent = totalRows * layout.rowPitch;
    int_t thumbH = totalContent > 0 ? (trackH * trackH) / totalContent : trackH;
    if (thumbH < 12)
        thumbH = 12;
    const int_t maxScroll = std::max<int_t>(0, totalContent - trackH);
    const int_t offset = maxScroll > 0
        ? ((scrolledRow * layout.rowPitch) * (trackH - thumbH)) / maxScroll
        : 0;
    drawRect(x, y, x + 4, y + trackH, static_cast<int_t>(0xff383838u));
    drawRect(x + 1, y + 1, x + 3, y + trackH - 1, static_cast<int_t>(0xff898989u));
    drawRect(x + 1, y + offset, x + 3, y + offset + thumbH, static_cast<int_t>(0xffb0b0b0u));
    drawRect(x + 1, y + offset, x + 2, y + offset + thumbH, static_cast<int_t>(0xffedededu));
}

void GuiTexturePacks::drawScreen(int_t mouseX, int_t mouseY, float_t partialTick)
{
    drawBackgroundScreen(partialTick);
    clampSelection();
    const Layout layout = computeLayout();
    updateControls(layout);
    drawPanelFrame(layout);

    std::string title = StringTranslate::getInstance()->translateKey("texturePack.title");
    if (title.empty() || title == "texturePack.title")
        title = "Select Texture Pack";
    drawCenteredString(fontRenderer, title, width / 2, layout.titleY,
        static_cast<int_t>(0xff3f3f3fu));

    for (int_t slot = 0; slot < layout.visibleRows; ++slot)
    {
        const int_t packIndex = scrollRow + slot;
        if (packIndex < 0 || packIndex >= static_cast<int_t>(packs.size()))
            break;
        drawRow(layout, slot, packIndex, packIndex == selectedIndex);
    }
    drawScrollBar(layout, static_cast<int_t>(packs.size()), scrollRow);

    std::string buttons[5] = {"D-Pad", "Cross", "Square", "Triangle", "Circle"};
    std::string actions[5] = {
        tr("Move", "Mover"),
        tr("Use", "Usar"),
        tr("Download", "Descargar"),
        tr("Delete", "Eliminar"),
        tr("Back", "Volver")
    };
    drawControlHintRow(mc, width, legacyHintRowY(height), buttons, actions, 5);

    GuiScreen::drawScreen(mouseX, mouseY, partialTick);
}
