#include "net/minecraft/src/UiStrings.h"
#include "GuiVideoSettings.h"
#include "GuiGeneralVideoSettings.h"
#include "GuiButton.h"
#include "FontRenderer.h"
#include "GameSettings.h"
#include "StringTranslate.h"
#include "Minecraft.h"
#include "GuiDetailSettingsOF.h"
#include "GuiAnimationSettingsOF.h"
#include "GuiOtherSettingsOF.h"
#include "GuiTexturePacks.h"
#include "GuiPerformanceSettingsOF.h"
#include "GuiQualitySettingsOF.h"
#include "platform/Input.h"
#include "pc/lwjgl/Keyboard.h"
#if PLATFORM_PS2
#include "legacy/GuiPs2TuningSettings.h"
#include "legacy/LegacyOptionsScreen.h"
#endif

#include <algorithm>

namespace
{
struct VideoCategory
{
	const char *name;
	const char *description;
};

const VideoCategory VIDEO_CATEGORIES[] = {
	{"General", "Pocket Optimizations, graphics, view distance, frame rate, GUI scale, and fog."},
	{"Details", "Clouds, trees, sky, weather, and world detail."},
	{"Quality", "Texture quality, colors, smooth biomes, and filtering."},
	{"Animations", "Configure animated textures and particle effects."},
	{"Performance", "Tune chunk updates, loading, and frame pacing."},
	{"Other", "Debug, weather, time, and autosave options."},
	{"Texture Packs", "Install and select texture packs."},
#if PLATFORM_PS2
	// PS2-only live tuning profile; its own section, deliberately not mixed
	// with the render-distance slider (ViewDistancePolicy owns that ladder).
	{"Tuning", "PS2 live performance knobs: budgets, mesh memory, generation, entities."},
#endif
};

constexpr int_t CATEGORY_BUTTON_BASE = 100;
constexpr int_t OPEN_CATEGORY_BUTTON = 200;
constexpr int_t DONE_BUTTON = 201;
constexpr int_t VIDEO_CATEGORY_COUNT = sizeof(VIDEO_CATEGORIES) / sizeof(VIDEO_CATEGORIES[0]);
}

GuiVideoSettings::GuiVideoSettings(GuiScreen *parent, GameSettings *settings)
	: screenTitle(uiText("Video Settings"))
	, parentScreen(parent)
	, guiGameSettings(settings)
{
}

void GuiVideoSettings::initGui()
{
	controlList.clear();
	screenTitle = StringTranslate::getInstance()->translateKey("options.videoTitle");
	const int_t gridWidth = std::min<int_t>(420, std::max<int_t>(1, width - 20));
	const int_t buttonWidth = std::max<int_t>(1, (gridWidth - 10) / 2);
	const int_t gridX = (width - gridWidth) / 2;
	const int_t gridTop = std::max<int_t>(50, (height - 183) / 2 + 20);
	for (int_t index = 0; index < VIDEO_CATEGORY_COUNT; ++index)
	{
		const int_t x = gridX + (index % 2) * (buttonWidth + 10);
		const int_t y = gridTop + (index / 2) * 25;
		controlList.push_back(new GuiButton(CATEGORY_BUTTON_BASE + index,
			x, y, buttonWidth, 20, uiText(VIDEO_CATEGORIES[index].name)));
	}

	const int_t openY = gridTop + 138;
	openButton = new GuiButton(OPEN_CATEGORY_BUTTON, width / 2 - 100, openY,
		200, 20, uiText("Open Section"));
	controlList.push_back(openButton);
	StringTranslate *translate = StringTranslate::getInstance();
	controlList.push_back(new GuiButton(DONE_BUTTON, width / 2 - 100,
		gridTop + 163, translate->translateKey("gui.done")));
	selectCategory(selectedCategory);
}

void GuiVideoSettings::actionPerformed(GuiButton *button)
{
	if (button == nullptr || !button->enabled)
		return;
	if (button->id >= CATEGORY_BUTTON_BASE && button->id < CATEGORY_BUTTON_BASE + VIDEO_CATEGORY_COUNT)
	{
		selectCategory(button->id - CATEGORY_BUTTON_BASE);
		return;
	}
	if (button->id == OPEN_CATEGORY_BUTTON)
	{
		openSelectedCategory();
		return;
	}
	if (button->id == DONE_BUTTON)
		finish();
}

void GuiVideoSettings::selectCategory(int_t index)
{
	if (index < 0 || index >= VIDEO_CATEGORY_COUNT)
		return;
	selectedCategory = index;
	for (GuiButton *button : controlList)
		if (button->id >= CATEGORY_BUTTON_BASE && button->id < CATEGORY_BUTTON_BASE + VIDEO_CATEGORY_COUNT)
			button->setKeyboardSelected(button->id == CATEGORY_BUTTON_BASE + selectedCategory);
}

void GuiVideoSettings::openSelectedCategory()
{
	guiGameSettings->saveOptions();
	switch (selectedCategory)
	{
	case 0: mc->displayGuiScreen(new GuiGeneralVideoSettings(this, guiGameSettings)); break;
	case 1: mc->displayGuiScreen(new GuiDetailSettingsOF(this, guiGameSettings)); break;
	case 2: mc->displayGuiScreen(new GuiQualitySettingsOF(this, guiGameSettings)); break;
	case 3: mc->displayGuiScreen(new GuiAnimationSettingsOF(this, guiGameSettings)); break;
	case 4: mc->displayGuiScreen(new GuiPerformanceSettingsOF(this, guiGameSettings)); break;
	case 5: mc->displayGuiScreen(new GuiOtherSettingsOF(this, guiGameSettings)); break;
	case 6: mc->displayGuiScreen(new GuiTexturePacks(this)); break;
#if PLATFORM_PS2
	case 7: mc->displayGuiScreen(new GuiPs2TuningSettings(this, guiGameSettings)); break;
#endif
	default: break;
	}
}

void GuiVideoSettings::finish()
{
	guiGameSettings->saveOptions();
	mc->displayGuiScreen(parentScreen);
}

void GuiVideoSettings::keyTyped(char_t, int_t key)
{
	if (key == lwjgl::Keyboard::KEY_ESCAPE)
	{
		finish();
		return;
	}
	if (key == lwjgl::Keyboard::KEY_UP)
	{
		selectCategory(selectedCategory - 1);
		return;
	}
	if (key == lwjgl::Keyboard::KEY_DOWN)
	{
		selectCategory(selectedCategory + 1);
		return;
	}
	if (key == lwjgl::Keyboard::KEY_RETURN || key == lwjgl::Keyboard::KEY_SPACE)
		openSelectedCategory();
}

void GuiVideoSettings::handleSpecializedMenuInput()
{
#if PLATFORM_PS2 || PLATFORM_WII || PLATFORM_PSP
	if (platformTextInputExclusive())
		return;
	const PlatformTextInputSnapshot pad = platformTextInputSnapshot(platformMenuPad());
	if (!pad.connected)
		return;
#if PLATFORM_PS2 || PLATFORM_PSP
	if ((pad.pressed & (PLATFORM_TEXT_BACK | PLATFORM_TEXT_CLOSE | PLATFORM_TEXT_SHIFT)) != 0)
	{
		finish();
		return;
	}
#endif
	if ((pad.pressed & PLATFORM_TEXT_UP) != 0)
		selectCategory(selectedCategory - 1);
	else if ((pad.pressed & PLATFORM_TEXT_DOWN) != 0)
		selectCategory(selectedCategory + 1);
#if PLATFORM_PS2 || PLATFORM_PSP
	if ((pad.pressed & PLATFORM_TEXT_TYPE) != 0)
		openSelectedCategory();
#elif PLATFORM_WII
	if (!platformMenuPointerActive() && (pad.pressed & PLATFORM_TEXT_TYPE) != 0)
		openSelectedCategory();
	if ((pad.pressed & PLATFORM_TEXT_BACK) != 0)
		finish();
#endif
#endif
}

void GuiVideoSettings::drawScreen(int_t mouseX, int_t mouseY, float_t partialTick)
{
	drawDefaultBackground();
	drawCenteredString(fontRenderer, screenTitle, width / 2, 20, 0xffffff);
	const int_t gridWidth = std::min<int_t>(420, std::max<int_t>(1, width - 20));
	const int_t descriptionWidth = std::max<int_t>(1, gridWidth - 20);
	const int_t gridTop = std::max<int_t>(50, (height - 183) / 2 + 20);
	drawCenteredString(fontRenderer, uiText(VIDEO_CATEGORIES[selectedCategory].name),
		width / 2, gridTop + 115, 0xFFFFFF);
	drawCenteredString(fontRenderer,
		fontRenderer->trimStringToWidth(uiText(VIDEO_CATEGORIES[selectedCategory].description), descriptionWidth),
		width / 2, gridTop + 130, 0xB0B0B0);
	GuiScreen::drawScreen(mouseX, mouseY, partialTick);
}
