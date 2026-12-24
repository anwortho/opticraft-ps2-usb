#include "GuiLegacyCreative.h"

#include "AchievementList.h"
#include "ContainerCreative.h"
#include "CreativeLayout.h"
#include "UiStrings.h"
#include "EntityPlayer.h"
#include "EntityPlayerSP.h"
#include "FontRenderer.h"
#include "legacy/LegacyTooltip.h"
#include "GameSettings.h"
#include "GuiAchievements.h"
#include "GuiButton.h"
#include "GuiInventory.h"
#include "GuiStats.h"
#include "InventoryBasic.h"
#include "InventoryPlayer.h"
#include "ItemStack.h"
#include "Minecraft.h"
#include "PlayerController.h"
#include "RenderEngine.h"
#include "Slot.h"
#include "Tessellator.h"
#include "legacy/LegacyUiTexture.h"
#include "StatCollector.h"
#include "Block.h"
#if defined(CTR_PLATFORM)
#include "3ds/input/DsPadKeyCodes.h"
#endif
#include "BlockFlower.h"
#include "Item.h"
#include "KeyBinding.h"
#include "RenderHelper.h"
#include "RenderItem.h"
#include "SoundManager.h"
#include "pc/lwjgl/Keyboard.h"
#include "pc/lwjgl/Mouse.h"
#include "platform/PlatformConfig.h"
#include "platform/Input.h"
#include "platform/RenderAPI.h"
#if PLATFORM_PS2
#include "ps2/input/Ps2PadKeyCodes.h"
#include "ps2/input/Ps2PadState.h"
#endif

InventoryBasic GuiLegacyCreative::inventory("tmp", 72, false);
ItemStack *GuiLegacyCreative::s_tabIcons[8] = { nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr };
RenderItem *GuiLegacyCreative::creativeItemRenderer = new RenderItem();

// Eight tabs in the Legacy Console Edition order (CREATIVE_TAB_ALL is the tab count).
static const char *s_creativeTabNames[8] = {
    "Building Blocks",
    "Decoration",
    "Redstone & Transportation",
    "Materials",
    "Food",
    "Tools, Weapons & Armor",
    "Brewing",
    "Miscellaneous"
};

static const int_t kTabCount = 8;

namespace
{
LegacyUiTexture &texPanel()   { static LegacyUiTexture t("/legacy/creative/creative.png"); return t; }
LegacyUiTexture &texTab()     { static LegacyUiTexture t("/legacy/creative/creativetab.png"); return t; }
LegacyUiTexture &texTabEdge() { static LegacyUiTexture t("/legacy/creative/creativetabedge.png"); return t; }
LegacyUiTexture &texThumb()   { static LegacyUiTexture t("/legacy/creative/scroller.png"); return t; }
LegacyUiTexture &texArrow()   { static LegacyUiTexture t("/legacy/creative/scrollarrow.png"); return t; }

// Tab icon art. The crafting screen's icons are reused as they are; the four new
// ones were drawn at the larger screenshot scale, so `scale` brings them down to
// the size of creative.png.
struct TabIconArt
{
    float w;
    float h;
    float scale;
};
const TabIconArt kTabIconArt[8] = {
    {39.0f, 46.0f, 1.0f},     // structures.png
    {40.0f, 42.0f, 1.0f},     // decoration.png
    {70.0f, 66.0f, 0.59f},    // redstoneandtransportations.png
    {58.0f, 57.0f, 0.59f},    // materials.png
    {38.0f, 31.0f, 1.0f},     // food.png
    {38.0f, 35.0f, 1.0f},     // toolsandweapons.png
    {41.0f, 59.0f, 0.59f},    // brewing.png
    {54.0f, 59.0f, 0.59f},    // misc.png
};

LegacyUiTexture &texTabIcon(int_t t)
{
    static LegacyUiTexture icons[8] = {
        LegacyUiTexture("/legacy/crafting/structures.png"),
        LegacyUiTexture("/legacy/crafting/decoration.png"),
        LegacyUiTexture("/legacy/creative/redstoneandtransportations.png"),
        LegacyUiTexture("/legacy/creative/materials.png"),
        LegacyUiTexture("/legacy/crafting/food.png"),
        LegacyUiTexture("/legacy/crafting/toolsandweapons.png"),
        LegacyUiTexture("/legacy/creative/brewing.png"),
        LegacyUiTexture("/legacy/creative/misc.png"),
    };
    return icons[t < 0 ? 0 : (t > 7 ? 7 : t)];
}

// Same as legacyDrawUiTexture, mirrored left to right (the last tab reuses the first tab's edge art).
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

// Same, mirrored top to bottom (the arrow art points down; the up arrow is its flip).
void drawUiTextureFlippedY(int_t texture, int_t x, int_t y, int_t width, int_t height, float_t zLevel)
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
    tess->addVertexWithUV(x, y + height, zLevel, 0.0, 0.0);
    tess->addVertexWithUV(x + width, y + height, zLevel, 1.0, 0.0);
    tess->addVertexWithUV(x + width, y, zLevel, 1.0, 1.0);
    tess->addVertexWithUV(x, y, zLevel, 0.0, 1.0);
    tess->draw();
    renderDisable(RenderCapability::Blend);
}

// Click area of a scroll arrow (dir -1 = up, +1 = down).
bool inArrow(int_t guiLeft, int_t guiTop, int_t mouseX, int_t mouseY, int_t dir)
{
    using namespace CreativeLayout;
    const float cy = dir < 0 ? ARROW_UP_Y : ARROW_DOWN_Y;
    return mouseX >= guiLeft + units(ARROW_X - ARROW_HIT) && mouseX < guiLeft + units(ARROW_X + ARROW_HIT)
        && mouseY >= guiTop + units(cy - ARROW_HIT) && mouseY < guiTop + units(cy + ARROW_HIT);
}

// Which tab (0-7) is under the point, or -1.
int_t tabAtPoint(int_t guiLeft, int_t guiTop, int_t mouseX, int_t mouseY)
{
    using namespace CreativeLayout;
    if (mouseY < guiTop || mouseY >= guiTop + units(TAB_BODY_H))
        return -1;
    for (int_t t = 0; t < kTabCount; ++t)
    {
        const int_t x0 = guiLeft + units(TAB_PITCH * static_cast<float>(t));
        const int_t x1 = guiLeft + units(TAB_PITCH * static_cast<float>(t + 1));
        if (mouseX >= x0 && mouseX < x1)
            return t;
    }
    return -1;
}
}

GuiLegacyCreative::GuiLegacyCreative(EntityPlayer *player)
    : GuiContainer(new ContainerCreative(player, false, true), true, player)
    , currentScroll(0.0f)
    , isScrolling(false)
    , wasClicking(false)
{
    player->craftingInventory = inventorySlots;
    field_948_f = true;
    player->addStat(AchievementList::openInventory, 1);
    xSize = CreativeLayout::PANEL_W;
    ySize = CreativeLayout::PANEL_H;
}

InventoryBasic *GuiLegacyCreative::getInventory()
{
    return &inventory;
}

void GuiLegacyCreative::updateScreen()
{
    if (!mc->playerController->isInCreativeMode())
    {
        EntityPlayer *p = getContainerPlayer();
        if (p == nullptr && mc != nullptr) p = mc->thePlayer;
        if (mc != nullptr && mc->isSplitScreenActive())
            mc->displayPlayerScreen(getOwnerPlayerIndex(), new GuiInventory(p ? p : mc->thePlayer));
        else
            mc->displayGuiScreen(new GuiInventory(p ? p : mc->thePlayer));
        return;
    }
    const bool legacyCreativeEnabled = (mc == nullptr || mc->gameSettings == nullptr || mc->gameSettings->legacyCreative);
#if PLATFORM_PS2
    const int pIdx = getOwnerPlayerIndex();
    const Ps2PadSnapshot &pad = ps2PadGetSnapshot(pIdx);
    if (pad.connected)
    {
        // PS2: L2/R2 switch category tabs. L1/R1 keep their platform menu
        // wheel mapping (Ps2InputMapper), which this screen already turns into
        // scrollRows() through handleMouseInput().
        if (legacyCreativeEnabled && (pad.pressed & PS2_PAD_L2))
        {
            ContainerCreative *container = static_cast<ContainerCreative *>(inventorySlots);
            if (container != nullptr)
            {
                setCategory((container->getCategory() + kTabCount - 1) % kTabCount);
                if (mc != nullptr && mc->sndManager != nullptr)
                    mc->sndManager->playSoundFX("random.focus", 1.0f, 1.0f);
            }
        }
        else if (legacyCreativeEnabled && (pad.pressed & PS2_PAD_R2))
        {
            ContainerCreative *container = static_cast<ContainerCreative *>(inventorySlots);
            if (container != nullptr)
            {
                setCategory((container->getCategory() + kTabCount + 1) % kTabCount);
                if (mc != nullptr && mc->sndManager != nullptr)
                    mc->sndManager->playSoundFX("random.focus", 1.0f, 1.0f);
            }
        }

        // Square button clears held item stack on cursor
        if (pad.pressed & PS2_PAD_SQUARE)
        {
            EntityPlayer *p = getContainerPlayer();
            if (p == nullptr && mc != nullptr) p = mc->thePlayer;
            if (p != nullptr && p->inventory != nullptr && p->inventory->getItemStack() != nullptr)
            {
                delete p->inventory->getItemStack();
                p->inventory->setItemStack(nullptr);
                if (mc != nullptr && mc->sndManager != nullptr)
                    mc->sndManager->playSoundFX("random.pop", 0.6f, 0.8f);
            }
        }
    }
#else
    const PlatformTextInputSnapshot pad = platformTextInputSnapshot(getOwnerPlayerIndex());
    // The pad's "pressed" edges are consumed by whichever reader gets them
    // first (the slot navigator ticks before this screen does), so L/R used to
    // vanish before reaching the category switch. Derive the edge from the
    // held bits as well.
    static unsigned int s_previousPageHeld = 0;
    const unsigned int pageMask = PLATFORM_TEXT_PREV_PAGE | PLATFORM_TEXT_NEXT_PAGE;
    const unsigned int pageEdges = (pad.pressed | (pad.held & ~s_previousPageHeld)) & pageMask;
    s_previousPageHeld = pad.held & pageMask;
    if (pad.connected)
    {
        if (legacyCreativeEnabled && (pageEdges & PLATFORM_TEXT_PREV_PAGE))
        {
            ContainerCreative *container = static_cast<ContainerCreative *>(inventorySlots);
            if (container != nullptr)
            {
                setCategory((container->getCategory() + kTabCount - 1) % kTabCount);
                if (mc != nullptr && mc->sndManager != nullptr)
                    mc->sndManager->playSoundFX("random.focus", 1.0f, 1.0f);
            }
        }
        else if (legacyCreativeEnabled && (pageEdges & PLATFORM_TEXT_NEXT_PAGE))
        {
            ContainerCreative *container = static_cast<ContainerCreative *>(inventorySlots);
            if (container != nullptr)
            {
                setCategory((container->getCategory() + 1) % kTabCount);
                if (mc != nullptr && mc->sndManager != nullptr)
                    mc->sndManager->playSoundFX("random.focus", 1.0f, 1.0f);
            }
        }

        // Clear cursor item (X/Y on Classic/GameCube, 2/C on Wiimote/Nunchuk)
        if (pad.pressed & (PLATFORM_TEXT_SPACE | PLATFORM_TEXT_SHIFT))
        {
            EntityPlayer *p = getContainerPlayer();
            if (p == nullptr && mc != nullptr) p = mc->thePlayer;
            if (p != nullptr && p->inventory != nullptr && p->inventory->getItemStack() != nullptr)
            {
                delete p->inventory->getItemStack();
                p->inventory->setItemStack(nullptr);
                if (mc != nullptr && mc->sndManager != nullptr)
                    mc->sndManager->playSoundFX("random.pop", 0.6f, 0.8f);
            }
        }
    }
#endif
    GuiContainer::updateScreen();
}

namespace
{
// Creative pick: put the stack on the hotbar -- first onto a matching,
// non-full hotbar stack, then into the first empty hotbar slot. Returns true
// when the whole stack was placed (and ownership moved); otherwise whatever
// is left stays in `stack` for the caller to put on the cursor as before.
bool creativeAddToHotbar(Minecraft *mc, InventoryPlayer *inv, ItemStack *stack)
{
    if (inv == nullptr || stack == nullptr)
        return false;
    for (int_t i = 0; i < 9 && stack->stackSize > 0; ++i)
    {
        ItemStack *existing = inv->getStackInSlot(i);
        if (existing == nullptr || !existing->isItemEqual(stack) || !existing->isStackable())
            continue;
        const int_t room = existing->getMaxStackSize() - existing->stackSize;
        if (room <= 0)
            continue;
        const int_t moved = stack->stackSize < room ? stack->stackSize : room;
        existing->stackSize += moved;
        stack->stackSize -= moved;
        if (mc != nullptr && mc->playerController != nullptr)
            mc->playerController->sendSlotPacket(existing, 36 + i);
    }
    if (stack->stackSize <= 0)
    {
        delete stack;
        return true;
    }
    for (int_t i = 0; i < 9; ++i)
    {
        if (inv->getStackInSlot(i) != nullptr)
            continue;
        inv->setInventorySlotContents(i, stack);
        if (mc != nullptr && mc->playerController != nullptr)
            mc->playerController->sendSlotPacket(stack, 36 + i);
        return true;
    }
    return false;
}
}

void GuiLegacyCreative::clearQuickSelect()
{
    EntityPlayer *p = getContainerPlayer();
    if (p == nullptr && mc != nullptr) p = mc->thePlayer;
    if (p == nullptr || p->inventory == nullptr)
        return;
    InventoryPlayer *playerInventory = p->inventory;

    bool clearedAny = false;
    for (int_t i = 0; i < 9; ++i)
    {
        if (playerInventory->getStackInSlot(i) == nullptr)
            continue;
        playerInventory->setInventorySlotContents(i, nullptr);   // deletes the old stack
        if (mc != nullptr && mc->playerController != nullptr)
            mc->playerController->sendSlotPacket(nullptr, 36 + i);
        clearedAny = true;
    }
    // A stack on the cursor goes too.
    if (playerInventory->getItemStack() != nullptr)
    {
        delete playerInventory->getItemStack();
        playerInventory->setItemStack(nullptr);
        clearedAny = true;
    }
    if (clearedAny && mc != nullptr && mc->sndManager != nullptr)
        mc->sndManager->playSoundFX("random.pop", 0.6f, 0.8f);
}

bool GuiLegacyCreative::buildHintRow(bool carrying, bool overItem, const std::string &kX, const std::string &kY,
                                        std::vector<std::string> &buttons, std::vector<std::string> &actions)
{
    if (carrying)
        return false;   // a stack on the cursor keeps the standard Place All / Exit row
#if PLATFORM_PS2
    const std::string kPrimary = "Cross", kExit = "Circle";
#else
    const std::string kPrimary = "A", kExit = "B";
#endif
    buttons.push_back(kPrimary);
    actions.push_back(uiText("Take"));
    if (!overItem)
    {
        buttons.clear();
        actions.clear();
    }
    buttons.push_back(kX);
    actions.push_back(uiText("Clear Quick"));
    if (overItem)
    {
        buttons.push_back(kY);
        actions.push_back(uiText("Quick Move"));
    }
    buttons.push_back(kExit);
    actions.push_back(uiText("Exit"));
    return true;
}

void GuiLegacyCreative::handleMouseClick(Slot *slot, int_t slotId, int_t button, bool shift)
{
    // The Take Half / secondary button is Clear Quick Select on this screen.
    if (button == 1)
    {
        clearQuickSelect();
        return;
    }

    EntityPlayer *p = getContainerPlayer();
    if (p == nullptr && mc != nullptr) p = mc->thePlayer;
    if (p == nullptr) return;
    InventoryPlayer *playerInventory = p->inventory;
    if (playerInventory == nullptr) return;

    if (slot != nullptr)
    {
        if (mc != nullptr && mc->sndManager != nullptr)
            mc->sndManager->playSoundFX("random.action", 1.0f, 1.0f);
        if (slot->getInventory() == &inventory)
        {
            ItemStack *held = playerInventory->getItemStack();
            ItemStack *listed = slot->getStack();

            if (held != nullptr && listed != nullptr && held->itemID == listed->itemID)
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
                delete held;
                playerInventory->setItemStack(nullptr);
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
                // Picking from the creative list drops the item straight onto
                // the hotbar; only a full hotbar leaves it on the cursor.
                if (copy != nullptr && creativeAddToHotbar(mc, playerInventory, copy))
                    return;
                playerInventory->setItemStack(copy);
            }
            return;
        }

        if (button == 0 && shift && slot->getInventory() != &inventory)
        {
            slot->putStack(nullptr);
            const int_t packetSlot = slot->slotNumber - static_cast<int_t>(inventorySlots->slots.size()) + 45;
            mc->playerController->sendSlotPacket(nullptr, packetSlot);
            return;
        }
        inventorySlots->slotClick(slot->slotNumber, button, shift, p);
        ItemStack *stack = inventorySlots->getSlot(slot->slotNumber)->getStack();
        int_t packetSlot = slot->slotNumber - (int_t)inventorySlots->slots.size() + 45;
        mc->playerController->sendSlotPacket(stack, packetSlot);
        return;
    }

    ItemStack *held = playerInventory->getItemStack();
    if (held == nullptr)
        return;

    if (button == 0)
    {
        playerInventory->setItemStack(nullptr);
        p->dropPlayerItem(held);
        mc->playerController->sendPacketDropItem(held);
    }
    else if (button == 1)
    {
        ItemStack *dropped = held->splitStack(1);
        p->dropPlayerItem(dropped);
        mc->playerController->sendPacketDropItem(dropped);
        if (held->stackSize == 0)
        {
            delete held;
            playerInventory->setItemStack(nullptr);
        }
    }
}

void GuiLegacyCreative::onGuiClosed()
{
    // Creative panels are among the largest UI textures on the 4 MB PS2 GS.
    // Return them as soon as the screen closes so survival crafting and the
    // title panorama are not left competing for their VRAM.
    if (mc != nullptr && mc->renderEngine != nullptr)
    {
        LegacyUiTexture::releaseWithPrefix(mc->renderEngine, "/legacy/creative/");
        mc->renderEngine->releaseTexturesWithPrefix("/legacy/creative/");
    }
    GuiContainer::onGuiClosed();
}

void GuiLegacyCreative::initGui()
{
    if (!mc->playerController->isInCreativeMode())
    {
        EntityPlayer *p = getContainerPlayer();
        if (p == nullptr && mc != nullptr) p = mc->thePlayer;
        if (mc != nullptr && mc->isSplitScreenActive())
            mc->displayPlayerScreen(getOwnerPlayerIndex(), new GuiInventory(p ? p : mc->thePlayer));
        else
            mc->displayGuiScreen(new GuiInventory(p ? p : mc->thePlayer));
        return;
    }

    // NOTE: cleanup must run here, not in the constructor: GuiScreen::mc is
    // still null while the constructor runs. initGui() executes after
    // setWorldAndResolution() has bound mc, so the VRAM release really frees
    // the previous screen/world textures before the creative panel uploads.
    legacyReleaseScreenHeadroom(mc->renderEngine);
    xSize = CreativeLayout::PANEL_W;
    ySize = CreativeLayout::PANEL_H;
    GuiContainer::initGui();
    guiLeft = (width - xSize) / 2;
    guiTop = ((height - ySize) * 2) / 5;
    for (GuiButton *button : controlList)
        delete button;
    controlList.clear();

    if (s_tabIcons[0] == nullptr && Block::planks != nullptr)
        s_tabIcons[0] = new ItemStack(Block::planks);
    if (s_tabIcons[1] == nullptr && Item::painting != nullptr)
        s_tabIcons[1] = new ItemStack(Item::painting);
    if (s_tabIcons[2] == nullptr && Item::redstone != nullptr)
        s_tabIcons[2] = new ItemStack(Item::redstone);
    if (s_tabIcons[3] == nullptr && Item::stick != nullptr)
        s_tabIcons[3] = new ItemStack(Item::stick);
    if (s_tabIcons[4] == nullptr && Item::porkCooked != nullptr)
        s_tabIcons[4] = new ItemStack(Item::porkCooked);
    if (s_tabIcons[5] == nullptr && Item::swordDiamond != nullptr)
        s_tabIcons[5] = new ItemStack(Item::swordDiamond);
    if (s_tabIcons[6] == nullptr && Item::potion != nullptr)
        s_tabIcons[6] = new ItemStack(Item::potion);
    if (s_tabIcons[7] == nullptr && Item::bucketLava != nullptr)
        s_tabIcons[7] = new ItemStack(Item::bucketLava);
}

void GuiLegacyCreative::setCategory(int_t tabIndex)
{
    ContainerCreative *container = static_cast<ContainerCreative *>(inventorySlots);
    if (container != nullptr)
    {
        container->setCategory(tabIndex);
        currentScroll = 0.0f;
    }
}

void GuiLegacyCreative::mouseClicked(int_t mouseX, int_t mouseY, int_t button)
{
    const bool legacyCreativeEnabled = (mc == nullptr || mc->gameSettings == nullptr || mc->gameSettings->legacyCreative);
    if (legacyCreativeEnabled && button == 0)
    {
        const int_t tab = tabAtPoint(guiLeft, guiTop, mouseX, mouseY);
        if (tab >= 0)
        {
            setCategory(tab);
            if (mc != nullptr && mc->sndManager != nullptr)
                mc->sndManager->playSoundFX("random.focus", 1.0f, 1.0f);
            return;
        }
    }

    if (button == 0)
    {
        for (int_t dir = -1; dir <= 1; dir += 2)
        {
            if (inArrow(guiLeft, guiTop, mouseX, mouseY, dir) && scrollRows(dir))
            {
                if (mc != nullptr && mc->sndManager != nullptr)
                    mc->sndManager->playSoundFX("random.focus", 1.0f, 1.0f);
                return;
            }
        }
    }

    GuiContainer::mouseClicked(mouseX, mouseY, button);
}

void GuiLegacyCreative::keyTyped(char_t c, int_t key)
{
    if (key == 1 || (mc != nullptr && mc->gameSettings != nullptr && mc->gameSettings->keyBindInventory != nullptr && key == mc->gameSettings->keyBindInventory->keyCode)
#if PLATFORM_WII
        // Y opened this menu, so Y closes it again.
        || (mc != nullptr && mc->gameSettings != nullptr && mc->gameSettings->keyBindCrafting != nullptr && key == mc->gameSettings->keyBindCrafting->keyCode)
#endif
        )
    {
        EntityPlayer *p = getContainerPlayer();
        if (p == nullptr && mc != nullptr) p = mc->thePlayer;
        if (p != nullptr)
            p->closeScreen();
        return;
    }

    const bool legacyCreativeEnabled = (mc == nullptr || mc->gameSettings == nullptr || mc->gameSettings->legacyCreative);
    if (legacyCreativeEnabled &&
        (key == lwjgl::Keyboard::KEY_PRIOR || key == lwjgl::Keyboard::KEY_Q
#if defined(CTR_PLATFORM)
        || key == DS_KEY_L
#endif
        ))
    {
        ContainerCreative *container = static_cast<ContainerCreative *>(inventorySlots);
        if (container != nullptr)
        {
            setCategory((container->getCategory() + kTabCount - 1) % kTabCount);
            if (mc != nullptr && mc->sndManager != nullptr)
                mc->sndManager->playSoundFX("random.focus", 1.0f, 1.0f);
            return;
        }
    }
    else if (legacyCreativeEnabled &&
        (key == lwjgl::Keyboard::KEY_NEXT || key == lwjgl::Keyboard::KEY_TAB
#if defined(CTR_PLATFORM)
        || key == DS_KEY_R
#endif
        ))
    {
        ContainerCreative *container = static_cast<ContainerCreative *>(inventorySlots);
        if (container != nullptr)
        {
            setCategory((container->getCategory() + 1) % kTabCount);
            if (mc != nullptr && mc->sndManager != nullptr)
                mc->sndManager->playSoundFX("random.focus", 1.0f, 1.0f);
            return;
        }
    }
    else if (key == lwjgl::Keyboard::KEY_X || key == lwjgl::Keyboard::KEY_DELETE)
    {
        EntityPlayer *p = getContainerPlayer();
        if (p == nullptr && mc != nullptr) p = mc->thePlayer;
        if (p != nullptr && p->inventory != nullptr && p->inventory->getItemStack() != nullptr)
        {
            delete p->inventory->getItemStack();
            p->inventory->setItemStack(nullptr);
            if (mc != nullptr && mc->sndManager != nullptr)
                mc->sndManager->playSoundFX("random.pop", 0.6f, 0.8f);
            return;
        }
    }

    GuiContainer::keyTyped(c, key);
}

void GuiLegacyCreative::handleMouseInput()
{
    GuiContainer::handleMouseInput();
    int_t wheel = lwjgl::Mouse::getEventDWheel();
    if (wheel == 0)
        return;

    scrollRows(wheel > 0 ? -1 : 1);
}

Slot *GuiLegacyCreative::getControllerNavigationTarget(Slot *selected, int_t dirX, int_t dirY)
{
#if PLATFORM_PS2 || PLATFORM_WII || PLATFORM_PSP
    using namespace CreativeLayout;
    if (selected == nullptr || inventorySlots == nullptr)
        return nullptr;

    if (selected->getInventory() != &inventory)
    {
        // Hotbar slot navigating up into the creative grid
        if (dirY < 0)
        {
            int_t col = selected->slotNumber - GRID_SLOTS;
            if (col < 0) col = 0;
            if (col >= GRID_COLS) col = GRID_COLS - 1;
            return inventorySlots->slots[(GRID_ROWS - 1) * GRID_COLS + col];
        }
        return nullptr;
    }

    const int_t selectedIndex = selected->slotNumber;
    if (selectedIndex < 0 || selectedIndex >= GRID_SLOTS)
        return nullptr;

    const int_t column = selectedIndex % GRID_COLS;
    const int_t row = selectedIndex / GRID_COLS;
    if (dirX != 0)
    {
        const int_t targetColumn = column + dirX;
        if (targetColumn < 0 || targetColumn >= GRID_COLS)
            return selected;
        return inventorySlots->slots[row * GRID_COLS + targetColumn];
    }

    if (dirY < 0)
    {
        if (row > 0)
            return inventorySlots->slots[(row - 1) * GRID_COLS + column];
        scrollRows(-1);
        return selected;
    }

    if (dirY > 0)
    {
        if (row < GRID_ROWS - 1)
            return inventorySlots->slots[(row + 1) * GRID_COLS + column];
        // Bottom row: keep scrolling while there is more list, then step down to the hotbar.
        if (scrollRows(1))
            return selected;
        const int_t hotbarIndex = GRID_SLOTS + (column < HOTBAR_SLOTS ? column : HOTBAR_SLOTS - 1);
        if (hotbarIndex < (int_t)inventorySlots->slots.size())
            return inventorySlots->slots[hotbarIndex];
        return selected;
    }
#endif
    return nullptr;
}

bool GuiLegacyCreative::scrollRows(int_t direction)
{
    if (direction == 0 || inventorySlots == nullptr)
        return false;

    ContainerCreative *container = static_cast<ContainerCreative *>(inventorySlots);
    const int_t rows = container->scrollableRows();
    if (rows <= 0)
        return false;

    const int_t firstRow = (int_t)((double)(currentScroll * (float_t)rows) + 0.5);
    int_t targetRow = firstRow + direction;
    if (targetRow < 0) targetRow = 0;
    if (targetRow > rows) targetRow = rows;
    if (targetRow == firstRow)
        return false;

    currentScroll = (float_t)targetRow / (float_t)rows;
    container->scrollTo(currentScroll);
    return true;
}

void GuiLegacyCreative::drawScreen(int_t mouseXRaw, int_t mouseYRaw, float_t partialTick)
{
    drawScreenScaled(mouseXRaw, mouseYRaw, partialTick);
}

void GuiLegacyCreative::drawScreenScaled(int_t mouseX, int_t mouseY, float_t partialTick)
{
    using namespace CreativeLayout;
    bool pointerScrollingAllowed = true;
#if PLATFORM_PS2
    pointerScrollingAllowed = mc == nullptr || mc->gameSettings == nullptr || !mc->gameSettings->legacyUI;
#endif
    bool clicking = pointerScrollingAllowed && lwjgl::Mouse::isButtonDown(0);
    ContainerCreative *container = static_cast<ContainerCreative *>(inventorySlots);
    const bool canScroll = container != nullptr && container->scrollableRows() > 0;

    // The scrollbar track, a little wider than the art so it is easy to grab.
    const int_t trackLeft = guiLeft + units(SCROLL_X - 18.0f);
    const int_t trackRight = guiLeft + units(SCROLL_X + 18.0f);
    const int_t trackTop = guiTop + units(100.0f);
    const int_t trackBottom = guiTop + units(350.0f);
    const int_t thumbTop = guiTop + units(SCROLL_TOP);
    const int_t thumbBottom = guiTop + units(SCROLL_BOTTOM);

    if (!wasClicking && clicking && canScroll && mouseX >= trackLeft && mouseY >= trackTop
        && mouseX < trackRight && mouseY < trackBottom)
        isScrolling = true;
    if (!clicking)
        isScrolling = false;
    wasClicking = clicking;

    if (isScrolling && canScroll)
    {
        currentScroll = (float_t)(mouseY - thumbTop) / (float_t)(thumbBottom - thumbTop);
        if (currentScroll < 0.0f) currentScroll = 0.0f;
        if (currentScroll > 1.0f) currentScroll = 1.0f;
        container->scrollTo(currentScroll);
    }

    GuiContainer::drawScreen(mouseX, mouseY, partialTick);

    // Tab tooltip while hovering the tabs
    const bool legacyCreativeEnabled = (mc == nullptr || mc->gameSettings == nullptr || mc->gameSettings->legacyCreative);
    if (legacyCreativeEnabled)
    {
        const int_t hoveredTab = tabAtPoint(guiLeft, guiTop, mouseX, mouseY);
        if (hoveredTab >= 0)
            drawCreativeTabTooltip(s_creativeTabNames[hoveredTab], mouseX, mouseY);
    }

    renderColor4f(1.0f, 1.0f, 1.0f, 1.0f);
    renderDisable(RenderCapability::Lighting);
}

void GuiLegacyCreative::drawGuiContainerForegroundLayer()
{
    ContainerCreative *container = static_cast<ContainerCreative *>(inventorySlots);
    const bool legacyCreativeEnabled = (mc == nullptr || mc->gameSettings == nullptr || mc->gameSettings->legacyCreative);
    const int_t curTab = container ? container->getCategory() : 0;
    const char *title = (legacyCreativeEnabled && curTab >= 0 && curTab < kTabCount) ? s_creativeTabNames[curTab] : "Creative";
    // Centred above the item grid.
    const int_t titleW = fontRenderer->getStringWidth(title);
    fontRenderer->drawString(title, (CreativeLayout::PANEL_W - titleW) / 2, CreativeLayout::units(88.0f) - 4, 0x404040);
}

void GuiLegacyCreative::drawGuiContainerBackgroundLayer(float_t)
{
    using namespace CreativeLayout;
    renderColor4f(1.0f, 1.0f, 1.0f, 1.0f);
    renderDisable(RenderCapability::Lighting);

    static int s_panelRecoveryCooldown = 0;
    if (s_panelRecoveryCooldown > 0)
        --s_panelRecoveryCooldown;
    int_t panel = texPanel().resolve(mc->renderEngine);
    if (panel < 0 && s_panelRecoveryCooldown == 0)
    {
        // Self-heal once if something loaded after initGui still left the
        // panel without a VRAM slot: drop transient caches and retry.
        s_panelRecoveryCooldown = 120;
        legacyReleaseScreenHeadroom(mc->renderEngine);
        panel = texPanel().resolve(mc->renderEngine);
    }
    if (panel >= 0)
        legacyDrawUiTexture(panel, guiLeft, guiTop, PANEL_W, PANEL_H, zLevel);
    else
        drawRect(guiLeft, guiTop + units(60.0f), guiLeft + PANEL_W, guiTop + PANEL_H, 0xffc5c5c5);

    drawCategoryTabs(guiLeft, guiTop);

    // Scroll thumb (only when the list is longer than the grid).
    ContainerCreative *container = static_cast<ContainerCreative *>(inventorySlots);
    if (container != nullptr && container->scrollableRows() > 0)
    {
        const int_t size = units(48.0f * 0.59f);
        const int_t cx = guiLeft + units(SCROLL_X);
        const int_t cy = guiTop + units(SCROLL_TOP + (SCROLL_BOTTOM - SCROLL_TOP) * currentScroll);
        const int_t thumb = texThumb().resolve(mc->renderEngine);
        if (thumb >= 0)
            legacyDrawUiTexture(thumb, cx - size / 2, cy - size / 2, size, size, zLevel + 1.0f);
        else
            drawRect(cx - size / 2, cy - size / 2, cx + size / 2, cy + size / 2, 0xffe0e0e0);
    }

    // Scroll arrows: only on the side that still has rows to scroll to.
    if (container != nullptr && container->scrollableRows() > 0)
    {
        const int_t aw = units(ARROW_W) > 1 ? units(ARROW_W) : 1;
        const int_t ah = units(ARROW_H) > 1 ? units(ARROW_H) : 1;
        const int_t tex = texArrow().resolve(mc->renderEngine);
        for (int_t dir = -1; dir <= 1; dir += 2)
        {
            if ((dir < 0 && currentScroll <= 0.0f) || (dir > 0 && currentScroll >= 1.0f))
                continue;
            const int_t ax = guiLeft + units(ARROW_X) - aw / 2;
            const int_t ay = guiTop + units(dir < 0 ? ARROW_UP_Y : ARROW_DOWN_Y) - ah / 2;
            if (tex >= 0 && dir < 0)
                drawUiTextureFlippedY(tex, ax, ay, aw, ah, zLevel + 1.0f);
            else if (tex >= 0)
                legacyDrawUiTexture(tex, ax, ay, aw, ah, zLevel + 1.0f);
            else
                drawRect(ax, ay, ax + aw, ay + ah, 0xffe0c040);
        }
#if PLATFORM_PS2
        fontRenderer->drawStringWithShadow("L1", guiLeft + PANEL_W + 3,
            guiTop + units(ARROW_UP_Y) - 4, 0xffe0e0e0);
        fontRenderer->drawStringWithShadow("R1", guiLeft + PANEL_W + 3,
            guiTop + units(ARROW_DOWN_Y) - 4, 0xffe0e0e0);
#endif
    }
    renderColor4f(1.0f, 1.0f, 1.0f, 1.0f);
}

void GuiLegacyCreative::drawCategoryTabs(int_t guiLeft, int_t guiTop)
{
    using namespace CreativeLayout;
    if (mc != nullptr && mc->gameSettings != nullptr && !mc->gameSettings->legacyCreative)
        return;

    ContainerCreative *container = static_cast<ContainerCreative *>(inventorySlots);
    const int_t selectedTab = container ? container->getCategory() : 0;
    RenderEngine *engine = mc->renderEngine;

    // The unselected tabs are part of the panel art; only the selected one is drawn over it.
    if (selectedTab >= 0 && selectedTab < kTabCount)
    {
        const bool first = selectedTab == 0;
        const bool last = selectedTab == kTabCount - 1;
        const int_t tex = (first || last ? texTabEdge() : texTab()).resolve(engine);
        const float artX = first ? 0.0f : (last ? ART_W - 71.0f : TAB_PITCH * static_cast<float>(selectedTab) - 1.8f);
        const float artW = (first || last) ? 71.0f : 74.0f;
        const float artH = (first || last) ? 65.0f : 67.0f;
        const int_t x0 = guiLeft + units(artX);
        const int_t x1 = guiLeft + units(artX + artW);
        const int_t y1 = guiTop + units(artH);
        if (tex >= 0 && last)
            drawUiTextureFlippedX(tex, x0, guiTop, x1 - x0, y1 - guiTop, zLevel + 1.0f);
        else if (tex >= 0)
            legacyDrawUiTexture(tex, x0, guiTop, x1 - x0, y1 - guiTop, zLevel + 1.0f);
        else
            drawRect(x0, guiTop, x1, y1, 0xffc5c5c5);
    }

    bool fallbackLighting = false;
    for (int_t t = 0; t < kTabCount; ++t)
    {
        const float centreX = TAB_PITCH * static_cast<float>(t) + TAB_PITCH * 0.5f;
        const float centreY = TAB_ICON_Y;
        // Selected tab's icon sits higher. Whole units only, so the lift never rounds away.
        const int_t lift = (t == selectedTab) ? (units(3.0f) > 1 ? units(3.0f) : 1) : 0;
        const int_t tex = texTabIcon(t).resolve(engine);
        if (tex >= 0)
        {
            int_t w = units(kTabIconArt[t].w * kTabIconArt[t].scale);
            int_t h = units(kTabIconArt[t].h * kTabIconArt[t].scale);
            if (w < 1) w = 1;
            if (h < 1) h = 1;
            legacyDrawUiTexture(tex, guiLeft + units(centreX) - w / 2, guiTop + units(centreY) - h / 2 - lift, w, h, zLevel + 2.0f);
        }
        else if (s_tabIcons[t] != nullptr)
        {
            // No icon art at all: draw the item the tab used to show. One
            // lighting setup covers every fallback tab instead of paying for
            // eight full state setups per frame.
            if (!fallbackLighting)
            {
                renderEnable(RenderCapability::Lighting);
                RenderHelper::enableGUIStandardItemLighting();
                fallbackLighting = true;
            }
            creativeItemRenderer->renderItemIntoGUI(fontRenderer, mc->renderEngine, s_tabIcons[t],
                                                    guiLeft + units(centreX) - 8, guiTop + units(centreY) - 8 - lift);
        }
    }
    if (fallbackLighting)
    {
        RenderHelper::disableStandardItemLighting();
        renderDisable(RenderCapability::Lighting);
    }

    // Tab shoulder hints
#if PLATFORM_PS2
    fontRenderer->drawStringWithShadow("L2", guiLeft - 14, guiTop + units(20.0f), 0xffe0e0e0);
    fontRenderer->drawStringWithShadow("R2", guiLeft + PANEL_W + 3, guiTop + units(20.0f), 0xffe0e0e0);
#elif PLATFORM_3DS
    fontRenderer->drawStringWithShadow("L", guiLeft - 10, guiTop + units(20.0f), 0xffe0e0e0);
    fontRenderer->drawStringWithShadow("R", guiLeft + PANEL_W + 3, guiTop + units(20.0f), 0xffe0e0e0);
#elif PLATFORM_WII
    fontRenderer->drawStringWithShadow("L", guiLeft - 10, guiTop + units(20.0f), 0xffe0e0e0);
    fontRenderer->drawStringWithShadow("R", guiLeft + PANEL_W + 3, guiTop + units(20.0f), 0xffe0e0e0);
#else
    fontRenderer->drawStringWithShadow("Q", guiLeft - 9, guiTop + units(20.0f), 0xffe0e0e0);
    fontRenderer->drawStringWithShadow("Tab", guiLeft + PANEL_W + 3, guiTop + units(20.0f), 0xffe0e0e0);
#endif
}

void GuiLegacyCreative::drawCreativeTabTooltip(const char *text, int_t x, int_t y)
{
    if (text == nullptr || fontRenderer == nullptr)
        return;

    int_t textW = fontRenderer->getStringWidth(text);
    int_t tx = x + 10;
    int_t ty = y - 12;
    if (tx + textW + 6 > width)
        tx = width - textW - 6;
    if (ty < 4)
        ty = 4;

    renderPushMatrix();
    renderTranslate(static_cast<float_t>(tx), static_cast<float_t>(ty), 0.0f);
    renderScale(kTooltipScale, kTooltipScale, 1.0f);
    const auto box = [this](int a, int b, int c, int d, int color) { drawRect(a, b, c, d, color); };
    drawLegacyTooltipBox(box, -4, -5, textW + 4, 13);
    fontRenderer->drawString(text, 0, 0, 0xffffffff);
    renderPopMatrix();
}

void GuiLegacyCreative::actionPerformed(GuiButton *button)
{
    if (button->id == 0)
        mc->displayGuiScreen(new GuiAchievements(mc->statFileWriter));
    else if (button->id == 1)
        mc->displayGuiScreen(new GuiStats(this, mc->statFileWriter));
}
