#pragma once

#include "GuiScreen.h"
#include <string>

class GameSettings;

// net.minecraft.src.GuiVideoSettings
class GuiVideoSettings : public GuiScreen
{
public:
	GuiVideoSettings(GuiScreen *parent, GameSettings *settings);

	void initGui() override;
	void keyTyped(char_t c, int_t key) override;
	void handleSpecializedMenuInput() override;
	bool allowsPlatformPointerInput() const override { return true; }

protected:
	void actionPerformed(GuiButton *button) override;
	bool usesSpecializedMenuNavigation() const override { return true; }

public:
	void drawScreen(int_t mouseX, int_t mouseY, float_t partialTick) override;

private:
	void selectCategory(int_t index);
	void openSelectedCategory();
	void finish();

	GuiScreen *parentScreen;
	GameSettings *guiGameSettings;
	GuiButton *openButton = nullptr;
	int_t selectedCategory = 0;

protected:
	std::string screenTitle;

};
