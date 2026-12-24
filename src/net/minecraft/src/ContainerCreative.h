#pragma once

#include "Container.h"
#include <string>
#include <vector>

class EntityPlayer;
class InventoryBasic;
class ItemStack;

enum CreativeTabCategory
{
    CREATIVE_TAB_BUILDING = 0,
    CREATIVE_TAB_DECORATION,
    CREATIVE_TAB_REDSTONE_TRANSPORT,
    CREATIVE_TAB_MATERIALS,
    CREATIVE_TAB_FOOD,
    CREATIVE_TAB_COMBAT_TOOLS,
    CREATIVE_TAB_BREWING,
    CREATIVE_TAB_MISC,
    CREATIVE_TAB_ALL,
    CREATIVE_TAB_COUNT
};

// Tab identities of the 26.3 Creative screen. The numeric order is also the
// cycle order used by L1/R1; row/column placement lives in the screen.
enum CreativeTab26
{
    CT26_BUILDING = 0,
    CT26_COLORED,
    CT26_NATURAL,
    CT26_FUNCTIONAL,
    CT26_REDSTONE,
    CT26_TOOLS,
    CT26_COMBAT,
    CT26_FOOD,
    CT26_INGREDIENTS,
    CT26_SPAWN_EGGS,
    CT26_SEARCH,
    CT26_INVENTORY,
    CT26_COUNT
};

// net.minecraft.src.ContainerCreative
class ContainerCreative : public Container
{
public:
    explicit ContainerCreative(EntityPlayer *player, bool modern26 = false, bool legacyConsole = false);
    ~ContainerCreative() override;

    bool isUsableByPlayer(EntityPlayer *player) override;
    void scrollTo(float_t scroll);
    // Highest first-row index that still fills the grid (legacy console 10x5,
    // classic 8x9 or modern 9x5).
    int_t getMaxFirstRow() const;
    int_t scrollableRows() const;

    void setCategory(int_t tabIndex);
    int_t getCategory() const { return currentTab; }

    // 26.3 tab support. The classic setCategory() above is left untouched for
    // the original (non-legacy) Creative screen.
    void setModernTab(int_t tab);
    int_t getModernTab() const { return modernTab; }
    bool isInventoryMode() const { return inventoryMode; }
    int_t getModernTabItemCount(int_t tab) const;
    void applyModernSearch(const std::string &query);

    // Slot layout of the 26.3 ItemPickerMenu plus the player inventory that
    // the Inventory tab shows in the same container.
    static constexpr int_t MODERN_CREATIVE_SLOTS = 45;
    static constexpr int_t MODERN_ARMOR_START = 45;
    static constexpr int_t MODERN_MAIN_START = 49;
    static constexpr int_t MODERN_HOTBAR_START = 76;
    static constexpr int_t MODERN_TRASH_SLOT = 85;
    static constexpr int_t MODERN_SLOT_COUNT = 86;

protected:
    void retrySlotClick(int_t slot, int_t button, bool shift, EntityPlayer *player) override;

public:
    std::vector<ItemStack *> itemList;
    std::vector<ItemStack *> masterList;
    std::vector<ItemStack *> tabItems[CREATIVE_TAB_COUNT];
    std::vector<ItemStack *> modernTabItems[CT26_COUNT];
    int_t currentTab;
    int_t modernTab;
    bool modern26Layout;
    bool legacyConsoleLayout;
    bool inventoryMode;
    // The 26.3 screen owns its page buffer so two split-screen Creative
    // screens cannot overwrite each other's visible page. The original
    // screen keeps using GuiContainerCreative's process-wide buffer.
    InventoryBasic *creativeInventory;
    InventoryBasic *trashInventory;
};

