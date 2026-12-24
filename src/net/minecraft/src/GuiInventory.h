#pragma once

#include "GuiContainer.h"

class EntityPlayer;

// net.minecraft.src.GuiInventory
class GuiInventory : public GuiContainer
{
public:
	// allowInCreative: Wii opens the survival inventory from creative mode
	// (X) instead of redirecting to the creative menu (Y).
	GuiInventory(EntityPlayer *player, bool allowInCreative = false);

	void initGui() override;
	void updateScreen() override;
	void onGuiClosed() override;
	bool isSlotNavigable(const Slot *slot) const override;

protected:
	void drawGuiContainerForegroundLayer() override;

public:
	void drawScreen(int_t mouseX, int_t mouseY, float_t partialTick) override;

protected:
	void drawGuiContainerBackgroundLayer(float_t partialTick) override;
	void actionPerformed(GuiButton *button) override;
	void keyTyped(char_t c, int_t key) override;

private:
	void displayDebuffEffects();
	// Legacy layout: armor column, player box, 3x9 storage and hotbar, with the
	// 2x2 crafting moved to the separate legacy crafting screen. Only used when
	// Legacy UI and Legacy Crafting are both on.
	bool useLegacyLayout() const;
	void applySlotLayout(bool legacy);
	void drawLegacyPanel(int_t left, int_t top);

	EntityPlayer *inventoryPlayer;
	bool allowInCreative;
	float_t xSize_lo;
	float_t ySize_lo;
};
