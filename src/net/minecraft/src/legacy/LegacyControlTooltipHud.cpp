#include "net/minecraft/src/ControlIcon.h"
#include "net/minecraft/src/UiStrings.h"
#include "LegacyControlTooltipHud.h"

#include "LegacyHudLayout.h"
#include "LegacyMenuHints.h"

#include "net/minecraft/src/Block.h"
#include "net/minecraft/src/EntityCreeper.h"
#include "net/minecraft/src/EntityPlayer.h"
#include "net/minecraft/src/EntityPlayerSP.h"
#include "net/minecraft/src/FontRenderer.h"
#include "net/minecraft/src/FoodStats.h"
#include "net/minecraft/src/GameSettings.h"
#include "net/minecraft/src/InventoryPlayer.h"
#include "net/minecraft/src/Item.h"
#include "net/minecraft/src/ItemArmor.h"
#include "net/minecraft/src/ItemAxe.h"
#include "net/minecraft/src/ItemEgg.h"
#include "net/minecraft/src/ItemEnderPearl.h"
#include "net/minecraft/src/ItemExpBottle.h"
#include "net/minecraft/src/ItemPotion.h"
#include "net/minecraft/src/ItemSnowball.h"
#include "net/minecraft/src/ItemStack.h"
#include "net/minecraft/src/ItemSword.h"
#include "net/minecraft/src/EnumAction.h"
#include "net/minecraft/src/Enchantment.h"
#include "net/minecraft/src/EnchantmentHelper.h"
#include "net/minecraft/src/Minecraft.h"
#include "net/minecraft/src/MovingObjectPosition.h"
#include "net/minecraft/src/PlayerController.h"
#include "net/minecraft/src/World.h"
#include "platform/LegacyControlPromptBackend.h"
#include "platform/PlatformTuning.h"
#include "platform/RenderAPI.h"

#include <algorithm>

namespace
{
constexpr int_t PROMPT_COUNT = 5;

std::string actionName(LegacyControlAction action)
{
    switch (action)
    {
    case LegacyControlAction::Inventory: return uiText("Inventory");
    case LegacyControlAction::Crafting:
    {
        // Creative mode: the Crafting button opens the creative menu instead.
        Minecraft *mc = Minecraft::getMinecraft();
        if (mc != nullptr && mc->playerController != nullptr && mc->playerController->isInCreativeMode())
            return uiText("Creative");
        return uiText("Crafting");
    }
    case LegacyControlAction::Drop: return uiText("Drop");
    case LegacyControlAction::Jump: return uiText("Jump");
#if defined(PS2_PLATFORM) || defined(WII_PLATFORM)
    // These two slots only appear on console while the crosshair/held item
    // gives them a context, so they carry the Legacy wording.
    case LegacyControlAction::Attack: return uiText("Mine");
    case LegacyControlAction::Use: return uiText("Place");
#else
    case LegacyControlAction::Attack: return uiText("Attack");
    case LegacyControlAction::Use: return uiText("Use");
#endif
    }
    return "";
}

#if defined(PS2_PLATFORM) || defined(WII_PLATFORM)
// Hint for the held item itself (independent of the crosshair): Draw / Eat /
// Drink / Throw / Equip, or empty. Plain pointer and type checks only.
std::string heldItemHint(Minecraft *mc, ItemStack *held)
{
    if (held == nullptr || held->getItem() == nullptr || mc == nullptr || mc->thePlayer == nullptr)
        return std::string();
    Item *item = held->getItem();
    EntityPlayer *player = mc->thePlayer;
    const EnumAction action = item->getItemUseAction(held);
    if (action == EnumAction::bow)
    {
        const bool infinite = player->capabilities.isCreativeMode ||
            (Enchantment::infinity != nullptr &&
             EnchantmentHelper::getEnchantmentLevel(Enchantment::infinity->effectId, held) > 0);
        const bool hasArrow = Item::arrow != nullptr && player->inventory != nullptr &&
            player->inventory->getInventorySlotContainItem(Item::arrow->shiftedIndex) >= 0;
        if (infinite || hasArrow)
            return uiText("Draw");
        return std::string();
    }
    if (action == EnumAction::eat)
    {
        FoodStats *food = player->getFoodStats();
        if (food != nullptr && food->needFood())
            return uiText("Eat");
        return std::string();
    }
    if (action == EnumAction::drink)
    {
        if (dynamic_cast<ItemPotion *>(item) != nullptr && ItemPotion::isSplash(held->getItemDamage()))
            return uiText("Throw");
        return uiText("Drink");
    }
    if (dynamic_cast<ItemSnowball *>(item) != nullptr || dynamic_cast<ItemEgg *>(item) != nullptr ||
        dynamic_cast<ItemEnderPearl *>(item) != nullptr || dynamic_cast<ItemExpBottle *>(item) != nullptr)
        return uiText("Throw");
    if (dynamic_cast<ItemArmor *>(item) != nullptr)
        return uiText("Equip");
    return std::string();
}

// Contextual Legacy hints, decided from plain pointer checks only. An empty
// name hides the slot:
//   Attack slot: "Mine" on a block, "Hit" on an entity.
//   Use slot:    "Block" whenever a sword is held; otherwise "Use" on a
//                crafting table / furnace / enchanting table / brewing stand,
//                "Open" on a chest, "Sleep" on a bed, "Place" when holding a
//                block and aiming at a block, or the held-item action.
void hintContext(Minecraft *mc, std::string &attackName, std::string &useName)
{
    attackName.clear();
    useName.clear();
    if (mc == nullptr || mc->thePlayer == nullptr)
        return;
    ItemStack *held = mc->thePlayer->inventory != nullptr ? mc->thePlayer->inventory->getCurrentItem() : nullptr;
    const bool sword = held != nullptr && held->getItem() != nullptr &&
        dynamic_cast<ItemSword *>(held->getItem()) != nullptr;

    const MovingObjectPosition *hit = mc->objectMouseOver;
    const bool tile = hit != nullptr && hit->typeOfHit == EnumMovingObjectType::TILE;
    const bool entity = hit != nullptr && hit->typeOfHit == EnumMovingObjectType::ENTITY;
    if (tile)
        attackName = uiText("Mine");
    else if (entity)
        attackName = uiText("Hit");

    if (sword)
    {
        useName = uiText("Block");
        return;
    }
    const bool flint = held != nullptr && Item::flintAndSteel != nullptr &&
        held->itemID == Item::flintAndSteel->shiftedIndex;
    if (flint && entity && hit->entityHit != nullptr &&
        dynamic_cast<EntityCreeper *>(hit->entityHit) != nullptr)
    {
        useName = uiText("Ignite");
        return;
    }
    if (!tile)
    {
        useName = heldItemHint(mc, held);
        return;
    }
    int_t id = 0;
    if (mc->theWorld != nullptr)
        id = mc->theWorld->getBlockId(hit->blockX, hit->blockY, hit->blockZ);
    if (id > 0)
    {
        if ((Block::workbench != nullptr && id == Block::workbench->blockID) ||
            (Block::stoneOvenIdle != nullptr && id == Block::stoneOvenIdle->blockID) ||
            (Block::stoneOvenActive != nullptr && id == Block::stoneOvenActive->blockID) ||
            (Block::enchantmentTable != nullptr && id == Block::enchantmentTable->blockID) ||
            (Block::brewingStand != nullptr && id == Block::brewingStand->blockID))
        {
            useName = uiText("Use");
            return;
        }
        if (Block::blockBed != nullptr && id == Block::blockBed->blockID)
        {
            useName = uiText("Sleep");
            return;
        }
        if (Block::chest != nullptr && id == Block::chest->blockID)
        {
            useName = uiText("Open");
            return;
        }
    }
    if (flint)
    {
        useName = uiText("Ignite");
        return;
    }
    if (held != nullptr && held->itemID > 0 && held->itemID < Block::BLOCK_REGISTRY_SIZE &&
        Block::blocksList[held->itemID] != nullptr)
    {
        useName = uiText("Place");
        return;
    }
    useName = heldItemHint(mc, held);
}
#endif

LegacyControlAction actionAt(int_t index)
{
    switch (index)
    {
    case 0: return LegacyControlAction::Inventory;
    case 1: return LegacyControlAction::Crafting;
    case 2: return LegacyControlAction::Jump;
#if defined(PS2_PLATFORM) || defined(WII_PLATFORM)
    // Place/Use sits left of Mine/Hit (Legacy order).
    case 3: return LegacyControlAction::Use;
    case 4: return LegacyControlAction::Attack;
#else
    case 3: return LegacyControlAction::Attack;
    case 4: return LegacyControlAction::Use;
#endif
    default: return LegacyControlAction::Jump;
    }
}

std::string prompt(const GameSettings &settings, LegacyControlAction action)
{
    return legacyFormatControlPrompt(legacyControlPromptLabel(settings, action), actionName(action));
}

int_t contentWidth(FontRenderer *font, const std::string *texts, int_t count)
{
    int_t width = 0;
    for (int_t i = 0; i < count; ++i)
    {
        if (!texts[i].empty())
            width += font->getStringWidth(texts[i]);
    }
    return width;
}

int_t visiblePromptCount(const std::string *texts, int_t count)
{
    int_t visible = 0;
    for (int_t i = 0; i < count; ++i)
    {
        if (!texts[i].empty())
            ++visible;
    }
    return visible;
}

// The row this HUD draws is a pure function of the four displayed control labels the
// platform backend reports and the screen size, and neither moves while the
// player is simply playing. Rebuilding it per frame cost four formatted
// std::strings plus eight FontRenderer::getStringWidth calls, and every one of
// those allocates a jstring and a vector<char_t> to walk the text -- roughly
// fifty heap operations a frame on an arena this fragmentation-sensitive, all
// to produce a byte-identical row.
//
// Measured 2026-09-07 on hardware: with the row already batched into one
// Tessellator draw, hudHints still held at 10.3 ms of a 12.5 ms HUD phase in a
// 22 ms render, i.e. batching the glyph submission had not moved it. The setup
// is what the phase is made of.
//
// The cache is keyed on the LABELS rather than on the bindings behind them,
// because the three backends disagree about what a label depends on: PS2 reads
// GameSettings for the displayed actions, PC reads them from settings, and Wii
// ignores GameSettings entirely and follows the active pad
// family, which changes when the player picks up a different controller. Keying
// on backend output is therefore the only form that is correct on all three.
// Asking for the labels every frame is what makes that affordable: they are
// short enough ("R2", uiText("Square"), "E") to live inside the string's own storage,
// so the comparison costs no allocation, while a hit still skips the
// formatting, the width sweep and the layout.
struct PromptRow
{
    std::string language;
    std::string labels[PROMPT_COUNT];
    std::string texts[PROMPT_COUNT];
    std::string names[PROMPT_COUNT];   // contextual action names, empty = default
    int_t x[PROMPT_COUNT];
    ControlIcon icons[PROMPT_COUNT];
    int_t y;
    int_t screenWidth;
    int_t screenHeight;
    FontRenderer *fontOwner;
    unsigned int fontRevision;
    RenderCapturedMesh captured;
    bool capturedValid;
    bool widescreen;
    bool valid;
    bool creative;

    PromptRow() : y(0), screenWidth(-1), screenHeight(-1), fontOwner(nullptr),
                  fontRevision(0), capturedValid(false), widescreen(false), valid(false),
                  creative(false)
    {
        for (int_t i = 0; i < PROMPT_COUNT; ++i)
            x[i] = 0;
    }
};

PromptRow s_rows[2];

// True when the cached row can be drawn as it stands. The labels are read into
// the row either way, so a miss leaves them already refreshed for the rebuild.
bool refreshRowKey(Minecraft *mc, const GameSettings &settings, FontRenderer *font, PromptRow &row,
                   int_t screenWidth, int_t screenHeight)
{
    const unsigned int fontRevision = font != nullptr ? font->getTextCacheRevision() : 0u;
    // Keep the aspect setting in the key alongside the dimensions that drive
    // the layout.
    bool hit = row.valid && row.screenWidth == screenWidth && row.screenHeight == screenHeight &&
        row.widescreen == settings.widescreen &&
        row.fontOwner == font && row.fontRevision == fontRevision && row.language == settings.language;
    row.language = settings.language;
#if defined(PS2_PLATFORM) || defined(WII_PLATFORM)
    const bool creative = mc != nullptr && mc->playerController != nullptr &&
        mc->playerController->isInCreativeMode();
    if (row.creative != creative)
        hit = false;
    row.creative = creative;
    std::string attackName, useName;
    hintContext(mc, attackName, useName);
#endif
    for (int_t i = 0; i < PROMPT_COUNT; ++i)
    {
        std::string label = legacyControlPromptLabel(settings, actionAt(i));
#if defined(PS2_PLATFORM) || defined(WII_PLATFORM)
        // Like the console editions: Inventory and Crafting are always
        // listed; Jump stays off the row; Use (Place/Open/...) and Attack
        // (Mine/Hit) appear only when the crosshair/held item gives them a
        // context.
        const std::string &ctxName = i == 3 ? useName : (i == 4 ? attackName : std::string());
        if (i == 2 || ((i == 3 || i == 4) && ctxName.empty()))
            label.clear();
        if (hit && row.names[i] != ctxName)
            hit = false;
        row.names[i] = ctxName;
#endif
        if (hit && label != row.labels[i])
            hit = false;
        const ControlIcon icon = controlIconTexture(mc, label);
        if (row.icons[i] != icon) hit = false;
        row.icons[i] = icon;
        row.labels[i] = label;
    }
    return hit;
}

void rebuildRow(const GameSettings &settings, FontRenderer *font, PromptRow &row,
                int_t screenWidth, int_t screenHeight)
{
    for (int_t i = 0; i < PROMPT_COUNT; ++i)
    {
        const std::string shownName = row.names[i].empty() ? actionName(actionAt(i)) : row.names[i];
        row.texts[i] = row.labels[i].empty() ? ""
            : (row.icons[i].texture >= 0 ? shownName
               : legacyFormatControlPrompt(legacyControlPromptLabel(settings, actionAt(i)), shownName));
        row.x[i] = 0;
    }

    Minecraft *mc = Minecraft::getMinecraft();
    const bool isSplit = (mc != nullptr && mc->isSplitScreenActive());
    row.y = legacyHintRowY(screenHeight, isSplit);
    row.screenWidth = screenWidth;
    row.screenHeight = screenHeight;
    row.widescreen = settings.widescreen;
    row.fontOwner = font;
    row.fontRevision = font != nullptr ? font->getTextCacheRevision() : 0u;
    row.captured.clear();
    row.capturedValid = false;
    row.valid = true;

    const int_t visible = visiblePromptCount(row.texts, PROMPT_COUNT);
    if (visible <= 0)
        return;

    int_t textWidth = contentWidth(font, row.texts, PROMPT_COUNT);
    for (int_t i = 0; i < PROMPT_COUNT; ++i)
        if (!row.texts[i].empty() && row.icons[i].texture >= 0) textWidth += CONTROL_ICON_ADVANCE;
    const int_t availableWidth = std::max<int_t>(0, screenWidth - LEGACY_HINT_MARGIN * 2);
    int_t gap = LEGACY_HINT_GAP;
    if (visible > 1 && textWidth + gap * (visible - 1) > availableWidth)
        gap = std::max<int_t>(1, (availableWidth - textWidth) / (visible - 1));

    const int_t rowWidth = textWidth + gap * std::max<int_t>(0, visible - 1);
    // PS2/Wii anchor the row to the bottom-left like Legacy Console/Wii
    // Reborn; the other platforms keep the centred row.
    int_t x = CONTROL_ICON_LEFT_ALIGN >= 0
        ? CONTROL_ICON_LEFT_ALIGN
        : std::max<int_t>(LEGACY_HINT_MARGIN, (screenWidth - rowWidth) / 2);
    for (int_t i = 0; i < PROMPT_COUNT; ++i)
    {
        if (row.texts[i].empty())
            continue;
        row.x[i] = x;
        x += font->getStringWidth(row.texts[i]) + gap + (row.icons[i].texture >= 0 ? CONTROL_ICON_ADVANCE : 0);
    }
}

void emitRow(FontRenderer *font, const PromptRow &row)
{
    for (int_t i = 0; i < PROMPT_COUNT; ++i)
    {
        if (row.texts[i].empty())
            continue;
        font->drawStringWithShadow(row.texts[i],
            row.x[i] + (row.icons[i].texture >= 0 ? CONTROL_ICON_ADVANCE : 0), row.y, 0xf0f0f0);
    }
}

bool captureRow(FontRenderer *font, PromptRow &row)
{
#if PLATFORM_PS2 && PS2_CACHE_LEGACY_HINT_TEXT
    if (font == nullptr || visiblePromptCount(row.texts, PROMPT_COUNT) <= 0)
        return false;

    font->beginTextBatch();
    emitRow(font, row);
    row.capturedValid = font->captureTextBatch(row.captured);
    return row.capturedValid;
#else
    (void)font;
    (void)row;
    return false;
#endif
}

void drawRowImmediate(FontRenderer *font, const PromptRow &row)
{
    // One batch for the whole row. The cached path below removes this glyph
    // tessellation entirely on PS2; this remains the correctness fallback.
    font->beginTextBatch();
    emitRow(font, row);
    font->endTextBatch();
}

void drawRow(FontRenderer *font, PromptRow &row)
{
    if (visiblePromptCount(row.texts, PROMPT_COUNT) <= 0)
        return;

    renderDisable(RenderCapability::DepthTest);
    renderEnable(RenderCapability::Texture2D);

#if PLATFORM_PS2 && PS2_CACHE_LEGACY_HINT_TEXT
    if (!row.capturedValid)
        (void)captureRow(font, row);
    if (row.capturedValid && font->drawCapturedText(row.captured))
        return;
#endif

    drawRowImmediate(font, row);
}
}

void LegacyControlTooltipHud::render(Minecraft *mc, int_t screenWidth, int_t screenHeight)
{
    if (mc == nullptr || mc->gameSettings == nullptr || mc->fontRenderer == nullptr)
        return;
    if (!mc->gameSettings->legacyUI || mc->gameSettings->hideGUI || mc->currentScreen != nullptr)
        return;
    if (mc->theWorld == nullptr || mc->thePlayer == nullptr)
        return;

    const GameSettings &settings = *mc->gameSettings;
    FontRenderer *font = mc->fontRenderer;

    const int playerIndex = (mc->isSplitScreenActive() && mc->thePlayer == mc->thePlayer2) ? 1 : 0;
    PromptRow &s_row = s_rows[playerIndex];

    if (!refreshRowKey(mc, settings, font, s_row, screenWidth, screenHeight))
    {
        rebuildRow(settings, font, s_row, screenWidth, screenHeight);
#if PLATFORM_PS2 && PS2_CACHE_LEGACY_HINT_TEXT
        (void)captureRow(font, s_row);
#endif
    }

    renderDisable(RenderCapability::DepthTest);
    renderDepthMask(false);
    renderEnable(RenderCapability::Texture2D);
    renderEnable(RenderCapability::Blend);
    renderBlendFunc(RenderBlendFactor::SrcAlpha, RenderBlendFactor::OneMinusSrcAlpha);
    renderColor4f(1.0f, 1.0f, 1.0f, 1.0f);

    // Shrink icons and text together about the row's anchor so the Wii/LCE
    // hint row keeps its bottom-left position on 4:3 and 16:9.
    beginControlHintScale(
        CONTROL_ICON_LEFT_ALIGN >= 0 ? static_cast<float_t>(CONTROL_ICON_LEFT_ALIGN)
                                     : static_cast<float_t>(screenWidth) * 0.5f,
        static_cast<float_t>(s_row.y) + 4.0f);
    for (int_t i = 0; i < PROMPT_COUNT; ++i)
        if (!s_row.texts[i].empty() && s_row.icons[i].texture >= 0)
            drawControlIcon(mc, s_row.icons[i], s_row.x[i], s_row.y - CONTROL_ICON_Y_OFFSET);
    drawRow(font, s_row);
    endControlHintScale();
}
