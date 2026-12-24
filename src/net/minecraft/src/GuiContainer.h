#pragma once

#include "GuiScreen.h"

#include <string>
#include <vector>

class Container;
class Slot;
class RenderItem;
class InventoryPlayer;
class EntityPlayer;
class ItemStack;

// net.minecraft.src.GuiContainer
class GuiContainer : public GuiScreen
{
	friend class TooManyItems;
public:
	GuiContainer(Container *container, bool ownsContainer = false, EntityPlayer *player = nullptr);
	virtual ~GuiContainer();

	EntityPlayer *getContainerPlayer() const;
	void setContainerPlayer(EntityPlayer *player);
	int getOwnerPlayerIndex() const override;

	void initGui() override;
	void drawScreen(int_t mouseX, int_t mouseY, float_t partialTick) override;

protected:
	virtual void drawGuiContainerForegroundLayer();
	virtual void drawGuiContainerBackgroundLayer(float_t partialTick) = 0;
	// Item icons that render in 3D (full blocks) can overhang a 16x16 slot.
	// Screens may return a factor < 1 to inset just those icons while leaving
	// stack counts and durability bars at their normal size.
	virtual float_t getSlotItemScale(Slot *slot) const { (void)slot; return 1.0f; }
	// Draws an item icon (and its count/durability overlay) with the same
	// renderer the container slots use. Used by GUIs that draw previews
	// outside a Slot (the merchant trade rows).
	void drawItemStack(ItemStack *stack, int_t x, int_t y);
#if defined(CTR_PLATFORM)
	// Dual-screen fit (see GuiContainer.cpp): screen chrome that lives
	// ABOVE the xSize/ySize body -- the creative menu's category tabs --
	// reserves this much vertical room in the fit so it stays on the panel.
	virtual int_t containerPanelFitTopReserve() const { return 0; }
#endif

private:
	void drawSlotInventory(Slot *slot);

public:
	// Public for the console D-pad slot navigation (ContainerSlotNavigator),
	// which has to ask which slot the simulated cursor is over before it can
	// step to the next one. Sharing the click path's own hit test is what keeps
	// the two from disagreeing about where a slot ends.
	Slot *getSlotAtPosition(int_t mouseX, int_t mouseY);
	// A container can keep controller navigation inside a specialized slot grid.
	// Returning nullptr uses the normal geometric navigation.
	virtual Slot *getControllerNavigationTarget(Slot *selected, int_t dirX, int_t dirY);
	// False for slots a screen keeps in its container but never shows (the
	// legacy inventory hides the 2x2 crafting slots), so D-pad navigation and
	// the initial selection skip them.
	virtual bool isSlotNavigable(const Slot *slot) const;
	// Screens that lay out in finer units than the GUI scale (the villager trading
	// screen draws at physical-pixel size) return < 1: everything inside the panel
	// pass is drawn scaled by this and positioned in 1/scale units. Hint rows and
	// buttons stay in normal GUI units.
	virtual float_t containerUiScale() const { return 1.0f; }
	// True when the screen draws its own cursor/highlight for this slot, so the
	// white hover wash and the slot cursor are skipped.
	virtual bool usesCustomSlotHighlight(const Slot *) const { return false; }
	// False skips only the white hover wash; the controller slot cursor still draws.
	virtual bool usesSlotHoverFill(const Slot *) const { return true; }
	// A screen can supply its own button hint row. Return true after filling
	// buttons/actions (parallel lists); false keeps the default row.
	virtual bool buildHintRow(bool /*carrying*/, bool /*overItem*/, const std::string & /*kX*/, const std::string & /*kY*/,
	                          std::vector<std::string> & /*buttons*/, std::vector<std::string> & /*actions*/) { return false; }
	virtual void handleMouseClick(Slot *slot, int_t slotId, int_t button, bool shift);

private:
	bool getIsMouseOverSlot(Slot *slot, int_t mouseX, int_t mouseY);

protected:
	void mouseClicked(int_t x, int_t y, int_t button) override;
	void mouseMovedOrUp(int_t x, int_t y, int_t button) override;
	void keyTyped(char_t c, int_t key) override;

public:
	void onGuiClosed() override;
	bool doesGuiPauseGame() override;
	void updateScreen() override;
	bool allowsPlatformPointerInput() const override { return true; }

private:
	static RenderItem *itemRenderer;

protected:
	int_t xSize;
	int_t ySize;
	int_t guiLeft;
	int_t guiTop;
	EntityPlayer *m_containerPlayer;

public:
	Container *inventorySlots;

private:
	bool ownsInventorySlots;
};
