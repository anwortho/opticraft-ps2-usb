#include "net/minecraft/src/UiStrings.h"
#include "LegacyPlayGameScreen.h"

#include "platform/PlatformConfig.h"
#include <algorithm>

#include "GuiImportWorldList.h"
#include "GuiReadOnlyWorldBrowser.h"
#include "LegacyCreateWorldScreen.h"
#include "LegacyGuiButton.h"
#include "LegacyMainMenuLayout.h"
#include "LegacyMenuHints.h"
#include "LegacyMenuNavigation.h"
#include "LegacyOptionsLayout.h"
#include "LegacyPanorama.h"
#include "LegacySceneLayout.h"
#include "LegacySceneState.h"
#include "LegacyUiAssets.h"
#include "LegacyUiTexture.h"
#include "LegacyTutorialWorld.h"
#include "net/minecraft/src/Block.h"
#include "net/minecraft/src/BlockGrass.h"
#include "net/minecraft/src/FontRenderer.h"
#include "net/minecraft/src/GuiButton.h"
#include "net/minecraft/src/GuiRenameWorld.h"
#include "net/minecraft/src/Minecraft.h"
#include "net/minecraft/src/RenderEngine.h"
#include "net/minecraft/src/SaveFormatComparator.h"
#include "net/minecraft/src/SoundManager.h"
#include "net/minecraft/src/WorldModeIconRenderer.h"
#include "platform/RenderAPI.h"
#include "platform/Input.h"
#include "platform/PlatformConfig.h"
#include "pc/lwjgl/Mouse.h"

namespace
{
enum LegacyPlayButtonId
{
    BUTTON_CREATE_WORLD = 100,
    BUTTON_TUTORIAL = 101,
    BUTTON_IMPORT_WORLD = 102,
    BUTTON_USB_WORLDS = 103,
    BUTTON_WORLD_BASE = 200,
    // World-action rows. Kept far above BUTTON_WORLD_BASE, which grows with
    // the save count (BUTTON_WORLD_BASE + saveIndex), so no reachable save
    // list can ever collide with them.
    BUTTON_WORLD_ACTION_PLAY = 1000,
    BUTTON_WORLD_ACTION_RENAME = 1001,
    BUTTON_WORLD_ACTION_DELETE = 1002,
    BUTTON_WORLD_ACTION_BACK = 1003
};

constexpr int_t WORLD_ACTION_ROW_COUNT = 4;

// Create New World, then the shared second row (Tutorial/Import World on
// desktop; Tutorial/USB Worlds on PS2, where the world importer is hidden).
// World rows begin right after these fixed controls.
int_t firstWorldControlIndex()
{
    return 3;
}

constexpr int_t PLAY_PANEL_TARGET_HEIGHT = 274;
constexpr int_t PLAY_CONTENT_INSET = 10;
constexpr int_t PLAY_ROW_HEIGHT = 30;
constexpr int_t PLAY_ROW_SPACING = 4;
constexpr int_t PLAY_HEADER_HEIGHT = 28;
constexpr int_t PLAY_FOOTER_HEIGHT = 28;
constexpr int_t PLAY_SCROLL_ARROW_WIDTH = 13;
constexpr int_t PLAY_SCROLL_ARROW_HEIGHT = 7;
constexpr int_t PLAY_SCROLL_ARROW_BOTTOM_INSET = 8;
constexpr int_t PLAY_PANEL_FOOTER_GAP = 14;

LegacyUiTexture g_scrollDown("/legacy/scroll_down.png");

// The constants above describe the desktop composition. A console screen is 240 px
// tall and already only had room for a single world row; with the logo now taking
// its Legacy share of the height it would have room for none, so the world list
// scales with the screen like the rest of the Legacy layout.
int_t playRowHeight(int_t screenHeight)
{
    return legacyScaleToScreen(screenHeight, PLAY_ROW_HEIGHT, 18, PLAY_ROW_HEIGHT);
}

int_t playHeaderHeight(int_t screenHeight)
{
    return legacyScaleToScreen(screenHeight, PLAY_HEADER_HEIGHT, 17, PLAY_HEADER_HEIGHT);
}

int_t playFooterHeight(int_t screenHeight)
{
    return legacyScaleToScreen(screenHeight, PLAY_FOOTER_HEIGHT, 14, PLAY_FOOTER_HEIGHT);
}

LegacyOptionsLayout buildPlayLayout(int_t screenWidth, int_t screenHeight, int_t rows)
{
    const LegacySceneLayout scene = legacySceneLayout(screenWidth, screenHeight);
    LegacyOptionsLayout result{};
    result.panelWidth = legacyOptionsPanelWidth(screenWidth, LegacyOptionsLayoutPreset::Form);
    result.panelX = (screenWidth - result.panelWidth) / 2;
    result.rowHeight = playRowHeight(screenHeight);
    result.rowSpacing = PLAY_ROW_SPACING;
    result.contentX = result.panelX + PLAY_CONTENT_INSET;
    result.contentWidth = result.panelWidth - PLAY_CONTENT_INSET * 2;

    const int_t minimumHeight = playHeaderHeight(screenHeight) + playFooterHeight(screenHeight) +
        rows * result.rowHeight + std::max<int_t>(0, rows - 1) * result.rowSpacing;
    const int_t footerTop = legacyHintRowY(screenHeight) - PLAY_PANEL_FOOTER_GAP;
    const int_t availableHeight = std::max<int_t>(96, footerTop - scene.contentTop);
    result.panelHeight = std::min<int_t>(PLAY_PANEL_TARGET_HEIGHT,
        std::max<int_t>(minimumHeight, std::min<int_t>(PLAY_PANEL_TARGET_HEIGHT, availableHeight)));
    result.panelY = legacyCenteredPanelY(screenWidth, screenHeight, result.panelHeight, PLAY_PANEL_FOOTER_GAP);
    result.firstRowY = result.panelY + playHeaderHeight(screenHeight);

    result.titleY = scene.titleY;
    result.titleMaxWidth = scene.titleMaxWidth;
    result.titleMaxHeight = scene.titleMaxHeight;
    return result;
}

WorldModeBlockSpec actionButtonIcon(int_t buttonId)
{
    if (buttonId == BUTTON_CREATE_WORLD)
        return {Block::grass, 1};
    if (buttonId == BUTTON_WORLD_ACTION_PLAY)
        return {Block::grass, 1};
    if (buttonId == BUTTON_WORLD_ACTION_RENAME)
        return {Block::bookShelf, 2};
    if (buttonId == BUTTON_WORLD_ACTION_DELETE)
        return {Block::tnt, 2};
    if (buttonId == BUTTON_WORLD_ACTION_BACK)
        return {Block::cobblestone, 2};
    return {nullptr, 0};
}

void drawPanelTitle(FontRenderer *font, const std::string &text, int_t centerX, int_t y)
{
    if (font == nullptr)
        return;

    const int_t x = centerX - font->getStringWidth(text) / 2;
    font->drawString(text, x + 1, y + 1, 0xd0d0d0);
    font->drawString(text, x, y, 0x303030);
}
}

LegacyPlayGameScreen::LegacyPlayGameScreen(GuiScreen *parent)
    : GuiSelectWorld(parent), page(0), firstWorldIndex(0), visibleWorldCount(0), selectedControlIndex(0),
      hoveredControlIndex(-1), actionWorldIndex(-1), inWorldActions(false), tutorialMessageTicks(0),
      lastMouseX(-1), lastMouseY(-1), panoramaAvailable(false)
{
}

int_t LegacyPlayGameScreen::maxVisibleWorlds() const
{
    // Measure with the same scaled metrics buildPlayLayout() draws with. With
    // only the two fixed rows the panel takes its natural height, so whatever
    // is left below them is the room for world rows.
    const LegacyOptionsLayout base = buildPlayLayout(width, height, 2);
    const int_t staticRowsHeight = 2 * base.rowHeight + base.rowSpacing;
    const int_t available = base.panelHeight - playHeaderHeight(height) - playFooterHeight(height) -
        staticRowsHeight;
    return std::max<int_t>(1, std::min<int_t>(4, (available + base.rowSpacing) /
        (base.rowHeight + base.rowSpacing)));
}

int_t LegacyPlayGameScreen::maxPage() const
{
    const int_t pageSize = std::max<int_t>(1, maxVisibleWorlds());
    return saveList.empty() ? 0 : static_cast<int_t>((saveList.size() - 1) / pageSize);
}

void LegacyPlayGameScreen::initGui()
{
    loadSaves();
    panoramaAvailable = mc != nullptr && mc->renderEngine != nullptr &&
        mc->renderEngine->hasResource(legacyPanoramaResourcePath(mc->renderEngine));
    rebuildButtons();
}

void LegacyPlayGameScreen::rebuildButtons()
{
    hoveredControlIndex = -1;
    // clearControlList() also drops the mouse capture: activating a world row
    // rebuilds the panel from inside mouseClicked, and the release path
    // (mouseMovedOrUp) would otherwise call mouseReleased() on the freed row.
    clearControlList();

    if (inWorldActions &&
        (actionWorldIndex < 0 || static_cast<std::size_t>(actionWorldIndex) >= saveList.size()))
    {
        // The save vanished while its actions were open (a confirmed delete
        // reloads the list) -- land back on the world list.
        inWorldActions = false;
    }

    if (inWorldActions)
    {
        layout = buildPlayLayout(width, height, WORLD_ACTION_ROW_COUNT);
        int_t row = 0;
        controlList.push_back(new LegacyGuiButton(BUTTON_WORLD_ACTION_PLAY, layout.contentX,
            layout.rowY(row++), layout.contentWidth, layout.rowHeight, uiText("Play World")));
        controlList.push_back(new LegacyGuiButton(BUTTON_WORLD_ACTION_RENAME, layout.contentX,
            layout.rowY(row++), layout.contentWidth, layout.rowHeight, uiText("Rename World")));
        controlList.push_back(new LegacyGuiButton(BUTTON_WORLD_ACTION_DELETE, layout.contentX,
            layout.rowY(row++), layout.contentWidth, layout.rowHeight, uiText("Delete World")));
        controlList.push_back(new LegacyGuiButton(BUTTON_WORLD_ACTION_BACK, layout.contentX,
            layout.rowY(row++), layout.contentWidth, layout.rowHeight, uiText("Back")));
    }
    else
    {
        const int_t pageSize = std::max<int_t>(1, maxVisibleWorlds());
        const int_t lastPage = maxPage();
        page = std::max<int_t>(0, std::min<int_t>(page, lastPage));
        firstWorldIndex = page * pageSize;
        visibleWorldCount = std::min<int_t>(pageSize,
            std::max<int_t>(0, static_cast<int_t>(saveList.size()) - firstWorldIndex));

        const int_t rows = 2 + visibleWorldCount;
        layout = buildPlayLayout(width, height, rows);

        int_t row = 0;
        controlList.push_back(new LegacyGuiButton(BUTTON_CREATE_WORLD, layout.contentX, layout.rowY(row++),
            layout.contentWidth, layout.rowHeight, uiText("Create New World")));

        // Share the second fixed row between the tutorial and the companion
        // entry. The desktop build keeps the world importer; on PS2 the
        // importer is intentionally hidden (it duplicated the USB Worlds
        // browser), so Tutorial and USB Worlds split the row evenly.
        const int_t fixedGap = 4;
        const int_t tutorialWidth = std::max<int_t>(1, (layout.contentWidth - fixedGap) / 2);
        const int_t secondWidth = std::max<int_t>(1, layout.contentWidth - tutorialWidth - fixedGap);
#if PLATFORM_PS2
        controlList.push_back(new LegacyGuiButton(BUTTON_TUTORIAL, layout.contentX, layout.rowY(row),
            tutorialWidth, layout.rowHeight, uiText("Tutorial")));
        controlList.push_back(new LegacyGuiButton(BUTTON_USB_WORLDS,
            layout.contentX + tutorialWidth + fixedGap, layout.rowY(row),
            secondWidth, layout.rowHeight, uiText("USB Worlds")));
#else
        controlList.push_back(new LegacyGuiButton(BUTTON_TUTORIAL, layout.contentX, layout.rowY(row),
            tutorialWidth, layout.rowHeight, uiText("Play Tutorial")));
        controlList.push_back(new LegacyGuiButton(BUTTON_IMPORT_WORLD,
            layout.contentX + tutorialWidth + fixedGap, layout.rowY(row),
            secondWidth, layout.rowHeight, uiText("Import World")));
#endif
        ++row;

        for (int_t i = 0; i < visibleWorldCount; ++i)
        {
            const int_t saveIndex = firstWorldIndex + i;
            controlList.push_back(new LegacyGuiButton(BUTTON_WORLD_BASE + saveIndex,
                layout.contentX, layout.rowY(row++), layout.contentWidth, layout.rowHeight,
                getSaveName(saveIndex)));
        }
    }

    if (controlList.empty())
        selectedControlIndex = -1;
    else
        selectedControlIndex = std::max<int_t>(0,
            std::min<int_t>(selectedControlIndex, static_cast<int_t>(controlList.size()) - 1));
    syncSelectedButton();
}

void LegacyPlayGameScreen::openWorldActions(int_t saveIndex)
{
    if (saveIndex < 0 || static_cast<std::size_t>(saveIndex) >= saveList.size())
        return;
    actionWorldIndex = saveIndex;
    inWorldActions = true;
    // Play is the row the pad lands on first, so A-A starts the world -- the
    // same two-step play the common select-world menu needs.
    selectedControlIndex = 0;
    rebuildButtons();
}

void LegacyPlayGameScreen::closeWorldActions()
{
    const int_t saveIndex = actionWorldIndex;
    inWorldActions = false;
    actionWorldIndex = -1;
    if (saveIndex >= 0 && static_cast<std::size_t>(saveIndex) < saveList.size())
        page = saveIndex / std::max<int_t>(1, maxVisibleWorlds());
    rebuildButtons();
    // Put the cursor back on the world row the actions belonged to.
    const int_t controlIndex = firstWorldControlIndex() + (saveIndex - firstWorldIndex);
    if (saveIndex >= firstWorldIndex && saveIndex < firstWorldIndex + visibleWorldCount &&
        controlIndex >= 0 && controlIndex < static_cast<int_t>(controlList.size()) &&
        controlList[controlIndex] != nullptr && controlList[controlIndex]->id == BUTTON_WORLD_BASE + saveIndex)
    {
        selectedControlIndex = controlIndex;
        syncSelectedButton();
    }
}

void LegacyPlayGameScreen::deleteWorld(bool confirmed, int_t index)
{
    // See the header: a confirmed delete reloads the list, and the panel's
    // index would then name the world that shifted into the deleted one's
    // place -- so the decision ends the panel. A cancel keeps it: the
    // player returns to the same rows Delete was pressed in.
    if (confirmed && inWorldActions)
    {
        inWorldActions = false;
        actionWorldIndex = -1;
    }
    GuiSelectWorld::deleteWorld(confirmed, index);
}

void LegacyPlayGameScreen::syncSelectedButton()
{
    for (int_t i = 0; i < static_cast<int_t>(controlList.size()); ++i)
    {
        LegacyGuiButton *button = static_cast<LegacyGuiButton *>(controlList[i]);
        if (button != nullptr)
            button->setSelected(hoveredControlIndex < 0 && i == selectedControlIndex);
    }
}

void LegacyPlayGameScreen::activateSelection()
{
    const int_t targetIndex = hoveredControlIndex >= 0 ? hoveredControlIndex : selectedControlIndex;
    if (targetIndex < 0 || targetIndex >= static_cast<int_t>(controlList.size()))
        return;
    mc->sndManager->playSoundFX("random.action", 1.0f, 1.0f);
    actionPerformed(controlList[targetIndex]);
}

void LegacyPlayGameScreen::selectControl(int_t index)
{
    if (controlList.empty())
    {
        selectedControlIndex = -1;
        return;
    }
    selectedControlIndex = std::max<int_t>(0,
        std::min<int_t>(index, static_cast<int_t>(controlList.size()) - 1));
    syncSelectedButton();
}

void LegacyPlayGameScreen::moveSelection(int_t direction)
{
    if (hoveredControlIndex >= 0)
        return;
    if (controlList.empty() || direction == 0)
        return;

    if (direction < 0)
    {
        if (selectedControlIndex > 0)
        {
            selectControl(selectedControlIndex - 1);
            mc->sndManager->playSoundFX("random.focus", 1.0f, 1.0f);
        }
        else if (!inWorldActions && page > 0)
        {
            --page;
            rebuildButtons();
            selectControl(static_cast<int_t>(controlList.size()) - 1);
            mc->sndManager->playSoundFX("random.scroll", 1.0f, 1.0f);
        }
        return;
    }

    if (selectedControlIndex + 1 < static_cast<int_t>(controlList.size()))
    {
        selectControl(selectedControlIndex + 1);
        mc->sndManager->playSoundFX("random.focus", 1.0f, 1.0f);
    }
    else if (!inWorldActions && page < maxPage())
    {
        ++page;
        rebuildButtons();
        selectControl(std::min<int_t>(firstWorldControlIndex(),
                                      static_cast<int_t>(controlList.size()) - 1));
        mc->sndManager->playSoundFX("random.scroll", 1.0f, 1.0f);
    }
}

void LegacyPlayGameScreen::updateScreen()
{
    GuiSelectWorld::updateScreen();
    if (tutorialMessageTicks > 0)
        --tutorialMessageTicks;
#if PLATFORM_PS2 || PLATFORM_WII || PLATFORM_PSP
    const PlatformTextInputSnapshot pad = platformTextInputSnapshot(platformMenuPad());
#if PLATFORM_PS2 || PLATFORM_PSP
    if ((pad.pressed & (PLATFORM_TEXT_CLOSE | PLATFORM_TEXT_SHIFT)) != 0)
    {
        if (mc->sndManager != nullptr)
            mc->sndManager->playSoundFX("random.back", 1.0f, 1.0f);
        if (inWorldActions)
            closeWorldActions();
        else
            mc->displayGuiScreen(parentScreen);
        return;
    }
#endif
    if ((pad.pressed & PLATFORM_TEXT_UP) != 0)
        moveSelection(-1);
    else if ((pad.pressed & PLATFORM_TEXT_DOWN) != 0)
        moveSelection(1);
#if PLATFORM_PS2 || PLATFORM_PSP
    if ((pad.pressed & PLATFORM_TEXT_TYPE) != 0)
        activateSelection();
#elif PLATFORM_WII
    if (!platformMenuPointerActive() && (pad.pressed & PLATFORM_TEXT_TYPE) != 0)
        activateSelection();
#endif
#if PLATFORM_WII
    if ((pad.pressed & PLATFORM_TEXT_BACK) != 0)
    {
        mc->sndManager->playSoundFX("random.back", 1.0f, 1.0f);
        if (inWorldActions)
            closeWorldActions();
        else
            mc->displayGuiScreen(parentScreen);
    }
#endif
#endif
}

void LegacyPlayGameScreen::actionPerformed(GuiButton *button)
{
    if (button == nullptr || !button->enabled)
        return;
    if (button->id == BUTTON_CREATE_WORLD)
    {
        mc->displayGuiScreen(new LegacyCreateWorldScreen(this));
        return;
    }
    if (button->id == BUTTON_TUTORIAL)
    {
        std::string errorMessage;
        if (!LegacyTutorialWorld::play(mc, errorMessage))
        {
            tutorialMessage = errorMessage.empty() ? uiText("Could not load Tutorial World") : errorMessage;
            tutorialMessageTicks = 120;
        }
        return;
    }
    if (button->id == BUTTON_IMPORT_WORLD)
    {
        mc->displayGuiScreen(new GuiImportWorldList(this));
        return;
    }
    if (button->id == BUTTON_USB_WORLDS)
    {
        mc->displayGuiScreen(new GuiReadOnlyWorldBrowser(this));
        return;
    }
    if (button->id == BUTTON_WORLD_ACTION_PLAY)
    {
        selectWorld(actionWorldIndex);
        return;
    }
    if (button->id == BUTTON_WORLD_ACTION_RENAME)
    {
        mc->displayGuiScreen(new GuiRenameWorld(this, getSaveFileName(actionWorldIndex)));
        return;
    }
    if (button->id == BUTTON_WORLD_ACTION_DELETE)
    {
        requestWorldDelete(actionWorldIndex);
        return;
    }
    if (button->id == BUTTON_WORLD_ACTION_BACK)
    {
        closeWorldActions();
        return;
    }
    if (button->id >= BUTTON_WORLD_BASE && button->id < BUTTON_WORLD_ACTION_PLAY)
    {
        // Activating a world row opens its action rows instead of starting it
        // directly, so the rename/delete options the common menu has are
        // reachable here too.
        openWorldActions(button->id - BUTTON_WORLD_BASE);
    }
}

void LegacyPlayGameScreen::keyTyped(char_t c, int_t key)
{
    (void)c;
    if (key == 1)
    {
        mc->sndManager->playSoundFX("random.back", 1.0f, 1.0f);
        if (inWorldActions)
            closeWorldActions();
        else
            mc->displayGuiScreen(parentScreen);
        return;
    }
#if !PLATFORM_PS2 && !PLATFORM_WII && !PLATFORM_PSP
    if (key == 200)
    {
        moveSelection(-1);
        return;
    }
    if (key == 208)
    {
        moveSelection(1);
        return;
    }
    if (key == 28)
        activateSelection();
#endif
}

void LegacyPlayGameScreen::handleMouseInput()
{
    GuiSelectWorld::handleMouseInput();
    int_t wheel = lwjgl::Mouse::getEventDWheel();
    if (wheel > 0)
        moveSelection(-1);
    else if (wheel < 0)
        moveSelection(1);
}

void LegacyPlayGameScreen::drawLegacyScene(float_t partialTick)
{
    const bool drewPanorama = panoramaAvailable &&
        legacyDrawPanorama(mc, width, height, legacyScenePanoramaTimer(), partialTick, zLevel);
    if (!drewPanorama)
        drawDefaultBackground();
    else
        drawGradientRect(0, 0, width, height, static_cast<int_t>(0x14000000u), static_cast<int_t>(0x3c000000u));

    LegacyMainMenuLayout titleLayout{};
    titleLayout.titleY = layout.titleY;
    titleLayout.titleMaxWidth = layout.titleMaxWidth;
    titleLayout.titleMaxHeight = layout.titleMaxHeight;
#if !PLATFORM_3DS
    // The 3DS already shows the game title on the top LCD; a second banner
    // at the top of the bottom panel would only duplicate it.
    legacyDrawTitleTexture(mc, titleLayout, width, zLevel, nullptr);
#endif
    panelRenderer.draw(layout);
}

void LegacyPlayGameScreen::drawEntryIcons()
{
    if (mc == nullptr || mc->renderEngine == nullptr)
        return;

    for (GuiButton *button : controlList)
    {
        if (button == nullptr)
            continue;
        const int_t iconX = button->xPosition + 8;
        const int_t iconY = button->yPosition + (button->getButtonHeight() - 16) / 2;
        if (button->id >= BUTTON_WORLD_BASE)
        {
            const int_t saveIndex = button->id - BUTTON_WORLD_BASE;
            if (saveIndex >= 0 && static_cast<std::size_t>(saveIndex) < saveList.size() &&
                saveList[saveIndex] != nullptr)
            {
                const SaveFormatComparator *entry = saveList[saveIndex];
                drawWorldModeIconTile(mc, entry->getGameType(), entry->isHardcoreModeEnabled(),
                                      iconX, iconY, zLevel + 2.0f);
            }
            else
            {
                drawBlockIconTile(mc, Block::cobblestone, 2, iconX, iconY, zLevel + 2.0f);
            }
            continue;
        }
        const WorldModeBlockSpec spec = (button->id == BUTTON_WORLD_ACTION_PLAY &&
                                         actionWorldIndex >= 0 &&
                                         static_cast<std::size_t>(actionWorldIndex) < saveList.size() &&
                                         saveList[actionWorldIndex] != nullptr)
            ? worldModeBlockSpec(saveList[actionWorldIndex]->getGameType(),
                                 saveList[actionWorldIndex]->isHardcoreModeEnabled())
            : actionButtonIcon(button->id);
        if (spec.block != nullptr)
            drawBlockIconTile(mc, spec.block, spec.side, iconX, iconY, zLevel + 2.0f);
    }
}

void LegacyPlayGameScreen::drawScrollIndicators()
{
    if (firstWorldIndex + visibleWorldCount >= static_cast<int_t>(saveList.size()))
        return;
    if (mc == nullptr || mc->renderEngine == nullptr)
        return;

    const int_t texture = g_scrollDown.resolve(mc->renderEngine);
    if (texture < 0)
        return;

    const int_t x = layout.panelX + (layout.panelWidth - PLAY_SCROLL_ARROW_WIDTH) / 2;
    const int_t y = layout.panelY + layout.panelHeight - PLAY_SCROLL_ARROW_BOTTOM_INSET -
        PLAY_SCROLL_ARROW_HEIGHT;
    legacyDrawUiTexture(texture, x, y, PLAY_SCROLL_ARROW_WIDTH, PLAY_SCROLL_ARROW_HEIGHT, zLevel + 2.0f);
}

void LegacyPlayGameScreen::drawMenuControlHints()
{
    drawLegacyMenuHints(mc, width, height, true);
}

void LegacyPlayGameScreen::drawScreen(int_t mouseX, int_t mouseY, float_t partialTick)
{
    const int_t previousHover = hoveredControlIndex;
    hoveredControlIndex = legacyHoveredSelectableButton(controlList, mouseX, mouseY);
    if (hoveredControlIndex >= 0)
        selectedControlIndex = hoveredControlIndex;
    if (hoveredControlIndex != previousHover)
    {
        syncSelectedButton();
        if (hoveredControlIndex >= 0 && mc != nullptr && mc->sndManager != nullptr)
            mc->sndManager->playSoundFX("random.focus", 1.0f, 1.0f);
    }

    drawLegacyScene(partialTick);
    if (inWorldActions)
    {
        std::string title = getSaveName(actionWorldIndex);
        if (fontRenderer != nullptr)
            title = fontRenderer->trimStringToWidth(title, layout.panelWidth - PLAY_CONTENT_INSET * 2);
        drawPanelTitle(fontRenderer, title, width / 2, layout.panelY + 8);
    }
    else
    {
        drawPanelTitle(fontRenderer, uiText("Start Game"), width / 2, layout.panelY + 8);
    }
    GuiScreen::drawScreen(mouseX, mouseY, partialTick);
    drawEntryIcons();
    if (!inWorldActions)
        drawScrollIndicators();
    drawMenuControlHints();

    if (!inWorldActions && saveList.empty())
        drawPanelTitle(fontRenderer, uiText("No Games Found"), width / 2, layout.rowY(2) + 10);
    if (tutorialMessageTicks > 0 && !tutorialMessage.empty())
        drawCenteredString(fontRenderer, tutorialMessage, width / 2,
            layout.panelY + layout.panelHeight - 15, 0xffff00);
}
