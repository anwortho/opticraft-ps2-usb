#include "GuiMultiplayerLoading.h"
#include "GuiMultiplayer.h"
#include "Minecraft.h"
#include "FontRenderer.h"

GuiMultiplayerLoading::GuiMultiplayerLoading(GuiScreen *parent)
	: parentScreen(parent)
	, frameCount(0)
	, triggered(false)
{
}

void GuiMultiplayerLoading::initGui()
{
	controlList.clear();
}

void GuiMultiplayerLoading::updateScreen()
{
	++frameCount;
	if (frameCount >= 2 && !triggered && mc != nullptr)
	{
		triggered = true;
		mc->displayGuiScreen(new GuiMultiplayer(parentScreen));
	}
}

void GuiMultiplayerLoading::drawScreen(int_t mouseX, int_t mouseY, float_t partialTick)
{
	(void)mouseX;
	(void)mouseY;
	(void)partialTick;

	drawDefaultBackground();

	const int_t modalWidth = 320;
	const int_t modalHeight = 90;
	const int_t x0 = (width - modalWidth) / 2;
	const int_t y0 = (height - modalHeight) / 2;
	const int_t x1 = x0 + modalWidth;
	const int_t y1 = y0 + modalHeight;

	FontRenderer *font = fontRenderer;
	if (font != nullptr)
	{
		drawCenteredString(font, "Multiplayer Load", width / 2, y0 + 14, 0xFFFFAA);
		drawCenteredString(font, "Initializing subsystems and network adapters...", width / 2, y0 + 36, 0xFFFFFF);
		drawCenteredString(font, "Loading may take a few seconds. Please be patient.", width / 2, y0 + 52, 0xCCCCCC);
		drawCenteredString(font, "Network initialization in progress. Please wait...", width / 2, y0 + 66, 0x888888);
	}
}
