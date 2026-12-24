#pragma once

#include <string>
#include <vector>

class Block;
class CraftingManager;
class Item;
class RenderEngine;
class World;

// The "New features" block set. The blocks are compiled into the engine; the
// textures and metadata live in newfeatures.pak beside the ELF. A world only
// exposes/creates them when its level.dat has NewFeatures=1, which is chosen
// once on the create-world screen.
namespace NewFeatures
{
constexpr int FIRST_BLOCK_ID = 170;
constexpr int BLOCK_COUNT = 360;

// Called from Block::initialize(), before block items are generated.
void registerBlocks();

// Creates the bed/sign items. Call after Item::initItems().
void registerItems();

// Called after the RenderEngine exists. Opens newfeatures.pak. On PS2 the
// atlas uploads are deferred until ensureAssets() runs for a world with New
// Features enabled, so worlds/menus that never use them keep the GS VRAM free.
void loadAssets(RenderEngine *engine);
// Re-uploads the New Features atlases after releaseTextures() (used when a
// world with New Features enabled is entered).
void ensureAssets(RenderEngine *engine);
// Returns the atlases to GS VRAM for worlds with New Features disabled / when
// leaving a world, keeping the pak metadata (available()) intact.
void releaseTextures(RenderEngine *engine);

// Adds the crafting recipes. The recipes are filtered at match time by
// enabledForCurrentWorld(), so they exist in the manager but only work in a
// world created with New features on.
void addRecipes(CraftingManager *manager);

bool available();
int rawCopperItemId();
int textureId();
int textureId2();
// 26.3 merchant GUI atlas (assets/gui/merchant.png), or -1 when the pak
// predates it. The trading GUI falls back to a flat panel in that case.
int merchantTextureId();
int textureIdForBlock(Block *block);
bool usesSecondAtlas(int blockID);
int bedTextureId();
int itemTextureId();
int armorTextureForRenderIndex(int renderIndex, bool leggings);
int signTextureForBlock(int blockID);
// Texture id to bind for a block/item: the uploaded external atlas for the new
// feature blocks, or the engine's normal texture lookup for vanilla entries.
int textureForBlock(RenderEngine *engine, Block *block);
int textureForItem(RenderEngine *engine, Item *item);
const std::vector<Block *> &blocks();

bool isPlainFeatureBlock(int blockID);
// True for vanilla ores, New Features ores (keys ending in _ore) and ancient
// debris. Used by the compiled X-Ray mod to decide what stays visible.
bool isXrayBlock(int blockID);
bool isBedBlock(int blockID);
bool isSignBlock(int blockID);
bool isStairBlock(int blockID);
bool isStairDisplayBlock(int blockID);
bool isBedItem(int itemID);
bool isSignItem(int itemID);
bool isCraftItem(int itemID);
bool craftItemIsEquipment(int itemID);
int bedParticleTile(int blockID);
int stairBlockForDisplay(int displayBlockID, int damage);
int stairTextureForDisplay(int displayBlockID, int damage, int side);
const char *stairKeyForDisplay(int displayBlockID, int damage);

bool isNewFeatureBlock(int blockId);
bool isNewFeatureItem(int itemId);
// English/Spanish display name for a block key (e.g. "deepslate"), or nullptr.
const char *translatedName(const std::string &key, bool spanish);
bool enabledForWorld(World *world);
bool enabledForCurrentWorld();
}
