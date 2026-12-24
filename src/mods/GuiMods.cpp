#include "GuiMods.h"

#include "ModIcons.h"
#include "mods/ModManager.h"

#include "ControlIcon.h"
#include "FontRenderer.h"
#include "Gui.h"
#include "GuiButton.h"
#include "GuiTextField.h"
#include "GuiTexturePacks.h"
#include "Minecraft.h"
#include "RenderEngine.h"
#include "SoundManager.h"
#include "StringTranslate.h"
#include "platform/Input.h"
#include "pc/lwjgl/Keyboard.h"

#include "legacy/LegacyGuiButton.h"
#include "legacy/LegacyMenuHints.h"
#include "legacy/LegacyPanorama.h"
#include "legacy/LegacySceneState.h"
#include "legacy/LegacyUiTexture.h"
#include "legacy/LegacyUiTheme.h"

#include <algorithm>
#include <cctype>

namespace
{
LegacyUiTexture g_modTickBox("/legacy/tickbox.png");
LegacyUiTexture g_modTickBoxHovered("/legacy/tickbox_hovered.png");
LegacyUiTexture g_modTick("/legacy/tick.png");

std::string lowerAscii(const std::string &s)
{
    std::string out = s;
    std::transform(out.begin(), out.end(), out.begin(),
        [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return out;
}

void drawDarkHintRow(Minecraft *mc, int_t width, int_t y,
    const std::string *buttons, const std::string *actions, int_t count)
{
    if (mc == nullptr || mc->fontRenderer == nullptr || count < 1 || count > 8)
        return;
    FontRenderer *font = mc->fontRenderer;
    ControlIcon icons[8], secondIcons[8];
    int_t iconWidths[8] = {};
    int_t widths[8] = {};
    std::string texts[8];
    int_t total = 0;
    const int_t cellLimit = std::max<int_t>(1, (width - 16 - (count - 1) * 6) / count);
    for (int_t i = 0; i < count; ++i)
    {
        icons[i] = controlIconTexture(mc, buttons[i]);
        const auto separator = buttons[i].find('/');
        if (icons[i].texture < 0 && separator != std::string::npos)
        {
            const auto first = controlIconTexture(mc, buttons[i].substr(0, separator));
            const auto second = controlIconTexture(mc, buttons[i].substr(separator + 1));
            if (first.texture >= 0 && second.texture >= 0)
            {
                icons[i] = first;
                secondIcons[i] = second;
            }
        }
        iconWidths[i] = icons[i].texture >= 0 ? (secondIcons[i].texture >= 0 ? 30 : 15) : 0;
        texts[i] = font->trimStringToWidth(actions[i], std::max<int_t>(1, cellLimit - iconWidths[i]));
        widths[i] = font->getStringWidth(texts[i]) + iconWidths[i];
        total += widths[i];
    }
    int_t x = std::max<int_t>(8, (width - total - (count - 1) * 6) / 2);
    for (int_t i = 0; i < count; ++i)
    {
        if (icons[i].texture >= 0)
            drawControlIcon(mc, icons[i], x, y - 2);
        if (secondIcons[i].texture >= 0)
            drawControlIcon(mc, secondIcons[i], x + 15, y - 2);
        font->drawString(texts[i], x + iconWidths[i], y, 0xff3f3f3f);
        x += widths[i] + 6;
    }
}
}

GuiMods::GuiMods(GuiScreen *parent)
    : parentScreen(parent)
{
}

GuiMods::~GuiMods()
{
    if (searchField != nullptr)
    {
        if (searchField->getFocused())
            searchField->setFocused(false);
        delete searchField;
        searchField = nullptr;
    }
}

bool GuiMods::isSpanish() const
{
    const std::string &language = StringTranslate::getInstance()->getCurrentLanguage();
    return language.rfind("es", 0) == 0;
}

std::string GuiMods::tr(const char *english, const char *spanish) const
{
    return isSpanish() ? spanish : english;
}

void GuiMods::initGui()
{
    clearControlList();
    if (searchField != nullptr)
    {
        if (searchField->getFocused())
            searchField->setFocused(false);
        delete searchField;
        searchField = nullptr;
    }

    const std::string labels[3] = {
        tr("All", "Todos"),
        tr("Active", "Activos"),
        tr("Avail.", "Disp.")
    };
    const int_t ids[3] = {101, 102, 103};
    for (int_t i = 0; i < 3; ++i)
    {
        tabButtons[i] = new LegacyGuiButton(ids[i], 0, 0, 24, 14, labels[i]);
        controlList.push_back(tabButtons[i]);
    }
    actionButton = new LegacyGuiButton(104, 0, 0, 166, 16,
        tr("Install / Enable", "Instalar / Activar"));
    controlList.push_back(actionButton);

    searchField = new GuiTextField(this, fontRenderer, 0, 0, 1, 1, searchQuery);
    searchField->setEnableBackgroundDrawing(false);
    searchField->setMaxStringLength(32);
    searchField->setCanLoseFocus(true);
    lastFieldText = searchQuery;

    rebuildEntries();
    clampSelection();
    updateControls(computeLayout());
}

void GuiMods::onGuiClosed()
{
    if (searchField != nullptr && searchField->getFocused())
        searchField->setFocused(false);
    ModManager::getInstance().save();
}

void GuiMods::syncSearchText()
{
    if (searchField == nullptr)
        return;
    const std::string current(searchField->getText());
    if (current == lastFieldText)
        return;
    lastFieldText = current;
    if (searchQuery != current)
    {
        searchQuery = current;
        selectedIndex = entries.empty() ? -1 : 0;
        scrollRow = 0;
    }
}

void GuiMods::rebuildEntries()
{
    entries.clear();
    const std::string query = lowerAscii(searchQuery);
    ModManager &manager = ModManager::getInstance();
    const auto &mods = manager.getMods();
    entries.reserve(mods.size());
    for (const auto &mod : mods)
    {
        if (!mod)
            continue;
        const bool enabled = mod->isEnabled();
        if (selectedTab == 1 && !enabled)
            continue;
        if (selectedTab == 2 && enabled)
            continue;
        Entry entry;
        entry.id = mod->getId();
        entry.name = mod->getName();
        entry.version = mod->getVersion();
        entry.description = mod->getDescription();
        entry.author = mod->getAuthor();
        entry.enabled = enabled;
        entry.hasSettings = mod->hasSettings();
        if (!query.empty() && lowerAscii(entry.name).find(query) == std::string::npos)
            continue;
        entries.push_back(std::move(entry));
    }
}

void GuiMods::clampSelection()
{
    if (entries.empty())
    {
        selectedIndex = -1;
        scrollRow = 0;
        return;
    }
    if (selectedIndex < 0)
        selectedIndex = 0;
    if (selectedIndex >= static_cast<int_t>(entries.size()))
        selectedIndex = static_cast<int_t>(entries.size()) - 1;
    const int_t maxRows = width >= 380 ? 7 : 6;
    const int_t visible = std::min<int_t>(static_cast<int_t>(entries.size()), maxRows);
    const int_t maxScroll = std::max<int_t>(0, static_cast<int_t>(entries.size()) - visible);
    scrollRow = std::max<int_t>(0, std::min<int_t>(scrollRow, maxScroll));
}

GuiMods::Layout GuiMods::computeLayout() const
{
    Layout l;
    const int_t count = static_cast<int_t>(entries.size());
    l.full = width >= 380;
    const int_t maxRows = l.full ? 7 : 6;
    l.rowPitch = 24;
    l.rowH = 22;
    l.visibleRows = count > 0 ? std::min<int_t>(count, maxRows) : 0;
    const int_t rowsH = l.visibleRows > 0 ? l.visibleRows * l.rowPitch - 2 : 0;
    const int_t minContent = 70;
    if (l.full)
    {
        l.contentH = count > 0 ? std::max<int_t>(rowsH, minContent) : minContent;
        l.panelH = 42 + l.contentH + 20;
        l.panelX = 4;
        l.panelW = width - 8;
    }
    else
    {
        // 4:3 compact reference: full-width rows, a bottom detail strip and a
        // slightly narrower centred panel (300 px on a 320 px canvas).
        l.contentH = count > 0 ? std::max<int_t>(rowsH + 26, minContent) : minContent;
        l.panelH = 42 + l.contentH + 20;
        l.panelW = std::max<int_t>(1, width - 20);
        l.panelX = (width - l.panelW) / 2;
    }
    const int_t usableH = height - 18;
    l.panelY = std::max<int_t>(0, (usableH - l.panelH) / 2);

    l.titleX = l.panelX + 8;
    l.titleY = l.panelY + 9;
    l.tabY = l.panelY + 6;
    l.tabH = 14;

    const int_t contentLeft = l.panelX + 8;
    const int_t contentRight = l.panelX + l.panelW - 8;
    l.searchX = l.panelX + 9;
    l.searchY = l.panelY + 25;
    l.searchW = l.panelW - 18;
    l.searchH = 12;

    l.listX = contentLeft;
    l.listY = l.panelY + 42;
    const int_t innerW = contentRight - contentLeft;
    if (l.full)
    {
        l.detailW = ((innerW - 12) * 178) / 420;
        l.detailX = contentRight - l.detailW;
        l.listW = innerW - 12 - l.detailW;
        l.scrollBarX = l.listX + l.listW + 3;
        l.scrollBarW = 4;
        l.detailY = l.listY;
        l.detailH = l.contentH;
    }
    else
    {
        l.listW = std::max<int_t>(1, innerW - 7);
        l.scrollBarX = std::max<int_t>(l.listX + l.listW + 1, contentRight - 5);
        l.scrollBarW = 4;
        l.detailX = contentLeft;
        l.detailY = l.listY + l.visibleRows * l.rowPitch + 1;
        l.detailW = innerW;
        l.detailH = 24;
    }
    l.footerHintY = l.panelY + l.panelH - 11;
    return l;
}

void GuiMods::updateControls(const Layout &layout)
{
    if (fontRenderer == nullptr)
        return;

    int_t widths[3] = {};
    int_t total = 0;
    for (int_t i = 0; i < 3; ++i)
    {
        if (tabButtons[i] == nullptr)
            continue;
        widths[i] = fontRenderer->getStringWidth(tabButtons[i]->displayString) + 12;
        total += widths[i];
    }
    const int_t gap = 2;
    total += gap * 2;
    const int_t contentRight = layout.panelX + layout.panelW - 8;
    int_t x = contentRight - total;
    for (int_t i = 0; i < 3; ++i)
    {
        LegacyGuiButton *button = tabButtons[i];
        if (button == nullptr)
            continue;
        button->xPosition = x;
        button->yPosition = layout.tabY;
        button->setButtonSize(widths[i], layout.tabH);
        button->setSelected(i == selectedTab);
        x += widths[i] + gap;
    }

    const bool hasSelection = selectedIndex >= 0 && selectedIndex < static_cast<int_t>(entries.size());
    if (actionButton != nullptr)
    {
        const bool showAction = hasSelection && layout.full;
        actionButton->enabled2 = showAction;
        actionButton->xPosition = showAction ? layout.detailX + 6 : -100;
        actionButton->yPosition = showAction ? layout.detailY + layout.detailH - 21 : -100;
        actionButton->setButtonSize(showAction ? std::max<int_t>(1, layout.detailW - 12) : 1, 16);
        if (hasSelection)
        {
            actionButton->displayString = entries[static_cast<std::size_t>(selectedIndex)].enabled
                ? tr("Disable", "Desactivar")
                : tr("Install / Enable", "Instalar / Activar");
        }
        actionButton->setSelected(false);
    }
}

void GuiMods::selectIndex(int_t index, bool ensureVisible)
{
    if (entries.empty())
    {
        selectedIndex = -1;
        scrollRow = 0;
        return;
    }
    const int_t count = static_cast<int_t>(entries.size());
    index = ((index % count) + count) % count;
    selectedIndex = index;
    if (!ensureVisible)
        return;
    const int_t maxRows = width >= 380 ? 7 : 6;
    const int_t visible = std::min<int_t>(count, maxRows);
    if (selectedIndex < scrollRow)
        scrollRow = selectedIndex;
    else if (selectedIndex >= scrollRow + visible)
        scrollRow = selectedIndex - visible + 1;
    const int_t maxScroll = std::max<int_t>(0, count - visible);
    scrollRow = std::max<int_t>(0, std::min<int_t>(scrollRow, maxScroll));
}

void GuiMods::changeTab(int_t direction)
{
    selectedTab = (selectedTab + direction + 3) % 3;
    selectedIndex = -1;
    scrollRow = 0;
    rebuildEntries();
    clampSelection();
    updateControls(computeLayout());
    if (mc != nullptr && mc->sndManager != nullptr)
        mc->sndManager->playSoundFX("random.focus", 1.0f, 1.0f);
}

void GuiMods::toggleSelected()
{
    if (selectedIndex < 0 || selectedIndex >= static_cast<int_t>(entries.size()))
        return;
    const std::string id = entries[static_cast<std::size_t>(selectedIndex)].id;
    const bool enabled = entries[static_cast<std::size_t>(selectedIndex)].enabled;
    ModManager::getInstance().setModEnabled(id, !enabled);
    if (mc != nullptr && mc->sndManager != nullptr)
        mc->sndManager->playSoundFX("random.click", 1.0f, 1.0f);
    rebuildEntries();
    clampSelection();
    updateControls(computeLayout());
}

void GuiMods::activateSelected()
{
    toggleSelected();
}

void GuiMods::activateRow(int_t filteredIndex)
{
    selectIndex(filteredIndex, true);
}

void GuiMods::openSearch()
{
    if (searchField == nullptr)
        return;
    searchField->setFocused(true);
    if (mc != nullptr && mc->sndManager != nullptr)
        mc->sndManager->playSoundFX("random.click", 1.0f, 1.0f);
}

void GuiMods::closeSearch()
{
    if (searchField != nullptr && searchField->getFocused())
        searchField->setFocused(false);
}

void GuiMods::openOptions()
{
    if (selectedIndex < 0 || selectedIndex >= static_cast<int_t>(entries.size()))
        return;
    if (!entries[static_cast<std::size_t>(selectedIndex)].hasSettings)
        return;
    if (mc != nullptr && mc->sndManager != nullptr)
        mc->sndManager->playSoundFX("random.click", 1.0f, 1.0f);
    ModManager::getInstance().openModSettings(mc, entries[static_cast<std::size_t>(selectedIndex)].id);
}

void GuiMods::actionPerformed(GuiButton *button)
{
    if (button == nullptr || !button->enabled || !button->enabled2)
        return;
    if (button->id >= 101 && button->id <= 103)
    {
        const int_t target = button->id - 101;
        if (target != selectedTab)
        {
            selectedTab = target;
            selectedIndex = -1;
            scrollRow = 0;
            rebuildEntries();
            clampSelection();
            updateControls(computeLayout());
            if (mc != nullptr && mc->sndManager != nullptr)
                mc->sndManager->playSoundFX("random.focus", 1.0f, 1.0f);
        }
        return;
    }
    if (button->id == 104)
    {
        toggleSelected();
        return;
    }
}

void GuiMods::updateScreen()
{
    GuiScreen::updateScreen();
    if (searchField != nullptr)
    {
        searchField->updateCursorCounter();
        searchCursorCounter++;
        syncSearchText();
    }
    rebuildEntries();
    clampSelection();
    Layout layout = computeLayout();
    lastLayout = layout;
    updateControls(layout);
}

void GuiMods::keyTyped(char_t c, int_t key)
{
    if (searchField != nullptr && searchField->getFocused())
    {
        if (key == 1)
        {
            closeSearch();
            return;
        }
        searchField->textboxKeyTyped(c, key);
        return;
    }
    if (key == 1)
    {
        ModManager::getInstance().save();
        if (mc != nullptr && mc->sndManager != nullptr)
            mc->sndManager->playSoundFX("random.back", 1.0f, 1.0f);
        mc->displayGuiScreen(parentScreen);
        return;
    }
    if (key == lwjgl::Keyboard::KEY_UP)
    {
        if (!entries.empty())
        {
            selectIndex(selectedIndex - 1, true);
            if (mc != nullptr && mc->sndManager != nullptr)
                mc->sndManager->playSoundFX("random.focus", 1.0f, 1.0f);
        }
        return;
    }
    if (key == lwjgl::Keyboard::KEY_DOWN)
    {
        if (!entries.empty())
        {
            selectIndex(selectedIndex + 1, true);
            if (mc != nullptr && mc->sndManager != nullptr)
                mc->sndManager->playSoundFX("random.focus", 1.0f, 1.0f);
        }
        return;
    }
    if (key == lwjgl::Keyboard::KEY_LEFT)
    {
        changeTab(-1);
        return;
    }
    if (key == lwjgl::Keyboard::KEY_RIGHT)
    {
        changeTab(1);
        return;
    }
    if (key == lwjgl::Keyboard::KEY_RETURN || key == lwjgl::Keyboard::KEY_SPACE)
    {
        toggleSelected();
        return;
    }
    if (key == lwjgl::Keyboard::KEY_T)
    {
        openOptions();
        return;
    }
    if (key == lwjgl::Keyboard::KEY_F)
    {
        openSearch();
        return;
    }
    if (key == lwjgl::Keyboard::KEY_END)
    {
        if (mc != nullptr && mc->sndManager != nullptr)
            mc->sndManager->playSoundFX("random.click", 1.0f, 1.0f);
        mc->displayGuiScreen(new GuiTexturePacks(this));
        return;
    }
    GuiScreen::keyTyped(c, key);
}

void GuiMods::handleSpecializedMenuInput()
{
#if PLATFORM_PS2 || PLATFORM_WII || PLATFORM_PSP
    if (searchField != nullptr && searchField->getFocused())
        return;
    if (platformTextInputExclusive())
        return;
    const PlatformTextInputSnapshot pad = platformTextInputSnapshot(platformMenuPad());
    if (!pad.connected || pad.pressed == 0)
        return;
    const std::uint32_t pressed = pad.pressed;

    if ((pressed & PLATFORM_TEXT_BACK) != 0)
    {
        // Square opens the search keyboard, never Back.
        openSearch();
        return;
    }
    if ((pressed & PLATFORM_TEXT_CLOSE) != 0)
    {
        ModManager::getInstance().save();
        if (mc != nullptr && mc->sndManager != nullptr)
            mc->sndManager->playSoundFX("random.back", 1.0f, 1.0f);
        mc->displayGuiScreen(parentScreen);
        return;
    }
    if ((pressed & PLATFORM_TEXT_PREV_PAGE) != 0)
        changeTab(-1);
    if ((pressed & PLATFORM_TEXT_NEXT_PAGE) != 0)
        changeTab(1);
    if ((pressed & PLATFORM_TEXT_UP) != 0 && !entries.empty())
    {
        selectIndex(selectedIndex - 1, true);
        if (mc != nullptr && mc->sndManager != nullptr)
            mc->sndManager->playSoundFX("random.focus", 1.0f, 1.0f);
    }
    if ((pressed & PLATFORM_TEXT_DOWN) != 0 && !entries.empty())
    {
        selectIndex(selectedIndex + 1, true);
        if (mc != nullptr && mc->sndManager != nullptr)
            mc->sndManager->playSoundFX("random.focus", 1.0f, 1.0f);
    }
    if ((pressed & PLATFORM_TEXT_TYPE) != 0)
        toggleSelected();
    if ((pressed & PLATFORM_TEXT_SHIFT) != 0)
        openOptions();
    if ((pressed & PLATFORM_TEXT_ENTER) != 0)
    {
        if (mc != nullptr && mc->sndManager != nullptr)
            mc->sndManager->playSoundFX("random.click", 1.0f, 1.0f);
        mc->displayGuiScreen(new GuiTexturePacks(this));
        return;
    }
#endif
}

void GuiMods::mouseClicked(int_t x, int_t y, int_t button)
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
    if (x >= layout.searchX - 1 && x < layout.searchX + layout.searchW + 1 &&
        y >= layout.searchY - 1 && y < layout.searchY + layout.searchH + 1)
    {
        openSearch();
        return;
    }

    for (int_t slot = 0; slot < layout.visibleRows; ++slot)
    {
        const int_t filtered = scrollRow + slot;
        if (filtered < 0 || filtered >= static_cast<int_t>(entries.size()))
            break;
        const int_t rowY = layout.listY + slot * layout.rowPitch;
        if (x >= layout.listX && x < layout.listX + layout.listW + 2 &&
            y >= rowY && y < rowY + layout.rowH)
        {
            selectIndex(filtered, false);
            if (x >= layout.listX + layout.listW - 16)
                toggleSelected();
            else
            {
                rebuildEntries();
                clampSelection();
                updateControls(computeLayout());
                if (mc != nullptr && mc->sndManager != nullptr)
                    mc->sndManager->playSoundFX("random.click", 1.0f, 1.0f);
            }
            return;
        }
    }
}

void GuiMods::drawBackgroundScreen(float_t partialTick)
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

void GuiMods::drawPanelFrame(const Layout &layout) const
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

std::string GuiMods::fitText(const std::string &text, int_t maxWidth) const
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

std::vector<std::string> GuiMods::wrapText(const std::string &text, int_t maxWidth) const
{
    std::vector<std::string> lines;
    if (fontRenderer == nullptr || maxWidth <= 0)
        return lines;
    std::string line;
    std::string word;
    const auto flushWord = [&]()
    {
        if (word.empty())
            return;
        std::string candidate = line.empty() ? word : (line + " " + word);
        if (fontRenderer->getStringWidth(candidate) <= maxWidth)
        {
            line = candidate;
            word.clear();
            return;
        }
        if (!line.empty())
        {
            lines.push_back(line);
            line.clear();
        }
        if (fontRenderer->getStringWidth(word) <= maxWidth)
        {
            line = word;
            word.clear();
            return;
        }
        std::string part;
        for (char ch : word)
        {
            if (!part.empty() && fontRenderer->getStringWidth(part + ch) > maxWidth)
            {
                lines.push_back(part);
                part.clear();
            }
            part += ch;
        }
        line = part;
        word.clear();
    };
    for (char ch : text)
    {
        if (ch == '\n')
        {
            flushWord();
            lines.push_back(line);
            line.clear();
            continue;
        }
        if (ch == ' ')
        {
            flushWord();
            continue;
        }
        word += ch;
    }
    flushWord();
    if (!line.empty())
        lines.push_back(line);
    return lines;
}

void GuiMods::drawEmbossed(const std::string &text, int_t x, int_t y, int_t color) const
{
    if (fontRenderer == nullptr || text.empty())
        return;
    fontRenderer->drawString(text, x + 1, y + 1, static_cast<int_t>(0xff2a2a2au));
    fontRenderer->drawString(text, x, y, color);
}

void GuiMods::drawSearchBar(const Layout &layout) const
{
    const bool focused = searchField != nullptr && searchField->getFocused();
    const int_t borderColor = focused ? static_cast<int_t>(0xffffff00u)
                                      : static_cast<int_t>(0xffa0a0a0u);
    drawRect(layout.searchX - 1, layout.searchY - 1,
        layout.searchX + layout.searchW + 1, layout.searchY + layout.searchH + 1,
        borderColor);
    drawRect(layout.searchX, layout.searchY,
        layout.searchX + layout.searchW, layout.searchY + layout.searchH,
        static_cast<int_t>(0xff000000u));

    std::string shown;
    int_t color = static_cast<int_t>(0xff8a8a8au);
    bool shadow = true;
    if (searchQuery.empty())
    {
        if (focused)
        {
            shown = tr("Type to search...", "Escribe para buscar...");
            if ((searchCursorCounter / 6) % 2 == 0)
                shown += "_";
            color = static_cast<int_t>(0xffd0d0d0u);
        }
        else
        {
            shown = tr("Search mod by name (Square)", "Buscar mod por nombre (Square)");
        }
    }
    else
    {
        shown = tr("Search: ", "Buscar: ") + searchQuery;
        if (focused && ((searchCursorCounter / 6) % 2 == 0))
            shown += "_";
        color = static_cast<int_t>(0xffe0e0e0u);
    }
    shown = fitText(shown, std::max<int_t>(1, layout.searchW - 8));
    const int_t textX = layout.searchX + 4;
    const int_t textY = layout.searchY + (layout.searchH - 8) / 2;
    if (shadow)
        fontRenderer->drawStringWithShadow(shown, textX, textY, color);
    else
        fontRenderer->drawString(shown, textX, textY, color);
}

void GuiMods::drawRow(const Layout &layout, int_t slot, int_t filteredIndex, bool selected)
{
    if (filteredIndex < 0 || filteredIndex >= static_cast<int_t>(entries.size()))
        return;
    const Entry &entry = entries[static_cast<std::size_t>(filteredIndex)];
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

    drawModIcon(entry.id, x + 5, y + 3, 16);

    const int_t boxX = x + w - 16;
    const int_t boxY = y + 5;
    const int_t textX = x + 27;
    const int_t maxTextW = std::max<int_t>(8, boxX - textX - 4);

    const int_t nameColor = selected ? static_cast<int_t>(0xffffff00u)
                                     : static_cast<int_t>(0xfff0f0f0u);
    const int_t versionColor = selected ? static_cast<int_t>(0xffffff00u)
                                        : static_cast<int_t>(0xff9f9f9fu);
    const int_t descColor = selected ? static_cast<int_t>(0xffe8e8e8u)
                                     : static_cast<int_t>(0xffc7c7c7u);

    const int_t titleY = y + 2;
    const int_t descY = y + 12;
    std::string name = fitText(entry.name, maxTextW);
    drawEmbossed(name, textX, titleY, nameColor);
    const int_t nameWidth = fontRenderer->getStringWidth(name);
    if (!entry.version.empty() && nameWidth < maxTextW)
    {
        const int_t remaining = maxTextW - nameWidth;
        std::string version = " " + entry.version;
        version = fitText(version, remaining);
        if (!version.empty())
            drawEmbossed(version, textX + nameWidth, titleY, versionColor);
    }
    drawEmbossed(fitText(entry.description, maxTextW), textX, descY, descColor);

    const int_t tickBoxTex = (selected ? g_modTickBoxHovered : g_modTickBox).resolve(mc->renderEngine);
    if (tickBoxTex >= 0)
        legacyDrawUiTexture(tickBoxTex, boxX, boxY, 12, 12, zLevel);
    else
    {
        drawRect(boxX, boxY, boxX + 12, boxY + 12, static_cast<int_t>(0xff303030u));
        drawRect(boxX + 1, boxY + 1, boxX + 11, boxY + 11,
            selected ? static_cast<int_t>(0xff7f87bfu) : static_cast<int_t>(0xff878787u));
        drawRect(boxX + 1, boxY + 10, boxX + 11, boxY + 11, static_cast<int_t>(0xfff0f0f0u));
    }
    if (entry.enabled)
    {
        const int_t tickTex = g_modTick.resolve(mc->renderEngine);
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

void GuiMods::drawScrollBar(const Layout &layout, int_t totalRows, int_t scrolledRow) const
{
    if (totalRows <= 0 || layout.visibleRows <= 0 || totalRows <= layout.visibleRows)
        return;
    const int_t x = layout.scrollBarX;
    const int_t w = layout.scrollBarW;
    const int_t y = layout.listY;
    const int_t trackH = std::max<int_t>(1, layout.visibleRows * layout.rowPitch - 2);
    const int_t totalContent = totalRows * layout.rowPitch;
    int_t thumbH = totalContent > 0 ? (trackH * trackH) / totalContent : trackH;
    if (thumbH < 12)
        thumbH = 12;
    if (thumbH > trackH)
        thumbH = trackH;
    const int_t maxScroll = std::max<int_t>(0, totalContent - trackH);
    const int_t offset = maxScroll > 0
        ? ((scrolledRow * layout.rowPitch) * (trackH - thumbH)) / maxScroll
        : 0;

    drawRect(x, y, x + w, y + trackH, static_cast<int_t>(0xff383838u));
    drawRect(x + 1, y + 1, x + w - 1, y + trackH - 1, static_cast<int_t>(0xff898989u));
    drawRect(x + 1, y + offset, x + w - 1, y + offset + thumbH, static_cast<int_t>(0xffb0b0b0u));
    drawRect(x + 1, y + offset, x + 2, y + offset + thumbH, static_cast<int_t>(0xffedededu));
    drawRect(x + 1, y + trackH - 2, x + w - 1, y + trackH - 1, static_cast<int_t>(0xff616161u));
}

void GuiMods::drawDetail(const Layout &layout) const
{
    if (selectedIndex < 0 || selectedIndex >= static_cast<int_t>(entries.size()))
        return;
    const Entry &entry = entries[static_cast<std::size_t>(selectedIndex)];
    const int_t dx = layout.detailX;
    const int_t dy = layout.detailY;
    const int_t dw = layout.detailW;
    const int_t dh = layout.detailH;

    drawRect(dx, dy, dx + dw, dy + dh, static_cast<int_t>(0xff1e1e1eu));
    drawRect(dx, dy, dx + dw, dy + 1, static_cast<int_t>(0xff373737u));
    drawRect(dx, dy, dx + 1, dy + dh, static_cast<int_t>(0xff373737u));
    drawRect(dx, dy + dh - 1, dx + dw, dy + dh, static_cast<int_t>(0xffffffffu));
    drawRect(dx + dw - 1, dy, dx + dw, dy + dh, static_cast<int_t>(0xffffffffu));

    if (!layout.full)
    {
        std::string line = entry.name;
        if (!entry.description.empty())
            line += ": " + entry.description;
        fontRenderer->drawStringWithShadow(fitText(line, std::max<int_t>(8, dw - 8)),
            dx + 4, dy + 4, static_cast<int_t>(0xffedededu));
        std::string info;
        if (!entry.author.empty())
            info = tr("Author: ", "Autor: ") + entry.author;
        if (entry.hasSettings)
        {
            if (!info.empty())
                info += " | ";
            info += tr("Triangle options", "Opciones Triangulo");
        }
        if (!info.empty())
        {
            fontRenderer->drawStringWithShadow(fitText(info, std::max<int_t>(8, dw - 8)),
                dx + 4, dy + 14, static_cast<int_t>(0xff86deffu));
        }
        return;
    }

    drawModIcon(entry.id, dx + 7, dy + 7, 32);

    const int_t textX = dx + 45;
    const int_t textMaxW = std::max<int_t>(8, dx + dw - 8 - textX);
    fontRenderer->drawStringWithShadow(fitText(entry.name, textMaxW), textX, dy + 8,
        static_cast<int_t>(0xffffff87u));

    std::string sub = entry.version;
    if (!entry.author.empty())
        sub += (sub.empty() ? "" : " - ") + entry.author;
    fontRenderer->drawStringWithShadow(fitText(sub, textMaxW), textX, dy + 19,
        static_cast<int_t>(0xffaaaaaau));

    const std::string status = entry.enabled
        ? tr("Installed & active", "Instalado y activo")
        : tr("Disabled", "Desactivado");
    fontRenderer->drawStringWithShadow(status, textX, dy + 30,
        entry.enabled ? static_cast<int_t>(0xff55ff55u) : static_cast<int_t>(0xffcbcbcbu));

    const int_t descX = dx + 7;
    const int_t descY = dy + 46;
    const int_t buttonY = dy + dh - 21;
    const int_t descMaxW = std::max<int_t>(8, dw - 22);
    const std::vector<std::string> lines = wrapText(entry.description, descMaxW);
    int_t lineY = descY;
    for (const std::string &line : lines)
    {
        if (lineY + 8 > buttonY - 2)
            break;
        fontRenderer->drawStringWithShadow(line, descX, lineY, static_cast<int_t>(0xffddddddu));
        lineY += 10;
    }
}

void GuiMods::drawFooterHints(const Layout &layout) const
{
    const std::string buttons[2] = {"L1/R1", "Start"};
    const std::string actions[2] = {
        tr("Tabs", "Pestanas"),
        tr("Textures", "Texturas")
    };
    drawDarkHintRow(mc, width, layout.footerHintY, buttons, actions, 2);
}

void GuiMods::drawScreen(int_t mouseX, int_t mouseY, float_t partialTick)
{
    drawBackgroundScreen(partialTick);

    if (searchField != nullptr)
        syncSearchText();
    rebuildEntries();
    clampSelection();
    Layout layout = computeLayout();
    lastLayout = layout;
    updateControls(layout);

    drawPanelFrame(layout);

    fontRenderer->drawString(tr("Mods & Textures", "Mods y texturas"),
        layout.titleX, layout.titleY, static_cast<int_t>(0xff3f3f3fu));
    drawSearchBar(layout);

    if (!entries.empty())
    {
        for (int_t slot = 0; slot < layout.visibleRows; ++slot)
        {
            const int_t filtered = scrollRow + slot;
            if (filtered < 0 || filtered >= static_cast<int_t>(entries.size()))
                break;
            drawRow(layout, slot, filtered, filtered == selectedIndex);
        }
        drawScrollBar(layout, static_cast<int_t>(entries.size()), scrollRow);
        drawDetail(layout);
    }
    else
    {
        const std::string message = tr("No mods match your search.",
            "Ningun mod coincide con la busqueda.");
        const int_t messageY = layout.listY + layout.contentH / 2 - 4;
        drawCenteredString(fontRenderer, message, width / 2, messageY,
            static_cast<int_t>(0xff3f3f3fu));
    }

    drawFooterHints(layout);

    std::string hintButtons[5];
    std::string hintActions[5];
    int_t hintCount = 0;
    if (layout.full)
    {
        hintButtons[hintCount] = "D-Pad";
        hintActions[hintCount++] = tr("Move", "Mover");
    }
    hintButtons[hintCount] = "Cross";
    hintActions[hintCount++] = tr("Toggle", "Alternar");
    hintButtons[hintCount] = "Square";
    hintActions[hintCount++] = tr("Search", "Buscar");
    const bool showOptions = selectedIndex >= 0 &&
        selectedIndex < static_cast<int_t>(entries.size()) &&
        entries[static_cast<std::size_t>(selectedIndex)].hasSettings;
    if (showOptions)
    {
        hintButtons[hintCount] = "Triangle";
        hintActions[hintCount++] = tr("Options", "Opciones");
    }
    hintButtons[hintCount] = "Circle";
    hintActions[hintCount++] = tr("Back", "Volver");
    drawControlHintRow(mc, width, legacyHintRowY(height), hintButtons, hintActions, hintCount);

    GuiScreen::drawScreen(mouseX, mouseY, partialTick);
}
