#include "GuiMerchant.h"

#include "ContainerMerchant.h"
#include "EntityVillager.h"
#include "FontRenderer.h"
#include "InventoryPlayer.h"
#include "ItemStack.h"
#include "MerchantOffer.h"
#include "Minecraft.h"
#include "NewFeatures.h"
#include "legacy/LegacyUiTexture.h"
#include "OpenGlHelper.h"
#include "RenderEngine.h"
#include "RenderHelper.h"
#include "Slot.h"
#include "StatCollector.h"
#include "pc/lwjgl/Mouse.h"
#include "platform/Input.h"
#include "platform/PlatformCompat.h"
#include "platform/RenderAPI.h"

#include <algorithm>
#include <string>
#include <vector>

namespace
{
constexpr int_t kGuiWidth = 276;
constexpr int_t kGuiHeight = 166;
constexpr int_t kListX = 5;
constexpr int_t kListY = 18;
constexpr int_t kRowWidth = 88;
constexpr int_t kRowHeight = 20;
constexpr int_t kScrollX = 94;
constexpr int_t kScrollWidth = 6;
constexpr int_t kScrollHeight = 140;
constexpr int_t kHandleHeight = 27;

// Atlas layout built by tools/make_newfeatures_pak.py.
constexpr int_t kArrowU = 280;
constexpr int_t kArrowOutU = 292;
constexpr int_t kOutOfStockU = 304;
constexpr int_t kScrollerU = 334;
constexpr int_t kScrollerDisabledU = 342;

static_assert(kListX + 5 + 16 <= kListX + kRowWidth, "merchant buy1 icon exceeds row");
static_assert(kListX + 27 + 16 <= kListX + kRowWidth, "merchant buy2 icon exceeds row");
static_assert(kListX + 65 + 16 <= kListX + kRowWidth, "merchant sell icon exceeds row");
static_assert(kListY + ContainerMerchant::VIEW_ROWS * kRowHeight <= kListY + kScrollHeight,
	"merchant rows exceed scrollbar");
static_assert(kScrollX + kScrollWidth <= kGuiWidth, "merchant scrollbar exceeds panel");
static_assert(kGuiWidth <= 320 && kGuiHeight <= 224,
	"merchant GUI must fit the PS2 4:3 logical canvas");
} // namespace

GuiMerchant::GuiMerchant(InventoryPlayer *inventory, EntityVillager *villager, EntityPlayer *player)
	: GuiContainer(new ContainerMerchant(inventory, villager), true, player)
	, merchantContainer(static_cast<ContainerMerchant *>(inventorySlots))
	, villager(villager)
	, mouseX(0)
	, mouseY(0)
{
	xSize = kGuiWidth;
	ySize = kGuiHeight;
	field_948_f = false;
}

void GuiMerchant::initGui()
{
	if (mc != nullptr && mc->renderEngine != nullptr)
		legacyReleaseScreenHeadroom(mc->renderEngine);
	GuiContainer::initGui();
}

void GuiMerchant::handleMouseInput()
{
	GuiContainer::handleMouseInput();
	const int_t wheel = lwjgl::Mouse::getEventDWheel();
	if (wheel != 0)
		scrollBy(wheel > 0 ? -1 : 1);
}

void GuiMerchant::handleSpecializedMenuInput()
{
#if PLATFORM_PS2 || PLATFORM_WII || PLATFORM_PSP
	if (platformTextInputExclusive())
		return;
	const PlatformTextInputSnapshot input = platformTextInputSnapshot(platformMenuPad());
	if (!input.connected)
		return;

	if ((input.pressed & PLATFORM_TEXT_PREV_PAGE) != 0)
		scrollBy(-1);
	else if ((input.pressed & PLATFORM_TEXT_NEXT_PAGE) != 0)
		scrollBy(1);

	// Right-stick scroll mirrors the shoulder buttons. Keep a small cooldown
	// so a held stick moves one row per step instead of racing the whole list.
	static uint32_t s_lastStickScroll[2] = { 0, 0 };
	const int_t playerIndex = (getOwnerPlayerIndex() == 1) ? 1 : 0;
	const PlatformGamepadSnapshot pad = platformGamepadSnapshot(platformMenuPad());
	const uint32_t now = PlatformCompat::getTicks();
	if (pad.connected && now >= s_lastStickScroll[playerIndex])
	{
		if (pad.rightY > 0.5f)
		{
			scrollBy(1);
			s_lastStickScroll[playerIndex] = now + 180;
		}
		else if (pad.rightY < -0.5f)
		{
			scrollBy(-1);
			s_lastStickScroll[playerIndex] = now + 180;
		}
	}
#endif
}

void GuiMerchant::scrollBy(int_t direction)
{
	if (merchantContainer == nullptr || direction == 0)
		return;
	merchantContainer->setScrollOffset(merchantContainer->getScrollOffset() + direction);
}

void GuiMerchant::drawScreen(int_t mouseX, int_t mouseY, float_t partialTick)
{
	this->mouseX = mouseX;
	this->mouseY = mouseY;
	if (merchantContainer != nullptr)
		merchantContainer->refreshResult();
	GuiContainer::drawScreen(mouseX, mouseY, partialTick);
	drawRowTooltip(mouseX, mouseY);
}

void GuiMerchant::drawGuiContainerBackgroundLayer(float_t partialTick)
{
	(void)partialTick;
	const int_t tex = NewFeatures::merchantTextureId();
	if (tex > 0)
	{
		mc->renderEngine->bindTexture(tex);
		renderColor4f(1.0f, 1.0f, 1.0f, 1.0f);
		drawTexturedModalRect512(guiLeft, guiTop, 0, 0, kGuiWidth, kGuiHeight);
	}
	else
	{
		drawRect(guiLeft, guiTop, guiLeft + kGuiWidth, guiTop + kGuiHeight, 0xFFC6C6C6);
		drawRect(guiLeft + 4, guiTop + 4, guiLeft + kGuiWidth - 4, guiTop + kGuiHeight - 4, 0xFF8B8B8B);
	}
	drawTradeList();
}

void GuiMerchant::drawTradeList()
{
	if (villager == nullptr || merchantContainer == nullptr)
		return;

	const std::vector<MerchantOffer> &offers = villager->getOffers();
	const int_t scroll = merchantContainer->getScrollOffset();
	const int_t selected = merchantContainer->getSelectedOffer();
	const int_t tex = NewFeatures::merchantTextureId();
	const int_t listLeft = guiLeft + kListX;
	const int_t listTop = guiTop + kListY;

	RenderHelper::enableGUIStandardItemLighting();
	renderEnable(RenderCapability::RescaleNormal);
	OpenGlHelper::setLightmapTextureCoords(OpenGlHelper::lightmapTexUnit, 240.0f, 240.0f);
	renderColor4f(1.0f, 1.0f, 1.0f, 1.0f);

	for (int_t row = 0; row < ContainerMerchant::VIEW_ROWS; ++row)
	{
		const int_t index = scroll + row;
		const int_t rowX = listLeft;
		const int_t rowY = listTop + row * kRowHeight;
		const bool hovered = mouseX >= rowX && mouseX < rowX + kRowWidth &&
		                     mouseY >= rowY && mouseY < rowY + kRowHeight;

		if (index >= 0 && index < static_cast<int_t>(offers.size()))
		{
			const MerchantOffer &offer = offers[index];
			if (hovered || index == selected)
			{
				const int_t color = (index == selected) ? 0x60FFFFFF : 0x30FFFFFF;
				drawGradientRect(rowX, rowY, rowX + kRowWidth, rowY + kRowHeight, color, color);
			}

			if (offer.getBuy1() != nullptr)
				drawItemStack(offer.getBuy1(), rowX + 5, rowY + 2);
			if (offer.getBuy2() != nullptr)
				drawItemStack(offer.getBuy2(), rowX + 27, rowY + 2);
			if (offer.getSell() != nullptr)
				drawItemStack(offer.getSell(), rowX + 65, rowY + 2);

			if (tex > 0)
			{
				mc->renderEngine->bindTexture(tex);
				renderColor4f(1.0f, 1.0f, 1.0f, 1.0f);
				drawTexturedModalRect512(rowX + 47, rowY + 6,
				                         offer.isOutOfStock() ? kArrowOutU : kArrowU, 0, 10, 9);
				if (offer.isOutOfStock())
					drawTexturedModalRect512(rowX + 35, rowY - 1, kOutOfStockU, 0, 28, 21);
			}
			else if (offer.isOutOfStock())
			{
				drawRect(rowX + 35, rowY + 2, rowX + 85, rowY + 18, 0x60FF0000);
			}
		}
		else
		{
			drawGradientRect(rowX, rowY, rowX + kRowWidth, rowY + kRowHeight, 0x50000000, 0x50000000);
			drawLock(rowX + 65, rowY + 5);
		}
	}

	renderDisable(RenderCapability::RescaleNormal);
	RenderHelper::disableStandardItemLighting();
	renderDisable(RenderCapability::Lighting);
	renderDisable(RenderCapability::DepthTest);

	drawScrollbar();
}

void GuiMerchant::drawScrollbar()
{
	if (merchantContainer == nullptr)
		return;

	const int_t x = guiLeft + kScrollX;
	const int_t y = guiTop + kListY;
	drawRect(x, y, x + kScrollWidth, y + kScrollHeight, 0x40000000);

	const int_t maxOffset = std::max(0, merchantContainer->getOfferCount() - ContainerMerchant::VIEW_ROWS);
	const int_t tex = NewFeatures::merchantTextureId();
	if (maxOffset <= 0)
	{
		if (tex > 0)
		{
			mc->renderEngine->bindTexture(tex);
			renderColor4f(1.0f, 1.0f, 1.0f, 1.0f);
			drawTexturedModalRect512(x, y, kScrollerDisabledU, 0, kScrollWidth, kHandleHeight);
		}
		else
		{
			drawRect(x, y, x + kScrollWidth, y + kHandleHeight, 0xFF8B8B8B);
		}
		return;
	}

	const int_t travel = kScrollHeight - kHandleHeight;
	const int_t handleY = y + (merchantContainer->getScrollOffset() * travel) / maxOffset;
	if (tex > 0)
	{
		mc->renderEngine->bindTexture(tex);
		renderColor4f(1.0f, 1.0f, 1.0f, 1.0f);
		drawTexturedModalRect512(x, handleY, kScrollerU, 0, kScrollWidth, kHandleHeight);
	}
	else
	{
		drawRect(x, handleY, x + kScrollWidth, handleY + kHandleHeight, 0xFFC6C6C6);
	}
}

void GuiMerchant::drawLock(int_t x, int_t y)
{
	const int_t color = 0xFF9A9A9A;
	drawRect(x + 3, y + 5, x + 9, y + 11, color);
	drawRect(x + 4, y + 2, x + 8, y + 5, color);
	drawRect(x + 3, y + 3, x + 4, y + 6, color);
	drawRect(x + 8, y + 3, x + 9, y + 6, color);
	drawRect(x + 5, y + 7, x + 7, y + 9, 0xFF505050);
}

void GuiMerchant::drawGuiContainerForegroundLayer()
{
	fontRenderer->drawString(StatCollector::translateToLocal("merchant.trades"), 8, 6, 0x404040);
}

void GuiMerchant::mouseClicked(int_t x, int_t y, int_t button)
{
	if (button == 0 || button == 1)
	{
		const int_t row = rowAt(x, y);
		if (row >= 0 && merchantContainer != nullptr)
		{
			Slot *slot = merchantContainer->getViewSlot(row);
			if (slot != nullptr)
			{
				handleMouseClick(slot, slot->slotNumber, button, false);
				return;
			}
		}
		if (scrollbarClick(x, y))
			return;
	}
	GuiContainer::mouseClicked(x, y, button);
}

int_t GuiMerchant::rowAt(int_t x, int_t y) const
{
	const int_t rx = x - guiLeft;
	const int_t ry = y - guiTop;
	if (rx < kListX || rx >= kListX + kRowWidth ||
	    ry < kListY || ry >= kListY + ContainerMerchant::VIEW_ROWS * kRowHeight)
		return -1;
	return (ry - kListY) / kRowHeight;
}

bool GuiMerchant::scrollbarClick(int_t x, int_t y)
{
	const int_t rx = x - guiLeft;
	const int_t ry = y - guiTop;
	if (rx < kScrollX || rx >= kScrollX + kScrollWidth ||
	    ry < kListY || ry >= kListY + kScrollHeight)
		return false;

	if (merchantContainer == nullptr)
		return true;

	const int_t maxOffset = std::max(0, merchantContainer->getOfferCount() - ContainerMerchant::VIEW_ROWS);
	if (maxOffset <= 0)
		return true;

	const int_t travel = kScrollHeight - kHandleHeight;
	int_t rel = ry - kListY - kHandleHeight / 2;
	if (rel < 0)
		rel = 0;
	if (rel > travel)
		rel = travel;
	const int_t newOffset = (rel * maxOffset + travel / 2) / travel;
	merchantContainer->setScrollOffset(newOffset);
	return true;
}

Slot *GuiMerchant::getControllerNavigationTarget(Slot *selected, int_t dirX, int_t dirY)
{
	if (merchantContainer != nullptr && selected != nullptr && dirY != 0)
	{
		const int_t row = merchantContainer->getViewSlotRow(selected);
		if (row == 0 && dirY < 0 && merchantContainer->getScrollOffset() > 0)
		{
			merchantContainer->setScrollOffset(merchantContainer->getScrollOffset() - 1);
			return selected;
		}
		if (row == ContainerMerchant::VIEW_ROWS - 1 && dirY > 0 &&
		    merchantContainer->getScrollOffset() + ContainerMerchant::VIEW_ROWS < merchantContainer->getOfferCount())
		{
			merchantContainer->setScrollOffset(merchantContainer->getScrollOffset() + 1);
			return selected;
		}
	}
	return GuiContainer::getControllerNavigationTarget(selected, dirX, dirY);
}

void GuiMerchant::drawRowTooltip(int_t mouseX, int_t mouseY)
{
	if (villager == nullptr || merchantContainer == nullptr)
		return;

	const int_t row = rowAt(mouseX, mouseY);
	if (row < 0)
		return;

	const MerchantOffer *offer = merchantContainer->getOffer(merchantContainer->getScrollOffset() + row);
	if (offer == nullptr || offer->isOutOfStock())
		return;

	const int_t rowX = guiLeft + kListX;
	const int_t rowY = guiTop + kListY + row * kRowHeight;
	ItemStack *hovered = nullptr;

	if (mouseX >= rowX + 5 && mouseX < rowX + 21 &&
	    mouseY >= rowY + 2 && mouseY < rowY + 18)
		hovered = offer->getBuy1();
	else if (offer->getBuy2() != nullptr && mouseX >= rowX + 27 && mouseX < rowX + 43 &&
	         mouseY >= rowY + 2 && mouseY < rowY + 18)
		hovered = offer->getBuy2();
	else if (offer->getSell() != nullptr && mouseX >= rowX + 65 && mouseX < rowX + 81 &&
	         mouseY >= rowY + 2 && mouseY < rowY + 18)
		hovered = offer->getSell();

	if (hovered != nullptr)
		drawItemTooltip(hovered, mouseX, mouseY);
}

void GuiMerchant::drawItemTooltip(ItemStack *stack, int_t mouseX, int_t mouseY)
{
	if (stack == nullptr)
		return;

	std::vector<std::string> information = stack->getItemNameandInformation();
	if (information.empty())
		return;

	int_t tooltipWidth = 0;
	for (std::size_t i = 0; i < information.size(); ++i)
		tooltipWidth = std::max(tooltipWidth, fontRenderer->getStringWidth(information[i]));

	int_t tooltipX = mouseX + 12;
	int_t tooltipY = mouseY - 12;
	if (tooltipX + tooltipWidth + 6 > width)
		tooltipX = width - tooltipWidth - 6;
	if (tooltipX < 0)
		tooltipX = 0;
	if (tooltipY < 0)
		tooltipY = 0;

	const int_t tooltipHeight = 8 + (static_cast<int_t>(information.size()) - 1) * 10;
	if (tooltipY + tooltipHeight + 6 > height)
		tooltipY = height - tooltipHeight - 6;
	if (tooltipY < 0)
		tooltipY = 0;

	const int_t background = static_cast<int_t>(0xf0100010u);
	drawGradientRect(tooltipX - 3, tooltipY - 4, tooltipX + tooltipWidth + 3, tooltipY - 3, background, background);
	drawGradientRect(tooltipX - 3, tooltipY + tooltipHeight + 3, tooltipX + tooltipWidth + 3, tooltipY + tooltipHeight + 4, background, background);
	drawGradientRect(tooltipX - 3, tooltipY - 3, tooltipX + tooltipWidth + 3, tooltipY + tooltipHeight + 3, background, background);
	drawGradientRect(tooltipX - 4, tooltipY - 3, tooltipX - 3, tooltipY + tooltipHeight + 3, background, background);
	drawGradientRect(tooltipX + tooltipWidth + 3, tooltipY - 3, tooltipX + tooltipWidth + 4, tooltipY + tooltipHeight + 3, background, background);

	const int_t borderTop = 0x505000ff;
	const int_t borderBottom = (borderTop & 0x00fefefe) >> 1 | (borderTop & static_cast<int_t>(0xff000000u));
	drawGradientRect(tooltipX - 3, tooltipY - 2, tooltipX - 2, tooltipY + tooltipHeight + 2, borderTop, borderBottom);
	drawGradientRect(tooltipX + tooltipWidth + 2, tooltipY - 2, tooltipX + tooltipWidth + 3, tooltipY + tooltipHeight + 2, borderTop, borderBottom);
	drawGradientRect(tooltipX - 3, tooltipY - 3, tooltipX + tooltipWidth + 3, tooltipY - 2, borderTop, borderTop);
	drawGradientRect(tooltipX - 3, tooltipY + tooltipHeight + 2, tooltipX + tooltipWidth + 3, tooltipY + tooltipHeight + 3, borderBottom, borderBottom);

	for (std::size_t i = 0; i < information.size(); ++i)
	{
		const std::string line = (i == 0 ? std::string(u8"§f") : std::string(u8"§7")) + information[i];
		fontRenderer->drawStringWithShadow(line, tooltipX, tooltipY, -1);
		if (i == 0)
			tooltipY += 2;
		tooltipY += 10;
	}
}
