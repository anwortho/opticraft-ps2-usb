#include "GuiLoadTexturePacksMenu.h"
#include "GuiButton.h"
#include "Minecraft.h"
#include "FontRenderer.h"
#include "GuiLoadTexturePacksList.h"
#include "platform/PlatformConfig.h"

#if PLATFORM_PS2 || PLATFORM_WII
#include "platform/Input.h"
#endif

GuiLoadTexturePacksMenu::GuiLoadTexturePacksMenu(GuiScreen *parent)
    : parentScreen(parent)
{
}

void GuiLoadTexturePacksMenu::initGui()
{
    controlList.clear();

    int_t btnW = 200;
    int_t btnH = 20;
    int_t centerX = width / 2 - btnW / 2;
    int_t startY = height / 4 + 30;

#if PLATFORM_PC
    controlList.push_back(new GuiButton(1, centerX, startY, btnW, btnH, "Load from File..."));
#else
    controlList.push_back(new GuiButton(1, centerX, startY, btnW, btnH, "Load from Device (Recommended)"));
    controlList.push_back(new GuiButton(2, centerX, startY + 28, btnW, btnH, "Load from USB Storage"));
    controlList.push_back(new GuiButton(3, centerX, startY + 70, btnW, btnH, "Back"));
#endif
#if PLATFORM_PC
    controlList.push_back(new GuiButton(3, centerX, startY + 42, btnW, btnH, "Back"));
#endif
}

void GuiLoadTexturePacksMenu::actionPerformed(GuiButton *button)
{
    if (!button->enabled)
        return;

    if (button->id == 1) // Device
    {
        mc->displayGuiScreen(new GuiLoadTexturePacksList(this, GuiLoadTexturePacksList::Source::Device));
    }
    else if (button->id == 2) // USB
    {
        mc->displayGuiScreen(new GuiLoadTexturePacksList(this, GuiLoadTexturePacksList::Source::USB));
    }
    else if (button->id == 3) // Back
    {
        mc->displayGuiScreen(parentScreen);
    }
}

void GuiLoadTexturePacksMenu::keyTyped(char_t c, int_t key)
{
    if (key == 1) // ESC
    {
        mc->displayGuiScreen(parentScreen);
        return;
    }
    GuiScreen::keyTyped(c, key);
}

void GuiLoadTexturePacksMenu::handleSpecializedMenuInput()
{
#if PLATFORM_PS2 || PLATFORM_WII
    const PlatformTextInputSnapshot pad = platformTextInputSnapshot(platformMenuPad());
    if ((pad.pressed & (PLATFORM_TEXT_BACK | PLATFORM_TEXT_CLOSE)) != 0)
    {
        mc->displayGuiScreen(parentScreen);
        return;
    }
#endif
}

void GuiLoadTexturePacksMenu::drawScreen(int_t mouseX, int_t mouseY, float_t partialTick)
{
    drawDefaultBackground();

    drawCenteredString(fontRenderer, "Load Texture Packs (.ochpack / .zip)", width / 2, 25, 0xFFFFFF);
#if PLATFORM_PC
    drawCenteredString(fontRenderer, std::string("\xc2\xa7") + "7Choose a texture pack file from your computer", width / 2, 40, 0x888888);
#else
    drawCenteredString(fontRenderer, std::string("\xc2\xa7") + "7Select the storage location to scan for texture packs", width / 2, 40, 0x888888);
#endif

    GuiScreen::drawScreen(mouseX, mouseY, partialTick);
}
