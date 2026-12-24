#pragma once

#include "GuiScreen.h"

class GameSettings;

class GuiOptiCraftOptions : public GuiScreen
{
public:
	GuiOptiCraftOptions(GuiScreen *parent, GameSettings *settings);

	void initGui() override;
	void drawScreen(int_t mouseX, int_t mouseY, float_t partialTick) override;

protected:
	void keyTyped(char_t c, int_t key) override;
	void actionPerformed(GuiButton *button) override;

private:
	void saveAndClose();

	GuiScreen *parentScreen;
	GameSettings *settings;
};
