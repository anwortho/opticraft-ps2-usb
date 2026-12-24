#include "GuiContainerCreative26.h"

#include "AchievementList.h"
#include "Block.h"
#include "BlockPortal.h"
#include "ContainerCreative.h"
#include "Creative26TextureData.h"
#include "EntityList.h"
#include "EntityPlayer.h"
#include "EntityPlayerSP.h"
#include "FontRenderer.h"
#include "GameSettings.h"
#include "GuiButton.h"
#include "GuiInventory.h"
#include "GuiTextField.h"
#include "InventoryBasic.h"
#include "InventoryPlayer.h"
#include "Item.h"
#include "ItemStack.h"
#include "KeyBinding.h"
#include "Minecraft.h"
#include "PlayerController.h"
#include "RenderBlocks.h"
#include "RenderEngine.h"
#include "RenderHelper.h"
#include "RenderItem.h"
#include "RenderManager.h"
#include "Slot.h"
#include "SoundManager.h"
#include "Tessellator.h"
#include "java/BufferedImage.h"
#include "java/String.h"
#include "pc/lwjgl/Keyboard.h"
#include "pc/lwjgl/Mouse.h"
#include "platform/Input.h"
#include "platform/PlatformConfig.h"
#include "platform/RenderAPI.h"
#if PLATFORM_PS2
#include "ps2/input/Ps2PadKeyCodes.h"
#include "ps2/input/Ps2PadState.h"
#endif

#include <cmath>
#include <cstring>
#include <memory>

namespace
{
constexpr int_t kPanelW = 195;
constexpr int_t kPanelH = 136;
constexpr int_t kTabW = 26;
constexpr int_t kTabH = 32;
constexpr int_t kTabStep = 27;
constexpr int_t kScrollX = 175;
constexpr int_t kScrollY = 18;
constexpr int_t kScrollW = 12;
constexpr int_t kScrollTrack = 112;
constexpr int_t kScrollH = 15;

struct TabPlacement
{
    int_t row;      // 0 = top, 1 = bottom
    int_t column;
    bool alignedRight;
};

const TabPlacement kTabPlacement[CT26_COUNT] = {
    { 0, 0, false }, // Building Blocks
    { 0, 1, false }, // Colored Blocks
    { 0, 2, false }, // Natural Blocks
    { 0, 3, false }, // Functional Blocks
    { 0, 4, false }, // Redstone Blocks
    { 1, 0, false }, // Tools & Utilities
    { 1, 1, false }, // Combat
    { 1, 2, false }, // Food & Drinks
    { 1, 3, false }, // Ingredients
    { 1, 4, false }, // Spawn Eggs
    { 0, 6, true  }, // Search
    { 1, 6, true  }  // Inventory
};

const char *const kTabNames[CT26_COUNT] = {
    "Building Blocks",
    "Colored Blocks",
    "Natural Blocks",
    "Functional Blocks",
    "Redstone Blocks",
    "Tools & Utilities",
    "Combat",
    "Food & Drinks",
    "Ingredients",
    "Spawn Eggs",
    "Search Items",
    "Inventory"
};

// Spatial reading order: full top row, then the bottom row.
const int_t kCycleOrder[CT26_COUNT] = {
    CT26_BUILDING, CT26_COLORED, CT26_NATURAL, CT26_FUNCTIONAL, CT26_REDSTONE,
    CT26_SEARCH, CT26_TOOLS, CT26_COMBAT, CT26_FOOD, CT26_INGREDIENTS,
    CT26_SPAWN_EGGS, CT26_INVENTORY
};

int s_topSelectedTexture = -1;
int s_topUnselectedTexture = -1;
int s_bottomSelectedTexture = -1;
int s_bottomUnselectedTexture = -1;
int s_scrollerTexture = -1;
int s_scrollerDisabledTexture = -1;

int makeSpriteTexture(const unsigned char *pixels, int_t width, int_t height)
{
    Minecraft *minecraft = Minecraft::getMinecraft();
    if (minecraft == nullptr || minecraft->renderEngine == nullptr || pixels == nullptr)
        return -1;

    const std::size_t byteCount = static_cast<std::size_t>(width) * static_cast<std::size_t>(height) * 4u;
    std::unique_ptr<unsigned char[]> copy(new unsigned char[byteCount]);
    std::memcpy(copy.get(), pixels, byteCount);
    BufferedImage image(width, height, std::move(copy));
    return minecraft->renderEngine->allocateAndSetupTexture(&image);
}

}

ItemStack *GuiContainerCreative26::s_tabIcons[CT26_COUNT] = {
    nullptr, nullptr, nullptr, nullptr, nullptr, nullptr,
    nullptr, nullptr, nullptr, nullptr, nullptr, nullptr
};
RenderItem *GuiContainerCreative26::s_itemRenderer = new RenderItem();

GuiContainerCreative26::GuiContainerCreative26(EntityPlayer *player)
    : GuiContainer(new ContainerCreative(player, true), true, player)
    , activeTab(CT26_BUILDING)
    , searchField(nullptr)
    , currentScroll(0.0f)
    , isScrolling(false)
    , wasClicking(false)
    , lastMouseX(0)
    , lastMouseY(0)
{
    xSize = kPanelW;
    ySize = kPanelH;
    field_948_f = true;
    if (player != nullptr)
    {
        player->craftingInventory = inventorySlots;
        player->addStat(AchievementList::openInventory, 1);
    }
}

GuiContainerCreative26::~GuiContainerCreative26()
{
    if (searchField != nullptr)
    {
        searchField->setFocused(false);
        delete searchField;
        searchField = nullptr;
    }

    // The normal path is onGuiClosed() -> closeWindow(), but a screen can be
    // scrapped during a world/server teardown. Do not leave craftingInventory
    // pointing at the container the base destructor is about to delete.
    EntityPlayer *p = getContainerPlayer();
    if (p != nullptr && p->craftingInventory == inventorySlots)
        p->craftingInventory = p->inventorySlots;
}

ContainerCreative *GuiContainerCreative26::creativeContainer() const
{
    return static_cast<ContainerCreative *>(inventorySlots);
}

void GuiContainerCreative26::initGui()
{
    if (mc == nullptr)
        return;

    if (mc->playerController == nullptr || !mc->playerController->isInCreativeMode())
    {
        EntityPlayer *p = getContainerPlayer();
        if (p == nullptr)
            p = mc->thePlayer;
        if (p == nullptr)
            return;
        if (mc->isSplitScreenActive())
            mc->displayPlayerScreen(getOwnerPlayerIndex(), new GuiInventory(p));
        else
            mc->displayGuiScreen(new GuiInventory(p));
        return;
    }

    GuiContainer::initGui();
    for (GuiButton *button : controlList)
        delete button;
    controlList.clear();

    if (s_tabIcons[CT26_BUILDING] == nullptr && Block::brick != nullptr)
        s_tabIcons[CT26_BUILDING] = new ItemStack(Block::brick);
    if (s_tabIcons[CT26_COLORED] == nullptr && Block::cloth != nullptr)
        s_tabIcons[CT26_COLORED] = new ItemStack(Block::cloth, 1, 9);
    if (s_tabIcons[CT26_NATURAL] == nullptr && Block::dirt != nullptr)
        s_tabIcons[CT26_NATURAL] = new ItemStack(Block::dirt);
    if (s_tabIcons[CT26_FUNCTIONAL] == nullptr)
    {
        if (Item::sign != nullptr)
            s_tabIcons[CT26_FUNCTIONAL] = new ItemStack(Item::sign);
        else if (Block::workbench != nullptr)
            s_tabIcons[CT26_FUNCTIONAL] = new ItemStack(Block::workbench);
    }
    if (s_tabIcons[CT26_REDSTONE] == nullptr && Item::redstone != nullptr)
        s_tabIcons[CT26_REDSTONE] = new ItemStack(Item::redstone);
    if (s_tabIcons[CT26_TOOLS] == nullptr && Item::pickaxeDiamond != nullptr)
        s_tabIcons[CT26_TOOLS] = new ItemStack(Item::pickaxeDiamond);
    if (s_tabIcons[CT26_COMBAT] == nullptr && Item::swordDiamond != nullptr)
        s_tabIcons[CT26_COMBAT] = new ItemStack(Item::swordDiamond);
    if (s_tabIcons[CT26_FOOD] == nullptr && Item::appleGold != nullptr)
        s_tabIcons[CT26_FOOD] = new ItemStack(Item::appleGold);
    if (s_tabIcons[CT26_INGREDIENTS] == nullptr && Item::ingotIron != nullptr)
        s_tabIcons[CT26_INGREDIENTS] = new ItemStack(Item::ingotIron);
    if (s_tabIcons[CT26_SPAWN_EGGS] == nullptr && Item::monsterPlacer != nullptr)
    {
        const std::vector<int_t> eggIds = EntityList::getEntityEggIDs();
        s_tabIcons[CT26_SPAWN_EGGS] = new ItemStack(Item::monsterPlacer, 1,
                                                   eggIds.empty() ? 0 : eggIds[0]);
    }
    if (s_tabIcons[CT26_SEARCH] == nullptr && Item::compass != nullptr)
        s_tabIcons[CT26_SEARCH] = new ItemStack(Item::compass);
    if (s_tabIcons[CT26_INVENTORY] == nullptr && Block::chest != nullptr)
        s_tabIcons[CT26_INVENTORY] = new ItemStack(Block::chest);

    jstring savedSearch;
    bool savedSearchFocus = false;
    if (searchField != nullptr)
    {
        savedSearch = searchField->getText();
        savedSearchFocus = searchField->getFocused();
        searchField->setFocused(false);
        delete searchField;
        searchField = nullptr;
    }
    searchField = new GuiTextField(this, fontRenderer, guiLeft + 82, guiTop + 6, 80, 9, "");
    searchField->setMaxStringLength(50);
    searchField->setEnableBackgroundDrawing(false);
    searchField->setCanLoseFocus(true);
    searchField->setText(savedSearch);

    ContainerCreative *container = creativeContainer();
    if (container != nullptr)
    {
        activeTab = container->getModernTab();
        if (activeTab < 0 || activeTab >= CT26_COUNT || !tabVisible(activeTab))
            activeTab = CT26_BUILDING;

        if (activeTab != container->getModernTab())
            container->setModernTab(activeTab);
    }

    if (activeTab == CT26_SEARCH && searchField != nullptr)
    {
        searchField->setText(savedSearch);
        if (savedSearchFocus && !mc->isSplitScreenActive())
            searchField->setFocused(true);
    }

    refreshSlotVisibility();
}

void GuiContainerCreative26::onGuiClosed()
{
    if (searchField != nullptr)
        searchField->setFocused(false);
    GuiContainer::onGuiClosed();
}

void GuiContainerCreative26::refreshSlotVisibility()
{
    ContainerCreative *container = creativeContainer();
    if (container == nullptr || (int_t)inventorySlots->slots.size() < ContainerCreative::MODERN_SLOT_COUNT)
        return;

    const bool inventory = (activeTab == CT26_INVENTORY);
    for (int_t i = 0; i < ContainerCreative::MODERN_CREATIVE_SLOTS; ++i)
        inventorySlots->slots[(std::size_t)i]->setVisible(!inventory);

    for (int_t i = ContainerCreative::MODERN_ARMOR_START; i < ContainerCreative::MODERN_HOTBAR_START; ++i)
        inventorySlots->slots[(std::size_t)i]->setVisible(inventory);

    for (int_t i = ContainerCreative::MODERN_HOTBAR_START; i < ContainerCreative::MODERN_TRASH_SLOT; ++i)
        inventorySlots->slots[(std::size_t)i]->setVisible(true);

    inventorySlots->slots[(std::size_t)ContainerCreative::MODERN_TRASH_SLOT]->setVisible(inventory);
}

void GuiContainerCreative26::updateScreen()
{
    if (mc == nullptr)
        return;

    if (mc->playerController == nullptr || !mc->playerController->isInCreativeMode())
    {
        EntityPlayer *p = getContainerPlayer();
        if (p == nullptr)
            p = mc->thePlayer;
        if (p == nullptr)
            return;
        if (mc->isSplitScreenActive())
            mc->displayPlayerScreen(getOwnerPlayerIndex(), new GuiInventory(p));
        else
            mc->displayGuiScreen(new GuiInventory(p));
        return;
    }

    if (searchField != nullptr)
        searchField->updateCursorCounter();

    const bool searchFocused = activeTab == CT26_SEARCH && searchField != nullptr &&
                               searchField->getFocused();
    const bool splitScreen = mc->isSplitScreenActive();

    if (!platformTextInputExclusive() && !searchFocused)
    {
#if PLATFORM_PS2
        const Ps2PadSnapshot &pad = ps2PadGetSnapshot(getOwnerPlayerIndex());
        if (pad.connected)
        {
            // L2/R2 change tabs. L1/R1 stay on the platform menu mapper's
            // wheel path, which already turns them into row scrolling. In
            // split-screen the player screen's split handler owns both.
            if (!splitScreen)
            {
                if (pad.pressed & PS2_PAD_L2)
                    cycleTab(-1);
                else if (pad.pressed & PS2_PAD_R2)
                    cycleTab(1);
            }

            if (pad.pressed & PS2_PAD_SQUARE)
            {
                EntityPlayer *p = getContainerPlayer();
                if (p == nullptr && mc != nullptr)
                    p = mc->thePlayer;
                if (p != nullptr && p->inventory != nullptr && p->inventory->getItemStack() != nullptr)
                {
                    delete p->inventory->getItemStack();
                    p->inventory->setItemStack(nullptr);
                    if (mc->sndManager != nullptr)
                        mc->sndManager->playSoundFX("random.pop", 0.6f, 0.8f);
                }
            }
        }
#else
        const PlatformTextInputSnapshot pad = platformTextInputSnapshot(getOwnerPlayerIndex());
        if (pad.connected)
        {
            if (!splitScreen)
            {
                if (pad.pressed & PLATFORM_TEXT_PREV_PAGE)
                    cycleTab(-1);
                else if (pad.pressed & PLATFORM_TEXT_NEXT_PAGE)
                    cycleTab(1);
            }

            if (pad.pressed & (PLATFORM_TEXT_SPACE | PLATFORM_TEXT_SHIFT))
            {
                EntityPlayer *p = getContainerPlayer();
                if (p == nullptr && mc != nullptr)
                    p = mc->thePlayer;
                if (p != nullptr && p->inventory != nullptr && p->inventory->getItemStack() != nullptr)
                {
                    delete p->inventory->getItemStack();
                    p->inventory->setItemStack(nullptr);
                    if (mc->sndManager != nullptr)
                        mc->sndManager->playSoundFX("random.pop", 0.6f, 0.8f);
                }
            }
        }
#endif
    }

    GuiContainer::updateScreen();
}

bool GuiContainerCreative26::isInventoryTab() const
{
    return activeTab == CT26_INVENTORY;
}

bool GuiContainerCreative26::tabVisible(int_t tab) const
{
    if (tab == CT26_SEARCH || tab == CT26_INVENTORY)
        return true;
    if (tab < 0 || tab >= CT26_COUNT)
        return false;
    ContainerCreative *container = creativeContainer();
    return container != nullptr && container->getModernTabItemCount(tab) > 0;
}

void GuiContainerCreative26::tabPosition(int_t tab, int_t &x, int_t &y) const
{
    if (tab < 0 || tab >= CT26_COUNT)
    {
        x = 0;
        y = 0;
        return;
    }

    const TabPlacement &placement = kTabPlacement[tab];
    if (placement.alignedRight)
        x = kPanelW - kTabStep * (7 - placement.column) + 1;
    else
        x = kTabStep * placement.column;
    y = placement.row == 0 ? -28 : (kPanelH - 4);
}

int_t GuiContainerCreative26::tabAt(int_t mouseX, int_t mouseY) const
{
    const int_t rx = mouseX - guiLeft;
    const int_t ry = mouseY - guiTop;
    for (int_t tab = 0; tab < CT26_COUNT; ++tab)
    {
        if (!tabVisible(tab))
            continue;
        int_t x;
        int_t y;
        tabPosition(tab, x, y);
        if (rx >= x && rx < x + kTabW && ry >= y && ry < y + kTabH)
            return tab;
    }
    return -1;
}

void GuiContainerCreative26::setTab(int_t tab)
{
    if (tab < 0 || tab >= CT26_COUNT || !tabVisible(tab))
        return;

    if (tab == activeTab)
        return;

    ContainerCreative *container = creativeContainer();
    if (container == nullptr)
        return;

    if (activeTab == CT26_SEARCH && searchField != nullptr)
    {
        searchField->setFocused(false);
        searchField->setText("");
    }

    activeTab = tab;
    currentScroll = 0.0f;
    container->setModernTab(tab);
    refreshSlotVisibility();

    if (tab == CT26_SEARCH)
    {
        if (searchField != nullptr)
            searchField->setText("");
        container->applyModernSearch("");
    }
    else if (searchField != nullptr)
    {
        searchField->setFocused(false);
    }

    if (mc != nullptr && mc->sndManager != nullptr)
        mc->sndManager->playSoundFX("random.click", 1.0f, 1.0f);
}

void GuiContainerCreative26::cycleTab(int_t direction)
{
    if (direction == 0)
        return;

    int_t currentPosition = 0;
    for (int_t i = 0; i < CT26_COUNT; ++i)
    {
        if (kCycleOrder[i] == activeTab)
        {
            currentPosition = i;
            break;
        }
    }

    for (int_t step = 1; step <= CT26_COUNT; ++step)
    {
        int_t candidatePosition = currentPosition + (direction > 0 ? step : -step);
        while (candidatePosition < 0)
            candidatePosition += CT26_COUNT;
        while (candidatePosition >= CT26_COUNT)
            candidatePosition -= CT26_COUNT;

        const int_t candidate = kCycleOrder[candidatePosition];
        if (candidate == activeTab)
            break;
        if (tabVisible(candidate))
        {
            setTab(candidate);
            return;
        }
    }
}

bool GuiContainerCreative26::scrollRows(int_t direction)
{
    if (direction == 0 || inventorySlots == nullptr || activeTab == CT26_INVENTORY)
        return false;

    ContainerCreative *container = creativeContainer();
    if (container == nullptr)
        return false;

    const int_t maxFirstRow = container->getMaxFirstRow();
    if (maxFirstRow <= 0)
        return false;

    const int_t firstRow = (int_t)((double)(currentScroll * (float_t)maxFirstRow) + 0.5);
    int_t targetRow = firstRow + direction;
    if (targetRow < 0)
        targetRow = 0;
    if (targetRow > maxFirstRow)
        targetRow = maxFirstRow;
    if (targetRow == firstRow)
        return false;

    currentScroll = (float_t)targetRow / (float_t)maxFirstRow;
    container->scrollTo(currentScroll);
    return true;
}

void GuiContainerCreative26::handleMouseInput()
{
    GuiContainer::handleMouseInput();
    const int_t wheel = lwjgl::Mouse::getEventDWheel();
    if (wheel != 0)
        scrollRows(wheel > 0 ? -1 : 1);
}

void GuiContainerCreative26::mouseClicked(int_t mouseX, int_t mouseY, int_t button)
{
    const int_t tab = tabAt(mouseX, mouseY);
    if (tab >= 0)
    {
        if (button == 0)
            setTab(tab);
        return;
    }

    if (activeTab == CT26_SEARCH && searchField != nullptr)
    {
        const int_t boxX = guiLeft + 80;
        const int_t boxY = guiTop + 4;
        if (mouseX >= boxX && mouseX < boxX + 92 && mouseY >= boxY && mouseY < boxY + 12)
        {
            // The platform's on-screen keyboard is a single global overlay;
            // split-screen leaves the search tab as a browse-all page.
            if (mc == nullptr || !mc->isSplitScreenActive())
            {
                searchField->setFocused(true);
                // Only forward clicks inside the text rect: the decorative
                // 26.3 box is wider, and an outside click would unfocus it.
                if (mouseX >= guiLeft + 82 && mouseX < guiLeft + 162 &&
                    mouseY >= guiTop + 6 && mouseY < guiTop + 15)
                    searchField->mouseClicked(mouseX, mouseY, button);
            }
            return;
        }
    }

    if (activeTab != CT26_INVENTORY)
    {
        const int_t scrollLeft = guiLeft + kScrollX;
        const int_t scrollTop = guiTop + kScrollY;
        if (mouseX >= scrollLeft && mouseX < scrollLeft + kScrollW &&
            mouseY >= scrollTop && mouseY < scrollTop + kScrollTrack)
        {
            isScrolling = true;
            return;
        }
    }

    GuiContainer::mouseClicked(mouseX, mouseY, button);
}

void GuiContainerCreative26::keyTyped(char_t c, int_t key)
{
    if (key == 1)
    {
        EntityPlayer *p = getContainerPlayer();
        if (p == nullptr && mc != nullptr)
            p = mc->thePlayer;
        if (p != nullptr)
            p->closeScreen();
        return;
    }

    // While the search field owns the keyboard, printable keys (including the
    // inventory key letter) belong to the field, not to the screen shortcuts.
    if (activeTab == CT26_SEARCH && searchField != nullptr && searchField->getFocused())
    {
        // Start/Enter finishes typing so the results can be browsed with the
        // D-pad; Circle still cancels the on-screen keyboard directly.
        if (key == lwjgl::Keyboard::KEY_RETURN)
        {
            searchField->setFocused(false);
            return;
        }
        const jstring before = searchField->getText();
        if (searchField->textboxKeyTyped(c, key))
        {
            if (searchField->getText() != before)
                applySearchFromField();
        }
        return;
    }

    // Typing on a USB keyboard after the on-screen keyboard was dismissed
    // should start a new search rather than fall through to screen shortcuts.
    if (activeTab == CT26_SEARCH && searchField != nullptr &&
        !searchField->getFocused() && c >= 32 && c != 127)
    {
        searchField->setFocused(true);
        const jstring before = searchField->getText();
        if (searchField->textboxKeyTyped(c, key) && searchField->getText() != before)
            applySearchFromField();
        return;
    }

    if (mc != nullptr && mc->gameSettings != nullptr &&
        mc->gameSettings->keyBindInventory != nullptr &&
        key == mc->gameSettings->keyBindInventory->keyCode)
    {
        EntityPlayer *p = getContainerPlayer();
        if (p == nullptr && mc != nullptr)
            p = mc->thePlayer;
        if (p != nullptr)
            p->closeScreen();
        return;
    }

    // With the on-screen keyboard dismissed, Start/Enter brings it back.
    if (activeTab == CT26_SEARCH && searchField != nullptr &&
        key == lwjgl::Keyboard::KEY_RETURN &&
        (mc == nullptr || !mc->isSplitScreenActive()))
    {
        searchField->setFocused(true);
        return;
    }

    if (key == lwjgl::Keyboard::KEY_PRIOR || key == lwjgl::Keyboard::KEY_Q)
    {
        cycleTab(-1);
        return;
    }
    if (key == lwjgl::Keyboard::KEY_NEXT || key == lwjgl::Keyboard::KEY_TAB)
    {
        cycleTab(1);
        return;
    }
    if (key == lwjgl::Keyboard::KEY_X || key == lwjgl::Keyboard::KEY_DELETE)
    {
        EntityPlayer *p = getContainerPlayer();
        if (p == nullptr && mc != nullptr)
            p = mc->thePlayer;
        if (p != nullptr && p->inventory != nullptr && p->inventory->getItemStack() != nullptr)
        {
            delete p->inventory->getItemStack();
            p->inventory->setItemStack(nullptr);
            if (mc->sndManager != nullptr)
                mc->sndManager->playSoundFX("random.pop", 0.6f, 0.8f);
            return;
        }
    }

    GuiContainer::keyTyped(c, key);
}

void GuiContainerCreative26::applySearchFromField()
{
    if (searchField == nullptr)
        return;
    ContainerCreative *container = creativeContainer();
    if (container == nullptr)
        return;
    container->applyModernSearch(searchField->getText());
    currentScroll = 0.0f;
}

void GuiContainerCreative26::drawScreen(int_t mouseX, int_t mouseY, float_t partialTick)
{
    lastMouseX = mouseX;
    lastMouseY = mouseY;

    const int_t scrollLeft = guiLeft + kScrollX;
    const int_t scrollTop = guiTop + kScrollY;
    const bool clicking = activeTab != CT26_INVENTORY && lwjgl::Mouse::isButtonDown(0);

    if (!wasClicking && clicking && mouseX >= scrollLeft &&
        mouseX < scrollLeft + kScrollW && mouseY >= scrollTop &&
        mouseY < scrollTop + kScrollTrack)
        isScrolling = true;
    if (!clicking)
        isScrolling = false;
    wasClicking = clicking;

    if (isScrolling && inventorySlots != nullptr)
    {
        ContainerCreative *container = creativeContainer();
        if (container != nullptr && container->getMaxFirstRow() > 0)
        {
            currentScroll = ((float_t)mouseY - (float_t)scrollTop - 7.5f) /
                            ((float_t)(kScrollTrack - kScrollH));
            if (currentScroll < 0.0f)
                currentScroll = 0.0f;
            if (currentScroll > 1.0f)
                currentScroll = 1.0f;
            container->scrollTo(currentScroll);
        }
    }

    GuiContainer::drawScreen(mouseX, mouseY, partialTick);

    if (!platformTextInputExclusive())
    {
        const int_t tab = tabAt(mouseX, mouseY);
        if (tab >= 0)
            drawCreativeTabTooltip(kTabNames[tab], mouseX, mouseY);
        else if (activeTab == CT26_INVENTORY &&
                 mouseX >= guiLeft + 172 && mouseX < guiLeft + 190 &&
                 mouseY >= guiTop + 111 && mouseY < guiTop + 129)
            drawCreativeTabTooltip("Destroy Item", mouseX, mouseY);
    }

    renderColor4f(1.0f, 1.0f, 1.0f, 1.0f);
    renderDisable(RenderCapability::Lighting);
}

void GuiContainerCreative26::ensureTabTextures()
{
    if (mc == nullptr || mc->renderEngine == nullptr)
        return;

    if (s_topSelectedTexture >= 0)
    {
        if (renderTextureIsValid(s_topSelectedTexture))
            return;
        s_topSelectedTexture = -1;
        s_topUnselectedTexture = -1;
        s_bottomSelectedTexture = -1;
        s_bottomUnselectedTexture = -1;
        s_scrollerTexture = -1;
        s_scrollerDisabledTexture = -1;
    }

    s_topSelectedTexture = makeSpriteTexture(Creative26Textures::TopSelected,
                                             Creative26Textures::kTabWidth,
                                             Creative26Textures::kTabHeight);
    s_topUnselectedTexture = makeSpriteTexture(Creative26Textures::TopUnselected,
                                               Creative26Textures::kTabWidth,
                                               Creative26Textures::kTabHeight);
    s_bottomSelectedTexture = makeSpriteTexture(Creative26Textures::BottomSelected,
                                                Creative26Textures::kTabWidth,
                                                Creative26Textures::kTabHeight);
    s_bottomUnselectedTexture = makeSpriteTexture(Creative26Textures::BottomUnselected,
                                                  Creative26Textures::kTabWidth,
                                                  Creative26Textures::kTabHeight);
    s_scrollerTexture = makeSpriteTexture(Creative26Textures::Scroller,
                                          Creative26Textures::kScrollerWidth,
                                          Creative26Textures::kScrollerHeight);
    s_scrollerDisabledTexture = makeSpriteTexture(Creative26Textures::ScrollerDisabled,
                                                  Creative26Textures::kScrollerWidth,
                                                  Creative26Textures::kScrollerHeight);
}

void GuiContainerCreative26::drawSprite(int_t texture, int_t x, int_t y, int_t w, int_t h)
{
    if (texture < 0 || mc == nullptr || mc->renderEngine == nullptr)
        return;

    mc->renderEngine->bindTexture(texture);
    renderColor4f(1.0f, 1.0f, 1.0f, 1.0f);
    renderEnable(RenderCapability::Texture2D);
    renderEnable(RenderCapability::Blend);
    renderDisable(RenderCapability::AlphaTest);
    renderBlendFunc(RenderBlendFactor::SrcAlpha, RenderBlendFactor::OneMinusSrcAlpha);

    Tessellator *tess = &Tessellator::instance;
    tess->startDrawingQuads();
    tess->addVertexWithUV((float_t)x, (float_t)(y + h), zLevel, 0.0f, 1.0f);
    tess->addVertexWithUV((float_t)(x + w), (float_t)(y + h), zLevel, 1.0f, 1.0f);
    tess->addVertexWithUV((float_t)(x + w), (float_t)y, zLevel, 1.0f, 0.0f);
    tess->addVertexWithUV((float_t)x, (float_t)y, zLevel, 0.0f, 0.0f);
    tess->draw();

    renderDisable(RenderCapability::Blend);
    renderEnable(RenderCapability::AlphaTest);
}

void GuiContainerCreative26::drawTabFallback(int_t x, int_t y, bool selected)
{
    const int_t fill = selected ? 0xffc6c6c6 : 0xff8b8b8b;
    const int_t highlight = selected ? 0xffffffff : 0xffc6c6c6;
    drawRect(x + 2, y, x + kTabW - 2, y + 1, 0xff000000);
    drawRect(x + 1, y + 1, x + kTabW - 1, y + 2, 0xff000000);
    drawRect(x, y + 2, x + 1, y + kTabH - 2, 0xff000000);
    drawRect(x + kTabW - 1, y + 2, x + kTabW, y + kTabH - 2, 0xff000000);
    drawRect(x + 2, y + kTabH - 2, x + kTabW - 2, y + kTabH - 1, 0xff000000);
    drawRect(x + 1, y + kTabH - 1, x + kTabW - 1, y + kTabH, 0xff000000);
    drawRect(x + 1, y + 1, x + kTabW - 2, y + kTabH - 2, fill);
    drawRect(x + 1, y + 1, x + kTabW - 2, y + 3, highlight);
    drawRect(x + 1, y + 1, x + 3, y + kTabH - 2, highlight);
    drawRect(x + kTabW - 3, y + 3, x + kTabW - 2, y + kTabH - 2, 0xff555555);
    drawRect(x + 3, y + kTabH - 3, x + kTabW - 2, y + kTabH - 2, 0xff555555);
}

void GuiContainerCreative26::drawTabIcon(int_t tab, int_t x, int_t y, bool top)
{
    if (tab < 0 || tab >= CT26_COUNT || s_tabIcons[tab] == nullptr || mc == nullptr)
        return;

    RenderHelper::enableGUIStandardItemLighting();
    s_itemRenderer->renderItemIntoGUI(fontRenderer, mc->renderEngine,
                                      s_tabIcons[tab], x + 5, y + (top ? 9 : 7));
    RenderHelper::disableStandardItemLighting();
}

void GuiContainerCreative26::drawTab(int_t tab, bool selected)
{
    if (!tabVisible(tab))
        return;

    int_t relX;
    int_t relY;
    tabPosition(tab, relX, relY);
    const int_t x = guiLeft + relX;
    const int_t y = guiTop + relY;
    const bool top = kTabPlacement[tab].row == 0;

    int_t texture = -1;
    if (top)
        texture = selected ? s_topSelectedTexture : s_topUnselectedTexture;
    else
        texture = selected ? s_bottomSelectedTexture : s_bottomUnselectedTexture;

    if (texture >= 0)
        drawSprite(texture, x, y, kTabW, kTabH);
    else
        drawTabFallback(x, y, selected);

    drawTabIcon(tab, x, y, top);
}

void GuiContainerCreative26::drawPanel(int_t x, int_t y, int_t w, int_t h)
{
    // 26.3 frame: black outline, thick white top/left, dark bottom/right.
    drawRect(x + 2, y, x + w - 2, y + 1, 0xff000000);
    drawRect(x + 1, y + 1, x + w - 1, y + 2, 0xff000000);
    drawRect(x, y + 2, x + 1, y + h - 2, 0xff000000);
    drawRect(x + 1, y + h - 2, x + w - 1, y + h - 1, 0xff000000);
    drawRect(x + 2, y + h - 1, x + w - 2, y + h, 0xff000000);

    drawRect(x + 1, y + 1, x + w - 2, y + h - 2, 0xffffffff);
    drawRect(x + w - 3, y + 2, x + w - 2, y + h - 2, 0xff555555);
    drawRect(x + 2, y + h - 3, x + w - 2, y + h - 2, 0xff555555);
    drawRect(x + 3, y + 3, x + w - 3, y + h - 3, 0xffc6c6c6);
}

void GuiContainerCreative26::drawSearchBox(int_t x, int_t y)
{
    drawRect(x + 80, y + 4, x + 172, y + 16, 0xff555555);
    drawRect(x + 81, y + 5, x + 171, y + 15, 0xff8b8b8b);
    drawRect(x + 81, y + 15, x + 171, y + 16, 0xffffffff);
    drawRect(x + 171, y + 5, x + 172, y + 15, 0xffffffff);
}

void GuiContainerCreative26::drawTrashSlot(int_t x, int_t y)
{
    drawRect(x, y, x + 18, y + 18, 0xff373737);
    drawRect(x + 1, y + 1, x + 17, y + 17, 0xffffffff);
    drawRect(x + 1, y + 1, x + 16, y + 16, 0xffab7f7f);
    for (int_t i = 0; i < 12; ++i)
    {
        drawRect(x + 3 + i, y + 3 + i, x + 4 + i, y + 4 + i, 0xff1f1f1f);
        drawRect(x + 14 - i, y + 3 + i, x + 15 - i, y + 4 + i, 0xff1f1f1f);
    }
}

void GuiContainerCreative26::drawScrollbar(int_t guiLeft, int_t guiTop)
{
    if (activeTab == CT26_INVENTORY)
        return;

    const int_t x = guiLeft + kScrollX;
    const int_t y = guiTop + kScrollY;
    drawRect(x, y, x + kScrollW, y + kScrollTrack, 0xff373737);
    drawRect(x + 1, y + 1, x + kScrollW - 1, y + kScrollTrack - 1, 0xff8b8b8b);
    drawRect(x + kScrollW - 1, y + 1, x + kScrollW, y + kScrollTrack, 0xffffffff);
    drawRect(x + 1, y + kScrollTrack - 1, x + kScrollW - 1, y + kScrollTrack, 0xffffffff);

    ContainerCreative *container = creativeContainer();
    const bool canScroll = container != nullptr && container->getMaxFirstRow() > 0;
    const int_t handleY = y + (int_t)((float_t)(kScrollTrack - 17) * currentScroll);
    if (canScroll)
    {
        if (s_scrollerTexture >= 0)
            drawSprite(s_scrollerTexture, x, handleY, kScrollW, kScrollH);
        else
        {
            drawRect(x, handleY, x + kScrollW, handleY + kScrollH, 0xff000000);
            drawRect(x + 1, handleY + 1, x + kScrollW - 1, handleY + kScrollH - 1, 0xffc6c6c6);
        }
    }
    else if (s_scrollerDisabledTexture >= 0)
    {
        drawSprite(s_scrollerDisabledTexture, x, y, kScrollW, kScrollH);
    }
}

void GuiContainerCreative26::drawPlayerPreview(int_t guiLeft, int_t guiTop)
{
    EntityPlayer *player = getContainerPlayer();
    if (player == nullptr && mc != nullptr)
        player = mc->thePlayer;
    if (player == nullptr || mc == nullptr)
        return;

    const float_t f5 = (float_t)(guiLeft + 89) - (float_t)lastMouseX;
    const float_t f6 = (float_t)guiTop + 27.5f - (float_t)lastMouseY;

    renderEnable(RenderCapability::RescaleNormal);
    renderEnable(RenderCapability::ColorMaterial);
    renderClear(RenderClearMask::Depth);
    renderEnable(RenderCapability::DepthTest);
    renderPushMatrix();
    renderTranslate((float_t)(guiLeft + 89), (float_t)(guiTop + 46), 50.0f);
    const float_t scale = 20.0f;
    renderScale(-scale, scale, scale);
    renderRotate(180.0f, 0.0f, 0.0f, 1.0f);
    renderRotate(-(float_t)std::atan(f6 / 40.0f) * 20.0f, 1.0f, 0.0f, 0.0f);

    const float_t savedYawOffset = player->renderYawOffset;
    const float_t savedYaw = player->rotationYaw;
    const float_t savedPitch = player->rotationPitch;
    const float_t savedYawHead = player->rotationYawHead;

    player->renderYawOffset = (float_t)std::atan(f5 / 40.0f) * 20.0f;
    player->rotationYaw = (float_t)std::atan(f5 / 40.0f) * 40.0f;
    player->rotationPitch = -(float_t)std::atan(f6 / 40.0f) * 20.0f;
    player->rotationYawHead = player->rotationYaw;
    player->entityBrightness = 1.0f;

    RenderHelper::enableStandardItemLighting();
    renderTranslate(0.0f, player->yOffset, 0.0f);
    RenderManager::instance->playerViewY = 180.0f;
    RenderManager::instance->renderEntityWithPosYaw(player, 0.0, 0.0, 0.0, 0.0f, 1.0f);

    player->entityBrightness = 0.0f;
    player->renderYawOffset = savedYawOffset;
    player->rotationYaw = savedYaw;
    player->rotationPitch = savedPitch;
    player->rotationYawHead = savedYawHead;

    renderPopMatrix();
    renderDisable(RenderCapability::ColorMaterial);
    renderDisable(RenderCapability::RescaleNormal);
    RenderHelper::disableStandardItemLighting();
}

void GuiContainerCreative26::drawGuiContainerBackgroundLayer(float_t)
{
    if (mc == nullptr)
        return;

    ensureTabTextures();
    renderColor4f(1.0f, 1.0f, 1.0f, 1.0f);
    renderDisable(RenderCapability::Lighting);
    // The previous frame's item pass leaves depth testing on; the flat tab
    // sprites and panel must start from a clean 2D state. Clearing here also
    // drops the previous Inventory-tab player preview, whose depth used to
    // occlude the first grid row for one frame after a tab switch.
    renderDepthMask(true);
    renderClear(RenderClearMask::Depth);
    renderDisable(RenderCapability::DepthTest);

    for (int_t tab = 0; tab < CT26_COUNT; ++tab)
    {
        if (tab != activeTab && tabVisible(tab))
            drawTab(tab, false);
    }

    // Item icons above enable depth for their 3D render; the flat panel and
    // the tab sprites must not depth-test against each other.
    renderDisable(RenderCapability::DepthTest);
    drawPanel(guiLeft, guiTop, kPanelW, kPanelH);

    // Slot backgrounds are identical flat rectangles. Batch all of them into
    // one Tessellator draw instead of paying one state change per rectangle --
    // the 5x9 grid alone would otherwise be 162 separate drawRect calls.
    auto drawSlotBatch = [&](bool inventoryLayout)
    {
        renderEnable(RenderCapability::Blend);
        renderDisable(RenderCapability::Texture2D);
        renderBlendFunc(RenderBlendFactor::SrcAlpha, RenderBlendFactor::OneMinusSrcAlpha);

        Tessellator *tess = &Tessellator::instance;
        tess->startDrawingQuads();
        auto addRect = [&](int_t x1, int_t y1, int_t x2, int_t y2,
                           float_t r, float_t g, float_t b)
        {
            tess->setColorRGBA_F(r, g, b, 1.0f);
            tess->addVertex((float_t)x1, (float_t)y2, zLevel);
            tess->addVertex((float_t)x2, (float_t)y2, zLevel);
            tess->addVertex((float_t)x2, (float_t)y1, zLevel);
            tess->addVertex((float_t)x1, (float_t)y1, zLevel);
        };
        auto addSlot = [&](int_t x, int_t y)
        {
            addRect(x, y, x + 18, y + 18, 55.0f / 255.0f, 55.0f / 255.0f, 55.0f / 255.0f);
            addRect(x + 1, y + 1, x + 17, y + 17, 1.0f, 1.0f, 1.0f);
            addRect(x + 1, y + 1, x + 16, y + 16, 139.0f / 255.0f, 139.0f / 255.0f, 139.0f / 255.0f);
        };

        if (inventoryLayout)
        {
            static const int_t armorX[4] = { 54, 54, 108, 108 };
            static const int_t armorY[4] = { 6, 33, 6, 33 };
            for (int_t i = 0; i < 4; ++i)
                addSlot(guiLeft + armorX[i] - 1, guiTop + armorY[i] - 1);
            for (int_t row = 0; row < 3; ++row)
                for (int_t col = 0; col < 9; ++col)
                    addSlot(guiLeft + 8 + col * 18, guiTop + 53 + row * 18);
        }
        else
        {
            for (int_t row = 0; row < 5; ++row)
                for (int_t col = 0; col < 9; ++col)
                    addSlot(guiLeft + 8 + col * 18, guiTop + 17 + row * 18);
        }

        for (int_t col = 0; col < 9; ++col)
            addSlot(guiLeft + 8 + col * 18, guiTop + 111);

        tess->draw();
        renderEnable(RenderCapability::Texture2D);
        renderDisable(RenderCapability::Blend);
    };

    if (activeTab == CT26_INVENTORY)
    {
        drawRect(guiLeft + 73, guiTop + 6, guiLeft + 105, guiTop + 49, 0xff000000);
        drawSlotBatch(true);
        drawTrashSlot(guiLeft + 172, guiTop + 111);
    }
    else
    {
        if (activeTab == CT26_SEARCH)
        {
            drawSearchBox(guiLeft, guiTop);
            // Drawn here, outside GuiContainer's slot-space translate, because
            // a GuiTextField stores absolute screen coordinates.
            if (searchField != nullptr)
            {
                searchField->drawTextBox();
                if (searchField->getText().empty() && !searchField->getFocused())
                    fontRenderer->drawString("Search...", guiLeft + 84, guiTop + 7, 0xff606060);
            }
        }
        drawSlotBatch(false);
        drawScrollbar(guiLeft, guiTop);
    }

    if (tabVisible(activeTab))
        drawTab(activeTab, true);

    renderDisable(RenderCapability::DepthTest);

#if PLATFORM_PS2
    fontRenderer->drawStringWithShadow("L2", guiLeft + 146, guiTop - 15, 0xffe0e0e0);
    fontRenderer->drawStringWithShadow("R2", guiLeft + 146, guiTop + 139, 0xffe0e0e0);
    if (activeTab != CT26_INVENTORY)
        fontRenderer->drawStringWithShadow("L1/R1", guiLeft + 134, guiTop + 149, 0xffb8b8b8);
#endif

    if (activeTab == CT26_INVENTORY)
        drawPlayerPreview(guiLeft, guiTop);

    renderEnable(RenderCapability::Lighting);
}

float_t GuiContainerCreative26::getSlotItemScale(Slot *slot) const
{
    if (slot == nullptr)
        return 1.0f;

    ItemStack *stack = slot->getStack();
    if (stack == nullptr)
        return 1.0f;
    Item *item = stack->getItem();
    if (item == nullptr)
        return 1.0f;

    const int_t blockId = item->getBlockIDForRender();
    // The End and Nether portal items are drawn as flat 16x16 icons even
    // though they are block items, so they keep the normal 2D item size.
    if (blockId == (Block::endPortal != nullptr ? Block::endPortal->blockID : -1) ||
        blockId == (Block::portal != nullptr ? Block::portal->blockID : -1))
        return 1.0f;
    if (blockId >= 0 && blockId < Block::BLOCK_REGISTRY_SIZE &&
        Block::blocksList[blockId] != nullptr &&
        RenderBlocks::renderItemIn3d(Block::blocksList[blockId]->getRenderType()))
        return 0.85f;

    return 1.0f;
}

void GuiContainerCreative26::drawGuiContainerForegroundLayer()
{
    if (activeTab >= 0 && activeTab < CT26_COUNT &&
        activeTab != CT26_SEARCH && activeTab != CT26_INVENTORY)
        fontRenderer->drawString(kTabNames[activeTab], 8, 6, 0xff404040);
}

void GuiContainerCreative26::drawCreativeTabTooltip(const char *text, int_t x, int_t y)
{
    if (text == nullptr || fontRenderer == nullptr)
        return;

    const int_t textW = fontRenderer->getStringWidth(text);
    const int_t width = textW + 8;
    drawGradientRect(x - 3, y - 12, x + width + 3, y - 2, 0xf0100010, 0xf0100010);
    drawRect(x - 3, y - 12, x + width + 3, y - 11, 0xff5000ff);
    drawRect(x - 3, y - 3, x + width + 3, y - 2, 0xff28007f);
    fontRenderer->drawStringWithShadow(text, x, y - 10, 0xffffffff);
}

int_t GuiContainerCreative26::mapToPlayerContainerSlot(const Slot *slot) const
{
    if (slot == nullptr)
        return -1;
    const int_t index = slot->slotNumber;
    if (index >= ContainerCreative::MODERN_ARMOR_START &&
        index < ContainerCreative::MODERN_MAIN_START)
        return 5 + (index - ContainerCreative::MODERN_ARMOR_START);
    if (index >= ContainerCreative::MODERN_MAIN_START &&
        index < ContainerCreative::MODERN_HOTBAR_START)
        return 9 + (index - ContainerCreative::MODERN_MAIN_START);
    if (index >= ContainerCreative::MODERN_HOTBAR_START &&
        index < ContainerCreative::MODERN_TRASH_SLOT)
        return 36 + (index - ContainerCreative::MODERN_HOTBAR_START);
    return -1;
}

void GuiContainerCreative26::syncPlayerInventory(const int_t *beforeIds,
                                                 const int_t *beforeCounts,
                                                 const int_t *beforeDamage)
{
    EntityPlayer *p = getContainerPlayer();
    if (p == nullptr && mc != nullptr)
        p = mc->thePlayer;
    if (p == nullptr || p->inventory == nullptr || mc == nullptr ||
        mc->playerController == nullptr)
        return;

    for (int_t i = 0; i < 40; ++i)
    {
        ItemStack *stack = p->inventory->getStackInSlot(i);
        const int_t id = stack != nullptr ? stack->itemID : -1;
        const int_t count = stack != nullptr ? stack->stackSize : 0;
        const int_t damage = stack != nullptr ? stack->getItemDamage() : 0;
        if (id != beforeIds[i] || count != beforeCounts[i] || damage != beforeDamage[i])
            mc->playerController->sendSlotPacket(stack, i);
    }
}

void GuiContainerCreative26::handleTrashClick(int_t button, bool shift)
{
    EntityPlayer *p = getContainerPlayer();
    if (p == nullptr && mc != nullptr)
        p = mc->thePlayer;
    if (p == nullptr || p->inventory == nullptr)
        return;

    InventoryPlayer *inventory = p->inventory;
    int_t beforeIds[40];
    int_t beforeCounts[40];
    int_t beforeDamage[40];
    for (int_t i = 0; i < 40; ++i)
    {
        ItemStack *stack = inventory->getStackInSlot(i);
        beforeIds[i] = stack != nullptr ? stack->itemID : -1;
        beforeCounts[i] = stack != nullptr ? stack->stackSize : 0;
        beforeDamage[i] = stack != nullptr ? stack->getItemDamage() : 0;
    }

    if (shift)
    {
        for (int_t i = 0; i < 40; ++i)
            inventory->setInventorySlotContents(i, nullptr);
        ItemStack *held = inventory->getItemStack();
        if (held != nullptr)
        {
            delete held;
            inventory->setItemStack(nullptr);
        }
    }
    else
    {
        ItemStack *held = inventory->getItemStack();
        if (held == nullptr)
            return;
        // 26.3 destroys the whole carried stack in the trash, whichever mouse
        // button opened the slot.
        delete held;
        inventory->setItemStack(nullptr);
        (void)button;
    }

    syncPlayerInventory(beforeIds, beforeCounts, beforeDamage);
    if (mc != nullptr && mc->sndManager != nullptr)
        mc->sndManager->playSoundFX("random.pop", 0.6f, 0.8f);
}

void GuiContainerCreative26::handleMouseClick(Slot *slot, int_t slotId, int_t button, bool shift)
{
    EntityPlayer *p = getContainerPlayer();
    if (p == nullptr && mc != nullptr)
        p = mc->thePlayer;
    if (p == nullptr || p->inventory == nullptr)
        return;

    InventoryPlayer *playerInventory = p->inventory;
    if (slot == nullptr)
    {
        ItemStack *held = playerInventory->getItemStack();
        if (held == nullptr)
            return;

        if (button == 0)
        {
            playerInventory->setItemStack(nullptr);
            p->dropPlayerItem(held);
            if (mc->playerController != nullptr)
                mc->playerController->sendPacketDropItem(held);
        }
        else if (button == 1)
        {
            ItemStack *dropped = held->splitStack(1);
            p->dropPlayerItem(dropped);
            if (mc->playerController != nullptr)
                mc->playerController->sendPacketDropItem(dropped);
            if (held->stackSize == 0)
            {
                delete held;
                playerInventory->setItemStack(nullptr);
            }
        }
        return;
    }

    const int_t index = slot->slotNumber;
    if (index == ContainerCreative::MODERN_TRASH_SLOT)
    {
        handleTrashClick(button, shift);
        return;
    }

    if (index >= ContainerCreative::MODERN_ARMOR_START &&
        index < ContainerCreative::MODERN_TRASH_SLOT)
    {
        const int_t mapped = mapToPlayerContainerSlot(slot);
        if (mapped < 0 || p->inventorySlots == nullptr)
            return;

        int_t beforeIds[40];
        int_t beforeCounts[40];
        int_t beforeDamage[40];
        for (int_t i = 0; i < 40; ++i)
        {
            ItemStack *stack = playerInventory->getStackInSlot(i);
            beforeIds[i] = stack != nullptr ? stack->itemID : -1;
            beforeCounts[i] = stack != nullptr ? stack->stackSize : 0;
            beforeDamage[i] = stack != nullptr ? stack->getItemDamage() : 0;
        }

        p->inventorySlots->slotClick(mapped, button, shift, p);
        syncPlayerInventory(beforeIds, beforeCounts, beforeDamage);
        return;
    }

    if (index >= 0 && index < ContainerCreative::MODERN_CREATIVE_SLOTS)
    {
        // ItemPickerMenu creative slot: an infinite source, never consumed.
        ItemStack *held = playerInventory->getItemStack();
        ItemStack *listed = slot->getStack();

        if (held != nullptr && listed != nullptr && held->isItemEqual(listed))
        {
            if (button == 0)
            {
                if (shift)
                    held->stackSize = held->getMaxStackSize();
                else if (held->stackSize < held->getMaxStackSize())
                    ++held->stackSize;
            }
            else if (held->stackSize <= 1)
            {
                delete held;
                playerInventory->setItemStack(nullptr);
            }
            else
            {
                --held->stackSize;
            }
        }
        else if (held != nullptr)
        {
            if (button == 0 || held->stackSize <= 1)
            {
                delete held;
                playerInventory->setItemStack(nullptr);
            }
            else
            {
                --held->stackSize;
            }
        }
        else if (listed == nullptr)
        {
            playerInventory->setItemStack(nullptr);
        }
        else
        {
            ItemStack *copy = ItemStack::copyItemStack(listed);
            if (copy != nullptr && shift)
                copy->stackSize = copy->getMaxStackSize();
            playerInventory->setItemStack(copy);
        }
        return;
    }

    // Fallback for any future slot kind: keep the cursor/container consistent.
    GuiContainer::handleMouseClick(slot, slotId, button, shift);
}

Slot *GuiContainerCreative26::getControllerNavigationTarget(Slot *selected, int_t dirX, int_t dirY)
{
#if PLATFORM_PS2 || PLATFORM_WII || PLATFORM_PSP
    if (selected == nullptr || inventorySlots == nullptr)
        return nullptr;

    ContainerCreative *container = creativeContainer();
    if (container == nullptr || container->isInventoryMode())
        return nullptr; // geometric fallback over the visible Inventory tab slots

    const int_t index = selected->slotNumber;
    if (index >= 0 && index < ContainerCreative::MODERN_CREATIVE_SLOTS)
    {
        const int_t column = index % 9;
        const int_t row = index / 9;
        if (dirX != 0)
        {
            const int_t target = column + dirX;
            if (target < 0 || target >= 9)
                return selected;
            return inventorySlots->slots[(std::size_t)(row * 9 + target)];
        }
        if (dirY < 0)
        {
            if (row > 0)
                return inventorySlots->slots[(std::size_t)((row - 1) * 9 + column)];
            scrollRows(-1);
            return selected;
        }
        if (dirY > 0)
        {
            if (row < 4)
                return inventorySlots->slots[(std::size_t)((row + 1) * 9 + column)];
            if (scrollRows(1))
                return selected;
            if (inventorySlots->slots.size() >
                (std::size_t)(ContainerCreative::MODERN_HOTBAR_START + column))
                return inventorySlots->slots[(std::size_t)(ContainerCreative::MODERN_HOTBAR_START + column)];
        }
    }
    else if (index >= ContainerCreative::MODERN_HOTBAR_START &&
             index < ContainerCreative::MODERN_TRASH_SLOT)
    {
        const int_t column = index - ContainerCreative::MODERN_HOTBAR_START;
        if (dirY < 0)
            return inventorySlots->slots[(std::size_t)(4 * 9 + column)];
        if (dirX != 0)
        {
            const int_t target = column + dirX;
            if (target < 0 || target >= 9)
                return selected;
            return inventorySlots->slots[(std::size_t)(ContainerCreative::MODERN_HOTBAR_START + target)];
        }
    }
#endif
    return nullptr;
}
