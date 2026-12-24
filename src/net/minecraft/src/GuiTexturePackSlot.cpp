#include "GuiTexturePackSlot.h"
#include "GuiTexturePacks.h"
#include "TexturePackList.h"
#include "TexturePackBase.h"
#include "RenderEngine.h"
#include "FontRenderer.h"
#include "Minecraft.h"
#include "Tessellator.h"
#include "SoundManager.h"
#include "platform/RenderAPI.h"

GuiTexturePackSlot::GuiTexturePackSlot(GuiTexturePacks *guitexturepacks)
	: GuiSlot(guitexturepacks->mc, guitexturepacks->width, guitexturepacks->height, 36, guitexturepacks->height - 54, 36)
	, parentTexturePackGui(guitexturepacks)
{
	setShowSelectionBox(true);
}

int_t GuiTexturePackSlot::getSize()
{
	if (!parentTexturePackGui || !parentTexturePackGui->mc || !parentTexturePackGui->mc->texturePackList)
		return 0;
	return static_cast<int_t>(parentTexturePackGui->mc->texturePackList->getAvailableTexturePacks().size());
}

void GuiTexturePackSlot::elementClicked(int_t index, bool doubleClicked)
{
	if (!parentTexturePackGui || !parentTexturePackGui->mc || !parentTexturePackGui->mc->texturePackList)
		return;

	const auto &list = parentTexturePackGui->mc->texturePackList->getAvailableTexturePacks();
	if (index < 0 || index >= static_cast<int_t>(list.size()))
		return;

	int_t toggleBtnLeft = parentTexturePackGui->width / 2 + 32;
	if (currentMouseX >= toggleBtnLeft || doubleClicked)
	{
		// Clicked right badge or double clicked: apply pack!
		parentTexturePackGui->setSelectedPackIndex(index);
		parentTexturePackGui->applySelectedPack();
	}
	else
	{
		// Single clicked row: select and highlight row
		parentTexturePackGui->setSelectedPackIndex(index);
		if (parentTexturePackGui->mc != nullptr && parentTexturePackGui->mc->sndManager != nullptr)
			parentTexturePackGui->mc->sndManager->playSoundFX("random.click", 1.0f, 1.0f);
	}
}

bool GuiTexturePackSlot::isSelected(int_t index)
{
	if (!parentTexturePackGui)
		return false;
	return index == parentTexturePackGui->getSelectedPackIndex();
}

int_t GuiTexturePackSlot::getContentHeight()
{
	return getSize() * 36;
}

void GuiTexturePackSlot::drawBackground()
{
	if (parentTexturePackGui)
		parentTexturePackGui->drawDefaultBackground();
}

void GuiTexturePackSlot::drawSlot(int_t index, int_t x, int_t y, int_t height, Tessellator *tess)
{
	if (!parentTexturePackGui || !parentTexturePackGui->mc || !parentTexturePackGui->mc->texturePackList)
		return;

	const auto &list = parentTexturePackGui->mc->texturePackList->getAvailableTexturePacks();
	if (index < 0 || index >= static_cast<int_t>(list.size()))
		return;

	TexturePackBase *pack = list[index];
	FontRenderer *fr = parentTexturePackGui->getFont();
	if (!fr)
		return;

	// 1. Draw 32x32 Thumbnail
	pack->bindThumbnailTexture(parentTexturePackGui->mc);
	renderColor4f(1.0f, 1.0f, 1.0f, 1.0f);
	tess->startDrawingQuads();
	tess->setColorOpaque_I(0xffffff);
	tess->addVertexWithUV(x + 2,      y + 34, 0.0, 0.0, 1.0);
	tess->addVertexWithUV(x + 2 + 32, y + 34, 0.0, 1.0, 1.0);
	tess->addVertexWithUV(x + 2 + 32, y + 2,  0.0, 1.0, 0.0);
	tess->addVertexWithUV(x + 2,      y + 2,  0.0, 0.0, 0.0);
	tess->draw();

	// 2. Title & Descriptions
	int_t textX = x + 38;
	std::string title = pack->texturePackFileName;
	parentTexturePackGui->drawString(fr, title, textX, y + 3, 0xFFFFFF);

	std::string desc1 = pack->firstDescriptionLine;
	parentTexturePackGui->drawString(fr, desc1, textX, y + 15, 0x888888);

	std::string desc2 = pack->secondDescriptionLine;
	if (!desc2.empty())
		parentTexturePackGui->drawString(fr, desc2, textX, y + 25, 0x666666);

	// 3. Status Badge on right side of slot
	int_t btnW = 76;
	int_t btnH = 18;
	int_t btnX = x + 216 - btnW;
	int_t btnY = y + 6;

	bool isActive = (parentTexturePackGui->mc->texturePackList->getSelectedTexturePack() == pack);
	int_t bgColor = isActive ? 0x80104510 : 0x80202030;
	int_t borderColor = isActive ? 0xFF28A828 : 0xFF405070;

	parentTexturePackGui->drawRect(btnX, btnY, btnX + btnW, btnY + btnH, bgColor);
	parentTexturePackGui->drawRect(btnX, btnY, btnX + btnW, btnY + 1, borderColor);
	parentTexturePackGui->drawRect(btnX, btnY + btnH - 1, btnX + btnW, btnY + btnH, borderColor);
	parentTexturePackGui->drawRect(btnX, btnY, btnX + 1, btnY + btnH, borderColor);
	parentTexturePackGui->drawRect(btnX + btnW - 1, btnY, btnX + btnW, btnY + btnH, borderColor);

	std::string statusText = isActive ? (std::string("\xc2\xa7") + "a[ ACTIVE ]") : (std::string("\xc2\xa7") + "7[ INACTIVE ]");
	parentTexturePackGui->drawCenteredString(fr, statusText, btnX + btnW / 2, btnY + 5, 0xFFFFFF);
}
