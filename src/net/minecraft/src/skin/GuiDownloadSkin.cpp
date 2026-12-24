#include "GuiDownloadSkin.h"
#include "GuiDownloadingSkin.h"
#include "GuiButton.h"
#include "GuiTextField.h"
#include "Minecraft.h"
#include "FontRenderer.h"
#include "SoundManager.h"

#include "VirtualKeyboard.h"
#include "pc/lwjgl/Keyboard.h"

#if PLATFORM_PS2 || PLATFORM_WII
#include "platform/Input.h"
#endif

#include <algorithm>

GuiDownloadSkin::GuiDownloadSkin(GuiScreen *parent)
    : parentScreen(parent)
    , usernameField(nullptr)
    , downloadButton(nullptr)
{
}

GuiDownloadSkin::~GuiDownloadSkin()
{
    delete usernameField;
    usernameField = nullptr;
}

void GuiDownloadSkin::initGui()
{
    controlList.clear();
    delete usernameField;

    lwjgl::Keyboard::enableRepeatEvents(true);

    const int_t boxW = 200;
    const int_t boxH = 20;
    const int_t centerX = width / 2 - boxW / 2;
    const int_t startY = height / 4 + 35;

    usernameField = new GuiTextField(this, fontRenderer, centerX, startY, boxW, boxH, "");
    usernameField->setMaxStringLength(24);
    usernameField->setFocused(true);

    downloadButton = new GuiButton(1, centerX, startY + 36, boxW, boxH, "Download Skin");
    controlList.push_back(downloadButton);
    controlList.push_back(new GuiButton(2, centerX, startY + 64, boxW, boxH, "Cancel"));
}

void GuiDownloadSkin::onGuiClosed()
{
    lwjgl::Keyboard::enableRepeatEvents(false);
}

void GuiDownloadSkin::updateScreen()
{
    if (usernameField != nullptr)
        usernameField->updateCursorCounter();
}

void GuiDownloadSkin::mouseClicked(int_t x, int_t y, int_t button)
{
    GuiScreen::mouseClicked(x, y, button);
    if (usernameField != nullptr)
        usernameField->mouseClicked(x, y, button);
}

void GuiDownloadSkin::keyTyped(char_t c, int_t key)
{
    if (key == 1) // ESC
    {
        mc->displayGuiScreen(parentScreen);
        return;
    }

    if (key == 28 || key == 0x9C || c == '\r' || c == '\n') // ENTER / RETURN
    {
        if (downloadButton != nullptr)
            actionPerformed(downloadButton);
        return;
    }

    if (usernameField != nullptr)
        usernameField->textboxKeyTyped(c, key);
}

void GuiDownloadSkin::actionPerformed(GuiButton *button)
{
    if (!button->enabled)
        return;

    if (mc != nullptr && mc->sndManager != nullptr)
        mc->sndManager->playSoundFX("random.click", 1.0f, 1.0f);

    if (button->id == 1) // Download Skin
    {
        std::string user = usernameField != nullptr ? usernameField->getText() : "";
        while (!user.empty() && (user.front() == ' ' || user.front() == '\t'))
            user.erase(user.begin());
        while (!user.empty() && (user.back() == ' ' || user.back() == '\t'))
            user.pop_back();

        if (user.empty())
        {
            statusMessage = std::string("\xc2\xa7") + "cPlease enter a valid Minecraft username.";
            return;
        }

        mc->displayGuiScreen(new GuiDownloadingSkin(parentScreen, user));
    }
    else if (button->id == 2) // Cancel
    {
        mc->displayGuiScreen(parentScreen);
    }
}

void GuiDownloadSkin::handleSpecializedMenuInput()
{
#if PLATFORM_PS2 || PLATFORM_WII
    // If the virtual keyboard is active, do not consume the controller snapshot
    if (VirtualKeyboard::instance().isActive())
        return;

    const PlatformTextInputSnapshot pad = platformTextInputSnapshot(platformMenuPad());
    if ((pad.pressed & (PLATFORM_TEXT_BACK | PLATFORM_TEXT_CLOSE)) != 0)
    {
        mc->displayGuiScreen(parentScreen);
        return;
    }
#endif
}

void GuiDownloadSkin::drawScreen(int_t mouseX, int_t mouseY, float_t partialTick)
{
    drawDefaultBackground();

    drawCenteredString(fontRenderer, "Download Minecraft Skin (Online)", width / 2, height / 4 - 10, 0xFFFFFF);
    drawCenteredString(fontRenderer, std::string("\xc2\xa7") + "7Enter Minecraft Username:", width / 2, height / 4 + 18, 0xCCCCCC);

    if (usernameField != nullptr)
        usernameField->drawTextBox();

    if (!statusMessage.empty())
    {
        drawCenteredString(fontRenderer, statusMessage, width / 2, height / 4 + 105, 0xFFFFFF);
    }
    else
    {
        drawCenteredString(fontRenderer, std::string("\xc2\xa7") + "8Service: minotar.net (HTTP Port 80) - Requires Network", width / 2, height / 4 + 105, 0x888888);
    }

    GuiScreen::drawScreen(mouseX, mouseY, partialTick);
}
