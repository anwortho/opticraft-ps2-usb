#include "GuiContainer.h"
#include "mods/ModManager.h"
#include "java/String.h"
#include "EntityPlayerSP.h"
#include "World.h"
#include "Container.h"
#include "Slot.h"
#include "RenderItem.h"
#include "RenderHelper.h"
#include "InventoryPlayer.h"
#include "StringTranslate.h"
#include "ItemStack.h"
#include "EnumRarity.h"
#include "FontRenderer.h"
#include "legacy/LegacyTooltip.h"
#include "RenderEngine.h"
#include "OpenGlHelper.h"
#include "Minecraft.h"
#include "SoundManager.h"
#include "GameSettings.h"
#include "KeyBinding.h"
#include "legacy/LegacySlotCursor.h"
#include "legacy/LegacyMenuHints.h"
#include "ControlIcon.h"
#include "UiStrings.h"
#include "platform/LegacyControlPromptBackend.h"
#include "PlayerController.h"
#include "platform/RenderAPI.h"
#include "platform/PlatformConfig.h"
#include "pc/lwjgl/Keyboard.h"
#include "pc/lwjgl/Mouse.h"
#include <algorithm>

#if defined(PS2_PLATFORM) || defined(WII_PLATFORM) || defined(CTR_PLATFORM) || PLATFORM_PSP || PLATFORM_PC
#include "ContainerSlotNavigator.h"
#include "legacy/LegacySelectionCursor.h"
#include "platform/Input.h"
#endif

RenderItem *GuiContainer::itemRenderer = new RenderItem();

GuiContainer::GuiContainer(Container *container, bool ownsContainer, EntityPlayer *player)
	: xSize(176)
	, ySize(166)
	, guiLeft(0)
	, guiTop(0)
	, m_containerPlayer(player)
	, inventorySlots(container)
	, ownsInventorySlots(ownsContainer)
{
	if (player != nullptr)
	{
		Minecraft *m = Minecraft::getMinecraft();
		if (m != nullptr && player == m->thePlayer2)
			m_ownerPlayerIndex = 1;
		else
			m_ownerPlayerIndex = 0;
	}
}

EntityPlayer *GuiContainer::getContainerPlayer() const
{
	if (m_containerPlayer != nullptr)
		return m_containerPlayer;
	return mc ? mc->thePlayer : nullptr;
}

void GuiContainer::setContainerPlayer(EntityPlayer *player)
{
	m_containerPlayer = player;
	if (player != nullptr)
	{
		Minecraft *m = Minecraft::getMinecraft();
		if (m != nullptr && player == m->thePlayer2)
			m_ownerPlayerIndex = 1;
		else
			m_ownerPlayerIndex = 0;
	}
}

int GuiContainer::getOwnerPlayerIndex() const
{
	if (m_ownerPlayerIndex >= 0)
		return m_ownerPlayerIndex;
	if (m_containerPlayer != nullptr && mc != nullptr && m_containerPlayer == mc->thePlayer2)
		return 1;
	if (mc != nullptr && mc->isScreenOwnedByPlayer2())
		return 1;
	return 0;
}

GuiContainer::~GuiContainer()
{
#if defined(PS2_PLATFORM) || defined(WII_PLATFORM) || defined(CTR_PLATFORM) || PLATFORM_PC
	// onGuiClosed() is the normal exit, but a container screen can also be
	// destroyed while it is still the one the navigator points at (world change,
	// shutdown), and that pointer is read from the pad poll rather than from a
	// tick -- so it has to stop being live here too.
	ContainerSlotNavigator::instance(getOwnerPlayerIndex()).notifyClosed(this);
#endif

	if (ownsInventorySlots)
	{
		delete inventorySlots;
		inventorySlots = nullptr;
	}
}

void GuiContainer::initGui()
{
	GuiScreen::initGui();
	guiLeft = (width - xSize) / 2;
	guiTop = (height - ySize) / 2;
	EntityPlayer *p = getContainerPlayer();
	if (p != nullptr)
		p->craftingInventory = inventorySlots;
}

#if defined(CTR_PLATFORM)
namespace
{
// The dual-screen bottom panel is 320x240 and the vanilla container panel
// (176x166 at GUI scale 1) sits centered inside it with a bare frame
// around. The container scales to the biggest uniform fit instead, and the
// touch coordinates fold back into logical space so every slot, hover
// and tooltip rect keeps working untouched.
//
// The fit may shrink below 1: screens that carry chrome OUTSIDE their
// xSize/ySize (the creative menu's category tabs sit 22 px above the
// body) overflowed the panel at fit 1, which is how the tabs vanished --
// topReserve reserves that chrome in the divisor so the whole screen fits.
float_t containerPanelFit(int_t canvasW, int_t canvasH, int_t guiW, int_t guiH,
	int_t topReserve)
{
	if (guiW <= 0 || guiH <= 0)
		return 1.0f;
	const float_t availH = canvasH > 4 ? static_cast<float_t>(canvasH - 4) : 1.0f;
	const float_t fitX = static_cast<float_t>(canvasW) / static_cast<float_t>(guiW);
	const float_t fitY = availH / (static_cast<float_t>(guiH) + static_cast<float_t>(topReserve));
	return fitX < fitY ? fitX : fitY;
}

void containerPanelUnfold(float_t &x, float_t &y, int_t canvasW, int_t canvasH, float_t fit,
	float_t liftY)
{
	if (fit <= 1.0f)
		return;
	const float_t cx = static_cast<float_t>(canvasW) * 0.5f;
	const float_t cy = static_cast<float_t>(canvasH) * 0.5f;
	x = (x - cx) / fit + cx;
	y = (y - cy - liftY) / fit + cy;
}
}
#endif

void GuiContainer::drawScreen(int_t mouseX, int_t mouseY, float_t partialTick)
{
	drawDefaultBackground();
	// Optional finer layout grid (see containerUiScale): work in 1/scale units for
	// the whole panel pass and restore the real size before the hint rows.
	const float_t uiScale = containerUiScale();
	const bool scaledUi = uiScale != 1.0f;
	const int_t realWidth = width;
	const int_t realHeight = height;
	const int_t realMouseX = mouseX;
	const int_t realMouseY = mouseY;
	if (scaledUi)
	{
		const float_t inv = 1.0f / uiScale;
		mouseX = static_cast<int_t>(static_cast<float_t>(mouseX) * inv);
		mouseY = static_cast<int_t>(static_cast<float_t>(mouseY) * inv);
		width = static_cast<int_t>(static_cast<float_t>(realWidth) * inv);
		height = static_cast<int_t>(static_cast<float_t>(realHeight) * inv);
		renderPushMatrix();
		renderScale(uiScale, uiScale, 1.0f);
	}
#if defined(CTR_PLATFORM)
	// Fill the panel: the content below scales to the fit, and the mouse
	// folds back into logical space first so hover, tooltips and the
	// buttons GuiScreen::drawScreen draws at the end all line up with the
	// scaled geometry. The body has no early returns, so the push brackets
	// the whole draw. The translate lifts the body by the reserved chrome
	// (topReserve) so a screen with tabs above shows them too.
	const int_t panelTopReserve = containerPanelFitTopReserve();
	const float_t panelFit = containerPanelFit(width, height, xSize, ySize, panelTopReserve);
	const float_t panelLiftY = static_cast<float_t>(panelTopReserve) * panelFit * 0.5f;
	{
		float_t mx = static_cast<float_t>(mouseX);
		float_t my = static_cast<float_t>(mouseY);
		containerPanelUnfold(mx, my, width, height, panelFit, panelLiftY);
		mouseX = static_cast<int_t>(mx);
		mouseY = static_cast<int_t>(my);
	}
	renderPushMatrix();
	renderTranslate(static_cast<float_t>(width) * 0.5f,
		static_cast<float_t>(height) * 0.5f + panelLiftY, 0.0f);
	renderScale(panelFit, panelFit, 1.0f);
	renderTranslate(-static_cast<float_t>(width) * 0.5f, -static_cast<float_t>(height) * 0.5f, 0.0f);
#endif
	int_t guiX = guiLeft;
	int_t guiY = guiTop;

#if defined(PS2_PLATFORM) || defined(WII_PLATFORM) || defined(CTR_PLATFORM) || PLATFORM_PC
	ContainerSlotNavigator &navigator = ContainerSlotNavigator::instance(getOwnerPlayerIndex());
	Slot *controllerSlot = nullptr;
	if (mc->gameSettings != nullptr && mc->gameSettings->legacyUI)
	{
		ContainerSlotNavigator::Layout navigation;
		navigation.guiLeft = guiX;
		navigation.guiTop = guiY;
		navigation.screenWidth = width;
		navigation.screenHeight = height;
		navigation.displayWidth = mc->displayWidth;
		navigation.displayHeight = mc->displayHeight;
		navigator.notifyOpen(this, navigation);
		navigator.notePointerSlot(platformMenuPointerActive() && !suppressesPlatformPointerInput() ? getSlotAtPosition(mouseX, mouseY) : nullptr);
#if defined(WII_PLATFORM)
		// A slot is highlighted from the start unless the Wii Remote is pointing.
		if (!platformMenuPointerActive() && !navigator.controllerSelectionActive() && !navigator.freeCursorActive())
			navigator.activateControllerSelection();
#endif
		if (navigator.controllerSelectionActive())
			controllerSlot = navigator.selectedSlot();
		// While the stick carries the cursor it stands in for the mouse: hover,
		// tooltip and the held stack all follow it.
		if (navigator.freeCursorActive())
		{
			mouseX = navigator.cursorX();
			mouseY = navigator.cursorY();
		}
	}
	else
	{
		navigator.notifyClosed(this);
	}

	Slot *selectedSlot = controllerSlot;
	if (mc == nullptr || !mc->isSplitScreenActive())
	{
		if (navigator.freeCursorActive())
		{
			selectedSlot = getSlotAtPosition(mouseX, mouseY);
			// Off the panel, A drops the held stack and the secondary drops one.
			const bool outside = mouseX < guiX || mouseY < guiY || mouseX >= guiX + xSize || mouseY >= guiY + ySize;
			const bool primary = navigator.consumePrimaryClick();
			const bool secondary = navigator.consumeSecondaryClick();
			if (selectedSlot == nullptr && outside && (primary || secondary))
				handleMouseClick(nullptr, -999, primary ? 0 : 1, false);
			if (selectedSlot != nullptr && primary)
				handleMouseClick(selectedSlot, selectedSlot->slotNumber, 0, false);
			if (selectedSlot != nullptr && secondary)
				handleMouseClick(selectedSlot, selectedSlot->slotNumber, 1, false);
		}
		if (selectedSlot != nullptr && navigator.consumePrimaryClick())
			handleMouseClick(selectedSlot, selectedSlot->slotNumber, 0, false);
		if (selectedSlot != nullptr && navigator.consumeSecondaryClick())
			handleMouseClick(selectedSlot, selectedSlot->slotNumber, 1, false);
		// Pad quick-move: the shift-click transfer with no keyboard involved
		// (PS2 Triangle, Wii Z/2, 3DS R) -- the same slotClick the keyboard
		// path issues for shift+click.
		if (selectedSlot != nullptr && navigator.consumeShiftMoveClick())
			handleMouseClick(selectedSlot, selectedSlot->slotNumber, 0, true);
		if (navigator.consumePointerShiftMove())
		{
			Slot *hovered = getSlotAtPosition(mouseX, mouseY);
			if (hovered != nullptr)
				handleMouseClick(hovered, hovered->slotNumber, 0, true);
		}
	}
	else
	{
		navigator.consumePrimaryClick();
		navigator.consumeSecondaryClick();
		navigator.consumeShiftMoveClick();
		navigator.consumePointerShiftMove();
	}
#endif

	drawGuiContainerBackgroundLayer(partialTick);

#if PLATFORM_GUI_FORCE_DEPTH_DISABLED
	// The console GUI pass starts with depth disabled, but 3D item icons need
	// their own faces depth-sorted before the 2D overlay/foreground pass.
	renderEnable(RenderCapability::DepthTest);
	renderDepthMask(true);
	renderDepthFunc(RenderCompare::LessEqual);
#endif

	RenderHelper::enableGUIStandardItemLighting();

	renderPushMatrix();
	renderTranslate((float_t)guiX, (float_t)guiY, 0.0f);
	renderColor4f(1.0f, 1.0f, 1.0f, 1.0f);
	renderEnable(RenderCapability::RescaleNormal);
	OpenGlHelper::setLightmapTextureCoords(OpenGlHelper::lightmapTexUnit, 240.0f, 240.0f);
	renderColor4f(1.0f, 1.0f, 1.0f, 1.0f);

	Slot *hoveredSlot = nullptr;
	for (int_t i = 0; i < (int_t)inventorySlots->slots.size(); i++)
	{
		Slot *slot = inventorySlots->slots[i];
		// Dormant slot sets of tabbed containers stay mounted; only visible
		// slots may draw or own hover/controller highlight.
		if (slot == nullptr || !slot->isVisible())
			continue;
		drawSlotInventory(slot);
#if defined(PS2_PLATFORM) || defined(WII_PLATFORM) || defined(CTR_PLATFORM) || PLATFORM_PC
		const bool selectedByController = slot == controllerSlot;
		const bool selectedByPointer = controllerSlot == nullptr && getIsMouseOverSlot(slot, mouseX, mouseY);
		if (selectedByController || selectedByPointer)
#else
		if (getIsMouseOverSlot(slot, mouseX, mouseY))
#endif
		{
			hoveredSlot = slot;
			if (!usesCustomSlotHighlight(slot) && usesSlotHoverFill(slot))
			{
				renderDisable(RenderCapability::Lighting);
				renderDisable(RenderCapability::DepthTest);
				int_t sx = slot->xDisplayPosition;
				int_t sy = slot->yDisplayPosition;
				drawGradientRect(sx, sy, sx + 16, sy + 16, 0x80ffffff, 0x80ffffff);
				renderEnable(RenderCapability::Lighting);
				renderEnable(RenderCapability::DepthTest);
			}
		}
	}

	EntityPlayer *cp = getContainerPlayer();
	InventoryPlayer *inv = (cp != nullptr) ? cp->inventory : mc->thePlayer->inventory;
	if (inv->getItemStack() != nullptr)
	{
		int_t carriedX = mouseX - guiX - 8;
		int_t carriedY = mouseY - guiY - 8;
#if defined(PS2_PLATFORM) || defined(WII_PLATFORM) || defined(CTR_PLATFORM) || PLATFORM_PC
		if (controllerSlot != nullptr)
		{
			carriedX = controllerSlot->xDisplayPosition;
			carriedY = controllerSlot->yDisplayPosition;
		}
#endif
		renderTranslate(0.0f, 0.0f, 32.0f);
		itemRenderer->renderItemIntoGUI(fontRenderer, mc->renderEngine, inv->getItemStack(), carriedX, carriedY);
		itemRenderer->renderItemOverlayIntoGUI(fontRenderer, mc->renderEngine, inv->getItemStack(), carriedX, carriedY);
	}

#if defined(PS2_PLATFORM) || defined(WII_PLATFORM) || defined(CTR_PLATFORM) || PLATFORM_PC
	if (navigator.freeCursorActive())
	{
		renderDisable(RenderCapability::Lighting);
		renderDisable(RenderCapability::DepthTest);
		legacyDrawSelectionCursorCentered(mc, mouseX - guiX, mouseY - guiY, 20, zLevel + 192.0f);
		renderEnable(RenderCapability::DepthTest);
		renderEnable(RenderCapability::Lighting);
	}
	if (controllerSlot != nullptr && !usesCustomSlotHighlight(controllerSlot))
	{
		renderDisable(RenderCapability::Lighting);
		renderDisable(RenderCapability::DepthTest);
		legacyDrawSlotCursor(mc, controllerSlot, zLevel + 128.0f);
		renderEnable(RenderCapability::DepthTest);
		renderEnable(RenderCapability::Lighting);
	}
#endif

	renderDisable(RenderCapability::RescaleNormal);
	RenderHelper::disableStandardItemLighting();
	renderDisable(RenderCapability::Lighting);
	renderDisable(RenderCapability::DepthTest);
	drawGuiContainerForegroundLayer();

	if (inv->getItemStack() == nullptr && hoveredSlot != nullptr && hoveredSlot->getHasStack())
	{
		ItemStack *hoveredStack = hoveredSlot->getStack();
		std::vector<std::string> information = hoveredStack->getItemNameandInformation();
		if (!information.empty())
		{
			int_t tooltipWidth = 0;
			for (const std::string& line : information)
				tooltipWidth = std::max(tooltipWidth, fontRenderer->getStringWidth(line));

			int_t tooltipX = mouseX - guiX + 12;
			int_t tooltipY = mouseY - guiY - 12;
#if defined(PS2_PLATFORM) || defined(WII_PLATFORM) || defined(CTR_PLATFORM) || PLATFORM_PC
			if (controllerSlot != nullptr)
			{
				tooltipX = controllerSlot->xDisplayPosition + 22;
				tooltipY = controllerSlot->yDisplayPosition - 10;
			}
			if (guiY + tooltipY + 24 > height)
				tooltipY = height - guiY - 24;
			if (guiY + tooltipY < 0)
				tooltipY = -guiY;
#endif
			int_t tooltipHeight = 8;
			if (information.size() > 1)
				tooltipHeight += 2 + (static_cast<int_t>(information.size()) - 1) * 10;

			renderPushMatrix();
			renderTranslate(static_cast<float_t>(tooltipX), static_cast<float_t>(tooltipY), 0.0f);
			renderScale(kTooltipScale, kTooltipScale, 1.0f);
			const auto box = [this](int a, int b, int c, int d, int color) { drawRect(a, b, c, d, color); };
			drawLegacyTooltipBox(box, -4, -5, tooltipWidth + 4, tooltipHeight + 5);

			const char *hex = "0123456789abcdef";
			int_t lineY = 0;
			for (std::size_t i = 0; i < information.size(); ++i)
			{
				std::string line = information[i];
				if (i == 0)
				{
					int_t color = hoveredStack->getRarity().nameColor & 15;
					line = std::string(u8"§") + hex[color] + line;
				}
				else
				{
					line = std::string(u8"§7") + line;
				}

				fontRenderer->drawString(line, 0, lineY, -1);
				lineY += (i == 0) ? 12 : 10;
			}
			renderPopMatrix();
		}
	}

	renderPopMatrix();
	if (scaledUi)
	{
		renderPopMatrix();
		width = realWidth;
		height = realHeight;
		mouseX = realMouseX;
		mouseY = realMouseY;
	}
	GuiScreen::drawScreen(mouseX, mouseY, partialTick);
#if !defined(CTR_PLATFORM)
	// LCE slot hints: a single item offers Take / Exit / Quick Move; a stack of
	// several adds Take All and Take Half. Anything else just offers Exit.
	if (mc != nullptr && mc->gameSettings != nullptr && mc->gameSettings->legacyUI)
	{
		// A and B are the same on every Wii controller; the second click and quick
		// move sit on different buttons per controller, so ask which one is in use.
#if PLATFORM_PS2
		static const std::string kA = "Cross", kB = "Circle";
		std::string kX = "Square", kY = "Triangle";
#else
		static const std::string kA = "A", kB = "B";
		std::string kX = "X", kY = "Y";
#if defined(WII_PLATFORM)
		legacyContainerHintButtons(kX, kY);
#endif
#endif
		const bool overItem = inv->getItemStack() == nullptr && hoveredSlot != nullptr && hoveredSlot->getHasStack();
		const int_t rowY = legacyHintRowY(height, mc->isSplitScreenActive());
		ItemStack *carried = inv->getItemStack();
		std::vector<std::string> customButtons, customActions;
		if (buildHintRow(carried != nullptr, overItem, kX, kY, customButtons, customActions)
			&& !customButtons.empty() && customButtons.size() == customActions.size())
		{
			drawControlHintRow(mc, width, rowY, customButtons.data(), customActions.data(), static_cast<int_t>(customButtons.size()));
		}
		else if (carried != nullptr)
		{
			// Carrying a stack: Place All / Place One (when stack > 1), Exit last.
			if (carried->stackSize > 1)
			{
				const std::string buttons[] = {kA, kX, kB};
				const std::string actions[] = {uiText("Place All"), uiText("Place One"), uiText("Exit")};
				drawControlHintRow(mc, width, rowY, buttons, actions, 3);
			}
			else
			{
				const std::string buttons[] = {kA, kB};
				const std::string actions[] = {uiText("Place All"), uiText("Exit")};
				drawControlHintRow(mc, width, rowY, buttons, actions, 2);
			}
		}
		else if (overItem && hoveredSlot->getStack()->stackSize > 1)
		{
			const std::string buttons[] = {kA, kX, kY, kB};
			const std::string actions[] = {uiText("Take All"), uiText("Take Half"), uiText("Quick Move"), uiText("Exit")};
			drawControlHintRow(mc, width, rowY, buttons, actions, 4);
		}
		else if (overItem)
		{
			const std::string buttons[] = {kA, kY, kB};
			const std::string actions[] = {uiText("Take"), uiText("Quick Move"), uiText("Exit")};
			drawControlHintRow(mc, width, rowY, buttons, actions, 3);
		}
		else
		{
			const std::string buttons[] = {kB};
			const std::string actions[] = {uiText("Exit")};
			drawControlHintRow(mc, width, rowY, buttons, actions, 1);
		}
	}
#endif
	ModManager::getInstance().onDrawContainer(this, mouseX, mouseY);
	renderEnable(RenderCapability::Lighting);
	renderEnable(RenderCapability::DepthTest);
#if defined(CTR_PLATFORM)
	renderPopMatrix();
#endif
}

void GuiContainer::drawGuiContainerForegroundLayer()
{
}

bool GuiContainer::isSlotNavigable(const Slot *slot) const
{
	return slot != nullptr && slot->isVisible();
}

void GuiContainer::drawItemStack(ItemStack *stack, int_t x, int_t y)
{
	if (stack == nullptr)
		return;
	itemRenderer->renderItemIntoGUI(fontRenderer, mc->renderEngine, stack, x, y);
	itemRenderer->renderItemOverlayIntoGUI(fontRenderer, mc->renderEngine, stack, x, y);
}

void GuiContainer::drawSlotInventory(Slot *slot)
{
	int_t x = slot->xDisplayPosition;
	int_t y = slot->yDisplayPosition;
	ItemStack *stack = slot->getStack();
	if (stack == nullptr)
	{
		int_t icon = slot->getBackgroundIconIndex();
		if (icon >= 0)
		{
			renderDisable(RenderCapability::Lighting);
			mc->renderEngine->bindTexture(mc->renderEngine->getTexture("/gui/items.png"));
			drawTexturedModalRect(x, y, (icon % 16) * 16, (icon / 16) * 16, 16, 16);
			renderEnable(RenderCapability::Lighting);
			return;
		}
	}
	const float_t itemScale = getSlotItemScale(slot);
	if (itemScale != 1.0f && stack != nullptr)
	{
		renderPushMatrix();
		renderTranslate(static_cast<float_t>(x + 8), static_cast<float_t>(y + 8), 0.0f);
		renderScale(itemScale, itemScale, 1.0f);
		renderTranslate(-8.0f, -8.0f, 0.0f);
		itemRenderer->renderItemIntoGUI(fontRenderer, mc->renderEngine, stack, 0, 0);
		itemRenderer->renderItemOverlayIntoGUI(fontRenderer, mc->renderEngine, stack, 0, 0);
		renderPopMatrix();
		return;
	}
	itemRenderer->renderItemIntoGUI(fontRenderer, mc->renderEngine, stack, x, y);
	itemRenderer->renderItemOverlayIntoGUI(fontRenderer, mc->renderEngine, stack, x, y);
}

Slot *GuiContainer::getSlotAtPosition(int_t mouseX, int_t mouseY)
{
	for (int_t i = 0; i < (int_t)inventorySlots->slots.size(); i++)
	{
		Slot *slot = inventorySlots->slots[i];
		if (slot != nullptr && slot->isVisible() && getIsMouseOverSlot(slot, mouseX, mouseY))
			return slot;
	}
	return nullptr;
}

Slot *GuiContainer::getControllerNavigationTarget(Slot *, int_t, int_t)
{
	return nullptr;
}

bool GuiContainer::getIsMouseOverSlot(Slot *slot, int_t mouseX, int_t mouseY)
{
	int_t guiX = guiLeft;
	int_t guiY = guiTop;
	int_t rx = mouseX - guiX;
	int_t ry = mouseY - guiY;
	return rx >= slot->xDisplayPosition - 1 && rx < slot->xDisplayPosition + 16 + 1
	    && ry >= slot->yDisplayPosition - 1 && ry < slot->yDisplayPosition + 16 + 1;
}

void GuiContainer::mouseClicked(int_t x, int_t y, int_t button)
{
#if defined(CTR_PLATFORM)
	// Fold the touch point back into the container's logical space: the
	// draw scales the panel up to fit (see drawScreen), so the hit tests
	// need the unscaled coordinates.
	{
		const int_t panelTopReserve = containerPanelFitTopReserve();
		const float_t panelFit = containerPanelFit(width, height, xSize, ySize, panelTopReserve);
		const float_t panelLiftY = static_cast<float_t>(panelTopReserve) * panelFit * 0.5f;
		float_t mx = static_cast<float_t>(x);
		float_t my = static_cast<float_t>(y);
		containerPanelUnfold(mx, my, width, height, panelFit, panelLiftY);
		x = static_cast<int_t>(mx);
		y = static_cast<int_t>(my);
	}
#endif
#if PLATFORM_PS2 || PLATFORM_WII || PLATFORM_3DS || PLATFORM_PSP || PLATFORM_PC
	ContainerSlotNavigator &navigator = ContainerSlotNavigator::instance(getOwnerPlayerIndex());
	const bool pointerActive = platformMenuPointerActive();
	// Console confirm buttons are exposed both as controller input and mouse
	// clicks. When D-pad selection owns the inventory (and the user is not pointing
	// with a hardware pointer like the Wii remote IR sensor), ignore the synthesized
	// mouse edge so the selected slot is activated exactly once.
	if (!pointerActive && !mc->isSplitScreenActive() && mc != nullptr && mc->gameSettings != nullptr && mc->gameSettings->legacyUI
	    && navigator.controllerSelectionActive() && (button == 0 || button == 1))
		return;
	Slot *controllerSlot = nullptr;
	if (navigator.controllerSelectionActive() && !pointerActive)
		controllerSlot = navigator.selectedSlot();
	navigator.notePointerActivity();
#endif
	GuiScreen::mouseClicked(x, y, button);
	if (ModManager::getInstance().onContainerMouseClicked(this, x, y, button))
		return;

	if (button == 0 || button == 1)
	{
		Slot *slot = nullptr;
#if PLATFORM_PS2 || PLATFORM_WII || PLATFORM_3DS || PLATFORM_PSP || PLATFORM_PC
		if (controllerSlot != nullptr)
			slot = controllerSlot;
#endif
		if (slot == nullptr)
			slot = getSlotAtPosition(x, y);

		int_t guiX = guiLeft;
		int_t guiY = guiTop;
		bool outsideGui = x < guiX || y < guiY || x >= guiX + xSize || y >= guiY + ySize;
		int_t slotId = -1;
		if (slot != nullptr) slotId = slot->slotNumber;
		if (outsideGui && slot == nullptr) slotId = -999;
		if (slotId != -1)
		{
			bool shift = slotId != -999 && (lwjgl::Keyboard::isKeyDown(42) || lwjgl::Keyboard::isKeyDown(54));
			handleMouseClick(slot, slotId, button, shift);
		}
	}
}


void GuiContainer::handleMouseClick(Slot *slot, int_t slotId, int_t button, bool shift)
{
	if (slot != nullptr)
	{
		slotId = slot->slotNumber;
		// Selecting, splitting and quick-moving a stack all click here.
		if (mc != nullptr && mc->sndManager != nullptr)
			mc->sndManager->playSoundFX("random.action", 1.0f, 1.0f);
	}
	EntityPlayer *p = getContainerPlayer();
	delete mc->playerController->windowClick(inventorySlots->windowId, slotId, button, shift, p ? p : mc->thePlayer);
}

void GuiContainer::mouseMovedOrUp(int_t x, int_t y, int_t button)
{
#if PLATFORM_PS2 || PLATFORM_WII || PLATFORM_3DS || PLATFORM_PSP || PLATFORM_PC
	// Button release is not pointer motion. Only actual movement should take
	// authority away from the controller-selected slot. Wheel and click events
	// have dx=0 and dy=0 and must not clear the controller slot selection.
	if (button < 0 && (lwjgl::Mouse::getEventDX() != 0 || lwjgl::Mouse::getEventDY() != 0))
		ContainerSlotNavigator::instance(getOwnerPlayerIndex()).notePointerActivity();
#endif
	(void)x;
	(void)y;
	(void)button;
}

void GuiContainer::keyTyped(char_t c, int_t key)
{
	if (ModManager::getInstance().onContainerKeyTyped(c, key))
		return;

	if (key == 1 || key == mc->gameSettings->keyBindInventory->keyCode)
	{
		EntityPlayer *p = getContainerPlayer();
		if (p != nullptr)
			p->closeScreen();
		else
			mc->thePlayer->closeScreen();
	}
}

void GuiContainer::onGuiClosed()
{
#if defined(PS2_PLATFORM) || defined(WII_PLATFORM) || defined(CTR_PLATFORM) || PLATFORM_PC
	// Before the thePlayer guard below: the navigator has to be released even on
	// the paths that return early here.
	ContainerSlotNavigator::instance(getOwnerPlayerIndex()).notifyClosed(this);
#endif

	EntityPlayer *p = getContainerPlayer();
	if (p == nullptr) p = mc->thePlayer;
	if (p == nullptr) return;
	inventorySlots->onCraftGuiClosed(p);
	mc->playerController->closeWindow(inventorySlots->windowId, p);
}

bool GuiContainer::doesGuiPauseGame()
{
	return false;
}

void GuiContainer::updateScreen()
{
	GuiScreen::updateScreen();
	EntityPlayer *p = getContainerPlayer();
	if (p == nullptr) p = mc->thePlayer;
	if (p != nullptr && (!p->isEntityAlive() || p->isDead))
	{
		p->closeScreen();
	}
}
