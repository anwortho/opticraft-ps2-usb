#pragma once

#include "GuiContainer.h"

#include "java/Type.h"

class ContainerMerchant;
class EntityPlayer;
class EntityVillager;
class InventoryPlayer;
class ItemStack;
class MerchantOffer;
class Slot;

// net.minecraft.src.GuiMerchant: 26.3 layout with pre-1.8 trading rules.
class GuiMerchant : public GuiContainer
{
public:
	GuiMerchant(InventoryPlayer *inventory, EntityVillager *villager, EntityPlayer *player);
	~GuiMerchant() override = default;

	void initGui() override;
	void drawScreen(int_t mouseX, int_t mouseY, float_t partialTick) override;
	void handleMouseInput() override;
	Slot *getControllerNavigationTarget(Slot *selected, int_t dirX, int_t dirY) override;

protected:
	void handleSpecializedMenuInput() override;
	void drawGuiContainerForegroundLayer() override;
	void drawGuiContainerBackgroundLayer(float_t partialTick) override;
	void mouseClicked(int_t x, int_t y, int_t button) override;

private:
	int_t rowAt(int_t x, int_t y) const;
	bool scrollbarClick(int_t x, int_t y);
	void scrollBy(int_t direction);
	void drawTradeList();
	void drawScrollbar();
	void drawRowTooltip(int_t mouseX, int_t mouseY);
	void drawItemTooltip(ItemStack *stack, int_t mouseX, int_t mouseY);
	void drawLock(int_t x, int_t y);

	ContainerMerchant *merchantContainer;
	EntityVillager *villager;
	int_t mouseX;
	int_t mouseY;
};
