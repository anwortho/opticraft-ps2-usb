#include "LegacyCraftingScreen.h"
#include "legacy/LegacyTooltip.h"

#include <algorithm>
#include <cmath>
#include <vector>
#include <string>

#include "net/minecraft/src/Block.h"
#include "net/minecraft/src/BlockFlower.h"
#include "net/minecraft/src/EntityPlayerSP.h"
#include "net/minecraft/src/Item.h"
#include "net/minecraft/src/ItemStack.h"
#include "net/minecraft/src/InventoryPlayer.h"
#include "net/minecraft/src/EntityPlayer.h"
#include "net/minecraft/src/World.h"
#include "net/minecraft/src/Container.h"
#include "net/minecraft/src/ContainerWorkbench.h"
#include "net/minecraft/src/Slot.h"
#include "net/minecraft/src/SlotCrafting.h"
#include "net/minecraft/src/PlayerController.h"
#include "net/minecraft/src/Minecraft.h"
#include "net/minecraft/src/FontRenderer.h"
#include "net/minecraft/src/RenderEngine.h"
#include "net/minecraft/src/RenderItem.h"
#include "net/minecraft/src/RenderHelper.h"
#include "net/minecraft/src/SoundManager.h"
#include "net/minecraft/src/ControlIcon.h"
#include "net/minecraft/src/UiStrings.h"
#include "net/minecraft/src/GuiInventory.h"
#include "net/minecraft/src/KeyBinding.h"
#include "net/minecraft/src/OpenGlHelper.h"
#include "platform/Input.h"
#include "platform/PlatformConfig.h"
#include "platform/RenderAPI.h"
#include "platform/ConsoleInputClock.h"
#include "LegacyMenuHints.h"
#include <algorithm>
#include "LegacySelectionCursor.h"
#include "LegacyUiTheme.h"
#include "LegacyUiTexture.h"
#include "pc/lwjgl/Keyboard.h"

#if PLATFORM_PS2
#include "ps2/input/Ps2PadKeyCodes.h"
#include "ps2/input/Ps2PadState.h"
#endif

RenderItem *LegacyCraftingScreen::itemRenderer = new RenderItem();

namespace LegacyCraftingData
{

struct RecipeIngredient
{
    int_t itemId = 0;
    int_t count = 0;
    int_t itemDamage = -1;
};

struct RecipeVariant
{
    const char *name = nullptr;
    int_t resultId = 0;
    int_t resultCount = 1;
    int_t resultDamage = 0;
    bool requiresWorkbench = false;
    int_t gridWidth = 0;
    int_t gridHeight = 0;
    int_t gridItemIds[9] = {0};
    int_t gridItemDamage[9] = {0};
    int_t ingredientCount = 0;
    RecipeIngredient ingredients[6];

    ItemStack *resultStack = nullptr;
    ItemStack *gridStacks[9] = {nullptr};
};

struct RecipeGroup
{
    int_t variantCount = 0;
    RecipeVariant variants[16];
};

struct RecipeCategory
{
    const char *name = nullptr;
    int_t iconItemId = 0;
    int_t iconDamage = 0;
    int_t groupCount = 0;
    RecipeGroup groups[16];
    ItemStack *iconStack = nullptr;
};

static RecipeCategory s_categories[LegacyCraftingScreen::kCategoryCount];
static RecipeCategory s_categories2x2[LegacyCraftingScreen::kCategoryCount];
static bool s_recipesInitialized = false;

// Index of each 3x3-table group inside s_categories2x2 (-1 = no 2x2 variant).
static int_t s_dst2x2[LegacyCraftingScreen::kCategoryCount][32];

// One tab of the Legacy layout: pointers into the category tables (no copies, the
// recipe tables are large). Groups are regrouped by tab here; the order inside a
// tab is the order of the source tables for now.
struct TabView
{
    const char *name = nullptr;
    int_t groupCount = 0;
    const RecipeGroup *groups[24] = {nullptr};
};
static TabView s_tabs2x2[LegacyCraftingScreen::kTabCount];
static TabView s_tabs3x3[LegacyCraftingScreen::kTabCount];

inline int_t modeTabCount(bool is2x2)
{
    return is2x2 ? 6 : 7;
}

inline int_t modeGroupCount(bool is2x2, int_t tab)
{
    if (tab < 0 || tab >= modeTabCount(is2x2))
        return 0;
    return (is2x2 ? s_tabs2x2[tab] : s_tabs3x3[tab]).groupCount;
}

inline const RecipeGroup *modeGroup(bool is2x2, int_t tab, int_t group)
{
    if (group < 0 || group >= modeGroupCount(is2x2, tab))
        return nullptr;
    return (is2x2 ? s_tabs2x2[tab] : s_tabs3x3[tab]).groups[group];
}

inline const RecipeCategory *getCategoriesTable(bool is2x2)
{
    return is2x2 ? s_categories2x2 : s_categories;
}

inline int_t bId(Block *b, int_t fallback)
{
    return b != nullptr ? b->blockID : fallback;
}

inline int_t iId(Item *it, int_t fallback)
{
    return it != nullptr ? it->shiftedIndex : fallback;
}

void initStaticRecipes()
{
    if (s_recipesInitialized)
        return;

    const int_t ID_STONE         = bId(Block::stone, 1);
    const int_t ID_COBBLE        = bId(Block::cobblestone, 4);
    const int_t ID_PLANKS        = bId(Block::planks, 5);
    const int_t ID_SAND          = bId(Block::sand, 12);
    const int_t ID_WOOD          = bId(Block::wood, 17);
    const int_t ID_GLASS         = bId(Block::glass, 20);
    const int_t ID_DISPENSER     = bId(Block::dispenser, 23);
    const int_t ID_SANDSTONE     = bId(Block::sandStone, 24);
    const int_t ID_NOTEBLOCK     = bId(Block::musicBlock, 25);
    const int_t ID_RAIL_POWERED  = bId(Block::railPowered, 27);
    const int_t ID_RAIL_DETECTOR = bId(Block::railDetector, 28);
    const int_t ID_STICKY_PISTON = bId(Block::pistonStickyBase, 29);
    const int_t ID_PISTON        = bId(Block::pistonBase, 33);
    const int_t ID_WOOL          = bId(Block::cloth, 35);
    const int_t ID_BROWN_MUSH    = bId(Block::mushroomBrown, 39);
    const int_t ID_RED_MUSH      = bId(Block::mushroomRed, 40);
    const int_t ID_GOLD_BLOCK    = bId(Block::blockGold, 41);
    const int_t ID_IRON_BLOCK    = bId(Block::blockSteel, 42);
    const int_t ID_SLAB          = bId(Block::stairSingle, 44);
    const int_t ID_BRICK_BLOCK   = bId(Block::brick, 45);
    const int_t ID_TNT           = bId(Block::tnt, 46);
    const int_t ID_BOOKSHELF     = bId(Block::bookShelf, 47);
    const int_t ID_TORCH         = bId(Block::torchWood, 50);
    const int_t ID_STAIR_WOOD    = bId(Block::stairCompactPlanks, 53);
    const int_t ID_CHEST         = bId(Block::chest, 54);
    const int_t ID_DIAMOND_BLOCK = bId(Block::blockDiamond, 57);
    const int_t ID_WORKBENCH     = bId(Block::workbench, 58);
    const int_t ID_FURNACE       = bId(Block::stoneOvenIdle, 61);
    const int_t ID_LADDER        = bId(Block::ladder, 65);
    const int_t ID_RAIL          = bId(Block::rail, 66);
    const int_t ID_STAIR_COBBLE  = bId(Block::stairCompactCobblestone, 67);
    const int_t ID_LEVER         = bId(Block::lever, 69);
    const int_t ID_PLATE_STONE   = bId(Block::pressurePlateStone, 70);
    const int_t ID_PLATE_WOOD    = bId(Block::pressurePlatePlanks, 72);
    const int_t ID_RED_TORCH     = bId(Block::torchRedstoneActive, 76);
    const int_t ID_BUTTON        = bId(Block::button, 77);
    const int_t ID_SNOW_BLOCK    = bId(Block::blockSnow, 80);
    const int_t ID_CLAY_BLOCK    = bId(Block::blockClay, 82);
    const int_t ID_JUKEBOX       = bId(Block::jukebox, 84);
    const int_t ID_FENCE         = bId(Block::fence, 85);
    const int_t ID_GLOWSTONE     = bId(Block::glowStone, 89);
    const int_t ID_TRAPDOOR      = bId(Block::trapdoor, 96);
    const int_t ID_STONE_BRICK   = bId(Block::stoneBrick, 98);
    const int_t ID_IRON_BARS     = bId(Block::fenceIron, 101);
    const int_t ID_GLASS_PANE    = bId(Block::thinGlass, 102);
    const int_t ID_FENCE_GATE    = bId(Block::fenceGate, 107);
    const int_t ID_STAIR_BRICK   = bId(Block::stairsBrick, 108);
    const int_t ID_STAIR_SBRICK  = bId(Block::stairsStoneBrickSmooth, 109);
    const int_t ID_NETHER_BRICK  = bId(Block::netherBrick, 112);
    const int_t ID_NETHER_FENCE  = bId(Block::netherFence, 113);

    const int_t ID_IRON_SHOVEL   = iId(Item::shovelSteel, 256);
    const int_t ID_IRON_PICKAXE  = iId(Item::pickaxeSteel, 257);
    const int_t ID_IRON_AXE      = iId(Item::axeSteel, 258);
    const int_t ID_FLINT_STEEL   = iId(Item::flintAndSteel, 259);
    const int_t ID_APPLE_RED     = iId(Item::appleRed, 260);
    const int_t ID_BOW           = iId(Item::bow, 261);
    const int_t ID_ARROW         = iId(Item::arrow, 262);
    const int_t ID_COAL          = iId(Item::coal, 263);
    const int_t ID_DIAMOND       = iId(Item::diamond, 264);
    const int_t ID_IRON_INGOT    = iId(Item::ingotIron, 265);
    const int_t ID_GOLD_INGOT    = iId(Item::ingotGold, 266);
    const int_t ID_IRON_SWORD    = iId(Item::swordSteel, 267);
    const int_t ID_WOOD_SWORD    = iId(Item::swordWood, 268);
    const int_t ID_WOOD_SHOVEL   = iId(Item::shovelWood, 269);
    const int_t ID_WOOD_PICKAXE  = iId(Item::pickaxeWood, 270);
    const int_t ID_WOOD_AXE      = iId(Item::axeWood, 271);
    const int_t ID_STONE_SWORD   = iId(Item::swordStone, 272);
    const int_t ID_STONE_SHOVEL  = iId(Item::shovelStone, 273);
    const int_t ID_STONE_PICKAXE = iId(Item::pickaxeStone, 274);
    const int_t ID_STONE_AXE     = iId(Item::axeStone, 275);
    const int_t ID_DIAM_SWORD    = iId(Item::swordDiamond, 276);
    const int_t ID_DIAM_SHOVEL   = iId(Item::shovelDiamond, 277);
    const int_t ID_DIAM_PICKAXE  = iId(Item::pickaxeDiamond, 278);
    const int_t ID_DIAM_AXE      = iId(Item::axeDiamond, 279);
    const int_t ID_STICK         = iId(Item::stick, 280);
    const int_t ID_BOWL          = iId(Item::bowlEmpty, 281);
    const int_t ID_STEW          = iId(Item::bowlSoup, 282);
    const int_t ID_GOLD_SWORD    = iId(Item::swordGold, 283);
    const int_t ID_GOLD_SHOVEL   = iId(Item::shovelGold, 284);
    const int_t ID_GOLD_PICKAXE  = iId(Item::pickaxeGold, 285);
    const int_t ID_GOLD_AXE      = iId(Item::axeGold, 286);
    const int_t ID_STRING        = iId(Item::silk, 287);
    const int_t ID_FEATHER       = iId(Item::feather, 288);
    const int_t ID_GUNPOWDER     = iId(Item::gunpowder, 289);
    const int_t ID_WOOD_HOE      = iId(Item::hoeWood, 290);
    const int_t ID_STONE_HOE     = iId(Item::hoeStone, 291);
    const int_t ID_IRON_HOE      = iId(Item::hoeSteel, 292);
    const int_t ID_DIAM_HOE      = iId(Item::hoeDiamond, 293);
    const int_t ID_GOLD_HOE      = iId(Item::hoeGold, 294);
    const int_t ID_WHEAT         = iId(Item::wheat, 296);
    const int_t ID_BREAD         = iId(Item::bread, 297);
    const int_t ID_LEATH_HELMET  = iId(Item::helmetLeather, 298);
    const int_t ID_LEATH_CHEST   = iId(Item::plateLeather, 299);
    const int_t ID_LEATH_LEGS    = iId(Item::legsLeather, 300);
    const int_t ID_LEATH_BOOTS   = iId(Item::bootsLeather, 301);
    const int_t ID_IRON_HELMET   = iId(Item::helmetSteel, 306);
    const int_t ID_IRON_CHEST    = iId(Item::plateSteel, 307);
    const int_t ID_IRON_LEGS     = iId(Item::legsSteel, 308);
    const int_t ID_IRON_BOOTS    = iId(Item::bootsSteel, 309);
    const int_t ID_DIAM_HELMET   = iId(Item::helmetDiamond, 310);
    const int_t ID_DIAM_CHEST    = iId(Item::plateDiamond, 311);
    const int_t ID_DIAM_LEGS     = iId(Item::legsDiamond, 312);
    const int_t ID_DIAM_BOOTS    = iId(Item::bootsDiamond, 313);
    const int_t ID_GOLD_HELMET   = iId(Item::helmetGold, 314);
    const int_t ID_GOLD_CHEST    = iId(Item::plateGold, 315);
    const int_t ID_GOLD_LEGS     = iId(Item::legsGold, 316);
    const int_t ID_GOLD_BOOTS    = iId(Item::bootsGold, 317);
    const int_t ID_FLINT         = iId(Item::flint, 318);
    const int_t ID_PAINTING      = iId(Item::painting, 321);
    const int_t ID_GOLD_APPLE    = iId(Item::appleGold, 322);
    const int_t ID_SIGN          = iId(Item::sign, 323);
    const int_t ID_WOOD_DOOR     = iId(Item::doorWood, 324);
    const int_t ID_BUCKET        = iId(Item::bucketEmpty, 325);
    const int_t ID_MINECART      = iId(Item::minecartEmpty, 328);
    const int_t ID_IRON_DOOR     = iId(Item::doorSteel, 330);
    const int_t ID_REDSTONE      = iId(Item::redstone, 331);
    const int_t ID_SNOWBALL      = iId(Item::snowball, 332);
    const int_t ID_BOAT          = iId(Item::boat, 333);
    const int_t ID_LEATHER       = iId(Item::leather, 334);
    const int_t ID_MILK          = iId(Item::bucketMilk, 335);
    const int_t ID_BRICK_ITEM    = iId(Item::brick, 336);
    const int_t ID_CLAY_BALL     = iId(Item::clay, 337);
    const int_t ID_REED          = iId(Item::reed, 338);
    const int_t ID_PAPER         = iId(Item::paper, 339);
    const int_t ID_BOOK          = iId(Item::book, 340);
    const int_t ID_SLIMEBALL     = iId(Item::slimeBall, 341);
    const int_t ID_CART_CHEST    = iId(Item::minecartCrate, 342);
    const int_t ID_CART_FURNACE  = iId(Item::minecartPowered, 343);
    const int_t ID_EGG           = iId(Item::egg, 344);
    const int_t ID_COMPASS       = iId(Item::compass, 345);
    const int_t ID_FISHING_ROD   = iId(Item::fishingRod, 346);
    const int_t ID_CLOCK         = iId(Item::pocketSundial, 347);
    const int_t ID_GLOW_DUST     = iId(Item::lightStoneDust, 348);
    const int_t ID_SUGAR         = iId(Item::sugar, 353);
    const int_t ID_CAKE          = iId(Item::cake, 354);
    const int_t ID_BED           = iId(Item::bed, 355);
    const int_t ID_REPEATER      = iId(Item::redstoneRepeater, 356);
    const int_t ID_MAP           = iId(Item::mapItem, 358);
    const int_t ID_SHEARS        = iId(Item::shears, 359);
    const int_t ID_GOLD_NUGGET   = iId(Item::goldNugget, 371);

    // ==========================================
    // TAB 0: Structures
    // ==========================================
    RecipeCategory &cat0 = s_categories[0];
    cat0.name = "Structures";
    cat0.iconItemId = ID_PLANKS;
    cat0.iconDamage = 0;
    cat0.groupCount = 8;
    // G0: Planks (4 variants)
    {
        RecipeGroup &g = cat0.groups[0];
        g.variantCount = 4;
        const char *names[4] = {"Oak Planks", "Spruce Planks", "Birch Planks", "Jungle Planks"};
        for (int i = 0; i < 4; ++i)
        {
            RecipeVariant &v = g.variants[i];
            v.name = names[i];
            v.resultId = ID_PLANKS;
            v.resultCount = 4;
            v.resultDamage = i;
            v.requiresWorkbench = false;
            v.gridWidth = 1; v.gridHeight = 1;
            v.gridItemIds[0] = ID_WOOD; v.gridItemDamage[0] = i;
            v.ingredientCount = 1;
            v.ingredients[0] = {ID_WOOD, 1, i};
        }
    }

    // G1: Sticks (1 variant)
    {
        RecipeGroup &g = cat0.groups[1];
        g.variantCount = 1;
        RecipeVariant &v = g.variants[0];
        v.name = "Sticks";
        v.resultId = ID_STICK;
        v.resultCount = 4;
        v.requiresWorkbench = false;
        v.gridWidth = 1; v.gridHeight = 2;
        v.gridItemIds[0] = ID_PLANKS; v.gridItemIds[1] = ID_PLANKS;
        v.ingredientCount = 1;
        v.ingredients[0] = {ID_PLANKS, 2, -1};
    }

    // G2: Sandstone & Stone Bricks (3 variants)
    {
        RecipeGroup &g = cat0.groups[2];
        g.variantCount = 3;
        // Sandstone
        {
            RecipeVariant &v = g.variants[0];
            v.name = "Sandstone";
            v.resultId = ID_SANDSTONE;
            v.resultCount = 1;
            v.requiresWorkbench = false;
            v.gridWidth = 2; v.gridHeight = 2;
            for (int i = 0; i < 4; ++i) v.gridItemIds[i] = ID_SAND;
            v.ingredientCount = 1;
            v.ingredients[0] = {ID_SAND, 4, -1};
        }
        // Smooth Sandstone
        {
            RecipeVariant &v = g.variants[1];
            v.name = "Smooth Sandstone";
            v.resultId = ID_SANDSTONE;
            v.resultCount = 4;
            v.resultDamage = 2;
            v.requiresWorkbench = false;
            v.gridWidth = 2; v.gridHeight = 2;
            for (int i = 0; i < 4; ++i) v.gridItemIds[i] = ID_SANDSTONE;
            v.ingredientCount = 1;
            v.ingredients[0] = {ID_SANDSTONE, 4, 0};
        }
        // Stone Bricks
        {
            RecipeVariant &v = g.variants[2];
            v.name = "Stone Bricks";
            v.resultId = ID_STONE_BRICK;
            v.resultCount = 4;
            v.requiresWorkbench = false;
            v.gridWidth = 2; v.gridHeight = 2;
            for (int i = 0; i < 4; ++i) v.gridItemIds[i] = ID_STONE;
            v.ingredientCount = 1;
            v.ingredients[0] = {ID_STONE, 4, -1};
        }
    }

    // G3: Slabs (6 variants)
    {
        RecipeGroup &g = cat0.groups[3];
        g.variantCount = 6;
        const char *names[6] = {"Stone Slab", "Sandstone Slab", "Oak Slab", "Cobblestone Slab", "Brick Slab", "Stone Brick Slab"};
        const int_t mats[6] = {ID_STONE, ID_SANDSTONE, ID_PLANKS, ID_COBBLE, ID_BRICK_BLOCK, ID_STONE_BRICK};
        for (int i = 0; i < 6; ++i)
        {
            RecipeVariant &v = g.variants[i];
            v.name = names[i];
            v.resultId = ID_SLAB;
            v.resultCount = 6;
            v.resultDamage = i;
            v.requiresWorkbench = true;
            v.gridWidth = 3; v.gridHeight = 1;
            v.gridItemIds[0] = mats[i]; v.gridItemIds[1] = mats[i]; v.gridItemIds[2] = mats[i];
            v.ingredientCount = 1;
            // Oak slabs need oak planks (the wood-type backport gave every wood its own slab).
            v.ingredients[0] = {mats[i], 3, mats[i] == ID_PLANKS ? 0 : -1};
        }
    }

    // G4: Stairs (4 variants)
    {
        RecipeGroup &g = cat0.groups[4];
        g.variantCount = 4;
        const char *names[4] = {"Oak Stairs", "Cobblestone Stairs", "Brick Stairs", "Stone Brick Stairs"};
        const int_t res[4] = {ID_STAIR_WOOD, ID_STAIR_COBBLE, ID_STAIR_BRICK, ID_STAIR_SBRICK};
        const int_t mats[4] = {ID_PLANKS, ID_COBBLE, ID_BRICK_BLOCK, ID_STONE_BRICK};
        for (int i = 0; i < 4; ++i)
        {
            RecipeVariant &v = g.variants[i];
            v.name = names[i];
            v.resultId = res[i];
            v.resultCount = 4;
            v.requiresWorkbench = true;
            v.gridWidth = 3; v.gridHeight = 3;
            v.gridItemIds[0] = mats[i];
            v.gridItemIds[3] = mats[i]; v.gridItemIds[4] = mats[i];
            v.gridItemIds[6] = mats[i]; v.gridItemIds[7] = mats[i]; v.gridItemIds[8] = mats[i];
            v.ingredientCount = 1;
            v.ingredients[0] = {mats[i], 6, mats[i] == ID_PLANKS ? 0 : -1};
        }
    }

    // G5: Fences (3 variants)
    {
        RecipeGroup &g = cat0.groups[5];
        g.variantCount = 3;
        // Wood Fence
        {
            RecipeVariant &v = g.variants[0];
            v.name = "Oak Fence";
            v.resultId = ID_FENCE;
            v.resultCount = 2;
            v.requiresWorkbench = true;
            v.gridWidth = 3; v.gridHeight = 2;
            for (int i = 0; i < 6; ++i) v.gridItemIds[i] = ID_STICK;
            v.ingredientCount = 1;
            v.ingredients[0] = {ID_STICK, 6, -1};
        }
        // Nether Fence
        {
            RecipeVariant &v = g.variants[1];
            v.name = "Nether Brick Fence";
            v.resultId = ID_NETHER_FENCE;
            v.resultCount = 6;
            v.requiresWorkbench = true;
            v.gridWidth = 3; v.gridHeight = 2;
            for (int i = 0; i < 6; ++i) v.gridItemIds[i] = ID_NETHER_BRICK;
            v.ingredientCount = 1;
            v.ingredients[0] = {ID_NETHER_BRICK, 6, -1};
        }
        // Fence Gate
        {
            RecipeVariant &v = g.variants[2];
            v.name = "Fence Gate";
            v.resultId = ID_FENCE_GATE;
            v.resultCount = 1;
            v.requiresWorkbench = true;
            v.gridWidth = 3; v.gridHeight = 2;
            v.gridItemIds[0] = ID_STICK; v.gridItemIds[1] = ID_PLANKS; v.gridItemIds[2] = ID_STICK;
            v.gridItemIds[3] = ID_STICK; v.gridItemIds[4] = ID_PLANKS; v.gridItemIds[5] = ID_STICK;
            v.ingredientCount = 2;
            v.ingredients[0] = {ID_STICK, 4, -1};
            v.ingredients[1] = {ID_PLANKS, 2, -1};
        }
    }

    // G6: Glass Pane & Iron Bars (2 variants)
    {
        RecipeGroup &g = cat0.groups[6];
        g.variantCount = 2;
        // Glass Pane
        {
            RecipeVariant &v = g.variants[0];
            v.name = "Glass Pane";
            v.resultId = ID_GLASS_PANE;
            v.resultCount = 16;
            v.requiresWorkbench = true;
            v.gridWidth = 3; v.gridHeight = 2;
            for (int i = 0; i < 6; ++i) v.gridItemIds[i] = ID_GLASS;
            v.ingredientCount = 1;
            v.ingredients[0] = {ID_GLASS, 6, -1};
        }
        // Iron Bars
        {
            RecipeVariant &v = g.variants[1];
            v.name = "Iron Bars";
            v.resultId = ID_IRON_BARS;
            v.resultCount = 16;
            v.requiresWorkbench = true;
            v.gridWidth = 3; v.gridHeight = 2;
            for (int i = 0; i < 6; ++i) v.gridItemIds[i] = ID_IRON_INGOT;
            v.ingredientCount = 1;
            v.ingredients[0] = {ID_IRON_INGOT, 6, -1};
        }
    }

    // G7: Mineral Blocks & Ingot Unpacking (8 variants)
    {
        RecipeGroup &g = cat0.groups[7];
        g.variantCount = 8;
        // 0: Iron Block
        {
            RecipeVariant &v = g.variants[0];
            v.name = "Block of Iron";
            v.resultId = ID_IRON_BLOCK;
            v.resultCount = 1;
            v.requiresWorkbench = true;
            v.gridWidth = 3; v.gridHeight = 3;
            for (int i = 0; i < 9; ++i) v.gridItemIds[i] = ID_IRON_INGOT;
            v.ingredientCount = 1;
            v.ingredients[0] = {ID_IRON_INGOT, 9, -1};
        }
        // 1: Iron Ingots (from Block)
        {
            RecipeVariant &v = g.variants[1];
            v.name = "Iron Ingots";
            v.resultId = ID_IRON_INGOT;
            v.resultCount = 9;
            v.requiresWorkbench = false;
            v.gridWidth = 1; v.gridHeight = 1;
            v.gridItemIds[0] = ID_IRON_BLOCK;
            v.ingredientCount = 1;
            v.ingredients[0] = {ID_IRON_BLOCK, 1, -1};
        }
        // 2: Gold Block
        {
            RecipeVariant &v = g.variants[2];
            v.name = "Block of Gold";
            v.resultId = ID_GOLD_BLOCK;
            v.resultCount = 1;
            v.requiresWorkbench = true;
            v.gridWidth = 3; v.gridHeight = 3;
            for (int i = 0; i < 9; ++i) v.gridItemIds[i] = ID_GOLD_INGOT;
            v.ingredientCount = 1;
            v.ingredients[0] = {ID_GOLD_INGOT, 9, -1};
        }
        // 3: Gold Ingots (from Block)
        {
            RecipeVariant &v = g.variants[3];
            v.name = "Gold Ingots";
            v.resultId = ID_GOLD_INGOT;
            v.resultCount = 9;
            v.requiresWorkbench = false;
            v.gridWidth = 1; v.gridHeight = 1;
            v.gridItemIds[0] = ID_GOLD_BLOCK;
            v.ingredientCount = 1;
            v.ingredients[0] = {ID_GOLD_BLOCK, 1, -1};
        }
        // 4: Diamond Block
        {
            RecipeVariant &v = g.variants[4];
            v.name = "Block of Diamond";
            v.resultId = ID_DIAMOND_BLOCK;
            v.resultCount = 1;
            v.requiresWorkbench = true;
            v.gridWidth = 3; v.gridHeight = 3;
            for (int i = 0; i < 9; ++i) v.gridItemIds[i] = ID_DIAMOND;
            v.ingredientCount = 1;
            v.ingredients[0] = {ID_DIAMOND, 9, -1};
        }
        // 5: Diamonds (from Block)
        {
            RecipeVariant &v = g.variants[5];
            v.name = "Diamonds";
            v.resultId = ID_DIAMOND;
            v.resultCount = 9;
            v.requiresWorkbench = false;
            v.gridWidth = 1; v.gridHeight = 1;
            v.gridItemIds[0] = ID_DIAMOND_BLOCK;
            v.ingredientCount = 1;
            v.ingredients[0] = {ID_DIAMOND_BLOCK, 1, -1};
        }
        // 6: Glowstone
        {
            RecipeVariant &v = g.variants[6];
            v.name = "Glowstone";
            v.resultId = ID_GLOWSTONE;
            v.resultCount = 1;
            v.requiresWorkbench = false;
            v.gridWidth = 2; v.gridHeight = 2;
            for (int i = 0; i < 4; ++i) v.gridItemIds[i] = ID_GLOW_DUST;
            v.ingredientCount = 1;
            v.ingredients[0] = {ID_GLOW_DUST, 4, -1};
        }
        // 7: Clay Block
        {
            RecipeVariant &v = g.variants[7];
            v.name = "Clay Block";
            v.resultId = ID_CLAY_BLOCK;
            v.resultCount = 1;
            v.requiresWorkbench = false;
            v.gridWidth = 2; v.gridHeight = 2;
            for (int i = 0; i < 4; ++i) v.gridItemIds[i] = ID_CLAY_BALL;
            v.ingredientCount = 1;
            v.ingredients[0] = {ID_CLAY_BALL, 4, -1};
        }
    }

    // ==========================================
    // TAB 1: Decoration
    // ==========================================
    RecipeCategory &cat1 = s_categories[1];
    cat1.name = "Decoration";
    cat1.iconItemId = ID_PAINTING;
    cat1.iconDamage = 0;
    cat1.groupCount = 8;
    // G0: Crafting Table (1 variant)
    {
        RecipeGroup &g = cat1.groups[0];
        g.variantCount = 1;
        RecipeVariant &v = g.variants[0];
        v.name = "Crafting Table";
        v.resultId = ID_WORKBENCH;
        v.resultCount = 1;
        v.requiresWorkbench = false;
        v.gridWidth = 2; v.gridHeight = 2;
        v.gridItemIds[0] = ID_PLANKS; v.gridItemIds[1] = ID_PLANKS;
        v.gridItemIds[2] = ID_PLANKS; v.gridItemIds[3] = ID_PLANKS;
        v.ingredientCount = 1;
        v.ingredients[0] = {ID_PLANKS, 4, -1};
    }

    // G1: Chest (1 variant)
    {
        RecipeGroup &g = cat1.groups[1];
        g.variantCount = 1;
        RecipeVariant &v = g.variants[0];
        v.name = "Chest";
        v.resultId = ID_CHEST;
        v.resultCount = 1;
        v.requiresWorkbench = true;
        v.gridWidth = 3; v.gridHeight = 3;
        for (int i = 0; i < 9; ++i) v.gridItemIds[i] = (i == 4) ? 0 : ID_PLANKS;
        v.ingredientCount = 1;
        v.ingredients[0] = {ID_PLANKS, 8, -1};
    }

    // G2: Furnace (1 variant)
    {
        RecipeGroup &g = cat1.groups[2];
        g.variantCount = 1;
        RecipeVariant &v = g.variants[0];
        v.name = "Furnace";
        v.resultId = ID_FURNACE;
        v.resultCount = 1;
        v.requiresWorkbench = true;
        v.gridWidth = 3; v.gridHeight = 3;
        for (int i = 0; i < 9; ++i) v.gridItemIds[i] = (i == 4) ? 0 : ID_COBBLE;
        v.ingredientCount = 1;
        v.ingredients[0] = {ID_COBBLE, 8, -1};
    }

    // G3: Bed
    {
        RecipeGroup &g = cat1.groups[3];
        g.variantCount = 1;
        RecipeVariant &v = g.variants[0];
        v.name = "Bed";
        v.resultId = ID_BED;
        v.resultCount = 1;
        v.requiresWorkbench = true;
        v.gridWidth = 3; v.gridHeight = 2;
        v.gridItemIds[0] = ID_WOOL;   v.gridItemIds[1] = ID_WOOL;   v.gridItemIds[2] = ID_WOOL;
        v.gridItemIds[3] = ID_PLANKS; v.gridItemIds[4] = ID_PLANKS; v.gridItemIds[5] = ID_PLANKS;
        v.ingredientCount = 2;
        v.ingredients[0] = {ID_WOOL, 3, -1};
        v.ingredients[1] = {ID_PLANKS, 3, -1};
    }
    // G4: Torches (2 variants)
    {
        RecipeGroup &g = cat1.groups[4];
        g.variantCount = 2;
        const char *names[2] = {"Torch (Coal)", "Torch (Charcoal)"};
        for (int i = 0; i < 2; ++i)
        {
            RecipeVariant &v = g.variants[i];
            v.name = names[i];
            v.resultId = ID_TORCH;
            v.resultCount = 4;
            v.requiresWorkbench = false;
            v.gridWidth = 1; v.gridHeight = 2;
            v.gridItemIds[0] = ID_COAL; v.gridItemDamage[0] = i;
            v.gridItemIds[1] = ID_STICK;
            v.ingredientCount = 2;
            v.ingredients[0] = {ID_COAL, 1, i};
            v.ingredients[1] = {ID_STICK, 1, -1};
        }
    }

    // G5: Ladder (1 variant)
    {
        RecipeGroup &g = cat1.groups[5];
        g.variantCount = 1;
        RecipeVariant &v = g.variants[0];
        v.name = "Ladder";
        v.resultId = ID_LADDER;
        v.resultCount = 3;
        v.requiresWorkbench = true;
        v.gridWidth = 3; v.gridHeight = 3;
        v.gridItemIds[0] = ID_STICK; v.gridItemIds[2] = ID_STICK;
        v.gridItemIds[3] = ID_STICK; v.gridItemIds[4] = ID_STICK; v.gridItemIds[5] = ID_STICK;
        v.gridItemIds[6] = ID_STICK; v.gridItemIds[8] = ID_STICK;
        v.ingredientCount = 1;
        v.ingredients[0] = {ID_STICK, 7, -1};
    }

    // G6: Bookshelf (1 variant)
    {
        RecipeGroup &g = cat1.groups[6];
        g.variantCount = 1;
        RecipeVariant &v = g.variants[0];
        v.name = "Bookshelf";
        v.resultId = ID_BOOKSHELF;
        v.resultCount = 1;
        v.requiresWorkbench = true;
        v.gridWidth = 3; v.gridHeight = 3;
        for (int i = 0; i < 3; ++i) v.gridItemIds[i] = ID_PLANKS;
        for (int i = 3; i < 6; ++i) v.gridItemIds[i] = ID_BOOK;
        for (int i = 6; i < 9; ++i) v.gridItemIds[i] = ID_PLANKS;
        v.ingredientCount = 2;
        v.ingredients[0] = {ID_PLANKS, 6, -1};
        v.ingredients[1] = {ID_BOOK, 3, -1};
    }

    // G7: Painting
    {
        RecipeGroup &g = cat1.groups[7];
        g.variantCount = 1;
        RecipeVariant &v = g.variants[0];
        v.name = "Painting";
        v.resultId = ID_PAINTING;
        v.resultCount = 1;
        v.requiresWorkbench = true;
        v.gridWidth = 3; v.gridHeight = 3;
        for (int i = 0; i < 9; ++i) v.gridItemIds[i] = (i == 4) ? ID_WOOL : ID_STICK;
        v.ingredientCount = 2;
        v.ingredients[0] = {ID_STICK, 8, -1};
        v.ingredients[1] = {ID_WOOL, 1, -1};
    }

    // ==========================================
    // TAB 2: Tools & Armor
    // ==========================================
    RecipeCategory &cat2 = s_categories[2];
    cat2.name = "Tools & Armor";
    cat2.iconItemId = ID_IRON_PICKAXE;
    cat2.iconDamage = 0;
    cat2.groupCount = 10;
    auto setup5TierTool = [&](RecipeGroup &g, const char *toolNames[5], const int_t resIds[5],
                              int_t s0, int_t s1, int_t s2, int_t s3, int_t s4, int_t s5, int_t s6, int_t s7, int_t s8,
                              int_t matCount)
    {
        g.variantCount = 5;
        const int_t mats[5] = {ID_PLANKS, ID_COBBLE, ID_IRON_INGOT, ID_GOLD_INGOT, ID_DIAMOND};
        for (int i = 0; i < 5; ++i)
        {
            RecipeVariant &v = g.variants[i];
            v.name = toolNames[i];
            v.resultId = resIds[i];
            v.resultCount = 1;
            v.requiresWorkbench = true;
            v.gridWidth = 3; v.gridHeight = 3;
            const int_t templateGrid[9] = {s0, s1, s2, s3, s4, s5, s6, s7, s8};
            for (int k = 0; k < 9; ++k)
            {
                if (templateGrid[k] == 1) v.gridItemIds[k] = mats[i];
                else if (templateGrid[k] == 2) v.gridItemIds[k] = ID_STICK;
                else v.gridItemIds[k] = 0;
            }
            v.ingredientCount = 2;
            v.ingredients[0] = {mats[i], matCount, -1};
            v.ingredients[1] = {ID_STICK, (s7 == 2 && s4 == 2) ? 2 : 1, -1};
        }
    };
    auto setupArmor = [&](RecipeGroup &g, const char *names[4], const int_t resIds[4],
                          int_t s0, int_t s1, int_t s2, int_t s3, int_t s4, int_t s5, int_t s6, int_t s7, int_t s8,
                          int_t matCount)
    {
        g.variantCount = 4;
        const int_t mats[4] = {ID_LEATHER, ID_IRON_INGOT, ID_GOLD_INGOT, ID_DIAMOND};
        for (int i = 0; i < 4; ++i)
        {
            RecipeVariant &v = g.variants[i];
            v.name = names[i];
            v.resultId = resIds[i];
            v.resultCount = 1;
            v.requiresWorkbench = true;
            v.gridWidth = 3; v.gridHeight = 3;
            const int_t templateGrid[9] = {s0, s1, s2, s3, s4, s5, s6, s7, s8};
            for (int k = 0; k < 9; ++k)
                v.gridItemIds[k] = (templateGrid[k] == 1) ? mats[i] : 0;
            v.ingredientCount = 1;
            v.ingredients[0] = {mats[i], matCount, -1};
        }
    };
    // G0: Pickaxes
    {
        const char *names[5] = {"Wooden Pickaxe", "Stone Pickaxe", "Iron Pickaxe", "Golden Pickaxe", "Diamond Pickaxe"};
        const int_t res[5] = {ID_WOOD_PICKAXE, ID_STONE_PICKAXE, ID_IRON_PICKAXE, ID_GOLD_PICKAXE, ID_DIAM_PICKAXE};
        setup5TierTool(cat2.groups[0], names, res, 1, 1, 1, 0, 2, 0, 0, 2, 0, 3);
    }
    // G1: Shovels
    {
        const char *names[5] = {"Wooden Shovel", "Stone Shovel", "Iron Shovel", "Golden Shovel", "Diamond Shovel"};
        const int_t res[5] = {ID_WOOD_SHOVEL, ID_STONE_SHOVEL, ID_IRON_SHOVEL, ID_GOLD_SHOVEL, ID_DIAM_SHOVEL};
        setup5TierTool(cat2.groups[1], names, res, 0, 1, 0, 0, 2, 0, 0, 2, 0, 1);
    }
    // G2: Axes
    {
        const char *names[5] = {"Wooden Axe", "Stone Axe", "Iron Axe", "Golden Axe", "Diamond Axe"};
        const int_t res[5] = {ID_WOOD_AXE, ID_STONE_AXE, ID_IRON_AXE, ID_GOLD_AXE, ID_DIAM_AXE};
        setup5TierTool(cat2.groups[2], names, res, 1, 1, 0, 1, 2, 0, 0, 2, 0, 3);
    }
    // G3: Hoes
    {
        const char *names[5] = {"Wooden Hoe", "Stone Hoe", "Iron Hoe", "Golden Hoe", "Diamond Hoe"};
        const int_t res[5] = {ID_WOOD_HOE, ID_STONE_HOE, ID_IRON_HOE, ID_GOLD_HOE, ID_DIAM_HOE};
        setup5TierTool(cat2.groups[3], names, res, 1, 1, 0, 0, 2, 0, 0, 2, 0, 2);
    }
    // G4: Swords
    {
        const char *names[5] = {"Wooden Sword", "Stone Sword", "Iron Sword", "Golden Sword", "Diamond Sword"};
        const int_t res[5] = {ID_WOOD_SWORD, ID_STONE_SWORD, ID_IRON_SWORD, ID_GOLD_SWORD, ID_DIAM_SWORD};
        setup5TierTool(cat2.groups[4], names, res, 0, 1, 0, 0, 1, 0, 0, 2, 0, 2);
    }

    // G5: Bow & Arrows (2 variants)
    {
        RecipeGroup &g = cat2.groups[5];
        g.variantCount = 2;
        // Bow
        {
            RecipeVariant &v = g.variants[0];
            v.name = "Bow";
            v.resultId = ID_BOW;
            v.resultCount = 1;
            v.requiresWorkbench = true;
            v.gridWidth = 3; v.gridHeight = 3;
            v.gridItemIds[0] = 0;        v.gridItemIds[1] = ID_STICK; v.gridItemIds[2] = ID_STRING;
            v.gridItemIds[3] = ID_STICK; v.gridItemIds[4] = 0;        v.gridItemIds[5] = ID_STRING;
            v.gridItemIds[6] = 0;        v.gridItemIds[7] = ID_STICK; v.gridItemIds[8] = ID_STRING;
            v.ingredientCount = 2;
            v.ingredients[0] = {ID_STICK, 3, -1};
            v.ingredients[1] = {ID_STRING, 3, -1};
        }
        // Arrows
        {
            RecipeVariant &v = g.variants[1];
            v.name = "Arrows";
            v.resultId = ID_ARROW;
            v.resultCount = 4;
            v.requiresWorkbench = true;
            v.gridWidth = 1; v.gridHeight = 3;
            v.gridItemIds[0] = ID_FLINT;
            v.gridItemIds[1] = ID_STICK;
            v.gridItemIds[2] = ID_FEATHER;
            v.ingredientCount = 3;
            v.ingredients[0] = {ID_FLINT, 1, -1};
            v.ingredients[1] = {ID_STICK, 1, -1};
            v.ingredients[2] = {ID_FEATHER, 1, -1};
        }
    }


    // G6: Helmets
    {
        const char *names[4] = {"Leather Cap", "Iron Helmet", "Golden Helmet", "Diamond Helmet"};
        const int_t res[4] = {ID_LEATH_HELMET, ID_IRON_HELMET, ID_GOLD_HELMET, ID_DIAM_HELMET};
        setupArmor(cat2.groups[6], names, res, 1, 1, 1, 1, 0, 1, 0, 0, 0, 5);
    }
    // G7: Chestplates
    {
        const char *names[4] = {"Leather Tunic", "Iron Chestplate", "Golden Chestplate", "Diamond Chestplate"};
        const int_t res[4] = {ID_LEATH_CHEST, ID_IRON_CHEST, ID_GOLD_CHEST, ID_DIAM_CHEST};
        setupArmor(cat2.groups[7], names, res, 1, 0, 1, 1, 1, 1, 1, 1, 1, 8);
    }
    // G8: Leggings
    {
        const char *names[4] = {"Leather Pants", "Iron Leggings", "Golden Leggings", "Diamond Leggings"};
        const int_t res[4] = {ID_LEATH_LEGS, ID_IRON_LEGS, ID_GOLD_LEGS, ID_DIAM_LEGS};
        setupArmor(cat2.groups[8], names, res, 1, 1, 1, 1, 0, 1, 1, 0, 1, 7);
    }
    // G9: Boots
    {
        const char *names[4] = {"Leather Boots", "Iron Boots", "Golden Boots", "Diamond Boots"};
        const int_t res[4] = {ID_LEATH_BOOTS, ID_IRON_BOOTS, ID_GOLD_BOOTS, ID_DIAM_BOOTS};
        setupArmor(cat2.groups[9], names, res, 0, 0, 0, 1, 0, 1, 1, 0, 1, 4);
    }


    // ==========================================
    // TAB 3: Mechanisms
    // ==========================================
    RecipeCategory &cat3 = s_categories[3];
    cat3.name = "Mechanisms";
    cat3.iconItemId = ID_MINECART;
    cat3.iconDamage = 0;
    cat3.groupCount = 12;
    // G0: Doors & Trapdoors (3 variants)
    {
        RecipeGroup &g = cat3.groups[0];
        g.variantCount = 3;
        // Wooden Door
        {
            RecipeVariant &v = g.variants[0];
            v.name = "Oak Door";
            v.resultId = ID_WOOD_DOOR;
            v.resultCount = 3;
            v.requiresWorkbench = true;
            v.gridWidth = 2; v.gridHeight = 3;
            for (int i = 0; i < 6; ++i) { v.gridItemIds[i] = ID_PLANKS; v.gridItemDamage[i] = 0; }
            v.ingredientCount = 1;
            v.ingredients[0] = {ID_PLANKS, 6, 0};
        }
        // Iron Door
        {
            RecipeVariant &v = g.variants[1];
            v.name = "Iron Door";
            v.resultId = ID_IRON_DOOR;
            v.resultCount = 1;
            v.requiresWorkbench = true;
            v.gridWidth = 2; v.gridHeight = 3;
            for (int i = 0; i < 6; ++i) v.gridItemIds[i] = ID_IRON_INGOT;
            v.ingredientCount = 1;
            v.ingredients[0] = {ID_IRON_INGOT, 6, -1};
        }
        // Trapdoor
        {
            RecipeVariant &v = g.variants[2];
            v.name = "Trapdoor";
            v.resultId = ID_TRAPDOOR;
            v.resultCount = 2;
            v.requiresWorkbench = true;
            v.gridWidth = 3; v.gridHeight = 2;
            for (int i = 0; i < 6; ++i) v.gridItemIds[i] = ID_PLANKS;
            v.ingredientCount = 1;
            v.ingredients[0] = {ID_PLANKS, 6, -1};
        }
    }

    // G1: Pressure Plates (2 variants)
    {
        RecipeGroup &g = cat3.groups[1];
        g.variantCount = 2;
        // Stone Plate
        {
            RecipeVariant &v = g.variants[0];
            v.name = "Stone Pressure Plate";
            v.resultId = ID_PLATE_STONE;
            v.resultCount = 1;
            v.requiresWorkbench = false;
            v.gridWidth = 2; v.gridHeight = 1;
            v.gridItemIds[0] = ID_STONE; v.gridItemIds[1] = ID_STONE;
            v.ingredientCount = 1;
            v.ingredients[0] = {ID_STONE, 2, -1};
        }
        // Wood Plate
        {
            RecipeVariant &v = g.variants[1];
            v.name = "Wooden Pressure Plate";
            v.resultId = ID_PLATE_WOOD;
            v.resultCount = 1;
            v.requiresWorkbench = false;
            v.gridWidth = 2; v.gridHeight = 1;
            v.gridItemIds[0] = ID_PLANKS; v.gridItemIds[1] = ID_PLANKS;
            v.ingredientCount = 1;
            v.ingredients[0] = {ID_PLANKS, 2, -1};
        }
    }
    // G2: Button
    {
        RecipeGroup &g = cat3.groups[2];
        g.variantCount = 1;
        RecipeVariant &v = g.variants[0];
        v.name = "Button";
        v.resultId = ID_BUTTON;
        v.resultCount = 1;
        v.requiresWorkbench = false;
        v.gridWidth = 1; v.gridHeight = 2;
        v.gridItemIds[0] = ID_STONE; v.gridItemIds[1] = ID_STONE;
        v.ingredientCount = 1;
        v.ingredients[0] = {ID_STONE, 2, -1};
    }
    // G3: Lever
    {
        RecipeGroup &g = cat3.groups[3];
        g.variantCount = 1;
        RecipeVariant &v = g.variants[0];
        v.name = "Lever";
        v.resultId = ID_LEVER;
        v.resultCount = 1;
        v.requiresWorkbench = false;
        v.gridWidth = 1; v.gridHeight = 2;
        v.gridItemIds[0] = ID_STICK; v.gridItemIds[1] = ID_COBBLE;
        v.ingredientCount = 2;
        v.ingredients[0] = {ID_STICK, 1, -1};
        v.ingredients[1] = {ID_COBBLE, 1, -1};
    }
    // G4: Redstone Torch
    {
        RecipeGroup &g = cat3.groups[4];
        g.variantCount = 1;
        RecipeVariant &v = g.variants[0];
        v.name = "Redstone Torch";
        v.resultId = ID_RED_TORCH;
        v.resultCount = 1;
        v.requiresWorkbench = false;
        v.gridWidth = 1; v.gridHeight = 2;
        v.gridItemIds[0] = ID_REDSTONE; v.gridItemIds[1] = ID_STICK;
        v.ingredientCount = 2;
        v.ingredients[0] = {ID_REDSTONE, 1, -1};
        v.ingredients[1] = {ID_STICK, 1, -1};
    }
    // G5: Redstone Repeater
    {
        RecipeGroup &g = cat3.groups[5];
        g.variantCount = 1;
        RecipeVariant &v = g.variants[0];
        v.name = "Redstone Repeater";
        v.resultId = ID_REPEATER;
        v.resultCount = 1;
        v.requiresWorkbench = true;
        v.gridWidth = 3; v.gridHeight = 2;
        v.gridItemIds[0] = ID_RED_TORCH; v.gridItemIds[1] = ID_REDSTONE; v.gridItemIds[2] = ID_RED_TORCH;
        v.gridItemIds[3] = ID_STONE;     v.gridItemIds[4] = ID_STONE;    v.gridItemIds[5] = ID_STONE;
        v.ingredientCount = 3;
        v.ingredients[0] = {ID_RED_TORCH, 2, -1};
        v.ingredients[1] = {ID_REDSTONE, 1, -1};
        v.ingredients[2] = {ID_STONE, 3, -1};
    }
    // G6: Pistons (2 variants)
    {
        RecipeGroup &g = cat3.groups[6];
        g.variantCount = 2;
        // Piston
        {
            RecipeVariant &v = g.variants[0];
            v.name = "Piston";
            v.resultId = ID_PISTON;
            v.resultCount = 1;
            v.requiresWorkbench = true;
            v.gridWidth = 3; v.gridHeight = 3;
            v.gridItemIds[0] = ID_PLANKS; v.gridItemIds[1] = ID_PLANKS;     v.gridItemIds[2] = ID_PLANKS;
            v.gridItemIds[3] = ID_COBBLE; v.gridItemIds[4] = ID_IRON_INGOT; v.gridItemIds[5] = ID_COBBLE;
            v.gridItemIds[6] = ID_COBBLE; v.gridItemIds[7] = ID_REDSTONE;   v.gridItemIds[8] = ID_COBBLE;
            v.ingredientCount = 4;
            v.ingredients[0] = {ID_PLANKS, 3, -1};
            v.ingredients[1] = {ID_COBBLE, 4, -1};
            v.ingredients[2] = {ID_IRON_INGOT, 1, -1};
            v.ingredients[3] = {ID_REDSTONE, 1, -1};
        }
        // Sticky Piston
        {
            RecipeVariant &v = g.variants[1];
            v.name = "Sticky Piston";
            v.resultId = ID_STICKY_PISTON;
            v.resultCount = 1;
            v.requiresWorkbench = false;
            v.gridWidth = 1; v.gridHeight = 2;
            v.gridItemIds[0] = ID_SLIMEBALL; v.gridItemIds[1] = ID_PISTON;
            v.ingredientCount = 2;
            v.ingredients[0] = {ID_SLIMEBALL, 1, -1};
            v.ingredients[1] = {ID_PISTON, 1, -1};
        }
    }
    // G7: Dispenser
    {
        RecipeGroup &g = cat3.groups[7];
        g.variantCount = 1;
        RecipeVariant &v = g.variants[0];
        v.name = "Dispenser";
        v.resultId = ID_DISPENSER;
        v.resultCount = 1;
        v.requiresWorkbench = true;
        v.gridWidth = 3; v.gridHeight = 3;
        v.gridItemIds[0] = ID_COBBLE; v.gridItemIds[1] = ID_COBBLE; v.gridItemIds[2] = ID_COBBLE;
        v.gridItemIds[3] = ID_COBBLE; v.gridItemIds[4] = ID_BOW;    v.gridItemIds[5] = ID_COBBLE;
        v.gridItemIds[6] = ID_COBBLE; v.gridItemIds[7] = ID_REDSTONE; v.gridItemIds[8] = ID_COBBLE;
        v.ingredientCount = 3;
        v.ingredients[0] = {ID_COBBLE, 7, -1};
        v.ingredients[1] = {ID_BOW, 1, -1};
        v.ingredients[2] = {ID_REDSTONE, 1, -1};
    }
    // G8: TNT
    {
        RecipeGroup &g = cat3.groups[8];
        g.variantCount = 1;
        RecipeVariant &v = g.variants[0];
        v.name = "TNT";
        v.resultId = ID_TNT;
        v.resultCount = 1;
        v.requiresWorkbench = true;
        v.gridWidth = 3; v.gridHeight = 3;
        v.gridItemIds[0] = ID_GUNPOWDER; v.gridItemIds[1] = ID_SAND;      v.gridItemIds[2] = ID_GUNPOWDER;
        v.gridItemIds[3] = ID_SAND;      v.gridItemIds[4] = ID_GUNPOWDER; v.gridItemIds[5] = ID_SAND;
        v.gridItemIds[6] = ID_GUNPOWDER; v.gridItemIds[7] = ID_SAND;      v.gridItemIds[8] = ID_GUNPOWDER;
        v.ingredientCount = 2;
        v.ingredients[0] = {ID_GUNPOWDER, 5, -1};
        v.ingredients[1] = {ID_SAND, 4, -1};
    }
    // G9: Note Block & Jukebox (2 variants)
    {
        RecipeGroup &g = cat3.groups[9];
        g.variantCount = 2;
        // Note Block
        {
            RecipeVariant &v = g.variants[0];
            v.name = "Note Block";
            v.resultId = ID_NOTEBLOCK;
            v.resultCount = 1;
            v.requiresWorkbench = true;
            v.gridWidth = 3; v.gridHeight = 3;
            for (int i = 0; i < 9; ++i) v.gridItemIds[i] = (i == 4) ? ID_REDSTONE : ID_PLANKS;
            v.ingredientCount = 2;
            v.ingredients[0] = {ID_PLANKS, 8, -1};
            v.ingredients[1] = {ID_REDSTONE, 1, -1};
        }
        // Jukebox
        {
            RecipeVariant &v = g.variants[1];
            v.name = "Jukebox";
            v.resultId = ID_JUKEBOX;
            v.resultCount = 1;
            v.requiresWorkbench = true;
            v.gridWidth = 3; v.gridHeight = 3;
            for (int i = 0; i < 9; ++i) v.gridItemIds[i] = (i == 4) ? ID_DIAMOND : ID_PLANKS;
            v.ingredientCount = 2;
            v.ingredients[0] = {ID_PLANKS, 8, -1};
            v.ingredients[1] = {ID_DIAMOND, 1, -1};
        }
    }

        // G10: Rails (3 variants)
    {
        RecipeGroup &g = cat3.groups[10];
        g.variantCount = 3;
        // Standard Rail
        {
            RecipeVariant &v = g.variants[0];
            v.name = "Rail";
            v.resultId = ID_RAIL;
            v.resultCount = 16;
            v.requiresWorkbench = true;
            v.gridWidth = 3; v.gridHeight = 3;
            v.gridItemIds[0] = ID_IRON_INGOT; v.gridItemIds[2] = ID_IRON_INGOT;
            v.gridItemIds[3] = ID_IRON_INGOT; v.gridItemIds[4] = ID_STICK; v.gridItemIds[5] = ID_IRON_INGOT;
            v.gridItemIds[6] = ID_IRON_INGOT; v.gridItemIds[8] = ID_IRON_INGOT;
            v.ingredientCount = 2;
            v.ingredients[0] = {ID_IRON_INGOT, 6, -1};
            v.ingredients[1] = {ID_STICK, 1, -1};
        }
        // Powered Rail
        {
            RecipeVariant &v = g.variants[1];
            v.name = "Powered Rail";
            v.resultId = ID_RAIL_POWERED;
            v.resultCount = 6;
            v.requiresWorkbench = true;
            v.gridWidth = 3; v.gridHeight = 3;
            v.gridItemIds[0] = ID_GOLD_INGOT; v.gridItemIds[2] = ID_GOLD_INGOT;
            v.gridItemIds[3] = ID_GOLD_INGOT; v.gridItemIds[4] = ID_STICK; v.gridItemIds[5] = ID_GOLD_INGOT;
            v.gridItemIds[6] = ID_GOLD_INGOT; v.gridItemIds[7] = ID_REDSTONE; v.gridItemIds[8] = ID_GOLD_INGOT;
            v.ingredientCount = 3;
            v.ingredients[0] = {ID_GOLD_INGOT, 6, -1};
            v.ingredients[1] = {ID_STICK, 1, -1};
            v.ingredients[2] = {ID_REDSTONE, 1, -1};
        }
        // Detector Rail
        {
            RecipeVariant &v = g.variants[2];
            v.name = "Detector Rail";
            v.resultId = ID_RAIL_DETECTOR;
            v.resultCount = 6;
            v.requiresWorkbench = true;
            v.gridWidth = 3; v.gridHeight = 3;
            v.gridItemIds[0] = ID_IRON_INGOT; v.gridItemIds[2] = ID_IRON_INGOT;
            v.gridItemIds[3] = ID_IRON_INGOT; v.gridItemIds[4] = ID_PLATE_STONE; v.gridItemIds[5] = ID_IRON_INGOT;
            v.gridItemIds[6] = ID_IRON_INGOT; v.gridItemIds[7] = ID_REDSTONE; v.gridItemIds[8] = ID_IRON_INGOT;
            v.ingredientCount = 3;
            v.ingredients[0] = {ID_IRON_INGOT, 6, -1};
            v.ingredients[1] = {ID_PLATE_STONE, 1, -1};
            v.ingredients[2] = {ID_REDSTONE, 1, -1};
        }
    }
    // G11: Minecarts (3 variants)
    {
        RecipeGroup &g = cat3.groups[11];
        g.variantCount = 3;
        // Minecart
        {
            RecipeVariant &v = g.variants[0];
            v.name = "Minecart";
            v.resultId = ID_MINECART;
            v.resultCount = 1;
            v.requiresWorkbench = true;
            v.gridWidth = 3; v.gridHeight = 2;
            v.gridItemIds[0] = ID_IRON_INGOT; v.gridItemIds[2] = ID_IRON_INGOT;
            v.gridItemIds[3] = ID_IRON_INGOT; v.gridItemIds[4] = ID_IRON_INGOT; v.gridItemIds[5] = ID_IRON_INGOT;
            v.ingredientCount = 1;
            v.ingredients[0] = {ID_IRON_INGOT, 5, -1};
        }
        // Powered Minecart
        {
            RecipeVariant &v = g.variants[1];
            v.name = "Powered Minecart";
            v.resultId = ID_CART_FURNACE;
            v.resultCount = 1;
            v.requiresWorkbench = false;
            v.gridWidth = 1; v.gridHeight = 2;
            v.gridItemIds[0] = ID_FURNACE; v.gridItemIds[1] = ID_MINECART;
            v.ingredientCount = 2;
            v.ingredients[0] = {ID_FURNACE, 1, -1};
            v.ingredients[1] = {ID_MINECART, 1, -1};
        }
        // Storage Minecart
        {
            RecipeVariant &v = g.variants[2];
            v.name = "Storage Minecart";
            v.resultId = ID_CART_CHEST;
            v.resultCount = 1;
            v.requiresWorkbench = false;
            v.gridWidth = 1; v.gridHeight = 2;
            v.gridItemIds[0] = ID_CHEST; v.gridItemIds[1] = ID_MINECART;
            v.ingredientCount = 2;
            v.ingredients[0] = {ID_CHEST, 1, -1};
            v.ingredients[1] = {ID_MINECART, 1, -1};
        }
    }

    // ==========================================
    // TAB 4: Food & Misc
    // ==========================================
    RecipeCategory &cat4 = s_categories[4];
    cat4.name = "Food & Misc";
    cat4.iconItemId = ID_APPLE_RED;
    cat4.iconDamage = 0;
    cat4.groupCount = 15;
    // G0: Bread
    {
        RecipeGroup &g = cat4.groups[0];
        g.variantCount = 1;
        RecipeVariant &v = g.variants[0];
        v.name = "Bread";
        v.resultId = ID_BREAD;
        v.resultCount = 1;
        v.requiresWorkbench = true;
        v.gridWidth = 3; v.gridHeight = 1;
        v.gridItemIds[0] = ID_WHEAT; v.gridItemIds[1] = ID_WHEAT; v.gridItemIds[2] = ID_WHEAT;
        v.ingredientCount = 1;
        v.ingredients[0] = {ID_WHEAT, 3, -1};
    }
    // G1: Cake
    {
        RecipeGroup &g = cat4.groups[1];
        g.variantCount = 1;
        RecipeVariant &v = g.variants[0];
        v.name = "Cake";
        v.resultId = ID_CAKE;
        v.resultCount = 1;
        v.requiresWorkbench = true;
        v.gridWidth = 3; v.gridHeight = 3;
        v.gridItemIds[0] = ID_MILK;  v.gridItemIds[1] = ID_MILK;  v.gridItemIds[2] = ID_MILK;
        v.gridItemIds[3] = ID_SUGAR; v.gridItemIds[4] = ID_EGG;   v.gridItemIds[5] = ID_SUGAR;
        v.gridItemIds[6] = ID_WHEAT; v.gridItemIds[7] = ID_WHEAT; v.gridItemIds[8] = ID_WHEAT;
        v.ingredientCount = 4;
        v.ingredients[0] = {ID_MILK, 3, -1};
        v.ingredients[1] = {ID_SUGAR, 2, -1};
        v.ingredients[2] = {ID_EGG, 1, -1};
        v.ingredients[3] = {ID_WHEAT, 3, -1};
    }
    // G2: Golden Apple
    {
        RecipeGroup &g = cat4.groups[2];
        g.variantCount = 1;
        RecipeVariant &v = g.variants[0];
        v.name = "Golden Apple";
        v.resultId = ID_GOLD_APPLE;
        v.resultCount = 1;
        v.requiresWorkbench = true;
        v.gridWidth = 3; v.gridHeight = 3;
        for (int i = 0; i < 9; ++i) v.gridItemIds[i] = (i == 4) ? ID_APPLE_RED : ID_GOLD_NUGGET;
        v.ingredientCount = 2;
        v.ingredients[0] = {ID_APPLE_RED, 1, -1};
        v.ingredients[1] = {ID_GOLD_NUGGET, 8, -1};
    }
    // G3: Bowl & Mushroom Stew
    {
        RecipeGroup &g = cat4.groups[3];
        g.variantCount = 2;
        // Bowl
        {
            RecipeVariant &v = g.variants[0];
            v.name = "Bowl";
            v.resultId = ID_BOWL;
            v.resultCount = 4;
            v.requiresWorkbench = false;
            v.gridWidth = 3; v.gridHeight = 2;
            v.gridItemIds[0] = ID_PLANKS; v.gridItemIds[2] = ID_PLANKS;
            v.gridItemIds[4] = ID_PLANKS;
            v.ingredientCount = 1;
            v.ingredients[0] = {ID_PLANKS, 3, -1};
        }
        // Stew
        {
            RecipeVariant &v = g.variants[1];
            v.name = "Mushroom Stew";
            v.resultId = ID_STEW;
            v.resultCount = 1;
            v.requiresWorkbench = false;
            v.gridWidth = 2; v.gridHeight = 2;
            v.gridItemIds[0] = ID_RED_MUSH;   v.gridItemIds[1] = ID_BROWN_MUSH;
            v.gridItemIds[2] = ID_BOWL;
            v.ingredientCount = 3;
            v.ingredients[0] = {ID_BOWL, 1, -1};
            v.ingredients[1] = {ID_RED_MUSH, 1, -1};
            v.ingredients[2] = {ID_BROWN_MUSH, 1, -1};
        }
    }
    // G4: Sugar
    {
        RecipeGroup &g = cat4.groups[4];
        g.variantCount = 1;
        RecipeVariant &v = g.variants[0];
        v.name = "Sugar";
        v.resultId = ID_SUGAR;
        v.resultCount = 1;
        v.requiresWorkbench = false;
        v.gridWidth = 1; v.gridHeight = 1;
        v.gridItemIds[0] = ID_REED;
        v.ingredientCount = 1;
        v.ingredients[0] = {ID_REED, 1, -1};
    }
    // G5: Flint and Steel (1 variant)
    {
        RecipeGroup &g = cat4.groups[5];
        g.variantCount = 1;
        RecipeVariant &v = g.variants[0];
        v.name = "Flint and Steel";
        v.resultId = ID_FLINT_STEEL;
        v.resultCount = 1;
        v.requiresWorkbench = false;
        v.gridWidth = 2; v.gridHeight = 2;
        v.gridItemIds[0] = ID_IRON_INGOT; v.gridItemIds[3] = ID_FLINT;
        v.ingredientCount = 2;
        v.ingredients[0] = {ID_IRON_INGOT, 1, -1};
        v.ingredients[1] = {ID_FLINT, 1, -1};
    }

    // G6: Shears (1 variant)
    {
        RecipeGroup &g = cat4.groups[6];
        g.variantCount = 1;
        RecipeVariant &v = g.variants[0];
        v.name = "Shears";
        v.resultId = ID_SHEARS;
        v.resultCount = 1;
        v.requiresWorkbench = false;
        v.gridWidth = 2; v.gridHeight = 2;
        v.gridItemIds[0] = ID_IRON_INGOT; v.gridItemIds[3] = ID_IRON_INGOT;
        v.ingredientCount = 1;
        v.ingredients[0] = {ID_IRON_INGOT, 2, -1};
    }

    // G7: Fishing Rod (1 variant)
    {
        RecipeGroup &g = cat4.groups[7];
        g.variantCount = 1;
        RecipeVariant &v = g.variants[0];
        v.name = "Fishing Rod";
        v.resultId = ID_FISHING_ROD;
        v.resultCount = 1;
        v.requiresWorkbench = true;
        v.gridWidth = 3; v.gridHeight = 3;
        v.gridItemIds[2] = ID_STICK;
        v.gridItemIds[4] = ID_STICK; v.gridItemIds[5] = ID_STRING;
        v.gridItemIds[6] = ID_STICK; v.gridItemIds[8] = ID_STRING;
        v.ingredientCount = 2;
        v.ingredients[0] = {ID_STICK, 3, -1};
        v.ingredients[1] = {ID_STRING, 2, -1};
    }

        // G8: Bucket
    {
        RecipeGroup &g = cat4.groups[8];
        g.variantCount = 1;
        RecipeVariant &v = g.variants[0];
        v.name = "Bucket";
        v.resultId = ID_BUCKET;
        v.resultCount = 1;
        v.requiresWorkbench = true;
        v.gridWidth = 3; v.gridHeight = 2;
        v.gridItemIds[0] = ID_IRON_INGOT; v.gridItemIds[2] = ID_IRON_INGOT;
        v.gridItemIds[4] = ID_IRON_INGOT;
        v.ingredientCount = 1;
        v.ingredients[0] = {ID_IRON_INGOT, 3, -1};
    }
    // G9: Compass
    {
        RecipeGroup &g = cat4.groups[9];
        g.variantCount = 1;
        RecipeVariant &v = g.variants[0];
        v.name = "Compass";
        v.resultId = ID_COMPASS;
        v.resultCount = 1;
        v.requiresWorkbench = true;
        v.gridWidth = 3; v.gridHeight = 3;
        v.gridItemIds[1] = ID_IRON_INGOT;
        v.gridItemIds[3] = ID_IRON_INGOT; v.gridItemIds[4] = ID_REDSTONE; v.gridItemIds[5] = ID_IRON_INGOT;
        v.gridItemIds[7] = ID_IRON_INGOT;
        v.ingredientCount = 2;
        v.ingredients[0] = {ID_IRON_INGOT, 4, -1};
        v.ingredients[1] = {ID_REDSTONE, 1, -1};
    }
    // G10: Clock
    {
        RecipeGroup &g = cat4.groups[10];
        g.variantCount = 1;
        RecipeVariant &v = g.variants[0];
        v.name = "Clock";
        v.resultId = ID_CLOCK;
        v.resultCount = 1;
        v.requiresWorkbench = true;
        v.gridWidth = 3; v.gridHeight = 3;
        v.gridItemIds[1] = ID_GOLD_INGOT;
        v.gridItemIds[3] = ID_GOLD_INGOT; v.gridItemIds[4] = ID_REDSTONE; v.gridItemIds[5] = ID_GOLD_INGOT;
        v.gridItemIds[7] = ID_GOLD_INGOT;
        v.ingredientCount = 2;
        v.ingredients[0] = {ID_GOLD_INGOT, 4, -1};
        v.ingredients[1] = {ID_REDSTONE, 1, -1};
    }
    // G11: Map
    {
        RecipeGroup &g = cat4.groups[11];
        g.variantCount = 1;
        RecipeVariant &v = g.variants[0];
        v.name = "Map";
        v.resultId = ID_MAP;
        v.resultCount = 1;
        v.requiresWorkbench = true;
        v.gridWidth = 3; v.gridHeight = 3;
        for (int i = 0; i < 9; ++i) v.gridItemIds[i] = (i == 4) ? ID_COMPASS : ID_PAPER;
        v.ingredientCount = 2;
        v.ingredients[0] = {ID_PAPER, 8, -1};
        v.ingredients[1] = {ID_COMPASS, 1, -1};
    }
    // G12: Paper & Book (2 variants)
    {
        RecipeGroup &g = cat4.groups[12];
        g.variantCount = 2;
        // Paper
        {
            RecipeVariant &v = g.variants[0];
            v.name = "Paper";
            v.resultId = ID_PAPER;
            v.resultCount = 3;
            v.requiresWorkbench = true;
            v.gridWidth = 3; v.gridHeight = 1;
            v.gridItemIds[0] = ID_REED; v.gridItemIds[1] = ID_REED; v.gridItemIds[2] = ID_REED;
            v.ingredientCount = 1;
            v.ingredients[0] = {ID_REED, 3, -1};
        }
        // Book
        {
            RecipeVariant &v = g.variants[1];
            v.name = "Book";
            v.resultId = ID_BOOK;
            v.resultCount = 1;
            v.requiresWorkbench = true;
            v.gridWidth = 1; v.gridHeight = 3;
            v.gridItemIds[0] = ID_PAPER; v.gridItemIds[1] = ID_PAPER; v.gridItemIds[2] = ID_PAPER;
            v.ingredientCount = 1;
            v.ingredients[0] = {ID_PAPER, 3, -1};
        }
    }
    // G13: Boat
    {
        RecipeGroup &g = cat4.groups[13];
        g.variantCount = 1;
        RecipeVariant &v = g.variants[0];
        v.name = "Boat";
        v.resultId = ID_BOAT;
        v.resultCount = 1;
        v.requiresWorkbench = true;
        v.gridWidth = 3; v.gridHeight = 2;
        v.gridItemIds[0] = ID_PLANKS; v.gridItemIds[2] = ID_PLANKS;
        v.gridItemIds[3] = ID_PLANKS; v.gridItemIds[4] = ID_PLANKS; v.gridItemIds[5] = ID_PLANKS;
        v.ingredientCount = 1;
        v.ingredients[0] = {ID_PLANKS, 5, -1};
    }
    // G14: Wool (1 variant)
    {
        RecipeGroup &g = cat4.groups[14];
        g.variantCount = 1;
        RecipeVariant &v = g.variants[0];
        v.name = "Wool";
        v.resultId = ID_WOOL;
        v.resultCount = 1;
        v.requiresWorkbench = false;
        v.gridWidth = 2; v.gridHeight = 2;
        for (int i = 0; i < 4; ++i) v.gridItemIds[i] = ID_STRING;
        v.ingredientCount = 1;
        v.ingredients[0] = {ID_STRING, 4, -1};
    }


    // ======================================================================
    // Menu additions: merged mineral column, the crafting-table column with the
    // furnace / enchanting table / brewing stand, and the recipes that had no
    // entry yet (dyes, brewing ingredients, food extras, lights, ...).
    // ======================================================================
    {
        const int_t ID_DYE         = iId(Item::dyePowder, 351);
        const int_t ID_BONE        = iId(Item::bone, 352);
        const int_t ID_BLAZE_ROD   = iId(Item::blazeRod, 369);
        const int_t ID_BLAZE_POWDER= iId(Item::blazePowder, 377);
        const int_t ID_MAGMA_CREAM = iId(Item::magmaCream, 378);
        const int_t ID_BREW_STAND  = iId(Item::brewingStand, 379);
        const int_t ID_CAULDRON    = iId(Item::cauldron, 380);
        const int_t ID_EYE_OF_ENDER= iId(Item::eyeOfEnder, 381);
        const int_t ID_GLIST_MELON = iId(Item::speckledMelon, 382);
        const int_t ID_FIRE_CHARGE = iId(Item::fireballCharge, 385);
        const int_t ID_GLASS_BOTTLE= iId(Item::glassBottle, 374);
        const int_t ID_SPIDER_EYE  = iId(Item::spiderEye, 375);
        const int_t ID_FERM_EYE    = iId(Item::fermentedSpiderEye, 376);
        const int_t ID_ENDER_PEARL = iId(Item::enderPearl, 368);
        const int_t ID_MELON_SLICE = iId(Item::melon, 360);
        const int_t ID_PUMPKIN_SEED= iId(Item::pumpkinSeeds, 361);
        const int_t ID_MELON_SEED  = iId(Item::melonSeeds, 362);
        const int_t ID_COOKIE      = iId(Item::cookie, 357);
        const int_t ID_PUMPKIN_PIE = iId(Item::itemsList[400], 400);
        const int_t ID_RABBIT_HIDE = iId(Item::itemsList[415], 415);
        const int_t ID_PUMPKIN     = bId(Block::pumpkin, 86);
        const int_t ID_PUMPKIN_LAMP= bId(Block::pumpkinLantern, 91);
        const int_t ID_ENCHANT_TBL = bId(Block::enchantmentTable, 116);
        const int_t ID_OBSIDIAN_B  = bId(Block::obsidian, 49);
        const int_t ID_REDSTONE_LAMP = bId(Block::redstoneLampIdle, 123);
        const int_t ID_STAIR_NETHER= bId(Block::stairsNetherBrick, 114);
        const int_t ID_BROWN_MUSH  = bId(Block::mushroomBrown, 39);
        const int_t ID_FLOWER_RED  = bId(Block::plantRed, 38);
        const int_t ID_FLOWER_YELLOW = bId(Block::plantYellow, 37);

        // One recipe cell: item id (0 = empty) and damage (-1 = any).
        struct Cell { int_t id; int_t dmg; };
        // Adds a variant to `g`. Cells are laid out row by row (stride = w); the
        // ingredient list is counted from the cells so the grid and the
        // requirement can never disagree.
        auto add = [&](RecipeGroup &g, const char *name, int_t resId, int_t resCount, int_t resDmg,
                       int_t w, int_t h, std::initializer_list<Cell> cells)
        {
            RecipeVariant &v = g.variants[g.variantCount++];
            v.name = name;
            v.resultId = resId;
            v.resultCount = resCount;
            v.resultDamage = resDmg;
            v.requiresWorkbench = w > 2 || h > 2;
            v.gridWidth = w;
            v.gridHeight = h;
            int_t i = 0;
            v.ingredientCount = 0;
            for (const Cell &c : cells)
            {
                if (i >= 9) break;
                v.gridItemIds[i] = c.id;
                v.gridItemDamage[i] = c.id > 0 ? c.dmg : 0;
                ++i;
                if (c.id <= 0) continue;
                bool found = false;
                for (int_t k = 0; k < v.ingredientCount; ++k)
                {
                    if (v.ingredients[k].itemId == c.id && v.ingredients[k].itemDamage == c.dmg)
                    {
                        ++v.ingredients[k].count;
                        found = true;
                        break;
                    }
                }
                if (!found && v.ingredientCount < 6)
                    v.ingredients[v.ingredientCount++] = {c.id, 1, c.dmg};
            }
        };
        const Cell E = {0, 0};

        // ---- Mineral column: iron, gold, diamond, emerald, redstone and coal blocks plus
        // ingot unpacking, glowstone and clay, all in Structures group 7.
        {
            RecipeGroup &minerals = cat0.groups[7];
            RecipeGroup &extra = cat0.groups[8];
            RecipeVariant ordered[14];
            const int_t order[14][2] = {{7,0},{7,1},{7,2},{7,3},{7,4},{7,5},   // iron, gold, diamond
                                        {8,4},{8,5},{8,2},{8,3},{8,0},{8,1},   // emerald, redstone, coal
                                        {7,6},{7,7}};                          // glowstone, clay
            for (int_t i = 0; i < 14; ++i)
                ordered[i] = order[i][0] == 7 ? minerals.variants[order[i][1]] : extra.variants[order[i][1]];
            for (int_t i = 0; i < 14; ++i)
                minerals.variants[i] = ordered[i];
            minerals.variantCount = 14;
            extra.variantCount = 0; // empty, no longer shown
        }

        // ---- Crafting table column: + furnace, enchanting table, brewing stand.
        {
            RecipeGroup &table = cat1.groups[0];
            RecipeGroup &furnace = cat1.groups[2];
            table.variants[table.variantCount++] = furnace.variants[0];
            furnace.variantCount = 0; // empty, no longer shown
            add(table, "Enchanting Table", ID_ENCHANT_TBL, 1, 0, 3, 3,
                {E, {ID_BOOK, -1}, E,
                 {ID_DIAMOND, -1}, {ID_OBSIDIAN_B, -1}, {ID_DIAMOND, -1},
                 {ID_OBSIDIAN_B, -1}, {ID_OBSIDIAN_B, -1}, {ID_OBSIDIAN_B, -1}});
            add(table, "Brewing Stand", ID_BREW_STAND, 1, 0, 3, 2,
                {E, {ID_BLAZE_ROD, -1}, E,
                 {ID_COBBLE, -1}, {ID_COBBLE, -1}, {ID_COBBLE, -1}});
        }

        // ---- Nether brick stairs join the stairs column.
        add(cat0.groups[4], "Nether Brick Stairs", ID_STAIR_NETHER, 4, 0, 3, 3,
            {{ID_NETHER_BRICK, -1}, E, E,
             {ID_NETHER_BRICK, -1}, {ID_NETHER_BRICK, -1}, E,
             {ID_NETHER_BRICK, -1}, {ID_NETHER_BRICK, -1}, {ID_NETHER_BRICK, -1}});







        // ---- Lights join the torches column.
        add(cat1.groups[4], "Redstone Lamp", ID_REDSTONE_LAMP, 1, 0, 3, 3,
            {E, {ID_REDSTONE, -1}, E,
             {ID_REDSTONE, -1}, {ID_GLOWSTONE, -1}, {ID_REDSTONE, -1},
             E, {ID_REDSTONE, -1}, E});
        add(cat1.groups[4], "Pumpkin Lantern", ID_PUMPKIN_LAMP, 1, 0, 1, 2,
            {{ID_PUMPKIN, -1}, {ID_TORCH, -1}});

        // ---- Dyes (G8): bone meal and every mixed dye.
        {
            RecipeGroup &g = cat1.groups[8];
            g.variantCount = 0;
            const Cell bone = {ID_DYE, 15}, red = {ID_DYE, 1}, green = {ID_DYE, 2}, lapis = {ID_DYE, 4};
            const Cell ink = {ID_DYE, 0}, purple = {ID_DYE, 5}, gray = {ID_DYE, 8}, pink = {ID_DYE, 9}, yellow = {ID_DYE, 11};
            add(g, "Bone Meal",          ID_DYE, 3, 15, 1, 1, {{ID_BONE, -1}});
            add(g, "Pink Dye",           ID_DYE, 2, 9,  2, 1, {red, bone});
            add(g, "Orange Dye",         ID_DYE, 2, 14, 2, 1, {red, yellow});
            add(g, "Lime Dye",           ID_DYE, 2, 10, 2, 1, {green, bone});
            add(g, "Gray Dye",           ID_DYE, 2, 8,  2, 1, {ink, bone});
            add(g, "Light Gray Dye",     ID_DYE, 2, 7,  2, 1, {gray, bone});
            add(g, "Light Gray Dye (Ink)", ID_DYE, 3, 7, 2, 2, {ink, bone, bone, E});
            add(g, "Light Blue Dye",     ID_DYE, 2, 12, 2, 1, {lapis, bone});
            add(g, "Cyan Dye",           ID_DYE, 2, 6,  2, 1, {lapis, green});
            add(g, "Purple Dye",         ID_DYE, 2, 5,  2, 1, {lapis, red});
            add(g, "Magenta Dye",        ID_DYE, 2, 13, 2, 1, {purple, pink});
            add(g, "Magenta Dye (3)",    ID_DYE, 3, 13, 2, 2, {lapis, red, pink, E});
            add(g, "Magenta Dye (4)",    ID_DYE, 4, 13, 2, 2, {lapis, red, red, bone});
        }

        // ---- Flower dyes (G9).
        {
            RecipeGroup &g = cat1.groups[9];
            g.variantCount = 0;
            add(g, "Rose Red (Poppy)",            ID_DYE, 2, 1,  1, 1, {{ID_FLOWER_RED, 0}});
            add(g, "Dandelion Yellow",            ID_DYE, 2, 11, 1, 1, {{ID_FLOWER_YELLOW, -1}});
            add(g, "Light Blue Dye (Blue Orchid)", ID_DYE, 1, 12, 1, 1, {{ID_FLOWER_RED, 1}});
            add(g, "Magenta Dye (Allium)",        ID_DYE, 1, 13, 1, 1, {{ID_FLOWER_RED, 2}});
            add(g, "Light Gray Dye (Azure Bluet)", ID_DYE, 1, 7, 1, 1, {{ID_FLOWER_RED, 3}});
            add(g, "Rose Red (Red Tulip)",        ID_DYE, 1, 1,  1, 1, {{ID_FLOWER_RED, 4}});
            add(g, "Orange Dye (Orange Tulip)",   ID_DYE, 1, 14, 1, 1, {{ID_FLOWER_RED, 5}});
            add(g, "Light Gray Dye (White Tulip)", ID_DYE, 1, 7, 1, 1, {{ID_FLOWER_RED, 6}});
            add(g, "Pink Dye (Pink Tulip)",       ID_DYE, 1, 9,  1, 1, {{ID_FLOWER_RED, 7}});
            add(g, "Light Gray Dye (Oxeye Daisy)", ID_DYE, 1, 7, 1, 1, {{ID_FLOWER_RED, 8}});
        }

        // ---- Brewing and magic ingredients (G10).
        {
            RecipeGroup &g = cat1.groups[10];
            g.variantCount = 0;
            add(g, "Glass Bottle",         ID_GLASS_BOTTLE, 3, 0, 3, 2, {{ID_GLASS, -1}, E, {ID_GLASS, -1}, E, {ID_GLASS, -1}, E});
            add(g, "Cauldron",             ID_CAULDRON, 1, 0, 3, 3,
                {{ID_IRON_INGOT, -1}, E, {ID_IRON_INGOT, -1},
                 {ID_IRON_INGOT, -1}, E, {ID_IRON_INGOT, -1},
                 {ID_IRON_INGOT, -1}, {ID_IRON_INGOT, -1}, {ID_IRON_INGOT, -1}});
            add(g, "Blaze Powder",         ID_BLAZE_POWDER, 2, 0, 1, 1, {{ID_BLAZE_ROD, -1}});
            add(g, "Magma Cream",          ID_MAGMA_CREAM, 1, 0, 2, 1, {{ID_BLAZE_POWDER, -1}, {ID_SLIMEBALL, -1}});
            add(g, "Fermented Spider Eye", ID_FERM_EYE, 1, 0, 2, 2, {{ID_SPIDER_EYE, -1}, {ID_BROWN_MUSH, -1}, {ID_SUGAR, -1}, E});
            add(g, "Glistering Melon",     ID_GLIST_MELON, 1, 0, 2, 1, {{ID_MELON_SLICE, -1}, {ID_GOLD_NUGGET, -1}});
            add(g, "Fire Charge (Coal)",   ID_FIRE_CHARGE, 3, 0, 2, 2, {{ID_GUNPOWDER, -1}, {ID_BLAZE_POWDER, -1}, {ID_COAL, 0}, E});
            add(g, "Fire Charge (Charcoal)", ID_FIRE_CHARGE, 3, 0, 2, 2, {{ID_GUNPOWDER, -1}, {ID_BLAZE_POWDER, -1}, {ID_COAL, 1}, E});
            add(g, "Eye of Ender",         ID_EYE_OF_ENDER, 1, 0, 2, 1, {{ID_ENDER_PEARL, -1}, {ID_BLAZE_POWDER, -1}});
        }

        // ---- Food extras (G11).
        {
            RecipeGroup &g = cat1.groups[11];
            g.variantCount = 0;
            add(g, "Cookie",        ID_COOKIE, 8, 0, 3, 1, {{ID_WHEAT, -1}, {ID_DYE, 3}, {ID_WHEAT, -1}});
            add(g, "Pumpkin Pie",   ID_PUMPKIN_PIE, 1, 0, 2, 2, {{ID_PUMPKIN, -1}, {ID_SUGAR, -1}, {ID_EGG, -1}, E});
            add(g, "Melon Block",   bId(Block::melon, 103), 1, 0, 3, 3,
                {{ID_MELON_SLICE, -1}, {ID_MELON_SLICE, -1}, {ID_MELON_SLICE, -1},
                 {ID_MELON_SLICE, -1}, {ID_MELON_SLICE, -1}, {ID_MELON_SLICE, -1},
                 {ID_MELON_SLICE, -1}, {ID_MELON_SLICE, -1}, {ID_MELON_SLICE, -1}});
            add(g, "Melon Seeds",   ID_MELON_SEED, 1, 0, 1, 1, {{ID_MELON_SLICE, -1}});
            add(g, "Pumpkin Seeds", ID_PUMPKIN_SEED, 4, 0, 1, 1, {{ID_PUMPKIN, -1}});
        }

        // ---- Leather from rabbit hide (G12).
        {
            RecipeGroup &g = cat1.groups[12];
            g.variantCount = 0;
            add(g, "Leather", ID_LEATHER, 1, 0, 2, 2,
                {{ID_RABBIT_HIDE, -1}, {ID_RABBIT_HIDE, -1}, {ID_RABBIT_HIDE, -1}, {ID_RABBIT_HIDE, -1}});
        }
        cat1.groupCount = 13;

        // ---- Dyed wool joins the wool column (white wool + a dye; bone meal would only
        // make white wool again, so it is left out).
        {
            RecipeGroup &g = cat4.groups[14];
            static const char *const woolNames[15] = {
                "Black Wool", "Red Wool", "Green Wool", "Brown Wool", "Blue Wool", "Purple Wool", "Cyan Wool",
                "Light Gray Wool", "Gray Wool", "Pink Wool", "Lime Wool", "Yellow Wool", "Light Blue Wool",
                "Magenta Wool", "Orange Wool"};
            for (int_t dye = 0; dye < 15; ++dye)
                add(g, woolNames[dye], ID_WOOL, 1, 15 - dye, 2, 1, {{ID_DYE, dye}, {ID_WOOL, 0}});
        }
    }

        // Allocate persistent ItemStack objects for zero-allocation rendering
    for (int c = 0; c < LegacyCraftingScreen::kCategoryCount; ++c)
    {
        RecipeCategory &cat = s_categories[c];
        if (cat.iconItemId > 0)
            cat.iconStack = new ItemStack(cat.iconItemId, 1, cat.iconDamage);
        for (int g = 0; g < cat.groupCount; ++g)
        {
            RecipeGroup &grp = cat.groups[g];
            for (int v = 0; v < grp.variantCount; ++v)
            {
                RecipeVariant &var = grp.variants[v];
                if (var.resultId > 0)
                    var.resultStack = new ItemStack(var.resultId, var.resultCount, var.resultDamage);
                for (int s = 0; s < 9; ++s)
                {
                    if (var.gridItemIds[s] > 0)
                        var.gridStacks[s] = new ItemStack(var.gridItemIds[s], 1, var.gridItemDamage[s] == -1 ? 0 : var.gridItemDamage[s]);
                }
            }
        }
    }

    // Precalculate s_categories2x2 with strict 2x2 non-workbench recipes
    for (int c = 0; c < LegacyCraftingScreen::kCategoryCount; ++c)
    {
        RecipeCategory &srcCat = s_categories[c];
        RecipeCategory &dstCat = s_categories2x2[c];
        dstCat.name = srcCat.name;
        dstCat.iconItemId = srcCat.iconItemId;
        dstCat.iconDamage = srcCat.iconDamage;
        dstCat.iconStack = srcCat.iconStack;
        dstCat.groupCount = 0;

        for (int g = 0; g < srcCat.groupCount; ++g)
        {
            const RecipeGroup &srcGrp = srcCat.groups[g];
            int_t validCount = 0;
            s_dst2x2[c][g] = -1;
            for (int v = 0; v < srcGrp.variantCount; ++v)
            {
                const RecipeVariant &var = srcGrp.variants[v];
                if (var.gridWidth <= 2 && var.gridHeight <= 2 && !var.requiresWorkbench)
                    validCount++;
            }

            if (validCount > 0)
            {
                RecipeGroup &dstGrp = dstCat.groups[dstCat.groupCount];
                dstGrp.variantCount = 0;
                for (int v = 0; v < srcGrp.variantCount; ++v)
                {
                    const RecipeVariant &var = srcGrp.variants[v];
                    if (var.gridWidth <= 2 && var.gridHeight <= 2 && !var.requiresWorkbench)
                    {
                        dstGrp.variants[dstGrp.variantCount++] = var;
                    }
                }
                s_dst2x2[c][g] = dstCat.groupCount;
                dstCat.groupCount++;
            }
        }

        // Ensure 2x2 tab icon shows a valid 2x2 item
        if (dstCat.groupCount > 0 && dstCat.groups[0].variantCount > 0)
        {
            const RecipeVariant &firstVar = dstCat.groups[0].variants[0];
            dstCat.iconItemId = firstVar.resultId;
            dstCat.iconDamage = firstVar.resultDamage;
            dstCat.iconStack = firstVar.resultStack;
        }
    }

    // Tabs of the Legacy layout for the 2x2 inventory screen. Each entry is a group of
    // the tables above (category, group); groups with no 2x2 variant are skipped.
    {
        struct Ref { int_t cat; int_t grp; };
        static const Ref structures[] = {{0,0},{0,1},{0,2},{0,3},{0,4},{0,5},{0,6},{0,7},{0,9},{1,0},{1,1}};
        static const Ref tools[]      = {{2,0},{2,1},{2,2},{2,3},{2,4},{2,5},{4,5},{4,6},{4,7},{4,8},{4,9},{4,10},{4,11},{1,10},{1,12}};
        static const Ref food[]       = {{4,0},{4,1},{4,2},{4,3},{4,4},{1,11}};
        static const Ref mech[]       = {{3,0},{3,1},{3,2},{3,3},{3,4},{3,5},{3,6},{3,7},{3,8},{3,9}};
        static const Ref transport[]  = {{3,10},{3,11},{4,13}};
        static const Ref deco[]       = {{1,3},{1,4},{1,5},{1,6},{1,7},{4,12},{4,14},{1,8},{1,9}};
        struct TabDef { const char *name; const Ref *refs; int_t count; };
        const TabDef defs[6] = {
            {"Structures",         structures, (int_t)(sizeof(structures) / sizeof(Ref))},
            {"Tools and Weapons",  tools,      (int_t)(sizeof(tools) / sizeof(Ref))},
            {"Food",               food,       (int_t)(sizeof(food) / sizeof(Ref))},
            {"Mechanisms",         mech,       (int_t)(sizeof(mech) / sizeof(Ref))},
            {"Transport",          transport,  (int_t)(sizeof(transport) / sizeof(Ref))},
            {"Decoration",         deco,       (int_t)(sizeof(deco) / sizeof(Ref))},
        };
        static const Ref armor[] = {{2,6},{2,7},{2,8},{2,9}};
        // Workbench: same tabs with every recipe, plus Armor.
        for (int t = 0; t < 7; ++t)
        {
            const Ref *refs = t == 6 ? armor : defs[t].refs;
            const int_t count = t == 6 ? (int_t)(sizeof(armor) / sizeof(Ref)) : defs[t].count;
            TabView &tab3 = s_tabs3x3[t];
            tab3.name = t == 6 ? "Armor" : defs[t].name;
            tab3.groupCount = 0;
            for (int_t i = 0; i < count && tab3.groupCount < 24; ++i)
                tab3.groups[tab3.groupCount++] = &s_categories[refs[i].cat].groups[refs[i].grp];
        }
        for (int t = 0; t < 6; ++t)
        {
            TabView &tab = s_tabs2x2[t];
            tab.name = defs[t].name;
            tab.groupCount = 0;
            for (int_t i = 0; i < defs[t].count && tab.groupCount < 24; ++i)
            {
                const int_t dst = s_dst2x2[defs[t].refs[i].cat][defs[t].refs[i].grp];
                if (dst >= 0)
                    tab.groups[tab.groupCount++] = &s_categories2x2[defs[t].refs[i].cat].groups[dst];
            }
        }
    }

    s_recipesInitialized = true;
}

} // namespace LegacyCraftingData

using namespace LegacyCraftingData;

LegacyCraftingScreen::LegacyCraftingScreen(InventoryPlayer *playerInventory, World *worldObj,
                                           int_t x, int_t y, int_t z, bool is2x2, EntityPlayer *player)
    : inventory(playerInventory), world(worldObj), posX(x), posY(y), posZ(z),
      is2x2Mode(is2x2), entityPlayer(player), selectedCategory(0),
      visibleCategoryCount(0), selectedVisibleTab(0),
      craftHoldTicks(0), ps2ActionReleaseLatch(false),
      navRepeatMs(0), tabRepeatMs(0),
      guiLeft(0), guiTop(0), xSize(282), ySize(168),
      ownerPlayerIndex(-1),
      invZoneActive(false), invCursorRow(0), invCursorCol(0), grabbedSlotIndex(-1),
      m_craftingStateDirty(true), m_cachedCanCraft(false), m_cachedInventoryHash(0)
{
    initStaticRecipes();

    for (int i = 0; i < 9; ++i)
        m_cachedSlotHasIngredient[i] = true;

    for (int i = 0; i < kTabCount; ++i)
    {
        visibleCategoryIndices[i] = i;
        selectedGroup[i] = 0;
        scrollOffset[i] = 0;
        for (int j = 0; j < 32; ++j)
            selectedVariant[i][j] = 0;
    }

    // The Legacy layout always shows every tab (6, or 7 with Armor), even an empty one.
    for (int i = 0; i < modeTabCount(is2x2); ++i)
        visibleCategoryIndices[visibleCategoryCount++] = i;
    if (visibleCategoryCount == 0)
    {
        visibleCategoryIndices[0] = 0;
        visibleCategoryCount = 1;
    }
    selectedVisibleTab = 0;
    selectedCategory = visibleCategoryIndices[0];

    if (player != nullptr && mc != nullptr && player == static_cast<EntityPlayer*>(mc->thePlayer2))
        ownerPlayerIndex = 1;

    // 3x3 workbench windows are real server windows on a remote world: the
    // server creates a ContainerWorkbench when the packet ordering lands in
    // NetClientHandler::handleOpenWindow and then stamps our container with
    // its windowId, which only works if a workbench container already lives
    // in craftingInventory -- the legacy screen never created one, so every
    // later Packet102 click fell into the player-inventory layout instead.
    // Mirror what GuiCrafting's ctor hands to GuiContainer.
    if (!is2x2Mode && worldObj != nullptr && worldObj->multiplayerWorld && player != nullptr)
    {
        mpWorkbenchContainer = new ContainerWorkbench(playerInventory, worldObj, x, y, z);
        player->craftingInventory = mpWorkbenchContainer;
    }
}

LegacyCraftingScreen::~LegacyCraftingScreen()
{
    if (mc != nullptr && mc->renderEngine != nullptr)
    {
        LegacyUiTexture::releaseWithPrefix(mc->renderEngine, "/legacy/crafting/");
        LegacyUiTexture::releaseWithPrefix(mc->renderEngine, "/legacy/villager/");
        mc->renderEngine->releaseTexturesWithPrefix("/legacy/crafting/");
        mc->renderEngine->releaseTexture("/legacy/villager/select.png");
        mc->renderEngine->releaseTexture("/legacy/villager/missing.png");
        mc->renderEngine->releaseTexture("/gui/crafting.png");
    }
    // Outlive check: onGuiClosed normally releases the session container, but
    // a hard world-teardown can skip it.
    if (mpWorkbenchContainer != nullptr)
    {
        EntityPlayer *p = entityPlayer != nullptr ? entityPlayer
                          : (mc != nullptr ? static_cast<EntityPlayer*>(mc->thePlayer) : nullptr);
        if (p != nullptr && p->craftingInventory == mpWorkbenchContainer)
            p->craftingInventory = p->inventorySlots;
        delete mpWorkbenchContainer;
        mpWorkbenchContainer = nullptr;
    }
}

int LegacyCraftingScreen::getOwnerPlayerIndex() const
{
    if (ownerPlayerIndex >= 0)
        return ownerPlayerIndex;
    if (entityPlayer != nullptr && mc != nullptr && entityPlayer == static_cast<EntityPlayer*>(mc->thePlayer2))
        return 1;
    if (mc != nullptr && mc->isScreenOwnedByPlayer2())
        return 1;
    return 0;
}

void LegacyCraftingScreen::initGui()
{
    // GuiScreen::mc is null during construction, so this is the first point
    // where releasing other panels and transient world textures can actually
    // free GS VRAM before this screen's large panel is uploaded.
    if (mc != nullptr && mc->renderEngine != nullptr)
    {
        legacyReleaseScreenHeadroom(mc->renderEngine);
    }
    GuiScreen::initGui();
    xSize = 282;
    ySize = 168;
    guiLeft = (width - xSize) / 2;
    guiTop = (height - ySize) / 2;
    // A revived screen (see Minecraft::displayGuiScreen) must not keep a
    // strip cursor or a half-finished grab from its previous life.
    invZoneActive = false;
    invCursorRow = 0;
    invCursorCol = 0;
    grabbedSlotIndex = -1;
#if PLATFORM_PS2
    const Ps2PadSnapshot &padNow = ps2PadGetSnapshot(getOwnerPlayerIndex());
    ps2ActionReleaseLatch = (padNow.held & PS2_PAD_CROSS) != 0;
#else
    ps2ActionReleaseLatch = false;
#endif
    craftHoldTicks = 0;
    navRepeatMs = 0;
    tabRepeatMs = 0;

    // Revive path: the screen object may come back from ownedGuiScreens after
    // onGuiClosed already tore the workbench container down -- rebuild the
    // container binding, or 3x3 clicks would fall into the inventory layout.
    if (!is2x2Mode && mpWorkbenchContainer == nullptr && world != nullptr &&
        world->multiplayerWorld)
    {
        EntityPlayer *p = entityPlayer != nullptr ? entityPlayer
                          : (mc != nullptr ? static_cast<EntityPlayer*>(mc->thePlayer) : nullptr);
        if (p != nullptr)
        {
            mpWorkbenchContainer = new ContainerWorkbench(inventory, world, posX, posY, posZ);
            p->craftingInventory = mpWorkbenchContainer;
        }
    }

    visibleCategoryCount = 0;
    for (int i = 0; i < modeTabCount(is2x2Mode); ++i)
        visibleCategoryIndices[visibleCategoryCount++] = i;
    if (visibleCategoryCount == 0)
    {
        visibleCategoryIndices[0] = 0;
        visibleCategoryCount = 1;
    }

    if (selectedVisibleTab >= visibleCategoryCount)
        selectedVisibleTab = 0;
    selectedCategory = visibleCategoryIndices[selectedVisibleTab];

    ensureSelectionVisible();
    updateCraftingState();
}

void LegacyCraftingScreen::legacyCloseScreen()
{
    EntityPlayer *p = entityPlayer != nullptr ? entityPlayer
                      : (mc != nullptr ? static_cast<EntityPlayer*>(mc->thePlayer) : nullptr);
    // Route through the player so multiplayer sends Packet101CloseWindow and
    // resets craftingInventory -- displayGuiScreen(nullptr) alone left the
    // server's workbench window open. Singleplayer closeScreen() ends in the
    // same displayGuiScreen/closePlayerScreen call, so offline behavior is
    // unchanged.
    if (p != nullptr)
    {
        p->closeScreen();
        return;
    }
    if (mc != nullptr && mc->isSplitScreenActive())
        mc->closePlayerScreen(getOwnerPlayerIndex());
    else if (mc != nullptr)
        mc->displayGuiScreen(nullptr);
}

void LegacyCraftingScreen::onGuiClosed()
{
    if (mc != nullptr && mc->renderEngine != nullptr)
    {
        LegacyUiTexture::releaseWithPrefix(mc->renderEngine, "/legacy/crafting/");
        LegacyUiTexture::releaseWithPrefix(mc->renderEngine, "/legacy/villager/");
        mc->renderEngine->releaseTexturesWithPrefix("/legacy/crafting/");
        mc->renderEngine->releaseTexture("/legacy/villager/select.png");
        mc->renderEngine->releaseTexture("/legacy/villager/missing.png");
        mc->renderEngine->releaseTexture("/gui/crafting.png");
    }
    // 3x3 multiplayer sessions created a real workbench container for this
    // screen (see the ctor): run its close semantics (matrix leftovers back to
    // the player) and hand the live container slot back to the inventory one,
    // exactly as GuiContainer::onGuiClosed + EntityPlayer::closeScreen do.
    if (mpWorkbenchContainer != nullptr)
    {
        EntityPlayer *p = entityPlayer != nullptr ? entityPlayer
                          : (mc != nullptr ? static_cast<EntityPlayer*>(mc->thePlayer) : nullptr);
        if (p != nullptr)
        {
            if (mc != nullptr && mc->playerController != nullptr)
                mc->playerController->closeWindow(mpWorkbenchContainer->windowId, p);
            mpWorkbenchContainer->onCraftGuiClosed(p);
            if (p->craftingInventory == mpWorkbenchContainer)
                p->craftingInventory = p->inventorySlots;
        }
        delete mpWorkbenchContainer;
        mpWorkbenchContainer = nullptr;
    }
    GuiScreen::onGuiClosed();
}

void LegacyCraftingScreen::ensureSelectionVisible()
{
    const int_t cat = selectedCategory;
    if (cat < 0 || cat >= kTabCount) return;
    const int_t groupCount = modeGroupCount(is2x2Mode, cat);
    if (groupCount <= 0) return;

    if (selectedGroup[cat] < 0) selectedGroup[cat] = 0;
    if (selectedGroup[cat] >= groupCount) selectedGroup[cat] = groupCount - 1;

    const int_t cur = selectedGroup[cat];
    const int_t varCount = modeGroup(is2x2Mode, cat, cur)->variantCount;
    if (selectedVariant[cat][cur] < 0) selectedVariant[cat][cur] = 0;
    if (selectedVariant[cat][cur] >= varCount) selectedVariant[cat][cur] = varCount - 1;

    const int_t visibleSlots = is2x2Mode ? 10 : 12;
    if (cur < scrollOffset[cat])
        scrollOffset[cat] = cur;
    if (cur >= scrollOffset[cat] + visibleSlots)
        scrollOffset[cat] = cur - visibleSlots + 1;
}

const RecipeVariant *LegacyCraftingScreen::activeRecipe() const
{
    const int_t cat = selectedCategory;
    if (cat < 0 || cat >= kTabCount)
        return nullptr;
    const int_t grp = selectedGroup[cat];
    const RecipeGroup *group = modeGroup(is2x2Mode, cat, grp);
    if (group == nullptr)
        return nullptr;
    const int_t var = selectedVariant[cat][grp];
    if (var < 0 || var >= group->variantCount)
        return nullptr;
    return &group->variants[var];
}

void LegacyCraftingScreen::changeCategory(int dir)
{
    if (visibleCategoryCount <= 0) return;
    selectedVisibleTab = (selectedVisibleTab + dir + visibleCategoryCount) % visibleCategoryCount;
    selectedCategory = visibleCategoryIndices[selectedVisibleTab];
    ensureSelectionVisible();
    updateCraftingState();
    if (mc != nullptr && mc->sndManager != nullptr)
        mc->sndManager->playSoundFX("random.focus", 1.0f, 1.0f);
}

void LegacyCraftingScreen::changeVariant(int dir)
{
    const int_t cat = selectedCategory;
    if (cat < 0 || cat >= kTabCount) return;
    const int_t grp = selectedGroup[cat];
    const RecipeGroup *group = modeGroup(is2x2Mode, cat, grp);
    if (group == nullptr) return;
    const int_t varCount = group->variantCount;
    if (varCount <= 1) return;

    // Wraps: the D-pad's second carousel direction became the strip handoff
    // (see handleNavigation), so the pad cycles variants on UP alone and
    // needs the wrap to reach every variant. The touch arrows above/below
    // the selected recipe use the same calls and wrap identically.
    selectedVariant[cat][grp] = (selectedVariant[cat][grp] + dir + varCount) % varCount;
    updateCraftingState();
    if (mc != nullptr && mc->sndManager != nullptr)
        mc->sndManager->playSoundFX("random.focus", 1.0f, 1.0f);
}

void LegacyCraftingScreen::stepVariantClamped(int dir)
{
    const int_t tab = selectedCategory;
    if (tab < 0 || tab >= kTabCount)
        return;
    const int_t grp = selectedGroup[tab];
    const RecipeGroup *group = modeGroup(is2x2Mode, tab, grp);
    if (group == nullptr || group->variantCount <= 1)
        return;
    const int_t next = selectedVariant[tab][grp] + dir;
    if (next < 0 || next >= group->variantCount)
        return;
    selectedVariant[tab][grp] = next;
    updateCraftingState();
    if (mc != nullptr && mc->sndManager != nullptr)
        mc->sndManager->playSoundFX("random.focus", 1.0f, 1.0f);
}

void LegacyCraftingScreen::handleNavigation(int dirX, int dirY)
{
    // The strip zone owns the D-pad while it is active; the carousel keeps
    // left/right and its variants ride UP (the touch arrows above/below the
    // selected recipe stay for direct access).
    {
        // Legacy layout: LEFT/RIGHT walk the recipe row, UP/DOWN the variant list
        // beside the selected recipe. The variant list wraps, the row does not, and there is no way down into the
        // inventory (it is view-only). NOTE: callers pass dirY=+1 for UP.
        const int_t tab = selectedCategory;
        const int_t count = modeGroupCount(is2x2Mode, tab);
        if (count <= 0 || tab < 0 || tab >= kTabCount)
            return;
        if (dirX != 0)
        {
            const int_t next = selectedGroup[tab] + dirX;
            if (next < 0 || next >= count)
                return;
            selectedGroup[tab] = next;
            ensureSelectionVisible();
            updateCraftingState();
            if (mc != nullptr && mc->sndManager != nullptr)
                mc->sndManager->playSoundFX("random.focus", 1.0f, 1.0f);
        }
        else if (dirY > 0)
            changeVariant(-1);
        else if (dirY < 0)
            changeVariant(1);
        return;
    }

    if (invZoneActive)
    {
        handleInventoryZoneNavigation(dirX, dirY);
        return;
    }

    const RecipeCategory *cats = getCategoriesTable(is2x2Mode);
    const int_t cat = selectedCategory;
    if (cat < 0 || cat >= kCategoryCount) return;
    const int_t groupCount = cats[cat].groupCount;
    if (groupCount <= 0) return;

    if (dirX != 0)
    {
        selectedGroup[cat] = (selectedGroup[cat] + dirX + groupCount) % groupCount;
        ensureSelectionVisible();
        updateCraftingState();
        if (mc != nullptr && mc->sndManager != nullptr)
            mc->sndManager->playSoundFX("random.focus", 1.0f, 1.0f);
    }
    else if (dirY > 0)
    {
        // Up cycles variants -- with wrap, since down is no longer the
        // carousel's second direction (see below); the touch arrows above
        // and below the selected recipe stay for direct access.
        changeVariant(1);
    }
    else if (dirY < 0)
    {
        // Down leaves the recipes for the inventory strip -- the strip is
        // the console inventory and reaching it is the whole point of the
        // D-pad here (2026-09-28: "the cursor never came down to the
        // inventory" on every platform). NOTE: this screen's callers pass
        // dirY=+1 for UP (see handleSpecializedMenuInput), so DOWN is the
        // negative dirY here.
        enterInventoryZone();
    }
}

void LegacyCraftingScreen::enterInventoryZone()
{
    // Enter under the recipe cursor: the strip's top row continues the
    // carousel's spatial flow, so the recipe's x maps onto a strip column.
    constexpr int_t visibleCount = 10;
    const int_t carouselW = visibleCount * 22;
    const int_t carouselStartX = guiLeft + (xSize - carouselW) / 2;
    const int_t activeSlotX = carouselStartX + (selectedGroup[selectedCategory] - scrollOffset[selectedCategory]) * 22;
    const int_t invX = guiLeft + 104;
    int_t col = (activeSlotX + 9 - invX) / 18;
    if (col < 0) col = 0;
    if (col > 8) col = 8;

    invCursorRow = 0;
    invCursorCol = col;
    invZoneActive = true;
    if (mc != nullptr && mc->sndManager != nullptr)
        mc->sndManager->playSoundFX("random.focus", 1.0f, 1.0f);
}

void LegacyCraftingScreen::handleInventoryZoneNavigation(int dirX, int dirY)
{
    // Screen-space rows: row 0 is the strip's top row and row 3 the hotbar,
    // but this screen's callers pass dirY=+1 for UP (see the carousel's
    // handleNavigation note), so up is the positive dirY here too.
    if (dirX < 0)
    {
        if (invCursorCol > 0)
        {
            --invCursorCol;
            if (mc != nullptr && mc->sndManager != nullptr)
                mc->sndManager->playSoundFX("random.focus", 1.0f, 1.0f);
        }
    }
    else if (dirX > 0)
    {
        if (invCursorCol < 8)
        {
            ++invCursorCol;
            if (mc != nullptr && mc->sndManager != nullptr)
                mc->sndManager->playSoundFX("random.focus", 1.0f, 1.0f);
        }
    }
    else if (dirY > 0)
    {
        // Up from the strip's top row hands the D-pad back to the recipes.
        if (invCursorRow > 0)
        {
            --invCursorRow;
            if (mc != nullptr && mc->sndManager != nullptr)
                mc->sndManager->playSoundFX("random.focus", 1.0f, 1.0f);
        }
        else
        {
            invZoneActive = false;
            if (mc != nullptr && mc->sndManager != nullptr)
                mc->sndManager->playSoundFX("random.focus", 1.0f, 1.0f);
        }
    }
    else if (dirY < 0)
    {
        // Down stops at the hotbar; wrapping between the strip and the
        // carousel would make the handoff unpredictable.
        if (invCursorRow < 3)
        {
            ++invCursorRow;
            if (mc != nullptr && mc->sndManager != nullptr)
                mc->sndManager->playSoundFX("random.focus", 1.0f, 1.0f);
        }
    }
}

void LegacyCraftingScreen::clickStripSlot(int slotIndex)
{
    if (slotIndex < 0 || slotIndex >= 36 ||
        inventory == nullptr || inventory->mainInventory == nullptr)
        return;

    if (mc != nullptr && mc->sndManager != nullptr)
        mc->sndManager->playSoundFX("random.click", 1.0f, 1.0f);

    // Multiplayer: a local swap is invisible to the server and reverts on the
    // next window sync. First press leaves a visual grab only; the physical
    // move runs on the second press as vanilla window clicks, so nothing is
    // ever held in a cursor the legacy UI cannot draw.
    if (world != nullptr && world->multiplayerWorld)
    {
        EntityPlayer *player = entityPlayer != nullptr ? entityPlayer
                               : (mc != nullptr ? static_cast<EntityPlayer*>(mc->thePlayer) : nullptr);
        Container *container = player != nullptr ? player->craftingInventory : nullptr;
        if (grabbedSlotIndex < 0)
        {
            if (inventory->mainInventory[slotIndex] != nullptr)
                grabbedSlotIndex = slotIndex;
            return;
        }
        if (grabbedSlotIndex == slotIndex || container == nullptr || player == nullptr)
        {
            grabbedSlotIndex = -1;
            return;
        }

        // map a mainInventory index to the container slot backing it. The
        // storage region's screen positions are identical in ContainerPlayer
        // and ContainerWorkbench (hotbar i<9 -> (8+i*18,142); main rows
        // i>=9 -> (8+((i-9)%9)*18, 84+((i-9)/9)*18)), so match on those --
        // Slot::slotIndex is private and stack-pointer identity is ambiguous
        // for empty slots.
        auto slotForInvIndex = [&](int_t invIndex) -> int_t
        {
            const int_t wantX = invIndex < 9 ? 8 + invIndex * 18
                                             : 8 + ((invIndex - 9) % 9) * 18;
            const int_t wantY = invIndex < 9 ? 142
                                             : 84 + ((invIndex - 9) / 9) * 18;
            for (Slot *slot : container->slots)
            {
                if (slot != nullptr && slot->getInventory() == inventory &&
                    slot->xDisplayPosition == wantX && slot->yDisplayPosition == wantY)
                    return slot->slotNumber;
            }
            return -1;
        };

        const int_t srcSlot = slotForInvIndex(grabbedSlotIndex);
        const int_t dstSlot = slotForInvIndex(slotIndex);
        grabbedSlotIndex = -1;
        if (srcSlot < 0 || dstSlot < 0)
            return;

        // Vanilla click semantics: pick A up, click B (swap/merge/place), and
        // if B partially merged, park the remainder back where it started.
        delete mc->playerController->windowClick(container->windowId, srcSlot, 0, false, player);
        delete mc->playerController->windowClick(container->windowId, dstSlot, 0, false, player);
        if (inventory->getItemStack() != nullptr)
            delete mc->playerController->windowClick(container->windowId, srcSlot, 0, false, player);
        return;
    }

    if (grabbedSlotIndex < 0)
    {
        // Nothing held: lift this slot's stack. Lifting an empty slot is a
        // no-op -- there is nothing to move and no cursor item would show.
        if (inventory->mainInventory[slotIndex] != nullptr)
            grabbedSlotIndex = slotIndex;
    }
    else if (grabbedSlotIndex == slotIndex)
    {
        grabbedSlotIndex = -1; // same slot again: put it back down
    }
    else
    {
        // Swap in place between the two slots. No cursor item ever exists,
        // so closing the screen mid-move loses nothing and nothing can be
        // duplicated; crafting's ingredient scan reads the same array and
        // is unaffected.
        ItemStack *held = inventory->mainInventory[grabbedSlotIndex];
        inventory->mainInventory[grabbedSlotIndex] = inventory->mainInventory[slotIndex];
        inventory->mainInventory[slotIndex] = held;
        grabbedSlotIndex = -1;
    }
}

bool LegacyCraftingScreen::playerHasIngredient(int_t itemId, int_t itemDamage) const
{
    if (itemId <= 0 || inventory == nullptr || inventory->mainInventory == nullptr)
        return false;

    for (int_t i = 0; i < 36; ++i)
    {
        ItemStack *st = inventory->mainInventory[i];
        if (st != nullptr && st->isValid() && st->itemID == itemId)
        {
            if (itemDamage == -1 || st->getItemDamage() == itemDamage)
                return true;
        }
    }
    return false;
}

namespace
{
// Whether `recipe` can be made from the player's inventory in this mode.
bool canCraftVariant(const RecipeVariant &recipe, InventoryPlayer *inventory, bool is2x2Mode)
{
    if (is2x2Mode && recipe.requiresWorkbench)
        return false;

    if (inventory == nullptr || inventory->mainInventory == nullptr)
        return false;

    for (int_t i = 0; i < recipe.ingredientCount; ++i)
    {
        const RecipeIngredient &ing = recipe.ingredients[i];
        if (ing.itemId <= 0 || ing.count <= 0)
            continue;
        int_t available = 0;
        for (int_t s = 0; s < 36; ++s)
        {
            ItemStack *st = inventory->mainInventory[s];
            if (st != nullptr && st->isValid() && st->itemID == ing.itemId)
            {
                if (ing.itemDamage == -1 || st->getItemDamage() == ing.itemDamage)
                    available += st->stackSize;
            }
        }
        if (available < ing.count)
            return false;
    }
    return true;
}
} // namespace

bool LegacyCraftingScreen::canCraftCurrentRecipe() const
{
    const RecipeVariant *recipe = activeRecipe();
    return recipe != nullptr && canCraftVariant(*recipe, inventory, is2x2Mode);
}

// ---------------------------------------------------------------------------
// Multiplayer crafting
//
// The legacy screen never touches the vanilla container: offline it just
// rewrites mainInventory, which a server knows nothing about and reverts on
// the next window sync. In multiplayer we instead drive the player's live
// container through windowClick() (slot pickup / place-one / put-back, then
// a click on the result slot), exactly what GuiCrafting's mouse handlers do
// -- each click simulates locally AND emits the Packet102 the server replays
// on its own mirror of the container. The 3x3 workbench variant additionally
// installs a real ContainerWorkbench in the player's craftingInventory while
// the screen is open (see the ctor), so the windowId the server just
// announced in Packet104 (handleOpenWindow) lands on the right container and
// window sync packets resolve.
// ---------------------------------------------------------------------------

namespace
{

// One container click with the vanilla semantics (mouseButton 1 = place a
// single unit). The simulated stack copy is dropped.
void legacyContainerClick(Minecraft *mc, EntityPlayer *player, Container *container,
                          int_t slotNumber, int_t mouseButton)
{
    delete mc->playerController->windowClick(container->windowId, slotNumber,
                                             mouseButton, false, player);
}

// The container slot whose backing stack pointer is `stack` inside
// `inventory` (the player's main inventory/armor pair), or -1.
int_t legacySlotForStack(Container *container, InventoryPlayer *inventory, ItemStack *stack)
{
    if (stack == nullptr)
        return -1;
    for (Slot *slot : container->slots)
    {
        if (slot == nullptr || slot->getInventory() != inventory)
            continue;
        if (slot->getStack() == stack)
            return slot->slotNumber;
    }
    return -1;
}

// The first storage slot able to receive `stack` (mergeable partial first,
// then any empty one). -1 if the inventory is full.
int_t legacyFindDepositSlot(Container *container, InventoryPlayer *inventory, ItemStack *stack)
{
    int_t emptySlot = -1;
    for (Slot *slot : container->slots)
    {
        if (slot == nullptr || slot->getInventory() != inventory)
            continue;
        if (!slot->isItemValid(stack))
            continue; // armor slots reject non-armor
        ItemStack *st = slot->getStack();
        if (st == nullptr)
        {
            if (emptySlot < 0)
                emptySlot = slot->slotNumber;
            continue;
        }
        if (st->isValid() && st->itemID == stack->itemID &&
            (!st->getHasSubtypes() || st->getItemDamage() == stack->getItemDamage()) &&
            st->stackSize + stack->stackSize <= st->getMaxStackSize())
            return slot->slotNumber;
    }
    return emptySlot;
}

} // namespace

bool LegacyCraftingScreen::craftCurrentRecipeViaContainerClicks()
{
    const RecipeVariant *recipePtr = activeRecipe();
    if (recipePtr == nullptr) return false;
    const RecipeVariant &recipe = *recipePtr;

    if (is2x2Mode && recipe.requiresWorkbench)
        return false;

    EntityPlayer *player = entityPlayer != nullptr ? entityPlayer
                           : (mc != nullptr ? static_cast<EntityPlayer*>(mc->thePlayer) : nullptr);
    if (player == nullptr || inventory == nullptr || inventory->mainInventory == nullptr ||
        mc == nullptr || mc->playerController == nullptr)
        return false;

    // The screen must be bound to the container the matrix lives in: the
    // player's own container for 2x2, the session workbench for 3x3 (created
    // in the ctor for the multiplayer window).
    Container *container = player->craftingInventory;
    if (container == nullptr)
        return false;
    const int_t gridW = is2x2Mode ? 2 : 3;
    const int_t matrixFirstSlot = 1; // slot 0 is the crafting result in both containers

    // A held cursor item would be dragged into the sequence; the legacy UI
    // has no cursor, but a stale one can survive a java-GUI round trip --
    // refuse rather than corrupting the exchange.
    if (inventory->getItemStack() != nullptr)
        return false;

    // Fill the recipe grid cell by cell, one unit each. The source search
    // runs fresh per placement (some recipes repeat an id across cells) --
    // the "pick up / place one / put the rest back" dance keeps every cell
    // stack at size 1 while the result drains exactly one unit each.
    for (int_t gy = 0; gy < recipe.gridHeight; ++gy)
    {
        for (int_t gx = 0; gx < recipe.gridWidth; ++gx)
        {
            const int_t wantId = recipe.gridItemIds[gy * recipe.gridWidth + gx];
            if (wantId <= 0)
                continue;
            const int_t wantDamage = recipe.gridItemDamage[gy * recipe.gridWidth + gx];

            int_t srcInvIdx = -1;
            for (int_t i = 0; i < 36; ++i)
            {
                ItemStack *st = inventory->mainInventory[i];
                if (st != nullptr && st->isValid() && st->stackSize > 0 &&
                    st->itemID == wantId && (wantDamage == -1 || st->getItemDamage() == wantDamage))
                {
                    srcInvIdx = i;
                    break;
                }
            }
            if (srcInvIdx < 0)
                return false;

            const int_t srcSlot = legacySlotForStack(container, inventory, inventory->mainInventory[srcInvIdx]);
            if (srcSlot < 0)
                return false;
            const int_t matrixSlot = matrixFirstSlot + gy * gridW + gx;

            legacyContainerClick(mc, player, container, srcSlot, 0);    // pick up
            legacyContainerClick(mc, player, container, matrixSlot, 1); // place exactly one
            if (inventory->getItemStack() != nullptr)
                legacyContainerClick(mc, player, container, srcSlot, 0); // put the rest back
        }
    }

    // Take the result (SlotCrafting consumes one unit per filled cell).
    legacyContainerClick(mc, player, container, 0, 0);

    // Deposit the held result; dropping to -999 mirrors "close the GUI with
    // an item on the cursor" when the inventory is full.
    ItemStack *held = inventory->getItemStack();
    if (held != nullptr)
    {
        const int_t dstSlot = legacyFindDepositSlot(container, inventory, held);
        if (dstSlot >= 0)
            legacyContainerClick(mc, player, container, dstSlot, 0);
        else
            legacyContainerClick(mc, player, container, -999, 0);
    }

    inventory->inventoryChanged = true;
    if (mc != nullptr && mc->sndManager != nullptr)
        mc->sndManager->playSoundFX("random.pop", 1.0f, 1.0f);
    return true;
}

uint32_t LegacyCraftingScreen::computeInventoryHash() const
{
    if (inventory == nullptr || inventory->mainInventory == nullptr)
        return 0;
    uint32_t h = 0x811c9dc5;
    for (int i = 0; i < 36; ++i)
    {
        ItemStack *st = inventory->mainInventory[i];
        if (st != nullptr && st->isValid())
        {
            h ^= static_cast<uint32_t>(st->itemID);
            h *= 0x01000193;
            h ^= static_cast<uint32_t>(st->stackSize);
            h *= 0x01000193;
            h ^= static_cast<uint32_t>(st->getItemDamage() + 1);
            h *= 0x01000193;
        }
    }
    return h;
}

void LegacyCraftingScreen::updateCraftingState()
{
    m_cachedCanCraft = canCraftCurrentRecipe();

    if (const RecipeVariant *vp = activeRecipe())
    {
        const RecipeVariant &v = *vp;
        const int slotCount = is2x2Mode ? 4 : 9;
        for (int s = 0; s < slotCount; ++s)
        {
            if (v.gridStacks[s] != nullptr)
                m_cachedSlotHasIngredient[s] = playerHasIngredient(v.gridItemIds[s], v.gridItemDamage[s]);
            else
                m_cachedSlotHasIngredient[s] = true;
        }
    }
    m_craftingStateDirty = false;
    m_cachedInventoryHash = computeInventoryHash();
}

void LegacyCraftingScreen::craftCurrentRecipe()
{
    // On a remote world only the server's container can craft; the local
    // mainInventory rewrite used offline would be reverted by the next
    // window sync. Emulate the GUI's own click sequence instead.
    if (world != nullptr && world->multiplayerWorld)
    {
        if (!craftCurrentRecipeViaContainerClicks())
        {
            if (mc != nullptr && mc->sndManager != nullptr)
                mc->sndManager->playSoundFX("note.bass", 1.0f, 0.8f);
        }
        return;
    }

    if (!canCraftCurrentRecipe())
    {
        if (mc != nullptr && mc->sndManager != nullptr)
            mc->sndManager->playSoundFX("note.bass", 1.0f, 0.8f);
        return;
    }

    const RecipeVariant *recipePtr = activeRecipe();
    if (recipePtr == nullptr) return;
    const RecipeVariant &recipe = *recipePtr;

    // Deduct ingredients
    for (int_t i = 0; i < recipe.ingredientCount; ++i)
    {
        const RecipeIngredient &ing = recipe.ingredients[i];
        if (ing.itemId <= 0 || ing.count <= 0)
            continue;
        int_t toTake = ing.count;
        for (int_t s = 0; s < 36 && toTake > 0; ++s)
        {
            ItemStack *st = inventory->mainInventory[s];
            if (st != nullptr && st->isValid() && st->itemID == ing.itemId)
            {
                if (ing.itemDamage == -1 || st->getItemDamage() == ing.itemDamage)
                {
                    int_t take = std::min(st->stackSize, toTake);
                    st->stackSize -= take;
                    toTake -= take;
                    if (st->stackSize <= 0)
                    {
                        delete st;
                        inventory->mainInventory[s] = nullptr;
                    }
                }
            }
        }
    }

    // Add crafted result to inventory
    ItemStack *result = new ItemStack(recipe.resultId, recipe.resultCount, recipe.resultDamage);
    inventory->addItemStackToInventory(result);
    if (result != nullptr && result->stackSize > 0)
    {
        EntityPlayer *p = entityPlayer ? entityPlayer : (mc ? static_cast<EntityPlayer*>(mc->thePlayer) : nullptr);
        if (p != nullptr)
            p->dropPlayerItem(result);
        else
            delete result;
    }
    else
    {
        delete result;
    }
    inventory->inventoryChanged = true;
    updateCraftingState();

    if (mc != nullptr && mc->sndManager != nullptr)
        mc->sndManager->playSoundFX("random.pop", 1.0f, 1.0f);
}

void LegacyCraftingScreen::drawSlotRect(int_t sx, int_t sy)
{
    // Sunken slot with 3 rects: dark top/left, light bottom/right, slot gray fill
    drawRect(sx, sy, sx + 18, sy + 18, 0xff373737);
    drawRect(sx + 1, sy + 1, sx + 18, sy + 18, 0xffffffff);
    drawRect(sx + 1, sy + 1, sx + 17, sy + 17, 0xff8b8b8b);
}

void LegacyCraftingScreen::drawTooltip(ItemStack *stack, int_t mouseX, int_t mouseY)
{
    if (stack == nullptr || fontRenderer == nullptr)
        return;

    std::vector<std::string> lines = stack->getItemNameandInformation();
    if (lines.empty())
        return;

    int_t tooltipWidth = 0;
    for (const std::string &l : lines)
        tooltipWidth = std::max(tooltipWidth, fontRenderer->getStringWidth(l));

    int_t tx = mouseX + 12;
    int_t ty = mouseY - 12;
    if (tx + tooltipWidth + 6 > width)
        tx = width - tooltipWidth - 6;
    if (ty < 4)
        ty = 4;

    int_t tooltipHeight = 8;
    if (lines.size() > 1)
        tooltipHeight += 2 + (static_cast<int_t>(lines.size()) - 1) * 10;

    renderPushMatrix();
    renderTranslate(static_cast<float_t>(tx), static_cast<float_t>(ty), 0.0f);
    renderScale(kTooltipScale, kTooltipScale, 1.0f);
    const auto box = [this](int a, int b, int c, int d, int color) { drawRect(a, b, c, d, color); };
    drawLegacyTooltipBox(box, -4, -5, tooltipWidth + 4, tooltipHeight + 5);

    int_t lineY = 0;
    for (std::size_t i = 0; i < lines.size(); ++i)
    {
        fontRenderer->drawString(lines[i], 0, lineY, 0xffffffff);
        lineY += (i == 0) ? 12 : 10;
    }
    renderPopMatrix();
}

void LegacyCraftingScreen::drawScreen(int_t mouseX, int_t mouseY, float_t partialTick)
{
    drawInventoryCrafting(mouseX, mouseY);
    return;

    drawDefaultBackground();

    const int_t panelLeft = guiLeft;
    const int_t panelTop = guiTop + 24;
    const int_t panelRight = guiLeft + xSize;
    const int_t panelBottom = guiTop + ySize;

    if (selectedCategory < 0 || selectedCategory >= kCategoryCount)
        selectedCategory = 0;
    if (selectedVisibleTab < 0 || selectedVisibleTab >= visibleCategoryCount)
        selectedVisibleTab = 0;

    const RecipeCategory *cats = getCategoriesTable(is2x2Mode);
    const RecipeCategory &currentCat = cats[selectedCategory];

    const int_t carouselY = panelTop + 16;
    const int_t visibleCount = 10;
    const int_t carouselW = visibleCount * 22;
    const int_t carouselStartX = guiLeft + (xSize - carouselW) / 2;

    const int_t curGroup = selectedGroup[selectedCategory];
    const int_t scroll = scrollOffset[selectedCategory];

    const int_t matrixX = is2x2Mode ? (guiLeft + 12) : (guiLeft + 9);
    const int_t matrixY = is2x2Mode ? (panelTop + 68) : (panelTop + 62);
    const int_t arrowX = is2x2Mode ? (guiLeft + 54) : (guiLeft + 66);
    const int_t arrowY = is2x2Mode ? (matrixY + 10) : (matrixY + 19);
    const int_t resultX = is2x2Mode ? (guiLeft + 82) : (guiLeft + 90);
    const int_t resultY = is2x2Mode ? (matrixY + 7) : (matrixY + 16);
    const int_t statusY = panelTop + 122;

    const int_t invX = guiLeft + 114;
    const int_t invY = panelTop + 62;

    const bool hasActiveGroup = (curGroup >= 0 && curGroup < currentCat.groupCount);
    const int_t curVar = hasActiveGroup ? selectedVariant[selectedCategory][curGroup] : 0;
    const RecipeVariant *activeVariant = (hasActiveGroup && curVar >= 0 && curVar < currentCat.groups[curGroup].variantCount)
                                             ? &currentCat.groups[curGroup].variants[curVar]
                                             : nullptr;

    const bool canCraft = m_cachedCanCraft;
    ItemStack *hoveredStack = nullptr;

    int_t activeSlotX = -1;
    int_t activeSlotY = -1;
    int_t activeGroupIdx = -1;

    // =============================================================
    // PASS 1: 2D Unlit Geometry (Panels, Tabs, Slots, Textures, Labels)
    // =============================================================
    renderDisable(RenderCapability::Lighting);

    // 1.1 Main panel drop shadow and outer bevel
    drawRect(panelLeft + 2, panelTop + 2, panelRight + 2, panelBottom + 2, 0x68000000);
    drawRect(panelLeft - 1, panelTop - 1, panelRight + 1, panelBottom + 1, 0xff343434);
    drawRect(panelLeft, panelTop, panelRight, panelBottom, 0xffc6c6c6);
    drawRect(panelLeft + 2, panelTop + 1, panelRight - 2, panelTop + 2, 0xffededed);
    drawRect(panelLeft + 1, panelTop + 2, panelLeft + 2, panelBottom - 2, 0xffededed);
    drawRect(panelLeft + 2, panelBottom - 2, panelRight - 2, panelBottom - 1, 0xff858585);
    drawRect(panelRight - 2, panelTop + 2, panelRight - 1, panelBottom - 2, 0xff858585);

    // 1.2 Top Tabs backgrounds
    for (int t = 0; t < visibleCategoryCount; ++t)
    {
        const int catIdx = visibleCategoryIndices[t];
        const int_t tabX = guiLeft + 16 + t * 32;
        const bool active = (t == selectedVisibleTab);
        const int_t tabY = active ? (guiTop + 4) : (guiTop + 7);
        const int_t tabH = active ? 22 : 18;

        drawRect(tabX - 1, tabY - 1, tabX + 29, tabY + tabH, 0xff343434);
        drawRect(tabX, tabY, tabX + 28, tabY + tabH, active ? 0xffc6c6c6 : 0xff9c9c9c);
        drawRect(tabX + 1, tabY + 1, tabX + 27, tabY + 2, active ? 0xffffffff : 0xffb8b8b8);
        drawRect(tabX + 1, tabY + 2, tabX + 2, tabY + tabH, active ? 0xffffffff : 0xffb8b8b8);
        drawRect(tabX + 27, tabY + 2, tabX + 28, tabY + tabH, active ? 0xff858585 : 0xff505050);

        if (active)
            drawRect(tabX + 1, panelTop, tabX + 27, panelTop + 2, 0xffc6c6c6);
    }

    // 1.3 Tab shoulder hints & Category Title
    // Shoulder button tab hints: the buttons that ride SPACE/SHIFT in
    // handleSpecializedMenuInput(). PS2's are L1/R1, the 3DS's are L/R
    // (mapTextButtons); the Wii maps them to its controller-dependent
    // X/Z (GameCube) or -/2 (Wiimote) pair, so it keeps the generic
    // desktop legend rather than a wrong single label.
    const int_t rHintX = guiLeft + 16 + visibleCategoryCount * 32 + 4;
#if PLATFORM_PS2
    fontRenderer->drawStringWithShadow("L1", guiLeft + 4, guiTop + 9, 0xffe0e0e0);
    fontRenderer->drawStringWithShadow("R1", rHintX, guiTop + 9, 0xffe0e0e0);
#elif PLATFORM_3DS
    fontRenderer->drawStringWithShadow("L", guiLeft + 5, guiTop + 9, 0xffe0e0e0);
    fontRenderer->drawStringWithShadow("R", rHintX, guiTop + 9, 0xffe0e0e0);
#elif PLATFORM_WII
    fontRenderer->drawStringWithShadow("L", guiLeft + 6, guiTop + 9, 0xffe0e0e0);
    fontRenderer->drawStringWithShadow("R", rHintX, guiTop + 9, 0xffe0e0e0);
#else
    fontRenderer->drawStringWithShadow("Q", guiLeft + 6, guiTop + 9, 0xffe0e0e0);
    fontRenderer->drawStringWithShadow("E", rHintX, guiTop + 9, 0xffe0e0e0);
#endif

    int_t catTitleW = fontRenderer->getStringWidth(currentCat.name);
    fontRenderer->drawStringWithShadow(currentCat.name, guiLeft + (xSize - catTitleW) / 2, panelTop + 4, 0xffffff00);

    // 1.4 Carousel slot backgrounds
    for (int i = 0; i < visibleCount; ++i)
    {
        const int_t gIdx = scroll + i;
        if (gIdx >= currentCat.groupCount) break;

        const int_t gx = carouselStartX + i * 22;
        const int_t gy = carouselY;
        const bool isSelected = (gIdx == curGroup);

        drawSlotRect(gx, gy);

        if (isSelected)
        {
            activeSlotX = gx;
            activeSlotY = gy;
            activeGroupIdx = gIdx;
        }
    }

    // 1.5 Horizontal divider line
    drawRect(guiLeft + 8, panelTop + 45, guiLeft + xSize - 8, panelTop + 46, 0xff858585);
    drawRect(guiLeft + 8, panelTop + 46, guiLeft + xSize - 8, panelTop + 47, 0xffffffff);

    // 1.6 Lower Section: Grid & Labels & Result Slot
    if (activeVariant != nullptr)
    {
        fontRenderer->drawString(activeVariant->name ? activeVariant->name : "Recipe", matrixX, panelTop + 50, 0x303030);
        fontRenderer->drawString("Inventory", invX, panelTop + 50, 0x303030);

        const int rows = is2x2Mode ? 2 : 3;
        const int cols = is2x2Mode ? 2 : 3;
        for (int r = 0; r < rows; ++r)
        {
            for (int c = 0; c < cols; ++c)
            {
                const int slot = r * cols + c;
                const int sx = matrixX + c * 18;
                const int sy = matrixY + r * 18;
                drawSlotRect(sx, sy);

                if (activeVariant->gridStacks[slot] != nullptr && !m_cachedSlotHasIngredient[slot])
                {
                    drawRect(sx + 1, sy + 1, sx + 17, sy + 17, 0x60cc2020);
                }
            }
        }

        // Arrow texture
        int_t craftTex = mc->renderEngine->getTexture("/gui/crafting.png");
        renderColor4f(1.0f, 1.0f, 1.0f, 1.0f);
        mc->renderEngine->bindTexture(craftTex);
        drawTexturedModalRect(arrowX, arrowY, 89, 35, 22, 15);

        // Result Slot frame
        drawRect(resultX, resultY, resultX + 22, resultY + 22, 0xff8b8b8b);
        drawRect(resultX, resultY, resultX + 22, resultY + 1, 0xff373737);
        drawRect(resultX, resultY, resultX + 1, resultY + 22, 0xff373737);
        drawRect(resultX + 1, resultY + 1, resultX + 21, resultY + 2, 0xff373737);
        drawRect(resultX + 1, resultY + 1, resultX + 2, resultY + 21, 0xff373737);
        drawRect(resultX + 21, resultY + 1, resultX + 22, resultY + 22, 0xffffffff);
        drawRect(resultX + 1, resultY + 21, resultX + 22, resultY + 22, 0xffffffff);

        if (!canCraft)
            drawRect(resultX + 1, resultY + 1, resultX + 21, resultY + 21, 0x60cc2020);
        else
            drawRect(resultX + 1, resultY + 1, resultX + 21, resultY + 21, 0x3020c020);

        // Status text
        if (canCraft)
        {
#if PLATFORM_PS2
            fontRenderer->drawString("Ready [Cross]", matrixX, statusY, 0x207820);
#elif PLATFORM_WII
            fontRenderer->drawString("Ready [A]", matrixX, statusY, 0x207820);
#else
            fontRenderer->drawString("Ready [Enter]", matrixX, statusY, 0x207820);
#endif
        }
        else if (is2x2Mode && activeVariant->requiresWorkbench)
        {
            fontRenderer->drawString("Needs Crafting Table", matrixX, statusY, 0x902020);
        }
        else
        {
            fontRenderer->drawString("Missing Items", matrixX, statusY, 0x902020);
        }
    }

    // 1.7 Inventory slot rectangles
    for (int r = 0; r < 4; ++r)
    {
        for (int c = 0; c < 9; ++c)
        {
            const int sx = invX + c * 18;
            const int sy = invY + r * 18 + (r == 3 ? 3 : 0);
            drawSlotRect(sx, sy);
        }
    }

    // =============================================================
    // PASS 2: 3D Item Rendering (Lighting ENABLED once!)
    // =============================================================
    RenderHelper::enableGUIStandardItemLighting();
    renderPushMatrix();
    renderTranslate(0.0f, 0.0f, 0.0f);
    renderColor4f(1.0f, 1.0f, 1.0f, 1.0f);
    renderEnable(RenderCapability::RescaleNormal);
    OpenGlHelper::setLightmapTextureCoords(OpenGlHelper::lightmapTexUnit, 240.0f, 240.0f);

    // 2.1 Tab icons
    for (int t = 0; t < visibleCategoryCount; ++t)
    {
        const int catIdx = visibleCategoryIndices[t];
        const int_t tabX = guiLeft + 16 + t * 32;
        const bool active = (t == selectedVisibleTab);
        const int_t tabY = active ? (guiTop + 4) : (guiTop + 7);
        if (cats[catIdx].iconStack != nullptr)
        {
            itemRenderer->renderItemIntoGUI(fontRenderer, mc->renderEngine, cats[catIdx].iconStack,
                                            tabX + 6, tabY + (active ? 3 : 2));
        }
    }

    // 2.2 Carousel items
    for (int i = 0; i < visibleCount; ++i)
    {
        const int_t gIdx = scroll + i;
        if (gIdx >= currentCat.groupCount) break;

        const RecipeGroup &grp = currentCat.groups[gIdx];
        const int_t gx = carouselStartX + i * 22;
        const int_t gy = carouselY;
        const int_t varIdx = selectedVariant[selectedCategory][gIdx];

        if (grp.variants[varIdx].resultStack != nullptr)
        {
            itemRenderer->renderItemIntoGUI(fontRenderer, mc->renderEngine,
                                            grp.variants[varIdx].resultStack, gx + 1, gy + 1);

            if (mouseX >= gx && mouseX < gx + 18 && mouseY >= gy && mouseY < gy + 18)
                hoveredStack = grp.variants[varIdx].resultStack;
        }
    }

    // 2.3 Crafting matrix items
    if (activeVariant != nullptr)
    {
        const int rows = is2x2Mode ? 2 : 3;
        const int cols = is2x2Mode ? 2 : 3;
        for (int r = 0; r < rows; ++r)
        {
            for (int c = 0; c < cols; ++c)
            {
                const int slot = r * cols + c;
                const int sx = matrixX + c * 18;
                const int sy = matrixY + r * 18;

                if (activeVariant->gridStacks[slot] != nullptr)
                {
                    itemRenderer->renderItemIntoGUI(fontRenderer, mc->renderEngine, activeVariant->gridStacks[slot], sx + 1, sy + 1);

                    if (mouseX >= sx && mouseX < sx + 18 && mouseY >= sy && mouseY < sy + 18)
                        hoveredStack = activeVariant->gridStacks[slot];
                }
            }
        }

        // 2.4 Result slot item
        if (activeVariant->resultStack != nullptr)
        {
            itemRenderer->renderItemIntoGUI(fontRenderer, mc->renderEngine, activeVariant->resultStack, resultX + 3, resultY + 3);
            itemRenderer->renderItemOverlayIntoGUI(fontRenderer, mc->renderEngine, activeVariant->resultStack, resultX + 3, resultY + 3);

            if (mouseX >= resultX && mouseX < resultX + 22 && mouseY >= resultY && mouseY < resultY + 22)
                hoveredStack = activeVariant->resultStack;
        }
    }

    // 2.5 Inventory items
    for (int r = 0; r < 4; ++r)
    {
        for (int c = 0; c < 9; ++c)
        {
            const int slotIndex = (r < 3) ? (9 + r * 9 + c) : c;
            const int sx = invX + c * 18;
            const int sy = invY + r * 18 + (r == 3 ? 3 : 0);

            ItemStack *st = (inventory != nullptr && inventory->mainInventory != nullptr)
                                ? inventory->mainInventory[slotIndex]
                                : nullptr;
            if (st != nullptr && st->isValid())
            {
                itemRenderer->renderItemIntoGUI(fontRenderer, mc->renderEngine, st, sx + 1, sy + 1);
                itemRenderer->renderItemOverlayIntoGUI(fontRenderer, mc->renderEngine, st, sx + 1, sy + 1);

                if (mouseX >= sx && mouseX < sx + 18 && mouseY >= sy && mouseY < sy + 18)
                    hoveredStack = st;
            }

            // The lifted stack keeps a tint until it lands somewhere: the
            // grab is the strip's only "cursor item" and it lives in its own
            // slot until the swap, so it needs a marker to be findable.
            if (grabbedSlotIndex == slotIndex)
                drawRect(sx + 1, sy + 1, sx + 17, sy + 17, 0x5020a0ff);
        }
    }

    renderDisable(RenderCapability::RescaleNormal);
    RenderHelper::disableStandardItemLighting();
    renderPopMatrix();

    // =============================================================
    // PASS 3: Overlays, Missing Markers, Popup & Cursor (Unlit)
    // =============================================================
    renderDisable(RenderCapability::Lighting);

    // Missing ingredient exclamation marks
    if (activeVariant != nullptr)
    {
        const int rows = is2x2Mode ? 2 : 3;
        const int cols = is2x2Mode ? 2 : 3;
        for (int r = 0; r < rows; ++r)
        {
            for (int c = 0; c < cols; ++c)
            {
                const int slot = r * cols + c;
                const int sx = matrixX + c * 18;
                const int sy = matrixY + r * 18;
                if (activeVariant->gridStacks[slot] != nullptr && !m_cachedSlotHasIngredient[slot])
                {
                    fontRenderer->drawString("!", sx + 2, sy + 1, 0xffff20);
                }
            }
        }

        if (!canCraft)
            fontRenderer->drawString("!", resultX + 3, resultY + 2, 0xffff20);
    }

    // Variant dropdown popup
    if (activeGroupIdx >= 0 && activeGroupIdx < currentCat.groupCount)
    {
        const RecipeGroup &grp = currentCat.groups[activeGroupIdx];
        const int_t gx = activeSlotX;
        const int_t gy = activeSlotY;
        const int_t curVar = selectedVariant[selectedCategory][activeGroupIdx];

        if (grp.variantCount > 1)
        {
            const int_t popTop = (curVar > 0) ? (gy - 28) : (gy - 12);
            const int_t popBottom = (curVar < grp.variantCount - 1) ? (gy + 46) : (gy + 28);

            // Drop shadow
            drawRect(gx - 2, popTop + 2, gx + 22, popBottom + 4, 0x60000000);
            // Outer dark border
            drawRect(gx - 2, popTop, gx + 20, popBottom + 2, 0xff343434);
            // Inner panel background
            drawRect(gx - 1, popTop + 1, gx + 19, popBottom + 1, 0xffc0c0c0);
            // 3D bevel highlights
            drawRect(gx - 1, popTop + 1, gx + 19, popTop + 2, 0xffffffff);
            drawRect(gx - 1, popTop + 1, gx, popBottom + 1, 0xffffffff);
            drawRect(gx + 18, popTop + 1, gx + 19, popBottom + 1, 0xff606060);
            drawRect(gx - 1, popBottom, gx + 19, popBottom + 1, 0xff606060);

            // Up indicator
            fontRenderer->drawString("^", gx + 7, (curVar > 0) ? (gy - 26) : (gy - 10), curVar > 0 ? 0x202020 : 0x808080);

            // Previous variant preview
            if (curVar > 0 && grp.variants[curVar - 1].resultStack != nullptr)
            {
                drawSlotRect(gx, gy - 18);
                RenderHelper::enableGUIStandardItemLighting();
                renderPushMatrix();
                renderEnable(RenderCapability::RescaleNormal);
                itemRenderer->renderItemIntoGUI(fontRenderer, mc->renderEngine,
                                                grp.variants[curVar - 1].resultStack, gx + 1, gy - 17);
                renderDisable(RenderCapability::RescaleNormal);
                RenderHelper::disableStandardItemLighting();
                renderPopMatrix();
                renderDisable(RenderCapability::Lighting);

                if (mouseX >= gx && mouseX < gx + 18 && mouseY >= gy - 18 && mouseY < gy)
                    hoveredStack = grp.variants[curVar - 1].resultStack;
            }

            // Redraw active center slot and item inside popup
            drawSlotRect(gx, gy);
            if (grp.variants[curVar].resultStack != nullptr)
            {
                RenderHelper::enableGUIStandardItemLighting();
                renderPushMatrix();
                renderEnable(RenderCapability::RescaleNormal);
                itemRenderer->renderItemIntoGUI(fontRenderer, mc->renderEngine,
                                                grp.variants[curVar].resultStack, gx + 1, gy + 1);
                renderDisable(RenderCapability::RescaleNormal);
                RenderHelper::disableStandardItemLighting();
                renderPopMatrix();
                renderDisable(RenderCapability::Lighting);
            }

            // Next variant preview
            if (curVar < grp.variantCount - 1 && grp.variants[curVar + 1].resultStack != nullptr)
            {
                drawSlotRect(gx, gy + 18);
                RenderHelper::enableGUIStandardItemLighting();
                renderPushMatrix();
                renderEnable(RenderCapability::RescaleNormal);
                itemRenderer->renderItemIntoGUI(fontRenderer, mc->renderEngine,
                                                grp.variants[curVar + 1].resultStack, gx + 1, gy + 19);
                renderDisable(RenderCapability::RescaleNormal);
                RenderHelper::disableStandardItemLighting();
                renderPopMatrix();
                renderDisable(RenderCapability::Lighting);

                if (mouseX >= gx && mouseX < gx + 18 && mouseY >= gy + 18 && mouseY < gy + 36)
                    hoveredStack = grp.variants[curVar + 1].resultStack;
            }

            // Down indicator
            fontRenderer->drawString("v", gx + 7, (curVar < grp.variantCount - 1) ? (gy + 37) : (gy + 19), curVar < grp.variantCount - 1 ? 0x202020 : 0x808080);
        }

        // Selection cursor centered on active recipe carousel slot, and on the
        // strip slot the pad cursor is on while that zone is active (same cursor,
        // one screen, whichever zone owns the D-pad).
        if (invZoneActive)
        {
            const int_t stripCursorY = invY + invCursorRow * 18 + (invCursorRow == 3 ? 3 : 0);
            legacyDrawSelectionCursorCentered(mc, invX + invCursorCol * 18 + 9, stripCursorY + 9, 20, zLevel + 64.0f);
        }
        else
        {
            legacyDrawSelectionCursorCentered(mc, gx + 9, gy + 9, 20, zLevel + 64.0f);
        }
    }

    // Tooltip display
    if (hoveredStack != nullptr)
        drawTooltip(hoveredStack, mouseX, mouseY);

    // Bottom Action Hints (static strings to avoid runtime heap allocation).
    // Every platform declares its arrays at function scope and draws exactly
    // once inside its own branch. An earlier merge left a second, shared
    // draw after this block: it double-drew the row on the consoles, and on
    // PS2 it referenced arrays that only existed inside the if/else blocks
    // -- out of scope there, so it broke the PS2 build outright.
#if PLATFORM_PS2
    static const std::string buttons2x2[] = {"L1/R1", "D-Pad", "Cross", "Triangle", "Circle"};
    static const std::string actions2x2[] = {uiText("Category"), uiText("Navigate"), uiText("Craft/Move"), uiText("Inventory"), uiText("Back")};
    static const std::string buttons3x3[] = {"L1/R1", "D-Pad", "Cross", "Circle"};
    static const std::string actions3x3[] = {uiText("Category"), uiText("Navigate"), uiText("Craft/Move"), uiText("Back")};
    if (is2x2Mode)
        drawControlHintRow(mc, width, legacyHintRowY(height), buttons2x2, actions2x2, 5);
    else
        drawControlHintRow(mc, width, legacyHintRowY(height), buttons3x3, actions3x3, 4);
#elif PLATFORM_3DS || PLATFORM_WII
    static const std::string buttons[] = {"L/R", "D-Pad", "A", "B"};
    static const std::string actions[] = {uiText("Category"), uiText("Navigate"), uiText("Craft/Move"), uiText("Back")};
    drawControlHintRow(mc, width, legacyHintRowY(height), buttons, actions, 4);
#else
    static const std::string buttons[] = {"Q/E", "Arrows", "Enter", "Esc"};
    static const std::string actions[] = {uiText("Category"), uiText("Navigate"), uiText("Craft/Move"), uiText("Back")};
    drawControlHintRow(mc, width, legacyHintRowY(height), buttons, actions, 4);
#endif
}


// ---------------------------------------------------------------------------
// Legacy Console Edition inventory crafting screen (2x2).
//
// Laid out on the supplied art, /legacy/crafting/inventorycrafting.png (578x482).
// Every coordinate below is a pixel of that image; kArt converts them to GUI units
// (the panel is kPanelW units wide). Pak files (all optional, a flat fallback is
// drawn without them), next to the villager ones this screen also reuses:
//   /legacy/crafting/inventorycrafting.png   panel with six empty tabs
//   /legacy/crafting/craftingtab.png         selected tab (152x120)
//   /legacy/crafting/craftingtabedge.png     selected tab when it is the first one (152x117); mirrored for the last tab
//   /legacy/crafting/category.png            variant list beside the selected recipe (108x315)
//   /legacy/crafting/structures.png toolsandweapons.png food.png mechanisms.png
//                     transport.png decoration.png     tab icons
//   /legacy/villager/select.png, missing.png         selection frame, red "!" tile
// The inventory is view-only here, like the villager screen.
// ---------------------------------------------------------------------------
namespace
{
// One art file per mode; both are scaled by the same factor so the slots match.
constexpr float kUnitsPerArt = 232.0f / 578.0f;
constexpr int_t kPanelH = 193;           // 482 art px

struct PanelLayout
{
    float artW;          // 578 (2x2) / 673 (3x3); the art is 482 tall
    int_t tabs;
    int_t rowSlots;
    float rowX0;         // centre of the first recipe slot
    int_t gridN;         // 2 or 3 cells per side
    float gridX[3];
    float gridY[3];
    float resultX;
    float resultY;
    float invX0;
    float leftTitleX;
    float centerX;
    int_t panelW;
};
const PanelLayout kLayout2x2 = {578.0f, 6, 10, 52.0f, 2, {51.5f, 98.5f, 0.0f}, {361.0f, 408.5f, 0.0f},
                                209.0f, 383.5f, 287.5f, 137.5f, 289.0f, 232};
const PanelLayout kLayout3x3 = {673.0f, 7, 12, 47.5f, 3, {43.0f, 88.0f, 133.0f}, {348.0f, 393.0f, 438.0f},
                                254.5f, 393.0f, 357.0f, 158.0f, 336.5f, 270};
inline const PanelLayout &layoutFor(bool is2x2) { return is2x2 ? kLayout2x2 : kLayout3x3; }

constexpr float kTabPitch = 95.83f;      // tab i starts at x = 95.83 * i
constexpr float kTabW = 99.0f;
constexpr float kTabH = 78.0f;
constexpr float kTabEdgeH = 76.0f;
constexpr float kTabIconX = 49.0f;       // icon centre inside a tab
constexpr float kTabIconY = 36.5f;       // unselected; the selected tab is raised by 2.6
constexpr float kTitleY = 102.0f;        // category title centre line
constexpr float kRowPitch = 52.78f;
constexpr float kRowY = 167.0f;
constexpr float kRowCell = 47.0f;
constexpr float kListMidX = 35.0f;       // category.png (72x209): centre of its middle cell
constexpr float kListMidY = 104.0f;
constexpr float kListW = 72.0f;
constexpr float kListH = 209.0f;
constexpr float kListPitch = 53.5f;
constexpr float kLeftTitleY = 305.0f;
constexpr float kGridCell3 = 41.0f;
constexpr float kGridCell2 = 42.0f;
constexpr float kResultCell = 62.0f;
constexpr float kInvPitch = 31.3f;
constexpr float kInvRowY[4] = {341.5f, 373.5f, 404.5f, 445.5f};
constexpr float kSelectArt = 65.0f;

struct IconArt { int_t w; int_t h; };
constexpr IconArt kTabIconArt[7] = {{39, 46}, {38, 35}, {38, 31}, {33, 35}, {33, 37}, {40, 42}, {32, 39}};

LegacyUiTexture &texPanel(bool is2x2)
{
    static LegacyUiTexture a("/legacy/crafting/inventorycrafting.png");
    static LegacyUiTexture b("/legacy/crafting/craftingtablecrafting.png");
    return is2x2 ? a : b;
}
LegacyUiTexture &texTab()      { static LegacyUiTexture t("/legacy/crafting/craftingtab.png"); return t; }
// Same as legacyDrawUiTexture but mirrored left-to-right (U swapped).
void drawUiTextureFlippedX(int_t texture, int_t x, int_t y, int_t width, int_t height, float_t zLevel)
{
    if (texture < 0 || width <= 0 || height <= 0)
        return;
    renderDisable(RenderCapability::DepthTest);
    renderEnable(RenderCapability::Texture2D);
    renderBindTexture(texture);
    renderColor4f(1.0f, 1.0f, 1.0f, 1.0f);
    renderEnable(RenderCapability::Blend);
    renderBlendFunc(RenderBlendFactor::SrcAlpha, RenderBlendFactor::OneMinusSrcAlpha);
    Tessellator *tess = &Tessellator::instance;
    tess->startDrawingQuads();
    tess->setColorOpaque_I(0xffffff);
    tess->addVertexWithUV(x, y + height, zLevel, 1.0, 1.0);
    tess->addVertexWithUV(x + width, y + height, zLevel, 0.0, 1.0);
    tess->addVertexWithUV(x + width, y, zLevel, 0.0, 0.0);
    tess->addVertexWithUV(x, y, zLevel, 1.0, 0.0);
    tess->draw();
    renderDisable(RenderCapability::Blend);
}

LegacyUiTexture &texTabEdge()  { static LegacyUiTexture t("/legacy/crafting/craftingtabedge.png"); return t; }
LegacyUiTexture &texCategory() { static LegacyUiTexture t("/legacy/crafting/category.png"); return t; }
LegacyUiTexture &texSelect()   { static LegacyUiTexture t("/legacy/villager/select.png"); return t; }
LegacyUiTexture &texMissing()  { static LegacyUiTexture t("/legacy/villager/missing.png"); return t; }
LegacyUiTexture &texTabIcon(int t)
{
    static LegacyUiTexture a("/legacy/crafting/structures.png");
    static LegacyUiTexture b("/legacy/crafting/toolsandweapons.png");
    static LegacyUiTexture c("/legacy/crafting/food.png");
    static LegacyUiTexture d("/legacy/crafting/mechanisms.png");
    static LegacyUiTexture e("/legacy/crafting/transport.png");
    static LegacyUiTexture f("/legacy/crafting/decoration.png");
    static LegacyUiTexture g("/legacy/crafting/armor.png");
    switch (t)
    {
    case 0: return a;
    case 1: return b;
    case 2: return c;
    case 3: return d;
    case 4: return e;
    case 5: return f;
    default: return g;
    }
}
} // namespace

void LegacyCraftingScreen::drawInventoryCrafting(int_t mouseX, int_t mouseY)
{
    (void)mouseX;
    (void)mouseY;
    const PanelLayout &L = layoutFor(is2x2Mode);
    xSize = L.panelW;
    ySize = kPanelH;
    guiLeft = (width - xSize) / 2;
    guiTop = (height - ySize) / 2;

    const float k = kUnitsPerArt;
    auto ax = [&](float a) -> int_t { return guiLeft + static_cast<int_t>(std::lround(a * k)); };
    auto ay = [&](float a) -> int_t { return guiTop + static_cast<int_t>(std::lround(a * k)); };
    auto cx = [&](float a) -> float { return static_cast<float>(guiLeft) + a * k; };
    auto cy = [&](float a) -> float { return static_cast<float>(guiTop) + a * k; };
    auto len = [&](float a) -> int_t { return std::max<int_t>(1, static_cast<int_t>(std::lround(a * k))); };

    if (selectedCategory < 0 || selectedCategory >= L.tabs)
        selectedCategory = 0;
    if (selectedVisibleTab < 0 || selectedVisibleTab >= visibleCategoryCount)
        selectedVisibleTab = 0;
    const int_t tab = selectedCategory;
    const int_t groupCount = modeGroupCount(is2x2Mode, tab);
    const int_t curGroup = selectedGroup[tab];
    const int_t scroll = scrollOffset[tab];
    const RecipeGroup *curGrp = modeGroup(is2x2Mode, tab, curGroup);
    const int_t curVar = curGrp != nullptr ? selectedVariant[tab][curGroup] : 0;
    const RecipeVariant *active = activeRecipe();
    const bool canCraft = m_cachedCanCraft;
    const bool showList = curGrp != nullptr && curGrp->variantCount > 1;
    const int_t selSlot = curGrp != nullptr ? curGroup - scroll : -1; // slot index in the row

    RenderEngine *engine = mc->renderEngine;
    renderColor4f(1.0f, 1.0f, 1.0f, 1.0f);
    renderDisable(RenderCapability::Lighting);

    // ---- pass 1: art -------------------------------------------------------
    {
        static int s_panelRecoveryCooldown = 0;
        if (s_panelRecoveryCooldown > 0)
            --s_panelRecoveryCooldown;
        int_t panel = texPanel(is2x2Mode).resolve(engine);
        if (panel < 0 && s_panelRecoveryCooldown == 0)
        {
            // Self-heal once if something loaded after initGui still left the
            // panel without a VRAM slot: drop transient caches and retry.
            s_panelRecoveryCooldown = 120;
            legacyReleaseScreenHeadroom(engine);
            panel = texPanel(is2x2Mode).resolve(engine);
        }
        if (panel >= 0)
            legacyDrawUiTexture(panel, guiLeft, guiTop, xSize, ySize, zLevel);
        else
            drawRect(guiLeft, guiTop + len(110.0f), guiLeft + xSize, guiTop + ySize, 0xffc5c5c5);
    }

    // selected tab (the first tab has its own edge piece)
    {
        const bool first = (tab == 0);
        const bool last = (tab == L.tabs - 1);
        const bool edge = first || last;
        const int_t tex = (edge ? texTabEdge() : texTab()).resolve(engine);
        const float artH = edge ? kTabEdgeH : kTabH;
        const int_t x0 = ax(kTabPitch * tab);
        const int_t x1 = ax(kTabPitch * tab + kTabW);
        const int_t y0 = ay(0.0f);
        const int_t y1 = ay(artH);
        if (tex >= 0 && last && !first)
            drawUiTextureFlippedX(tex, x0, y0, x1 - x0, y1 - y0, zLevel + 1.0f);
        else if (tex >= 0)
            legacyDrawUiTexture(tex, x0, y0, x1 - x0, y1 - y0, zLevel + 1.0f);
        else
            drawRect(x0, y0, x1, y1, 0xffc5c5c5);
    }
    // tab icons
    for (int t = 0; t < L.tabs; ++t)
    {
        const int_t tex = texTabIcon(t).resolve(engine);
        if (tex < 0)
            continue;
        const int_t w = len(static_cast<float>(kTabIconArt[t].w));
        const int_t h = len(static_cast<float>(kTabIconArt[t].h));
        const float iconY = kTabIconY - (t == tab ? 2.6f : 0.0f);
        legacyDrawUiTexture(tex, static_cast<int_t>(std::lround(cx(kTabPitch * t + kTabIconX))) - w / 2,
                            static_cast<int_t>(std::lround(cy(iconY))) - h / 2, w, h, zLevel + 2.0f);
    }

    // category title
    {
        const char *tabName = (is2x2Mode ? s_tabs2x2[tab] : s_tabs3x3[tab]).name;
        const char *name = tabName != nullptr ? tabName : "";
        const std::string title = uiText(name);
        fontRenderer->drawString(title, static_cast<int_t>(std::lround(cx(L.centerX))) - fontRenderer->getStringWidth(title) / 2,
                                 static_cast<int_t>(std::lround(cy(kTitleY))) - 4, 0x404040);
    }

    // variant list beside the selected recipe
    if (showList && selSlot >= 0 && selSlot < L.rowSlots)
    {
        const float slotCx = L.rowX0 + kRowPitch * selSlot;
        const int_t tex = texCategory().resolve(engine);
        const int_t x0 = ax(slotCx - kListMidX);
        const int_t y0 = ay(kRowY - kListMidY);
        const int_t x1 = ax(slotCx - kListMidX + kListW);
        const int_t y1 = ay(kRowY - kListMidY + kListH);
        if (tex >= 0)
            legacyDrawUiTexture(tex, x0, y0, x1 - x0, y1 - y0, zLevel + 1.0f);
        else
            drawRect(x0, y0, x1, y1, 0xff8b8b8b);
    }

    // missing-ingredient tiles (under the items)
    if (active != nullptr)
    {
        const int_t tex = texMissing().resolve(engine);
        auto tile = [&](float ccx, float ccy, float cell)
        {
            const int_t s = len(cell);
            const int_t x = static_cast<int_t>(std::lround(cx(ccx))) - s / 2;
            const int_t y = static_cast<int_t>(std::lround(cy(ccy))) - s / 2;
            if (tex >= 0)
                legacyDrawUiTexture(tex, x, y, s, s, zLevel + 1.0f);
            else
                drawRect(x, y, x + s, y + s, 0xffcc3333);
        };
        const float gridCell = is2x2Mode ? kGridCell2 : kGridCell3;
        for (int r = 0; r < L.gridN; ++r)
        {
            for (int c = 0; c < L.gridN; ++c)
            {
                if (c >= active->gridWidth || r >= active->gridHeight)
                    continue;
                const int idx = r * active->gridWidth + c;
                if (active->gridStacks[idx] != nullptr && !m_cachedSlotHasIngredient[idx])
                    tile(L.gridX[c], L.gridY[r], gridCell);
            }
        }
        if (!canCraft)
            tile(L.resultX, L.resultY, kResultCell);
    }

    // selection frame on the selected recipe
    if (curGrp != nullptr && selSlot >= 0 && selSlot < L.rowSlots)
    {
        const int_t tex = texSelect().resolve(engine);
        const int_t s = len(kSelectArt);
        const int_t x = static_cast<int_t>(std::lround(cx(L.rowX0 + kRowPitch * selSlot))) - s / 2;
        const int_t y = static_cast<int_t>(std::lround(cy(kRowY))) - s / 2;
        if (tex >= 0)
            legacyDrawUiTexture(tex, x, y, s, s, zLevel + 3.0f);
        else
            drawRect(x, y, x + s, y + s, 0x88ffffff);
    }

    // recipe name above the grid
    if (active != nullptr && active->name != nullptr)
    {
        std::string name = uiText(active->name);
        const int_t maxW = len(is2x2Mode ? 230.0f : 280.0f);
        while (name.size() > 3 && fontRenderer->getStringWidth(name) > maxW)
            name.pop_back();
        fontRenderer->drawString(name, static_cast<int_t>(std::lround(cx(L.leftTitleX))) - fontRenderer->getStringWidth(name) / 2,
                                 static_cast<int_t>(std::lround(cy(kLeftTitleY))) - 4, 0x404040);
    }

    // ---- pass 2: items (lighting on) ---------------------------------------
    RenderHelper::enableGUIStandardItemLighting();
    renderPushMatrix();
    renderColor4f(1.0f, 1.0f, 1.0f, 1.0f);
    renderEnable(RenderCapability::RescaleNormal);
    OpenGlHelper::setLightmapTextureCoords(OpenGlHelper::lightmapTexUnit, 240.0f, 240.0f);

    auto drawItem = [&](ItemStack *stack, float ccx, float ccy, float scale, bool overlay)
    {
        if (stack == nullptr)
            return;
        renderPushMatrix();
        renderTranslate(ccx, ccy, 0.0f);
        renderScale(scale, scale, 1.0f);
        renderTranslate(-8.0f, -8.0f, 0.0f);
        itemRenderer->renderItemIntoGUI(fontRenderer, engine, stack, 0, 0);
        if (overlay)
            itemRenderer->renderItemOverlayIntoGUI(fontRenderer, engine, stack, 0, 0);
        renderPopMatrix();
    };
    // Icons fill about 85% of a slot, like the console art; the panel is small, so
    // the inventory icons come out well under 16 px.
    const float rowScale = kRowCell * k * 0.85f / 16.0f;
    const float gridScale = (is2x2Mode ? kGridCell2 : kGridCell3) * k * 0.85f / 16.0f;
    const float resultScale = kResultCell * k * 0.85f / 16.0f;
    const float invScale = 28.0f * k * 0.9f / 16.0f;

    // recipe row
    for (int i = 0; i < L.rowSlots; ++i)
    {
        const int_t g = scroll + i;
        if (g >= groupCount)
            break;
        if (showList && i == selSlot)
            continue; // the list's middle cell shows it
        const RecipeGroup *grp = modeGroup(is2x2Mode, tab, g);
        if (grp == nullptr)
            continue;
        const int_t v = selectedVariant[tab][g];
        if (v >= 0 && v < grp->variantCount)
            drawItem(grp->variants[v].resultStack, cx(L.rowX0 + kRowPitch * i), cy(kRowY), rowScale, false);
    }
    // variant list: previous / selected / next
    if (showList && selSlot >= 0 && selSlot < L.rowSlots)
    {
        for (int d = -1; d <= 1; ++d)
        {
            const int_t v = (curVar + d + curGrp->variantCount) % curGrp->variantCount;
            drawItem(curGrp->variants[v].resultStack, cx(L.rowX0 + kRowPitch * selSlot), cy(kRowY + kListPitch * d), rowScale, false);
        }
    }
    // ingredients and result
    if (active != nullptr)
    {
        for (int r = 0; r < L.gridN; ++r)
        {
            for (int c = 0; c < L.gridN; ++c)
            {
                if (c >= active->gridWidth || r >= active->gridHeight)
                    continue;
                drawItem(active->gridStacks[r * active->gridWidth + c], cx(L.gridX[c]), cy(L.gridY[r]), gridScale, false);
            }
        }
        drawItem(active->resultStack, cx(L.resultX), cy(L.resultY), resultScale, true);
    }
    // inventory (view only)
    if (inventory != nullptr && inventory->mainInventory != nullptr)
    {
        for (int r = 0; r < 4; ++r)
        {
            for (int c = 0; c < 9; ++c)
            {
                const int slotIndex = (r < 3) ? (9 + r * 9 + c) : c;
                ItemStack *st = inventory->mainInventory[slotIndex];
                if (st != nullptr && st->isValid())
                    drawItem(st, cx(L.invX0 + kInvPitch * c), cy(kInvRowY[r]), invScale, true);
            }
        }
    }

    renderDisable(RenderCapability::RescaleNormal);
    RenderHelper::disableStandardItemLighting();
    renderPopMatrix();

    // ---- pass 3: recipes you cannot make yet look washed out ----------------
    renderDisable(RenderCapability::Lighting);
    // Block icons are drawn with depth writes, so the wash must ignore the depth test
    // or it only covers flat items.
    renderDisable(RenderCapability::DepthTest);
    auto wash = [&](float ccx, float ccy, float itemUnits)
    {
        const int_t half = static_cast<int_t>(std::lround(itemUnits * 0.5f));
        const int_t x = static_cast<int_t>(std::lround(ccx));
        const int_t y = static_cast<int_t>(std::lround(ccy));
        drawRect(x - half, y - half, x + half, y + half, 0x988b8b8b);
    };
    auto craftable = [&](const RecipeGroup *grp, int_t v) -> bool
    {
        return grp != nullptr && v >= 0 && v < grp->variantCount && canCraftVariant(grp->variants[v], inventory, is2x2Mode);
    };
    for (int i = 0; i < L.rowSlots; ++i)
    {
        const int_t g = scroll + i;
        if (g >= groupCount)
            break;
        if (showList && i == selSlot)
            continue;
        const RecipeGroup *grp = modeGroup(is2x2Mode, tab, g);
        const int_t v = grp != nullptr ? selectedVariant[tab][g] : 0;
        if (grp != nullptr && v >= 0 && v < grp->variantCount && grp->variants[v].resultStack != nullptr && !craftable(grp, v))
            wash(cx(L.rowX0 + kRowPitch * i), cy(kRowY), 16.0f * rowScale);
    }
    if (showList && selSlot >= 0 && selSlot < L.rowSlots)
    {
        for (int d = -1; d <= 1; ++d)
        {
            const int_t v = (curVar + d + curGrp->variantCount) % curGrp->variantCount;
            if (curGrp->variants[v].resultStack == nullptr)
                continue;
            if (!craftable(curGrp, v))
                wash(cx(L.rowX0 + kRowPitch * selSlot), cy(kRowY + kListPitch * d), 16.0f * rowScale);
        }
    }

    renderEnable(RenderCapability::DepthTest);

    // ---- hints -------------------------------------------------------------
#if PLATFORM_PS2
    if (is2x2Mode)
    {
        const std::string buttons[] = {"L1/R1", "D-Pad", "Cross", "Triangle", "Circle"};
        const std::string actions[] = {uiText("Category"), uiText("Navigate"), uiText("Create"), uiText("Inventory"), uiText("Back")};
        drawControlHintRow(mc, width, legacyHintRowY(height), buttons, actions, 5);
    }
    else
    {
        const std::string buttons[] = {"L1/R1", "D-Pad", "Cross", "Circle"};
        const std::string actions[] = {uiText("Category"), uiText("Navigate"), uiText("Create"), uiText("Back")};
        drawControlHintRow(mc, width, legacyHintRowY(height), buttons, actions, 4);
    }
#else
    // Y (Show Description) is drawn like the console but does nothing yet: no item
    // has a description written.
    if (canCraft)
    {
        const std::string buttons[] = {"A", "B", "Y", "L/R"};
        const std::string actions[] = {uiText("Create"), uiText("Exit"), uiText("Show Description"), uiText("Change Group")};
        drawControlHintRow(mc, width, legacyHintRowY(height), buttons, actions, 4);
    }
    else
    {
        const std::string buttons[] = {"B", "Y", "L/R"};
        const std::string actions[] = {uiText("Exit"), uiText("Show Description"), uiText("Change Group")};
        drawControlHintRow(mc, width, legacyHintRowY(height), buttons, actions, 3);
    }
#endif
    renderColor4f(1.0f, 1.0f, 1.0f, 1.0f);
}

void LegacyCraftingScreen::clickInventoryCrafting(int_t mouseX, int_t mouseY)
{
    const PanelLayout &L = layoutFor(is2x2Mode);
    const float k = kUnitsPerArt;
    const float ax = (static_cast<float>(mouseX) - static_cast<float>(guiLeft)) / k;
    const float ay = (static_cast<float>(mouseY) - static_cast<float>(guiTop)) / k;

    // tabs
    if (ay >= 3.0f && ay < 70.0f && ax >= 0.0f && ax < kTabPitch * static_cast<float>(L.tabs))
    {
        const int t = std::min(L.tabs - 1, static_cast<int>(ax / kTabPitch));
        if (t != selectedCategory)
        {
            selectedVisibleTab = t;
            selectedCategory = t;
            ensureSelectionVisible();
            updateCraftingState();
            if (mc != nullptr && mc->sndManager != nullptr)
                mc->sndManager->playSoundFX("random.focus", 1.0f, 1.0f);
        }
        return;
    }

    // recipe row
    const int_t tab = selectedCategory;
    if (tab >= 0 && tab < L.tabs && std::fabs(ay - kRowY) <= kRowCell * 0.5f)
    {
        for (int i = 0; i < L.rowSlots; ++i)
        {
            const int_t g = scrollOffset[tab] + i;
            if (g >= modeGroupCount(is2x2Mode, tab))
                break;
            if (std::fabs(ax - (L.rowX0 + kRowPitch * i)) <= kRowCell * 0.5f)
            {
                selectedGroup[tab] = g;
                ensureSelectionVisible();
                updateCraftingState();
                if (mc != nullptr && mc->sndManager != nullptr)
                    mc->sndManager->playSoundFX("random.focus", 1.0f, 1.0f);
                return;
            }
        }
    }

    // result slot crafts
    if (std::fabs(ax - L.resultX) <= kResultCell * 0.5f && std::fabs(ay - L.resultY) <= kResultCell * 0.5f)
        craftCurrentRecipe();
    // the inventory is view-only on this screen
}

void LegacyCraftingScreen::updateScreen()
{
    GuiScreen::updateScreen();
}

void LegacyCraftingScreen::stepHoldRepeat(unsigned int heldNavBits, unsigned int pressedNavBits,
                                          unsigned int heldTabBits, unsigned int pressedTabBits)
{
    constexpr int kRepeatDelayMs = 250;
    constexpr int kNavRepeatIntervalMs = 90;
    constexpr int kTabRepeatIntervalMs = 150;

    const int now = consoleInputNowMs();

    const unsigned int activeNav =
        heldNavBits & (PLATFORM_TEXT_LEFT | PLATFORM_TEXT_RIGHT | PLATFORM_TEXT_UP | PLATFORM_TEXT_DOWN);
    if ((pressedNavBits & activeNav) != 0)
    {
        navRepeatMs = now + kRepeatDelayMs;
    }
    else if (activeNav != 0 && now >= navRepeatMs)
    {
        int dirX = 0;
        int dirY = 0;
        if (activeNav & PLATFORM_TEXT_LEFT)       dirX = -1;
        else if (activeNav & PLATFORM_TEXT_RIGHT) dirX = 1;
        else if (activeNav & PLATFORM_TEXT_UP)    dirY = 1;
        else if (activeNav & PLATFORM_TEXT_DOWN)  dirY = -1;
        navRepeatMs = now + kNavRepeatIntervalMs;
        if (dirX != 0 || dirY != 0)
            handleNavigation(dirX, dirY);
    }

    const unsigned int activeTabs = heldTabBits & (PLATFORM_TEXT_PREV_PAGE | PLATFORM_TEXT_NEXT_PAGE);
    if ((pressedTabBits & activeTabs) != 0)
    {
        tabRepeatMs = now + kRepeatDelayMs;
    }
    else if (activeTabs != 0 && now >= tabRepeatMs)
    {
        tabRepeatMs = now + kTabRepeatIntervalMs;
        if (activeTabs & PLATFORM_TEXT_PREV_PAGE)
            changeCategory(-1);
        else if (activeTabs & PLATFORM_TEXT_NEXT_PAGE)
            changeCategory(1);
    }
}

void LegacyCraftingScreen::handleSpecializedMenuInput()
{
    // The specialized hook can be called on a screen that was replaced earlier
    // in the same frame's queue drain; a stale recipe click then would craft
    // into the wrong window.
    if (mc != nullptr && mc->currentScreen != this)
        return;

    if (inventory != nullptr)
    {
        if (inventory->inventoryChanged || m_craftingStateDirty)
        {
            inventory->inventoryChanged = false;
            updateCraftingState();
        }
        else
        {
            uint32_t h = computeInventoryHash();
            if (h != m_cachedInventoryHash)
            {
                updateCraftingState();
            }
        }
    }
    else if (m_craftingStateDirty)
    {
        updateCraftingState();
    }

#if PLATFORM_PS2
    const int padPort = getOwnerPlayerIndex();
    const Ps2PadSnapshot &ps2Pad = ps2PadGetSnapshot(padPort);
    // Drain the cross-frame edge latch instead of reading ps2Pad.pressed:
    // pad polling runs per render frame while runTick() runs at 20 Hz, so raw
    // pressed edges between ticks were silently discarded before this ran.
    unsigned short pressed = ps2PadConsumePressed(padPort);
    if (ps2Pad.connected || pressed != 0)
    {
        if (ps2ActionReleaseLatch)
        {
            pressed &= ~PS2_PAD_CROSS;
            if ((ps2Pad.held & PS2_PAD_CROSS) == 0)
                ps2ActionReleaseLatch = false;
        }

        const bool prevTabPressed = (pressed & (PS2_PAD_L1 | PS2_PAD_L2)) != 0;
        const bool nextTabPressed = (pressed & (PS2_PAD_R1 | PS2_PAD_R2)) != 0;
        if (prevTabPressed) changeCategory(-1);
        if (nextTabPressed) changeCategory(1);
        if (pressed & PS2_PAD_LEFT)  handleNavigation(-1, 0);
        if (pressed & PS2_PAD_RIGHT) handleNavigation(1, 0);
        if (pressed & PS2_PAD_UP)    handleNavigation(0, 1);
        if (pressed & PS2_PAD_DOWN)  handleNavigation(0, -1);

        const unsigned int ps2HeldNav =
            ((ps2Pad.held & PS2_PAD_LEFT) ? PLATFORM_TEXT_LEFT : 0u) |
            ((ps2Pad.held & PS2_PAD_RIGHT) ? PLATFORM_TEXT_RIGHT : 0u) |
            ((ps2Pad.held & PS2_PAD_UP) ? PLATFORM_TEXT_UP : 0u) |
            ((ps2Pad.held & PS2_PAD_DOWN) ? PLATFORM_TEXT_DOWN : 0u);
        const unsigned int ps2PressedNav =
            ((pressed & PS2_PAD_LEFT) ? PLATFORM_TEXT_LEFT : 0u) |
            ((pressed & PS2_PAD_RIGHT) ? PLATFORM_TEXT_RIGHT : 0u) |
            ((pressed & PS2_PAD_UP) ? PLATFORM_TEXT_UP : 0u) |
            ((pressed & PS2_PAD_DOWN) ? PLATFORM_TEXT_DOWN : 0u);
        const unsigned int ps2HeldTab =
            ((ps2Pad.held & (PS2_PAD_L1 | PS2_PAD_L2)) ? PLATFORM_TEXT_PREV_PAGE : 0u) |
            ((ps2Pad.held & (PS2_PAD_R1 | PS2_PAD_R2)) ? PLATFORM_TEXT_NEXT_PAGE : 0u);
        const unsigned int ps2PressedTab =
            (prevTabPressed ? PLATFORM_TEXT_PREV_PAGE : 0u) |
            (nextTabPressed ? PLATFORM_TEXT_NEXT_PAGE : 0u);
        stepHoldRepeat(ps2HeldNav, ps2PressedNav, ps2HeldTab, ps2PressedTab);

        // In the strip zone the action button moves items; on the recipes it
        // crafts.
        if (pressed & PS2_PAD_TRIANGLE)
        {
            if (is2x2Mode)
            {
                EntityPlayer *p = entityPlayer ? entityPlayer : (mc ? static_cast<EntityPlayer*>(mc->thePlayer) : nullptr);
                if (p != nullptr)
                {
                    if (mc->isSplitScreenActive())
                        mc->displayPlayerScreen(getOwnerPlayerIndex(), new GuiInventory(p));
                    else
                        mc->displayGuiScreen(new GuiInventory(p));
                    return;
                }
            }
        }

        if (pressed & PS2_PAD_CROSS)
        {
            if (invZoneActive)
                clickStripSlot(stripSlotIndex(static_cast<int>(invCursorRow), static_cast<int>(invCursorCol)));
            else
                craftCurrentRecipe();
        }

        if (pressed & (PS2_PAD_CIRCLE | PS2_PAD_SQUARE))
        {
            if (mc != nullptr && mc->sndManager != nullptr)
                mc->sndManager->playSoundFX("random.back", 1.0f, 1.0f);
            if (mc != nullptr && mc->isSplitScreenActive())
                mc->closePlayerScreen(getOwnerPlayerIndex());
            else
                legacyCloseScreen();
            return;
        }

        // Hold-to-repeat crafting: recipes only -- a held button must not
        // rattle off swaps in the strip zone.
        if (!ps2ActionReleaseLatch && (ps2Pad.held & PS2_PAD_CROSS) != 0 && !invZoneActive)
        {
            ++craftHoldTicks;
            if (craftHoldTicks >= 10 && (craftHoldTicks % 3 == 0))
                craftCurrentRecipe();
        }
        else
        {
            craftHoldTicks = 0;
        }
        return;
    }
#endif

    const PlatformTextInputSnapshot pad = platformTextInputSnapshot(platformMenuPad());
    if (pad.connected)
    {
#if PLATFORM_PC
        // On desktop, InputBackend_PC already emits synthetic keyboard events
        // (Arrows, PgUp/PgDn, Enter, Esc) handled by keyTyped(), so only read
        // buttons here that have no keyboard mirror (Y -> open inventory in 2x2).
        if ((pad.pressed & PLATFORM_TEXT_SHIFT) != 0 && is2x2Mode)
        {
            EntityPlayer *p = entityPlayer ? entityPlayer : (mc ? static_cast<EntityPlayer*>(mc->thePlayer) : nullptr);
            if (p != nullptr)
            {
                if (mc->isSplitScreenActive())
                    mc->displayPlayerScreen(getOwnerPlayerIndex(), new GuiInventory(p));
                else
                    mc->displayGuiScreen(new GuiInventory(p));
                return;
            }
        }
#else
        if (pad.pressed & PLATFORM_TEXT_PREV_PAGE) changeCategory(-1);
        if (pad.pressed & PLATFORM_TEXT_NEXT_PAGE) changeCategory(1);
        if (pad.pressed & PLATFORM_TEXT_LEFT)  handleNavigation(-1, 0);
        if (pad.pressed & PLATFORM_TEXT_RIGHT) handleNavigation(1, 0);
        if (pad.pressed & PLATFORM_TEXT_UP)    handleNavigation(0, 1);
        if (pad.pressed & PLATFORM_TEXT_DOWN)  handleNavigation(0, -1);
        stepHoldRepeat(pad.held, pad.pressed, pad.held, pad.pressed);
        // Category tabs ride the same shoulders the virtual keyboard uses as
        // SPACE/SHIFT (3DS L/R, GC-pad X/Z, Wiimote MINUS/2) -- the same
        // role PS2's L1/R1 play above. Before this the tabs had no button on
        // any pad in the generic branch.
        if (pad.pressed & PLATFORM_TEXT_SPACE) changeCategory(-1);
        if (pad.pressed & PLATFORM_TEXT_SHIFT) changeCategory(1);
        // Strip zone: the action button grabs/swaps a stack; recipes: it crafts.
        if (pad.pressed & PLATFORM_TEXT_TYPE)
        {
            if (invZoneActive)
                clickStripSlot(stripSlotIndex(static_cast<int>(invCursorRow), static_cast<int>(invCursorCol)));
            else
                craftCurrentRecipe();
        }

#if PLATFORM_WII
        // B only: the pad's CLOSE bit is the secondary-click button now.
        const bool closePressed = (pad.pressed & PLATFORM_TEXT_BACK) != 0;
#else
        const bool closePressed = (pad.pressed & PLATFORM_TEXT_CLOSE) != 0;
#endif
        if (closePressed)
        {
            if (mc != nullptr && mc->sndManager != nullptr)
                mc->sndManager->playSoundFX("random.back", 1.0f, 1.0f);
            if (mc != nullptr && mc->isSplitScreenActive())
                mc->closePlayerScreen(getOwnerPlayerIndex());
            else
                legacyCloseScreen();
            return;
        }

        if (pad.held & PLATFORM_TEXT_TYPE && !invZoneActive)
        {
            ++craftHoldTicks;
            if (craftHoldTicks >= 10 && (craftHoldTicks % 3 == 0))
                craftCurrentRecipe();
        }
        else
        {
            craftHoldTicks = 0;
        }
#endif
    }
}

void LegacyCraftingScreen::keyTyped(char_t c, int_t key)
{
    const bool isCloseKey = (key == lwjgl::Keyboard::KEY_ESCAPE) ||
        (mc != nullptr && mc->gameSettings != nullptr && mc->gameSettings->keyBindCrafting != nullptr && key == mc->gameSettings->keyBindCrafting->keyCode);
    if (isCloseKey)
    {
        if (mc != nullptr && mc->sndManager != nullptr)
            mc->sndManager->playSoundFX("random.back", 1.0f, 1.0f);
        if (mc != nullptr && mc->isSplitScreenActive())
            mc->closePlayerScreen(getOwnerPlayerIndex());
        else
            legacyCloseScreen();
        return;
    }

    // The keyboard handlers below are desktop's. On the consoles the same
    // buttons arrive through handleSpecializedMenuInput() as PLATFORM_TEXT_*
    // edges, AND the menu channel queues the D-pad/A as keyboard events that
    // end up here -- handling them twice made every D-pad step skip two slots
    // and every craft press produce two crafts (2026-09-28, 3DS). ESC stays
    // for everyone: B on 3DS, CIRCLE on PS2 and PLUS on Wii all reach this
    // screen as KEY_ESCAPE, which is the console "back" convention.
#if !defined(PS2_PLATFORM) && !defined(WII_PLATFORM) && !defined(CTR_PLATFORM)
    // Toggle to Inventory if in 2x2 hand crafting mode, or close workbench if in 3x3 mode
    const bool isInventoryKey = (key == lwjgl::Keyboard::KEY_I ||
        (mc != nullptr && mc->gameSettings != nullptr && mc->gameSettings->keyBindInventory != nullptr && key == mc->gameSettings->keyBindInventory->keyCode));
    if (isInventoryKey)
    {
        if (is2x2Mode)
        {
            EntityPlayer *p = entityPlayer ? entityPlayer : (mc ? static_cast<EntityPlayer*>(mc->thePlayer) : nullptr);
            if (p != nullptr)
            {
                if (mc->isSplitScreenActive())
                    mc->displayPlayerScreen(getOwnerPlayerIndex(), new GuiInventory(p));
                else
                    mc->displayGuiScreen(new GuiInventory(p));
                return;
            }
        }
        else
        {
            if (mc != nullptr && mc->sndManager != nullptr)
                mc->sndManager->playSoundFX("random.back", 1.0f, 1.0f);
            if (mc != nullptr && mc->isSplitScreenActive())
                mc->closePlayerScreen(getOwnerPlayerIndex());
            else
                legacyCloseScreen();
            return;
        }
    }

    if (key == lwjgl::Keyboard::KEY_Q || key == lwjgl::Keyboard::KEY_PRIOR)
    {
        changeCategory(-1);
        return;
    }
    if (key == lwjgl::Keyboard::KEY_E || key == lwjgl::Keyboard::KEY_NEXT)
    {
        changeCategory(1);
        return;
    }

    if (key == lwjgl::Keyboard::KEY_LEFT || key == lwjgl::Keyboard::KEY_A)
    {
        handleNavigation(-1, 0);
        return;
    }
    if (key == lwjgl::Keyboard::KEY_RIGHT || key == lwjgl::Keyboard::KEY_D)
    {
        handleNavigation(1, 0);
        return;
    }
    if (key == lwjgl::Keyboard::KEY_UP || key == lwjgl::Keyboard::KEY_W)
    {
        handleNavigation(0, 1);
        return;
    }
    if (key == lwjgl::Keyboard::KEY_DOWN || key == lwjgl::Keyboard::KEY_S)
    {
        handleNavigation(0, -1);
        return;
    }

    if (key == lwjgl::Keyboard::KEY_RETURN || key == lwjgl::Keyboard::KEY_SPACE)
    {
        // Desktop shares the pad's zone semantics: Enter on the strip moves
        // items, on the recipes it crafts.
        if (invZoneActive)
            clickStripSlot(stripSlotIndex(static_cast<int>(invCursorRow), static_cast<int>(invCursorCol)));
        else
            craftCurrentRecipe();
        return;
    }

#endif

    GuiScreen::keyTyped(c, key);
}

void LegacyCraftingScreen::mouseClicked(int_t mouseX, int_t mouseY, int_t button)
{
    GuiScreen::mouseClicked(mouseX, mouseY, button);

    clickInventoryCrafting(mouseX, mouseY);
    return;

    // 1. Click on Category Tabs
    for (int t = 0; t < visibleCategoryCount; ++t)
    {
        const int_t tabX = guiLeft + 16 + t * 32;
        const int_t tabY = guiTop + 4;
        if (mouseX >= tabX && mouseX < tabX + 28 && mouseY >= tabY && mouseY < tabY + 22)
        {
            selectedVisibleTab = t;
            selectedCategory = visibleCategoryIndices[t];
            ensureSelectionVisible();
            updateCraftingState();
            if (mc != nullptr && mc->sndManager != nullptr)
                mc->sndManager->playSoundFX("random.focus", 1.0f, 1.0f);
            return;
        }
    }

    // 2. Click on Recipe Carousel Items
    const RecipeCategory *cats = getCategoriesTable(is2x2Mode);
    const int_t panelTop = guiTop + 24;
    const int_t carouselY = panelTop + 16;
    const int_t visibleCount = 10;
    const int_t carouselW = visibleCount * 22;
    const int_t carouselStartX = guiLeft + (xSize - carouselW) / 2;
    const int_t scroll = scrollOffset[selectedCategory];
    const RecipeCategory &currentCat = cats[selectedCategory];

    for (int i = 0; i < visibleCount; ++i)
    {
        const int_t gIdx = scroll + i;
        if (gIdx >= currentCat.groupCount) break;

        const int_t gx = carouselStartX + i * 22;
        const int_t gy = carouselY;

        // If clicking on active group's variant arrows or popups
        if (gIdx == selectedGroup[selectedCategory] && currentCat.groups[gIdx].variantCount > 1)
        {
            const RecipeGroup &grp = currentCat.groups[gIdx];
            const int_t curVar = selectedVariant[selectedCategory][gIdx];
            const int_t popTop = (curVar > 0) ? (gy - 28) : (gy - 12);
            const int_t popBottom = (curVar < grp.variantCount - 1) ? (gy + 46) : (gy + 28);

            if (mouseX >= gx - 2 && mouseX < gx + 20)
            {
                if (mouseY >= popTop && mouseY < gy)
                {
                    changeVariant(-1);
                    return;
                }
                if (mouseY >= gy + 18 && mouseY <= popBottom)
                {
                    changeVariant(1);
                    return;
                }
            }
        }

        if (mouseX >= gx && mouseX < gx + 18 && mouseY >= gy && mouseY < gy + 18)
        {
            selectedGroup[selectedCategory] = gIdx;
            ensureSelectionVisible();
            updateCraftingState();
            if (mc != nullptr && mc->sndManager != nullptr)
                mc->sndManager->playSoundFX("random.focus", 1.0f, 1.0f);
            return;
        }
    }

    // 3. Click on Result Slot -> Craft
    const int_t matrixX = is2x2Mode ? (guiLeft + 12) : (guiLeft + 9);
    const int_t matrixY = is2x2Mode ? (panelTop + 68) : (panelTop + 62);
    const int_t resultX = is2x2Mode ? (guiLeft + 82) : (guiLeft + 90);
    const int_t resultY = is2x2Mode ? (matrixY + 7) : (matrixY + 16);

    if (mouseX >= resultX && mouseX < resultX + 22 && mouseY >= resultY && mouseY < resultY + 22)
    {
        craftCurrentRecipe();
        return;
    }

    // 4. Click on the inventory strip -> grab/swap. The same state the pad's
    // strip cursor uses, so touch and pad move the same stacks; the pad's
    // zone cursor itself is untouched (touch acts where it lands, as it does
    // on the tabs and recipes above).
    const int_t stripX = guiLeft + 104;
    const int_t stripY = panelTop + 60;
    if (mouseX >= stripX && mouseX < stripX + 9 * 18 && mouseY >= stripY && mouseY < stripY + 4 * 18 + 3)
    {
        int_t col = (mouseX - stripX) / 18;
        int_t row = (mouseY - stripY) / 18;
        if (col < 0) col = 0;
        if (col > 8) col = 8;
        if (row < 0) row = 0;
        if (row > 3) row = 3; // the hotbar row sits 3px lower; the gap rounds down onto it
        clickStripSlot(stripSlotIndex(static_cast<int>(row), static_cast<int>(col)));
        return;
    }
}
