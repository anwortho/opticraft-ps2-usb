#include "GuiInventory.h"
#include "ContainerSlotNavigator.h"
#include "EntityPlayer.h"
#include "EntityPlayerSP.h"
#include "AchievementList.h"
#include "FontRenderer.h"
#include "RenderEngine.h"
#include "RenderHelper.h"
#include "RenderManager.h"
#include "GuiAchievements.h"
#include "GuiStats.h"
#include "GuiButton.h"
#include "StatCollector.h"
#include "PotionEffect.h"
#include "Potion.h"
#include "PlayerController.h"
#include "platform/PlatformConfig.h"
#include "GuiContainerCreative.h"
#include "Minecraft.h"
#include "GameSettings.h"
#include "KeyBinding.h"
#include "Container.h"
#include "Slot.h"
#include "net/minecraft/src/legacy/LegacyCraftingScreen.h"
#include "net/minecraft/src/legacy/LegacyUiTexture.h"
#include "pc/lwjgl/Keyboard.h"
#include "platform/RenderAPI.h"
#include <cmath>


GuiInventory::GuiInventory(EntityPlayer *player, bool allowInCreativeValue)
	: GuiContainer(player->inventorySlots, false, player)
	, inventoryPlayer(player)
	, allowInCreative(allowInCreativeValue)
	, xSize_lo(0.0f)
	, ySize_lo(0.0f)
{
	field_948_f = true;
	player->addStat(AchievementList::openInventory, 1);
}

void GuiInventory::initGui()
{
	for (GuiButton *button : controlList)
		delete button;
	controlList.clear();
	EntityPlayer *p = inventoryPlayer ? inventoryPlayer : (mc ? mc->thePlayer : nullptr);
	if (mc->playerController->isInCreativeMode() && !allowInCreative)
	{
		if (mc != nullptr && mc->isSplitScreenActive())
			mc->displayPlayerScreen(getOwnerPlayerIndex(), GuiContainerCreative::create(p ? p : mc->thePlayer));
		else
			mc->displayGuiScreen(GuiContainerCreative::create(p ? p : mc->thePlayer));
		return;
	}

	GuiContainer::initGui();
	{
		const bool legacyLayout = useLegacyLayout();
		applySlotLayout(legacyLayout);
		xSize = legacyLayout ? 184 : 176;
		ySize = legacyLayout ? 186 : 166;
		guiLeft = (width - xSize) / 2;
		guiTop = (height - ySize) / 2;
		if (legacyLayout && mc != nullptr && mc->renderEngine != nullptr)
		{
			legacyReleaseScreenHeadroom(mc->renderEngine);
		}
	}
#if !PLATFORM_3DS
	// En 3DS jamas desplazamos el panel: la version portatil no dibuja los
	// iconos de efectos a la izquierda (ver displayDebuffEffects mas abajo),
	// y el desplazamiento a 160 dejaba el inventario descentrado en una
	// pantalla de 400px con efectos activos.
	if (p != nullptr && !p->getActivePotionEffects().empty())
		guiLeft = 160 + (width - xSize - 200) / 2;
#endif
}

bool GuiInventory::useLegacyLayout() const
{
	return mc != nullptr && mc->gameSettings != nullptr &&
		mc->gameSettings->legacyUI && mc->gameSettings->legacyCrafting;
}

bool GuiInventory::isSlotNavigable(const Slot *slot) const
{
	// Slots 0-4 are the crafting result and 2x2 grid; the legacy layout hides them.
	return slot != nullptr && slot->isVisible() &&
		!(useLegacyLayout() && slot->slotNumber < 5);
}

void GuiInventory::applySlotLayout(bool legacy)
{
	if (inventorySlots == nullptr)
		return;
	for (int_t n = 0; n < 45; ++n)
	{
		Slot *slot = inventorySlots->getSlot(n);
		if (slot == nullptr)
			continue;
		int_t x, y;
		if (n == 0)
		{
			x = legacy ? -3000 : 144;
			y = legacy ? -3000 : 36;
		}
		else if (n <= 4)
		{
			const int_t i = n - 1;
			x = legacy ? -3000 : 88 + (i % 2) * 18;
			y = legacy ? -3000 : 26 + (i / 2) * 18;
		}
		else if (n <= 8)
		{
			x = legacy ? 55 : 8;
			y = (legacy ? 12 : 8) + (n - 5) * 18;
		}
		else if (n <= 35)
		{
			const int_t i = n - 9;
			x = (legacy ? 12 : 8) + (i % 9) * 18;
			y = (legacy ? 99 : 84) + (i / 9) * 18;
		}
		else
		{
			x = (legacy ? 12 : 8) + (n - 36) * 18;
			y = legacy ? 160 : 142;
		}
		slot->xDisplayPosition = x;
		slot->yDisplayPosition = y;
	}
}

void GuiInventory::onGuiClosed()
{
	// The player's container outlives this screen and other screens (the legacy
	// crafting screen) match its slots by the vanilla positions.
	applySlotLayout(false);
	GuiContainer::onGuiClosed();
}

void GuiInventory::drawLegacyPanel(int_t left, int_t top)
{
	// Legacy Console Edition look: light grey face, 3 px white bevel on the
	// top/left, 3 px dark grey on the bottom/right, black outline with the
	// four corner pixels cut off.
	const int_t right = left + xSize;
	const int_t bottom = top + ySize;
	const int_t black = 0xff000000;
	drawRect(left, top, right, bottom, 0xffd3d3d3);
	drawRect(left, top, right - 3, top + 3, 0xffffffff);
	drawRect(left, top, left + 3, bottom - 3, 0xffffffff);
	drawRect(left + 3, bottom - 3, right, bottom, 0xff717171);
	drawRect(right - 3, top + 3, right, bottom, 0xff717171);
	// Outline (without the corner pixels).
	drawRect(left + 1, top - 1, right - 1, top, black);
	drawRect(left + 1, bottom, right - 1, bottom + 1, black);
	drawRect(left - 1, top + 1, left, bottom - 1, black);
	drawRect(right, top + 1, right + 1, bottom - 1, black);
	// Diagonal step that rounds each corner.
	drawRect(left, top, left + 1, top + 1, black);
	drawRect(right - 1, top, right, top + 1, black);
	drawRect(left, bottom - 1, left + 1, bottom, black);
	drawRect(right - 1, bottom - 1, right, bottom, black);

	// Player preview box: dark top/left, white bottom/right, black inside.
	const int_t bx = left + 78;
	const int_t by = top + 11;
	const int_t bw = 53;
	const int_t bh = 72;
	drawRect(bx - 2, by - 2, bx + bw + 2, by + bh + 2, 0xffffffff);
	drawRect(bx - 2, by - 2, bx + bw, by + bh, 0xff525252);
	drawRect(bx, by, bx + bw, by + bh, 0xff000000);

	// Armor, storage and hotbar cells: sunken, dark top/left, white bottom/right.
	for (int_t n = 5; n < 45; ++n)
	{
		Slot *slot = inventorySlots != nullptr ? inventorySlots->getSlot(n) : nullptr;
		if (slot == nullptr)
			continue;
		const int_t cx = left + slot->xDisplayPosition - 1;
		const int_t cy = top + slot->yDisplayPosition - 1;
		drawRect(cx, cy, cx + 18, cy + 18, 0xffffffff);
		drawRect(cx, cy, cx + 17, cy + 17, 0xff525252);
		drawRect(cx + 1, cy + 1, cx + 17, cy + 17, 0xffa3a3a3);
	}
}

void GuiInventory::updateScreen()
{
	if (mc != nullptr && mc->playerController != nullptr && mc->playerController->isInCreativeMode() && !allowInCreative)
	{
		EntityPlayer *p = inventoryPlayer ? inventoryPlayer : (mc ? mc->thePlayer : nullptr);
		if (mc->isSplitScreenActive())
			mc->displayPlayerScreen(getOwnerPlayerIndex(), GuiContainerCreative::create(p ? p : mc->thePlayer));
		else
			mc->displayGuiScreen(GuiContainerCreative::create(p ? p : mc->thePlayer));
	}
}

void GuiInventory::drawGuiContainerForegroundLayer()
{
	if (useLegacyLayout())
		fontRenderer->drawString(StatCollector::translateToLocal("container.inventory"), 11, 88, 0x4e4e4e);
	else
		fontRenderer->drawString(StatCollector::translateToLocal("container.crafting"), 86, 16, 0x404040);
}

void GuiInventory::drawScreen(int_t mouseX, int_t mouseY, float_t partialTick)
{
	GuiContainer::drawScreen(mouseX, mouseY, partialTick);
	xSize_lo = (float_t)mouseX;
	ySize_lo = (float_t)mouseY;
}

void GuiInventory::drawGuiContainerBackgroundLayer(float_t partialTick)
{
	const bool legacyLayout = useLegacyLayout();
	int_t guiX = guiLeft;
	int_t guiY = guiTop;
	if (legacyLayout)
	{
		drawLegacyPanel(guiX, guiY);
	}
	else
	{
		int_t tex = mc->renderEngine->getTexture("/gui/inventory.png");
		renderColor4f(1.0f, 1.0f, 1.0f, 1.0f);
		mc->renderEngine->bindTexture(tex);
		drawTexturedModalRect(guiX, guiY, 0, 0, xSize, ySize);
	}
#if !PLATFORM_3DS
	displayDebuffEffects();
#endif

	renderEnable(RenderCapability::RescaleNormal);
	renderEnable(RenderCapability::ColorMaterial);
	// The 3D player preview needs depth testing to sort its own limbs. The 2D GUI
	// pass reaches here with GL_DEPTH_TEST disabled (drawDefaultBackground leaves it
	// off), so without this the model draws in submission order -- back limbs paint
	// over the front (the "broken z-buffer" look). Clear the depth in this region
	// and enable the test for the model; the slot/item pass below wants it on too,
	// and GuiContainer disables it again before the 2D foreground text.
	renderClear(RenderClearMask::Depth);
	renderEnable(RenderCapability::DepthTest);
	renderPushMatrix();
	const int_t modelX = legacyLayout ? 105 : 51;
	const int_t modelY = legacyLayout ? 80 : 75;
	renderTranslate((float_t)(guiX + modelX), (float_t)(guiY + modelY), 50.0f);
	float_t scale = 30.0f;
	renderScale(-scale, scale, scale);
	renderRotate(180.0f, 0.0f, 0.0f, 1.0f);

	EntityPlayer *renderPlayer = inventoryPlayer ? inventoryPlayer : mc->thePlayer;
	if (renderPlayer == nullptr)
	{
		renderPopMatrix();
		RenderHelper::disableStandardItemLighting();
		renderDisable(RenderCapability::RescaleNormal);
		return;
	}

	float_t savedYawOffset = renderPlayer->renderYawOffset;
	float_t savedYaw       = renderPlayer->rotationYaw;
	float_t savedPitch     = renderPlayer->rotationPitch;
	// The model watches the cursor: the Wii Remote pointer, the stick cursor, or
	// the slot picked with the D-pad.
	float_t lookX = xSize_lo / containerUiScale();
	float_t lookY = ySize_lo / containerUiScale();
#if defined(PS2_PLATFORM) || defined(WII_PLATFORM) || defined(CTR_PLATFORM)
	const ContainerSlotNavigator &navigator = ContainerSlotNavigator::instance(getOwnerPlayerIndex());
	if (navigator.freeCursorActive())
	{
		lookX = (float_t)navigator.cursorX();
		lookY = (float_t)navigator.cursorY();
	}
	else if (navigator.controllerSelectionActive())
	{
		const Slot *slot = navigator.selectedSlot();
		lookX = (float_t)(guiX + slot->xDisplayPosition + 8);
		lookY = (float_t)(guiY + slot->yDisplayPosition + 8);
	}
#endif
	float_t f5 = (float_t)(guiX + modelX) - lookX;
	float_t f6 = (float_t)((guiY + modelY) - 50) - lookY;

	renderRotate(135.0f, 0.0f, 1.0f, 0.0f);
	RenderHelper::enableStandardItemLighting();
	renderRotate(-135.0f, 0.0f, 1.0f, 0.0f);
	renderRotate(-(float_t)std::atan(f6 / 40.0f) * 20.0f, 1.0f, 0.0f, 0.0f);

	renderPlayer->renderYawOffset = (float_t)std::atan(f5 / 40.0f) * 20.0f;
	renderPlayer->rotationYaw     = (float_t)std::atan(f5 / 40.0f) * 40.0f;
	renderPlayer->rotationPitch   = -(float_t)std::atan(f6 / 40.0f) * 20.0f;
	renderPlayer->rotationYawHead = renderPlayer->rotationYaw;
	renderPlayer->entityBrightness = 1.0f;

	renderTranslate(0.0f, renderPlayer->yOffset, 0.0f);
	RenderManager::instance->playerViewY = 180.0f;
	RenderManager::instance->renderEntityWithPosYaw(renderPlayer, 0.0, 0.0, 0.0, 0.0f, 1.0f);

	renderPlayer->entityBrightness = 0.0f;
	renderPlayer->renderYawOffset  = savedYawOffset;
	renderPlayer->rotationYaw      = savedYaw;
	renderPlayer->rotationPitch    = savedPitch;

	renderPopMatrix();
	RenderHelper::disableStandardItemLighting();
	renderDisable(RenderCapability::RescaleNormal);
}

void GuiInventory::displayDebuffEffects()
{
	EntityPlayer *effPlayer = inventoryPlayer ? inventoryPlayer : mc->thePlayer;
	if (effPlayer == nullptr)
		return;
	std::vector<PotionEffect *> effects = effPlayer->getActivePotionEffects();
	if (effects.empty())
		return;

	Potion::initPotions();
	int_t x = guiLeft - 124;
	int_t y = guiTop;
	int_t texture = mc->renderEngine->getTexture("/gui/inventory.png");
	int_t spacing = 33;
	if (effects.size() > 5)
		spacing = 132 / ((int_t)effects.size() - 1);

	for (PotionEffect *effect : effects)
	{
		if (effect == nullptr)
			continue;
		Potion *potion = Potion::getPotion(effect->getPotionID());
		if (potion == nullptr)
			continue;

		renderColor4f(1.0f, 1.0f, 1.0f, 1.0f);
		mc->renderEngine->bindTexture(texture);
		drawTexturedModalRect(x, y, 0, 166, 140, 32);
		if (potion->hasStatusIcon())
		{
			int_t icon = potion->getStatusIconIndex();
			drawTexturedModalRect(x + 6, y + 7, (icon % 8) * 18, 166 + 32 + (icon / 8) * 18, 18, 18);
		}

		std::string name = StatCollector::translateToLocal(potion->getName());
		if (effect->getAmplifier() == 1)
			name += " II";
		else if (effect->getAmplifier() == 2)
			name += " III";
		else if (effect->getAmplifier() == 3)
			name += " IV";

		fontRenderer->drawStringWithShadow(name, x + 28, y + 6, 0xffffff);
		fontRenderer->drawStringWithShadow(Potion::getDurationString(*effect), x + 28, y + 16, 0x7f7f7f);
		y += spacing;
	}
}

void GuiInventory::actionPerformed(GuiButton *button)
{
	if (button->id == 0)
	{
		mc->displayGuiScreen(new GuiAchievements(mc->statFileWriter));
	}
	if (button->id == 1)
	{
		mc->displayGuiScreen(new GuiStats(this, mc->statFileWriter));
	}
}

void GuiInventory::keyTyped(char_t c, int_t key)
{
#if PLATFORM_WII
	// Creative mode: Y switches from the survival inventory to the creative menu.
	if (allowInCreative && mc != nullptr && mc->playerController != nullptr && mc->playerController->isInCreativeMode() &&
		mc->gameSettings != nullptr && mc->gameSettings->keyBindCrafting != nullptr &&
		key == mc->gameSettings->keyBindCrafting->keyCode)
	{
		EntityPlayer *p = inventoryPlayer ? inventoryPlayer : mc->thePlayer;
		if (mc->isSplitScreenActive())
			mc->displayPlayerScreen(getOwnerPlayerIndex(), GuiContainerCreative::create(p));
		else
			mc->displayGuiScreen(GuiContainerCreative::create(p));
		return;
	}
#endif
	if (mc != nullptr && mc->gameSettings != nullptr && mc->gameSettings->legacyUI && mc->gameSettings->legacyCrafting)
	{
		const bool isCraftingKey = (mc->gameSettings->keyBindCrafting != nullptr && key == mc->gameSettings->keyBindCrafting->keyCode) ||
			key == lwjgl::Keyboard::KEY_C;
		if (isCraftingKey)
		{
			EntityPlayer *p = inventoryPlayer ? inventoryPlayer : mc->thePlayer;
			if (p != nullptr)
			{
				if (mc->isSplitScreenActive())
					mc->displayPlayerScreen(getOwnerPlayerIndex(), new LegacyCraftingScreen(p->inventory, p->worldObj, 0, 0, 0, true, p));
				else
					mc->displayGuiScreen(new LegacyCraftingScreen(p->inventory, p->worldObj, 0, 0, 0, true, p));
				return;
			}
		}
	}
	GuiContainer::keyTyped(c, key);
}
