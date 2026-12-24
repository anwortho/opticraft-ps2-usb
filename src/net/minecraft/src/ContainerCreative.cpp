#include "ContainerCreative.h"

#include "Block.h"
#include "BlockPortal.h"
#include "BlockDeadBush.h"
#include "BlockFlower.h"
#include "BlockGrass.h"
#include "BlockLeaves.h"
#include "BlockLilyPad.h"
#include "BlockMycelium.h"
#include "BlockTallGrass.h"
#include "BlockVine.h"
#include "EntityList.h"
#include "EntityPlayer.h"
#include "GuiContainerCreative.h"
#include "GuiLegacyCreative.h"
#include "CreativeLayout.h"
#include "InventoryBasic.h"
#include "InventoryPlayer.h"
#include "Item.h"
#include "ItemArmor.h"
#include "ItemStack.h"
#include "NewFeatures.h"
#include "Slot.h"
#include "Minecraft.h"
#include "GameSettings.h"

#include <algorithm>
#include <cctype>
#include <cmath>

namespace
{
std::string lowerName(const std::string &value)
{
    std::string result = value;
    std::transform(result.begin(), result.end(), result.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return result;
}

bool nameHas(const std::string &name, const char *needle)
{
    return name.find(needle) != std::string::npos;
}

const char *dyeColorName(int_t damage)
{
    static const char *const names[16] = {
        "white", "orange", "magenta", "light blue", "yellow", "lime", "pink", "gray",
        "light gray", "cyan", "purple", "blue", "brown", "green", "red", "black"
    };
    return names[damage & 15];
}

bool isFoodItem(const Item *item)
{
    if (item == nullptr)
        return false;
    return item == Item::appleRed || item == Item::appleGold || item == Item::bread ||
           item == Item::porkRaw || item == Item::porkCooked || item == Item::fishRaw ||
           item == Item::fishCooked || item == Item::cake || item == Item::cookie ||
           item == Item::melon || item == Item::beefRaw || item == Item::beefCooked ||
           item == Item::chickenRaw || item == Item::chickenCooked || item == Item::rottenFlesh ||
           item == Item::bowlSoup || item == Item::spiderEye || item == Item::potion;
}

bool isCombatItem(const Item *item, const std::string &name)
{
    if (item == nullptr)
        return false;
    if (dynamic_cast<const ItemArmor *>(item) != nullptr)
        return true;
    if (item == Item::swordWood || item == Item::swordStone || item == Item::swordSteel ||
        item == Item::swordDiamond || item == Item::swordGold || item == Item::bow ||
        item == Item::arrow)
        return true;
    return nameHas(name, "sword") || nameHas(name, "helmet") || nameHas(name, "plate") ||
           nameHas(name, "leggings") || nameHas(name, "boots") ||
           (nameHas(name, "bow") && !nameHas(name, "bowl")) || nameHas(name, "arrow");
}

bool isToolItem(const Item *item, const std::string &name)
{
    if (item == nullptr)
        return false;
    if (nameHas(name, "pickaxe") || nameHas(name, "shovel") || nameHas(name, "axe") ||
        nameHas(name, "hoe") || nameHas(name, "bucket") || nameHas(name, "compass") ||
        nameHas(name, "clock") || nameHas(name, "map") || nameHas(name, "shears") ||
        nameHas(name, "fishing") || nameHas(name, "flintandsteel") || nameHas(name, "boat") ||
        nameHas(name, "minecart") || nameHas(name, "saddle") || nameHas(name, "lead"))
        return true;
    return item == Item::compass || item == Item::pocketSundial || item == Item::mapItem ||
           item == Item::shears || item == Item::fishingRod || item == Item::flintAndSteel ||
           item == Item::boat || item == Item::minecartEmpty || item == Item::minecartCrate ||
           item == Item::minecartPowered;
}

bool isRedstoneItem(const Item *item)
{
    return item != nullptr &&
           (item == Item::redstone || item == Item::redstoneRepeater);
}

int_t modernTabForStack(ItemStack *stack)
{
    if (stack == nullptr)
        return CT26_INGREDIENTS;

    Item *item = stack->getItem();
    const int_t id = stack->itemID;
    const std::string name = lowerName(stack->getItemName());

    if (Item::monsterPlacer != nullptr && id == Item::monsterPlacer->shiftedIndex)
        return CT26_SPAWN_EGGS;
    if (Item::potion != nullptr && id == Item::potion->shiftedIndex)
        return CT26_FOOD;

    if (Block::cloth != nullptr && id == Block::cloth->blockID)
        return CT26_COLORED;

    if (NewFeatures::isBedItem(id) || NewFeatures::isSignItem(id))
        return CT26_FUNCTIONAL;

    if (NewFeatures::isCraftItem(id))
    {
        if (isCombatItem(item, name))
            return CT26_COMBAT;
        if (isToolItem(item, name))
            return CT26_TOOLS;
        return CT26_INGREDIENTS;
    }

    const bool blockLike = id >= 0 && id < 256;
    const bool featureBlock = NewFeatures::isPlainFeatureBlock(id) ||
                              NewFeatures::isStairDisplayBlock(id);
    if (blockLike || featureBlock)
    {
        if (nameHas(name, "cloth") || nameHas(name, "wool"))
            return CT26_COLORED;

        if (Block::portal != nullptr && id == Block::portal->blockID)
            return CT26_FUNCTIONAL;

        // 26.3 Nether flora and terrain.
        if (nameHas(name, "nylium") || nameHas(name, "fungus") ||
            nameHas(name, "roots") || nameHas(name, "sprouts") ||
            nameHas(name, "vines") || nameHas(name, "magma") ||
            name == "tile.soul_soil" || name == "tile.hellsand")
            return CT26_NATURAL;
        if (nameHas(name, "crying_obsidian") || nameHas(name, "respawn_anchor") ||
            nameHas(name, "soul_fire") || nameHas(name, "soul_torch") ||
            nameHas(name, "soul_lantern"))
            return CT26_FUNCTIONAL;

        // Crafted structural blocks before the broad "stone"/"sand" checks.
        if (nameHas(name, "stonebrick") || nameHas(name, "stonemoss") ||
            nameHas(name, "sandstone") || nameHas(name, "brick") ||
            nameHas(name, "stairs") || nameHas(name, "stoneslab") ||
            name == "tile.wood" || nameHas(name, "planks") ||
            nameHas(name, "glass") || nameHas(name, "netherbrick") ||
            nameHas(name, "whitestone"))
            return CT26_BUILDING;

        if (nameHas(name, "chest") || nameHas(name, "workbench") || nameHas(name, "furnace") ||
            nameHas(name, "bookshelf") || nameHas(name, "enchantment") || name == "tile.bed" ||
            nameHas(name, "sign") || nameHas(name, "door") || nameHas(name, "ladder") ||
            nameHas(name, "torch") || nameHas(name, "trapdoor") || nameHas(name, "fence") ||
            nameHas(name, "mobspawner") || nameHas(name, "cake") || nameHas(name, "litpumpkin") ||
            nameHas(name, "brewingstand") || nameHas(name, "cauldron"))
            return CT26_FUNCTIONAL;

        if (nameHas(name, "redstone") || nameHas(name, "tnt") || nameHas(name, "dispenser") ||
            nameHas(name, "piston") || nameHas(name, "rail") || nameHas(name, "lever") ||
            nameHas(name, "pressureplate") || nameHas(name, "notgate") || nameHas(name, "button") ||
            nameHas(name, "diode") || nameHas(name, "lamp") || nameHas(name, "musicblock") ||
            nameHas(name, "jukebox"))
            return CT26_REDSTONE;

        if (nameHas(name, "ore") || nameHas(name, "stone") || nameHas(name, "dirt") ||
            nameHas(name, "grass") || nameHas(name, "sand") || nameHas(name, "gravel") ||
            nameHas(name, "log") || nameHas(name, "leaves") ||
            nameHas(name, "sapling") || nameHas(name, "flower") || nameHas(name, "rose") ||
            nameHas(name, "mushroom") || nameHas(name, "tallgrass") || nameHas(name, "deadbush") ||
            nameHas(name, "cactus") || nameHas(name, "pumpkin") || nameHas(name, "melon") ||
            nameHas(name, "vine") || nameHas(name, "waterlily") || nameHas(name, "mycelium") ||
            nameHas(name, "snow") || nameHas(name, "ice") || nameHas(name, "hellrock") ||
            nameHas(name, "hellsand") || nameHas(name, "lightgem") || nameHas(name, "obsidian") ||
            nameHas(name, "bedrock") || nameHas(name, "sponge") || nameHas(name, "clay") ||
            nameHas(name, "web") || nameHas(name, "crops") || nameHas(name, "farmland") ||
            nameHas(name, "reeds"))
            return CT26_NATURAL;

        return CT26_BUILDING;
    }

    if (item == Item::sign || item == Item::painting || item == Item::doorWood ||
        item == Item::doorSteel || item == Item::brewingStand || item == Item::cauldron ||
        item == Item::bed)
        return CT26_FUNCTIONAL;

    if (isCombatItem(item, name))
        return CT26_COMBAT;
    if (isToolItem(item, name))
        return CT26_TOOLS;
    if (isFoodItem(item))
        return CT26_FOOD;
    if (isRedstoneItem(item))
        return CT26_REDSTONE;
    return CT26_INGREDIENTS;
}

// Armor slots of the 26.3 Creative Inventory tab. The slots wrap the real
// player armor inventory (36..39) so equipping and quick-moving share the
// exact rules the survival inventory already uses.
class CreativeArmorSlot : public Slot
{
public:
    CreativeArmorSlot(IInventory *inventory, int_t index, int_t x, int_t y, int_t type)
        : Slot(inventory, index, x, y), armorType(type)
    {
    }

    int_t getSlotStackLimit() override { return 1; }

    bool isItemValid(ItemStack *stack) override
    {
        if (stack == nullptr || !stack->isValid())
            return false;
        Item *item = stack->getItem();
        ItemArmor *armor = dynamic_cast<ItemArmor *>(item);
        if (armor != nullptr)
            return armor->armorType == armorType;
        return armorType == 0 && item != nullptr && Block::pumpkin != nullptr &&
               item->shiftedIndex == Block::pumpkin->blockID;
    }

private:
    int_t armorType;
};

// The 26.3 trash slot. Anything inserted is destroyed immediately; the
// backing inventory always reads back empty, so the slot never holds a stack.
class CreativeTrashInventory : public InventoryBasic
{
public:
    CreativeTrashInventory() : InventoryBasic("creativeTrash", 1, false) {}

    void setInventorySlotContents(int_t, ItemStack *stack) override { delete stack; }
    ItemStack *getStackInSlot(int_t) override { return nullptr; }
    ItemStack *getStackInSlotOnClosing(int_t) override { return nullptr; }
    ItemStack *decrStackSize(int_t, int_t) override { return nullptr; }
};
}

static int_t getCreativeCategory(ItemStack *stack)
{
    if (stack == nullptr)
        return CREATIVE_TAB_MATERIALS;

    const int_t id = stack->itemID;
    if (NewFeatures::isBedItem(id) || NewFeatures::isSignItem(id))
        return CREATIVE_TAB_DECORATION;
    if (NewFeatures::isStairDisplayBlock(id))
        return CREATIVE_TAB_BUILDING;
    if (NewFeatures::isPlainFeatureBlock(id))
        return CREATIVE_TAB_BUILDING;
    if (NewFeatures::isCraftItem(id))
        return NewFeatures::craftItemIsEquipment(id) ? CREATIVE_TAB_COMBAT_TOOLS
                                                     : CREATIVE_TAB_MATERIALS;

    if (id < 256)
    {
        // Redstone and mechanisms
        if ((Block::tnt != nullptr && id == Block::tnt->blockID) ||
            (Block::dispenser != nullptr && id == Block::dispenser->blockID) ||
            (Block::musicBlock != nullptr && id == Block::musicBlock->blockID) ||
            (Block::jukebox != nullptr && id == Block::jukebox->blockID) ||
            (Block::pistonStickyBase != nullptr && id == Block::pistonStickyBase->blockID) ||
            (Block::pistonBase != nullptr && id == Block::pistonBase->blockID) ||
            (Block::rail != nullptr && id == Block::rail->blockID) ||
            (Block::railPowered != nullptr && id == Block::railPowered->blockID) ||
            (Block::railDetector != nullptr && id == Block::railDetector->blockID) ||
            (Block::lever != nullptr && id == Block::lever->blockID) ||
            (Block::pressurePlateStone != nullptr && id == Block::pressurePlateStone->blockID) ||
            (Block::pressurePlatePlanks != nullptr && id == Block::pressurePlatePlanks->blockID) ||
            (Block::torchRedstoneActive != nullptr && id == Block::torchRedstoneActive->blockID) ||
            (Block::button != nullptr && id == Block::button->blockID) ||
            (Block::trapdoor != nullptr && id == Block::trapdoor->blockID) ||
            (Block::redstoneLampIdle != nullptr && id == Block::redstoneLampIdle->blockID))
        {
            return CREATIVE_TAB_REDSTONE_TRANSPORT;
        }

        // Decorative blocks
        if ((Block::leaves != nullptr && id == Block::leaves->blockID) ||
            (Block::sapling != nullptr && id == Block::sapling->blockID) ||
            (Block::deadBush != nullptr && id == Block::deadBush->blockID) ||
            (Block::sponge != nullptr && id == Block::sponge->blockID) ||
            (Block::plantYellow != nullptr && id == Block::plantYellow->blockID) ||
            (Block::plantRed != nullptr && id == Block::plantRed->blockID) ||
            (Block::mushroomBrown != nullptr && id == Block::mushroomBrown->blockID) ||
            (Block::mushroomRed != nullptr && id == Block::mushroomRed->blockID) ||
            (Block::cactus != nullptr && id == Block::cactus->blockID) ||
            (Block::melon != nullptr && id == Block::melon->blockID) ||
            (Block::pumpkin != nullptr && id == Block::pumpkin->blockID) ||
            (Block::pumpkinLantern != nullptr && id == Block::pumpkinLantern->blockID) ||
            (Block::vine != nullptr && id == Block::vine->blockID) ||
            (Block::fenceIron != nullptr && id == Block::fenceIron->blockID) ||
            (Block::thinGlass != nullptr && id == Block::thinGlass->blockID) ||
            (Block::netherFence != nullptr && id == Block::netherFence->blockID) ||
            (Block::waterlily != nullptr && id == Block::waterlily->blockID) ||
            (Block::tallGrass != nullptr && id == Block::tallGrass->blockID) ||
            (Block::chest != nullptr && id == Block::chest->blockID) ||
            (Block::workbench != nullptr && id == Block::workbench->blockID) ||
            (Block::cloth != nullptr && id == Block::cloth->blockID) ||
            (Block::fence != nullptr && id == Block::fence->blockID) ||
            (Block::fenceGate != nullptr && id == Block::fenceGate->blockID) ||
            (Block::ladder != nullptr && id == Block::ladder->blockID) ||
            (Block::torchWood != nullptr && id == Block::torchWood->blockID) ||
            (Block::enchantmentTable != nullptr && id == Block::enchantmentTable->blockID) ||
            (Block::bookShelf != nullptr && id == Block::bookShelf->blockID) ||
            (Block::stoneOvenIdle != nullptr && id == Block::stoneOvenIdle->blockID))
        {
            return CREATIVE_TAB_DECORATION;
        }

        return CREATIVE_TAB_BUILDING;
    }

    if ((Item::redstone != nullptr && id == Item::redstone->shiftedIndex) ||
        (Item::redstoneRepeater != nullptr && id == Item::redstoneRepeater->shiftedIndex) ||
        (Item::minecartEmpty != nullptr && id == Item::minecartEmpty->shiftedIndex) ||
        (Item::minecartCrate != nullptr && id == Item::minecartCrate->shiftedIndex) ||
        (Item::minecartPowered != nullptr && id == Item::minecartPowered->shiftedIndex) ||
        (Item::boat != nullptr && id == Item::boat->shiftedIndex) ||
        (Item::doorWood != nullptr && id == Item::doorWood->shiftedIndex) ||
        (Item::doorSteel != nullptr && id == Item::doorSteel->shiftedIndex))
    {
        return CREATIVE_TAB_REDSTONE_TRANSPORT;
    }

    if ((Item::dyePowder != nullptr && id == Item::dyePowder->shiftedIndex) ||
        (Item::painting != nullptr && id == Item::painting->shiftedIndex) ||
        (Item::sign != nullptr && id == Item::sign->shiftedIndex))
    {
        return CREATIVE_TAB_DECORATION;
    }

    if ((Item::appleRed != nullptr && id == Item::appleRed->shiftedIndex) ||
        (Item::appleGold != nullptr && id == Item::appleGold->shiftedIndex) ||
        (Item::bread != nullptr && id == Item::bread->shiftedIndex) ||
        (Item::porkRaw != nullptr && id == Item::porkRaw->shiftedIndex) ||
        (Item::porkCooked != nullptr && id == Item::porkCooked->shiftedIndex) ||
        (Item::fishRaw != nullptr && id == Item::fishRaw->shiftedIndex) ||
        (Item::fishCooked != nullptr && id == Item::fishCooked->shiftedIndex) ||
        (Item::cake != nullptr && id == Item::cake->shiftedIndex) ||
        (Item::cookie != nullptr && id == Item::cookie->shiftedIndex) ||
        (Item::melon != nullptr && id == Item::melon->shiftedIndex) ||
        (Item::beefRaw != nullptr && id == Item::beefRaw->shiftedIndex) ||
        (Item::beefCooked != nullptr && id == Item::beefCooked->shiftedIndex) ||
        (Item::chickenRaw != nullptr && id == Item::chickenRaw->shiftedIndex) ||
        (Item::chickenCooked != nullptr && id == Item::chickenCooked->shiftedIndex) ||
        (Item::rottenFlesh != nullptr && id == Item::rottenFlesh->shiftedIndex) ||
        (Item::bowlSoup != nullptr && id == Item::bowlSoup->shiftedIndex) ||
        (Item::spiderEye != nullptr && id == Item::spiderEye->shiftedIndex))
    {
        return CREATIVE_TAB_FOOD;
    }

    if ((Item::potion != nullptr && id == Item::potion->shiftedIndex) ||
        (Item::glassBottle != nullptr && id == Item::glassBottle->shiftedIndex) ||
        (Item::fermentedSpiderEye != nullptr && id == Item::fermentedSpiderEye->shiftedIndex) ||
        (Item::blazePowder != nullptr && id == Item::blazePowder->shiftedIndex) ||
        (Item::magmaCream != nullptr && id == Item::magmaCream->shiftedIndex) ||
        (Item::ghastTear != nullptr && id == Item::ghastTear->shiftedIndex) ||
        (Item::speckledMelon != nullptr && id == Item::speckledMelon->shiftedIndex) ||
        (Item::expBottle != nullptr && id == Item::expBottle->shiftedIndex))
    {
        return CREATIVE_TAB_BREWING;
    }

    {
        Item *miscItems[] = {
            Item::brewingStand, Item::cauldron, Item::eyeOfEnder, Item::bed, Item::bucketEmpty,
            Item::bucketWater, Item::bucketLava, Item::bucketMilk, Item::snowball, Item::paper,
            Item::book, Item::enderPearl, Item::monsterPlacer, Item::record13, Item::recordCat,
            Item::recordBlocks, Item::recordChirp, Item::recordFar, Item::recordMall,
            Item::recordMellohi, Item::recordStal, Item::recordStrad, Item::recordWard, Item::record11
        };
        for (Item *miscItem : miscItems)
            if (miscItem != nullptr && id == miscItem->shiftedIndex)
                return CREATIVE_TAB_MISC;
    }

    if ((Item::swordWood != nullptr && id == Item::swordWood->shiftedIndex) ||
        (Item::swordStone != nullptr && id == Item::swordStone->shiftedIndex) ||
        (Item::swordSteel != nullptr && id == Item::swordSteel->shiftedIndex) ||
        (Item::swordDiamond != nullptr && id == Item::swordDiamond->shiftedIndex) ||
        (Item::swordGold != nullptr && id == Item::swordGold->shiftedIndex) ||
        (Item::bow != nullptr && id == Item::bow->shiftedIndex) ||
        (Item::arrow != nullptr && id == Item::arrow->shiftedIndex) ||
        (Item::fishingRod != nullptr && id == Item::fishingRod->shiftedIndex) ||
        (Item::flintAndSteel != nullptr && id == Item::flintAndSteel->shiftedIndex) ||
        (Item::shears != nullptr && id == Item::shears->shiftedIndex) ||
        (Item::compass != nullptr && id == Item::compass->shiftedIndex) ||
        (Item::pocketSundial != nullptr && id == Item::pocketSundial->shiftedIndex) ||
        (Item::mapItem != nullptr && id == Item::mapItem->shiftedIndex) ||
        (Item::pickaxeWood != nullptr && id == Item::pickaxeWood->shiftedIndex) ||
        (Item::pickaxeStone != nullptr && id == Item::pickaxeStone->shiftedIndex) ||
        (Item::pickaxeSteel != nullptr && id == Item::pickaxeSteel->shiftedIndex) ||
        (Item::pickaxeDiamond != nullptr && id == Item::pickaxeDiamond->shiftedIndex) ||
        (Item::pickaxeGold != nullptr && id == Item::pickaxeGold->shiftedIndex) ||
        (Item::shovelWood != nullptr && id == Item::shovelWood->shiftedIndex) ||
        (Item::shovelStone != nullptr && id == Item::shovelStone->shiftedIndex) ||
        (Item::shovelSteel != nullptr && id == Item::shovelSteel->shiftedIndex) ||
        (Item::shovelDiamond != nullptr && id == Item::shovelDiamond->shiftedIndex) ||
        (Item::shovelGold != nullptr && id == Item::shovelGold->shiftedIndex) ||
        (Item::axeWood != nullptr && id == Item::axeWood->shiftedIndex) ||
        (Item::axeStone != nullptr && id == Item::axeStone->shiftedIndex) ||
        (Item::axeSteel != nullptr && id == Item::axeSteel->shiftedIndex) ||
        (Item::axeDiamond != nullptr && id == Item::axeDiamond->shiftedIndex) ||
        (Item::axeGold != nullptr && id == Item::axeGold->shiftedIndex) ||
        (Item::hoeWood != nullptr && id == Item::hoeWood->shiftedIndex) ||
        (Item::hoeStone != nullptr && id == Item::hoeStone->shiftedIndex) ||
        (Item::hoeSteel != nullptr && id == Item::hoeSteel->shiftedIndex) ||
        (Item::hoeDiamond != nullptr && id == Item::hoeDiamond->shiftedIndex) ||
        (Item::hoeGold != nullptr && id == Item::hoeGold->shiftedIndex) ||
        (Item::helmetLeather != nullptr && id == Item::helmetLeather->shiftedIndex) ||
        (Item::plateLeather != nullptr && id == Item::plateLeather->shiftedIndex) ||
        (Item::legsLeather != nullptr && id == Item::legsLeather->shiftedIndex) ||
        (Item::bootsLeather != nullptr && id == Item::bootsLeather->shiftedIndex) ||
        (Item::helmetChain != nullptr && id == Item::helmetChain->shiftedIndex) ||
        (Item::plateChain != nullptr && id == Item::plateChain->shiftedIndex) ||
        (Item::legsChain != nullptr && id == Item::legsChain->shiftedIndex) ||
        (Item::bootsChain != nullptr && id == Item::bootsChain->shiftedIndex) ||
        (Item::helmetSteel != nullptr && id == Item::helmetSteel->shiftedIndex) ||
        (Item::plateSteel != nullptr && id == Item::plateSteel->shiftedIndex) ||
        (Item::legsSteel != nullptr && id == Item::legsSteel->shiftedIndex) ||
        (Item::bootsSteel != nullptr && id == Item::bootsSteel->shiftedIndex) ||
        (Item::helmetDiamond != nullptr && id == Item::helmetDiamond->shiftedIndex) ||
        (Item::plateDiamond != nullptr && id == Item::plateDiamond->shiftedIndex) ||
        (Item::legsDiamond != nullptr && id == Item::legsDiamond->shiftedIndex) ||
        (Item::bootsDiamond != nullptr && id == Item::bootsDiamond->shiftedIndex) ||
        (Item::helmetGold != nullptr && id == Item::helmetGold->shiftedIndex) ||
        (Item::plateGold != nullptr && id == Item::plateGold->shiftedIndex) ||
        (Item::legsGold != nullptr && id == Item::legsGold->shiftedIndex) ||
        (Item::bootsGold != nullptr && id == Item::bootsGold->shiftedIndex))
    {
        return CREATIVE_TAB_COMBAT_TOOLS;
    }

    return CREATIVE_TAB_MATERIALS;
}

namespace
{
struct CreativeEntry
{
    int_t id;
    int_t meta;
};

CreativeEntry cb(Block *block, int_t meta = 0)
{
    return CreativeEntry{ block != nullptr ? static_cast<int_t>(block->blockID) : -1, meta };
}

CreativeEntry ci(Item *item, int_t meta = 0)
{
    return CreativeEntry{ item != nullptr ? static_cast<int_t>(item->shiftedIndex) : -1, meta };
}

// Raw vanilla id, for things the game only knows through the id tables.
CreativeEntry cr(int_t id, int_t meta = 0)
{
    return CreativeEntry{ id, meta };
}

// Builds every tab: first the items pinned in the Legacy Console Edition order
// (anything the game does not have yet is simply skipped), then whatever is left
// in the game's own order.
void buildLegacyCreativeTabs(const std::vector<ItemStack *> &master, std::vector<ItemStack *> *tabs)
{
    std::vector<char> used(master.size(), 0);

    auto place = [&](int_t tab, const CreativeEntry &entry) {
        if (entry.id < 0)
            return;
        for (std::size_t i = 0; i < master.size(); ++i)
        {
            ItemStack *stack = master[i];
            if (used[i] || stack == nullptr || stack->itemID != entry.id || stack->getItemDamage() != entry.meta)
                continue;
            used[i] = 1;
            tabs[tab].push_back(stack);
            return;
        }
    };

    // ---- Building Blocks ----
    {
        const CreativeEntry order[] = {
            cb(Block::stone, 0), cb(Block::stone, 1), cb(Block::stone, 2), cb(Block::stone, 3),
            cb(Block::stone, 4), cb(Block::stone, 5), cb(Block::stone, 6),
            cb(Block::grass), cb(Block::dirt), cb(Block::cobblestone),
            cb(Block::sand), cb(Block::sandStone, 0), cb(Block::sandStone, 1), cb(Block::sandStone, 2),
            cb(nullptr), cb(Block::blockGold), cb(Block::blockSteel), cb(Block::blockLapis),
            cb(Block::blockDiamond), cb(nullptr), cb(nullptr, 0),
            cb(Block::oreCoal), cb(Block::oreLapis), cb(Block::oreDiamond), cb(Block::oreRedstone),
            cb(Block::oreIron), cb(Block::oreGold), cb(nullptr), cb(nullptr),
            cb(Block::bedrock),
            cb(Block::planks, 0), cb(Block::planks, 1), cb(Block::planks, 2), cb(Block::planks, 3),
            cb(Block::planks, 4), cb(Block::planks, 5),
            cb(Block::wood, 0), cb(Block::wood, 1), cb(Block::wood, 2), cb(Block::wood, 3),
            cb(Block::stoneBrick, 0), cb(Block::brick), cb(Block::cobblestoneMossy)
        };
        for (const CreativeEntry &entry : order)
            place(CREATIVE_TAB_BUILDING, entry);
    }

    // ---- Redstone & Transportation ----
    {
        const CreativeEntry order[] = {
            cb(Block::rail), cb(Block::railPowered), cb(Block::railDetector), cb(Block::ladder),
            ci(Item::minecartEmpty), ci(Item::minecartCrate), ci(Item::minecartPowered),
            ci(Item::saddle), ci(Item::boat),
            cb(Block::dispenser), cb(Block::musicBlock), cb(Block::pistonBase), cb(Block::pistonStickyBase),
            cb(Block::tnt), cb(Block::lever), cb(Block::button),
            cb(Block::pressurePlateStone), cb(Block::pressurePlatePlanks),
            ci(Item::redstone), cb(nullptr), cb(Block::torchRedstoneActive),
            ci(Item::redstoneRepeater), cb(Block::redstoneLampIdle), cb(Block::trapdoor)
        };
        for (const CreativeEntry &entry : order)
            place(CREATIVE_TAB_REDSTONE_TRANSPORT, entry);
    }

    // ---- Materials ----
    {
        const CreativeEntry head[] = {
            ci(Item::coal, 0), ci(Item::coal, 1), ci(Item::diamond), ci(nullptr),
            ci(Item::ingotIron), ci(Item::ingotGold), ci(nullptr), ci(Item::brick), cr(405), ci(Item::stick),
            ci(Item::bowlEmpty), ci(Item::bone), ci(Item::silk), ci(Item::feather), ci(Item::flint),
            ci(Item::leather), cr(415), ci(Item::gunpowder), ci(Item::clay), ci(Item::lightStoneDust),
            ci(Item::seeds), ci(Item::melonSeeds), ci(Item::pumpkinSeeds), ci(Item::wheat), ci(Item::reed),
            ci(Item::egg), ci(Item::sugar), ci(Item::slimeBall), ci(Item::blazeRod), ci(Item::goldNugget),
            ci(Item::netherStalkSeeds)
        };
        for (const CreativeEntry &entry : head)
            place(CREATIVE_TAB_MATERIALS, entry);
        // Dyes: red, orange, yellow, lime, light blue, cyan, blue, purple, magenta, pink,
        // white, light gray, gray, black, green, brown.
        const int_t dyeOrder[16] = { 1, 14, 11, 10, 12, 6, 4, 5, 13, 9, 15, 7, 8, 0, 2, 3 };
        for (int_t dye : dyeOrder)
            place(CREATIVE_TAB_MATERIALS, ci(Item::dyePowder, dye));
    }

    // ---- Food ----
    {
        const CreativeEntry order[] = {
            ci(Item::appleRed), ci(Item::appleGold, 0), ci(Item::melon), ci(Item::bowlSoup),
            ci(Item::bread), ci(Item::cake), ci(Item::cookie), ci(Item::fishRaw), ci(Item::fishCooked),
            ci(Item::porkRaw), ci(Item::porkCooked), ci(Item::beefRaw), ci(Item::chickenRaw),
            ci(Item::chickenCooked), cr(423), ci(Item::beefCooked), cr(411), cr(412),
            ci(Item::rottenFlesh), ci(Item::spiderEye),
            cr(400)
        };
        for (const CreativeEntry &entry : order)
            place(CREATIVE_TAB_FOOD, entry);
    }

    // ---- Tools, Weapons & Armor (one material per row, 10 columns) ----
    {
        const CreativeEntry order[] = {
            ci(Item::compass), ci(Item::helmetLeather), ci(Item::plateLeather), ci(Item::legsLeather), ci(Item::bootsLeather),
            ci(Item::swordWood), ci(Item::shovelWood), ci(Item::pickaxeWood), ci(Item::axeWood), ci(Item::hoeWood),
            ci(Item::mapItem), ci(Item::helmetChain), ci(Item::plateChain), ci(Item::legsChain), ci(Item::bootsChain),
            ci(Item::swordStone), ci(Item::shovelStone), ci(Item::pickaxeStone), ci(Item::axeStone), ci(Item::hoeStone),
            ci(Item::bow), ci(Item::helmetSteel), ci(Item::plateSteel), ci(Item::legsSteel), ci(Item::bootsSteel),
            ci(Item::swordSteel), ci(Item::shovelSteel), ci(Item::pickaxeSteel), ci(Item::axeSteel), ci(Item::hoeSteel),
            ci(Item::arrow), ci(Item::helmetGold), ci(Item::plateGold), ci(Item::legsGold), ci(Item::bootsGold),
            ci(Item::swordGold), ci(Item::shovelGold), ci(Item::pickaxeGold), ci(Item::axeGold), ci(Item::hoeGold),
            ci(Item::flintAndSteel), ci(Item::helmetDiamond), ci(Item::plateDiamond), ci(Item::legsDiamond), ci(Item::bootsDiamond),
            ci(Item::swordDiamond), ci(Item::shovelDiamond), ci(Item::pickaxeDiamond), ci(Item::axeDiamond), ci(Item::hoeDiamond)
        };
        for (const CreativeEntry &entry : order)
            place(CREATIVE_TAB_COMBAT_TOOLS, entry);
    }

    // ---- Brewing (potions follow in the game's own order) ----
    {
        const CreativeEntry order[] = {
            ci(Item::expBottle), ci(Item::ghastTear), ci(Item::fermentedSpiderEye), ci(Item::blazePowder),
            ci(Item::magmaCream), ci(Item::speckledMelon), cr(414), ci(Item::glassBottle)
        };
        for (const CreativeEntry &entry : order)
            place(CREATIVE_TAB_BREWING, entry);
    }

    // ---- Miscellaneous ----
    {
        const CreativeEntry head[] = {
            cb(Block::chest), cr(130), cb(Block::workbench), cb(Block::stoneOvenIdle), ci(Item::brewingStand),
            cb(Block::enchantmentTable), cr(138), cr(120), cb(Block::jukebox), cr(145),
            ci(Item::bed), ci(Item::bucketEmpty), ci(Item::bucketLava), ci(Item::bucketWater), ci(Item::bucketMilk),
            ci(Item::cauldron), ci(Item::snowball), ci(Item::paper), ci(Item::book),
            ci(Item::enderPearl), ci(Item::eyeOfEnder)
        };
        for (const CreativeEntry &entry : head)
            place(CREATIVE_TAB_MISC, entry);
        // Spawn eggs in the console order: monsters, then animals, then villagers.
        // Husk (23) and the wither skeleton egg are not in the console list; they close the egg section.
        const int_t eggOrder[] = { 50, 51, 52, 54, 55, 56, 57, 58, 59, 60, 61, 62, 66, 90, 91, 92, 93, 94, 95, 96, 98, 101, 120,
                                   23 };
        for (int_t egg : eggOrder)
            place(CREATIVE_TAB_MISC, ci(Item::monsterPlacer, egg));
        const CreativeEntry discs[] = {
            ci(Item::record13), ci(Item::recordCat), ci(Item::recordBlocks), ci(Item::recordChirp),
            ci(Item::recordFar), ci(Item::recordMall), ci(Item::recordMellohi), ci(Item::recordStal),
            ci(Item::recordStrad), ci(Item::recordWard), ci(Item::record11),
            cr(256 + 2011) // 1.13 "wait": no Item.h static, only the item table
        };
        for (const CreativeEntry &entry : discs)
            place(CREATIVE_TAB_MISC, entry);
    }

    // Everything not pinned above keeps the game's own order and category.
    for (std::size_t i = 0; i < master.size(); ++i)
    {
        if (used[i] || master[i] == nullptr)
            continue;
        const int_t cat = getCreativeCategory(master[i]);
        if (cat >= 0 && cat < CREATIVE_TAB_ALL)
            tabs[cat].push_back(master[i]);
    }
}
}


ContainerCreative::ContainerCreative(EntityPlayer *player, bool modern26, bool legacyConsole)
    : currentTab(0), modernTab(CT26_BUILDING), modern26Layout(modern26),
      legacyConsoleLayout(legacyConsole), inventoryMode(false), creativeInventory(nullptr), trashInventory(nullptr)
{
    auto addItemStack = [this](ItemStack *stack) {
        if (stack == nullptr)
            return;
        masterList.push_back(stack);
        if (modern26Layout)
        {
            const int_t modern = modernTabForStack(stack);
            if (modern >= 0 && modern < CT26_COUNT)
                modernTabItems[modern].push_back(stack);
        }
        else if (legacyConsoleLayout)
        {
            // Tabs are filled after the full item list exists, in the pinned
            // Legacy Console order (buildLegacyCreativeTabs).
            tabItems[CREATIVE_TAB_ALL].push_back(stack);
        }
        else
        {
            const int_t cat = getCreativeCategory(stack);
            if (cat >= 0 && cat < CREATIVE_TAB_COUNT)
                tabItems[cat].push_back(stack);
            tabItems[CREATIVE_TAB_ALL].push_back(stack);
        }
    };

    Block *blocks[] = {
        Block::cobblestone, Block::stone, Block::oreDiamond, Block::oreGold, Block::oreIron, Block::oreCoal,
        Block::oreLapis, Block::oreRedstone, Block::stoneBrick, Block::stoneBrick, Block::stoneBrick,
        Block::stoneBrick, Block::blockClay, Block::blockDiamond, Block::blockGold, Block::blockSteel,
        Block::bedrock, Block::blockLapis, Block::brick, Block::cobblestoneMossy, Block::stairSingle,
        Block::stairSingle, Block::stairSingle, Block::stairSingle, Block::stairSingle, Block::stairSingle,
        Block::obsidian, Block::netherrack, Block::slowSand, Block::glowStone, Block::wood, Block::wood,
        Block::wood, Block::wood, Block::leaves, Block::leaves, Block::leaves, Block::leaves, Block::dirt,
        Block::grass, Block::sand, Block::sandStone, Block::sandStone, Block::sandStone, Block::gravel,
        Block::web, Block::planks, Block::planks, Block::planks, Block::planks, Block::sapling, Block::sapling,
        Block::sapling, Block::sapling, Block::deadBush, Block::sponge, Block::ice, Block::blockSnow,
        Block::plantYellow, Block::plantRed, Block::mushroomBrown, Block::mushroomRed, Block::cactus,
        Block::melon, Block::pumpkin, Block::pumpkinLantern, Block::vine, Block::fenceIron, Block::thinGlass,
        Block::netherBrick, Block::netherFence, Block::stairsNetherBrick, Block::endPortal, Block::portal,
        Block::whiteStone, Block::mycelium,
        Block::waterlily, Block::tallGrass, Block::tallGrass, Block::chest, Block::workbench, Block::glass,
        Block::tnt, Block::bookShelf, Block::cloth, Block::cloth, Block::cloth, Block::cloth, Block::cloth,
        Block::cloth, Block::cloth, Block::cloth, Block::cloth, Block::cloth, Block::cloth, Block::cloth,
        Block::cloth, Block::cloth, Block::cloth, Block::cloth, Block::dispenser, Block::stoneOvenIdle,
        Block::musicBlock, Block::jukebox, Block::pistonStickyBase, Block::pistonBase, Block::fence,
        Block::fenceGate, Block::ladder, Block::rail, Block::railPowered, Block::railDetector, Block::torchWood,
        Block::stairCompactPlanks, Block::stairCompactCobblestone, Block::stairsBrick,
        Block::stairsStoneBrickSmooth, Block::lever, Block::pressurePlateStone, Block::pressurePlatePlanks,
        Block::torchRedstoneActive, Block::button, Block::trapdoor, Block::enchantmentTable,
        Block::redstoneLampIdle
    };

    int_t clothMeta = 0;
    int_t slabMeta = 0;
    int_t logMeta = 0;
    int_t plankMeta = 0;
    int_t saplingMeta = 0;
    int_t stoneBrickMeta = 0;
    int_t sandstoneMeta = 0;
    int_t leavesMeta = 0;
    int_t tallGrassMeta = 1;

    for (Block *block : blocks)
    {
        if (block == nullptr)
            continue;

        int_t meta = 0;
        if (block == Block::cloth) meta = clothMeta++;
        else if (block == Block::stairSingle) meta = slabMeta++;
        else if (block == Block::wood) meta = logMeta++;
        else if (block == Block::planks) meta = plankMeta++;
        else if (block == Block::sapling) meta = saplingMeta++;
        else if (block == Block::stoneBrick) meta = stoneBrickMeta++;
        else if (block == Block::sandStone) meta = sandstoneMeta++;
        else if (block == Block::tallGrass) meta = tallGrassMeta++;
        else if (block == Block::leaves) meta = leavesMeta++;
        addItemStack(new ItemStack(block, 1, meta));
    }

    // New features sit directly behind the last vanilla block, before the
    // item-only entries, so the creative grid keeps the block section together.
    if (NewFeatures::available() && NewFeatures::enabledForCurrentWorld())
    {
        for (Block *block : NewFeatures::blocks())
            if (NewFeatures::isPlainFeatureBlock(block->blockID))
                addItemStack(new ItemStack(block, 1, 0));

        // Stairs are real blocks above 255, but their inventory entry is a
        // display block in the legacy item range plus a variant damage.
        for (int displayId = 166; displayId <= 169; ++displayId)
        {
            for (int damage = 0; damage < 16; ++damage)
            {
                if (NewFeatures::stairBlockForDisplay(displayId, damage) >= 0)
                    addItemStack(new ItemStack(displayId, 1, damage));
            }
        }
    }

    for (int_t id = 256; id < Item::ITEM_LIST_SIZE; ++id)
    {
        Item *item = Item::itemsList[id];
        if (item == nullptr || item == Item::potion || item == Item::monsterPlacer || item == Item::dyePowder)
            continue;
        // Block items are added by the block section above (including the
        // Atlas-2 blocks whose item ids are above 255); do not list them twice.
        if (item->getBlockIDForRender() >= 0)
            continue;
        if (NewFeatures::isNewFeatureItem(id) &&
            (!NewFeatures::available() || !NewFeatures::enabledForCurrentWorld()))
            continue;
        // Beds are temporarily hidden from the creative pages; the blocks and
        // their items remain registered for existing worlds and crafting.
        if (NewFeatures::isBedItem(id))
            continue;
        addItemStack(new ItemStack(item));
    }

    if (Item::dyePowder != nullptr)
    {
        for (int_t damage = 0; damage < 16; ++damage)
            addItemStack(new ItemStack(Item::dyePowder, 1, damage));
    }

    if (Item::potion != nullptr)
    {
        const int_t potionMetas[] = { 0, 16, 8193, 8194, 8195, 8196, 8197, 8200, 8201, 8202, 8204, 16385, 16386, 16388, 16389, 16392 };
        for (int_t meta : potionMetas)
            addItemStack(new ItemStack(Item::potion, 1, meta));
    }

    if (Item::monsterPlacer != nullptr)
    {
        for (int_t id : EntityList::getEntityEggIDs())
            addItemStack(new ItemStack(Item::monsterPlacer, 1, id));
    }

    if (legacyConsoleLayout)
        buildLegacyCreativeTabs(masterList, tabItems);

    if (modern26Layout)
    {
        creativeInventory = new InventoryBasic("creative26", 45, false);

        // ItemPickerMenu: 5x9 infinite grid.
        for (int_t row = 0; row < 5; ++row)
        {
            for (int_t col = 0; col < 9; ++col)
                addSlot(new Slot(creativeInventory, col + row * 9,
                                 9 + col * 18, 18 + row * 18));
        }

        // Inventory tab: armor around the player preview.
        static const int_t armorInventoryIndex[4] = { 39, 38, 37, 36 };
        static const int_t armorX[4] = { 54, 54, 108, 108 };
        static const int_t armorY[4] = { 6, 33, 6, 33 };
        for (int_t i = 0; i < 4; ++i)
        {
            Slot *slot = new CreativeArmorSlot(player->inventory, armorInventoryIndex[i],
                                              armorX[i], armorY[i], i);
            slot->setVisible(false);
            addSlot(slot);
        }

        // 3x9 main inventory.
        for (int_t row = 0; row < 3; ++row)
        {
            for (int_t col = 0; col < 9; ++col)
            {
                Slot *slot = new Slot(player->inventory, 9 + col + row * 9,
                                      9 + col * 18, 54 + row * 18);
                slot->setVisible(false);
                addSlot(slot);
            }
        }

        // Hotbar (shared by the item tabs and the Inventory tab).
        for (int_t col = 0; col < 9; ++col)
            addSlot(new Slot(player->inventory, col, 9 + col * 18, 112));

        // Trash slot of the Inventory tab.
        trashInventory = new CreativeTrashInventory();
        Slot *trash = new Slot(trashInventory, 0, 173, 112);
        trash->setVisible(false);
        addSlot(trash);

        setModernTab(CT26_BUILDING);
    }
    else if (legacyConsoleLayout)
    {
        creativeInventory = GuiLegacyCreative::getInventory();
        for (int_t row = 0; row < CreativeLayout::GRID_ROWS; ++row)
        {
            for (int_t col = 0; col < CreativeLayout::GRID_COLS; ++col)
                addSlot(new Slot(creativeInventory, col + row * CreativeLayout::GRID_COLS,
                                 CreativeLayout::gridX(col), CreativeLayout::gridY(row)));
        }

        for (int_t col = 0; col < CreativeLayout::HOTBAR_SLOTS; ++col)
            addSlot(new Slot(player->inventory, col, CreativeLayout::hotbarX(col), CreativeLayout::hotbarY()));

        Minecraft *mc = Minecraft::getMinecraft();
        if (mc != nullptr && mc->gameSettings != nullptr && !mc->gameSettings->legacyCreative)
        {
            currentTab = CREATIVE_TAB_ALL;
            itemList = masterList;
            scrollTo(0.0f);
        }
        else
        {
            setCategory(CREATIVE_TAB_BUILDING);
        }
    }
    else
    {
        creativeInventory = GuiContainerCreative::getInventory();
        for (int_t row = 0; row < 9; ++row)
        {
            for (int_t col = 0; col < 8; ++col)
                addSlot(new Slot(creativeInventory, col + row * 8,
                                 8 + col * 18, 18 + row * 18));
        }

        for (int_t col = 0; col < 9; ++col)
            addSlot(new Slot(player->inventory, col, 8 + col * 18, 184));

        Minecraft *mc = Minecraft::getMinecraft();
        if (mc != nullptr && mc->gameSettings != nullptr && !mc->gameSettings->legacyCreative)
        {
            currentTab = CREATIVE_TAB_ALL;
            itemList = masterList;
            scrollTo(0.0f);
        }
        else
        {
            setCategory(CREATIVE_TAB_BUILDING);
        }
    }
}

ContainerCreative::~ContainerCreative()
{
    if (creativeInventory != nullptr)
    {
        for (int_t i = 0; i < creativeInventory->getSizeInventory(); ++i)
            creativeInventory->setInventorySlotContents(i, nullptr);

        if (modern26Layout)
            delete creativeInventory;
        creativeInventory = nullptr;
    }

    for (ItemStack *stack : masterList)
        delete stack;
    masterList.clear();

    for (int_t t = 0; t < CREATIVE_TAB_COUNT; ++t)
        tabItems[t].clear();
    for (int_t t = 0; t < CT26_COUNT; ++t)
        modernTabItems[t].clear();
    itemList.clear();
    delete trashInventory;
    trashInventory = nullptr;
}

void ContainerCreative::setModernTab(int_t tab)
{
    if (tab < 0 || tab >= CT26_COUNT)
        tab = CT26_BUILDING;

    modernTab = tab;
    inventoryMode = (tab == CT26_INVENTORY);
    if (tab == CT26_INVENTORY)
        itemList.clear();
    else if (tab == CT26_SEARCH)
        itemList = masterList;
    else
        itemList = modernTabItems[tab];

    scrollTo(0.0f);
}

void ContainerCreative::applyModernSearch(const std::string &query)
{
    itemList.clear();
    if (query.empty())
    {
        itemList = masterList;
    }
    else
    {
        std::string needle = query;
        if (!needle.empty() && needle[0] == '#')
            needle.erase(needle.begin());
        needle = lowerName(needle);
        for (ItemStack *stack : masterList)
        {
            if (stack == nullptr)
                continue;
            const std::string internal = lowerName(stack->getItemName());
            std::string display;
            Item *item = stack->getItem();
            if (item != nullptr)
                display = lowerName(item->getItemDisplayName(stack));
            if ((Block::cloth != nullptr && stack->itemID == Block::cloth->blockID) ||
                (Item::dyePowder != nullptr && stack->itemID == Item::dyePowder->shiftedIndex))
            {
                display += ' ';
                display += dyeColorName(stack->getItemDamage());
            }
            if ((!needle.empty() && internal.find(needle) != std::string::npos) ||
                (!needle.empty() && display.find(needle) != std::string::npos))
                itemList.push_back(stack);
        }
    }
    scrollTo(0.0f);
}

int_t ContainerCreative::getModernTabItemCount(int_t tab) const
{
    if (tab == CT26_SEARCH)
        return (int_t)masterList.size();
    if (tab == CT26_INVENTORY)
        return 0;
    if (tab < 0 || tab >= CT26_COUNT)
        return 0;
    return (int_t)modernTabItems[tab].size();
}

void ContainerCreative::setCategory(int_t tabIndex)
{
    Minecraft *mc = Minecraft::getMinecraft();
    if (mc != nullptr && mc->gameSettings != nullptr && !mc->gameSettings->legacyCreative)
    {
        currentTab = CREATIVE_TAB_ALL;
        itemList = masterList;
        scrollTo(0.0f);
        return;
    }

    if (tabIndex < 0)
        tabIndex = 0;
    if (tabIndex >= CREATIVE_TAB_COUNT)
        tabIndex = CREATIVE_TAB_COUNT - 1;

    currentTab = tabIndex;
    itemList = tabItems[currentTab];
    scrollTo(0.0f);
}

bool ContainerCreative::isUsableByPlayer(EntityPlayer *)
{
    return true;
}

int_t ContainerCreative::getMaxFirstRow() const
{
    const int_t cols = legacyConsoleLayout ? CreativeLayout::GRID_COLS : (modern26Layout ? 9 : 8);
    const int_t rows = legacyConsoleLayout ? CreativeLayout::GRID_ROWS : (modern26Layout ? 5 : 9);
    const int_t totalRows = ((int_t)itemList.size() + cols - 1) / cols;
    return totalRows > rows ? totalRows - rows : 0;
}

int_t ContainerCreative::scrollableRows() const
{
    const int_t cols = CreativeLayout::GRID_COLS;
    const int_t totalRows = (static_cast<int_t>(itemList.size()) + cols - 1) / cols;
    const int_t rows = totalRows - CreativeLayout::GRID_ROWS;
    return rows > 0 ? rows : 0;
}

void ContainerCreative::scrollTo(float_t scroll)
{
    const int_t maxFirstRow = getMaxFirstRow();
    if (scroll < 0.0f)
        scroll = 0.0f;
    if (scroll > 1.0f)
        scroll = 1.0f;
    int_t firstRow = (int_t)((double)(scroll * (float_t)maxFirstRow) + 0.5);
    if (firstRow < 0)
        firstRow = 0;
    if (firstRow > maxFirstRow)
        firstRow = maxFirstRow;

    if (creativeInventory == nullptr)
        return;

    const int_t cols = legacyConsoleLayout ? CreativeLayout::GRID_COLS : (modern26Layout ? 9 : 8);
    const int_t rows = legacyConsoleLayout ? CreativeLayout::GRID_ROWS : (modern26Layout ? 5 : 9);
    for (int_t row = 0; row < rows; ++row)
    {
        for (int_t col = 0; col < cols; ++col)
        {
            int_t itemIndex = col + (row + firstRow) * cols;
            creativeInventory->setInventorySlotContents(
                col + row * cols,
                itemIndex >= 0 && itemIndex < (int_t)itemList.size() ? itemList[itemIndex] : nullptr);
        }
    }
}

void ContainerCreative::retrySlotClick(int_t, int_t, bool, EntityPlayer *)
{
}
