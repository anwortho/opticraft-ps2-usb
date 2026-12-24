#include "net/minecraft/src/UiStrings.h"
#include "GuiPlayerSettings.h"

#include <vector>

#include "FontRenderer.h"
#include "GameSettings.h"
#include "GuiButton.h"
#include "GuiMicrosoftLogin.h"
#include "GuiTextField.h"
#include "GuiTextFieldSelector.h"
#include "GuiYesNo.h"
#include "LauncherAccounts.h"
#include "MicrosoftAccount.h"
#include "Minecraft.h"
#include "Session.h"
#include "StringTranslate.h"
#include "pc/lwjgl/Keyboard.h"

namespace
{
constexpr int_t BUTTON_DONE = 0;
constexpr int_t BUTTON_OFFLINE_NAME = 1;
constexpr int_t BUTTON_IMPORT = 2;
constexpr int_t BUTTON_LOGIN = 3;
constexpr int_t BUTTON_UNLINK = 4;

// The note column under the name field; 280px is the width the account
// screens already wrap their copy to (GuiMicrosoftLogin).
constexpr int_t NOTE_MAX_WIDTH = 280;
} // namespace

GuiPlayerSettings::GuiPlayerSettings(GuiScreen *parent, GameSettings *settings)
	: parentScreen(parent)
	, settings(settings)
{
}

GuiPlayerSettings::~GuiPlayerSettings()
{
	delete nameField;
	nameField = nullptr;
}

void GuiPlayerSettings::initGui()
{
	rebuildControls();
}

void GuiPlayerSettings::rebuildControls()
{
	// The button set follows the identity state; clearControlList() owns
	// deletion and mouse capture, so re-entrant rebuilds stay clean.
	clearControlList();
	delete nameField;
	nameField = nullptr;

	const bool linked = MicrosoftAccounts::hasAccount();
	const bool canLogin = MicrosoftAccounts::loginSupported();
	// The candidate probe is storage IO (memory card / USB on the consoles),
	// so it runs once per rebuild and only shapes the account notes below.
	importCandidateFound = LauncherAccounts::hasCandidateFile(MicrosoftAccounts::dataDirectory());

	int_t topY = height / 6 - 8;
	if (topY < 18) topY = 18;

	// The offline field is always visible so the stored name is never a
	// secret, but while an account is linked the profile name owns the
	// identity and the field is shown disabled for reference.
	const std::string offlineName = settings != nullptr ? settings->playerName : std::string("Player");
	nameField = new GuiTextField(this, fontRenderer, width / 2 - 100, topY + 14, 200, 20, offlineName);
	nameField->setMaxStringLength(16);
	nameField->setFocused(false);
	nameField->setEnabled(!linked);
	if (!linked)
		controlList.push_back(new GuiTextFieldSelector(BUTTON_OFFLINE_NAME,
			width / 2 - 100, topY + 14, 200, 20));

	// Actions stack above the always-present Done in top-to-bottom draw
	// order, which is also the controller-navigation order. "Sign in" only
	// exists while nothing is linked (unlinking re-opens it). Import is a
	// fixed entry point on every platform: the copy lands on the player's
	// own storage (a memory card, a USB folder, the launcher's data dir), so
	// a probe that finds nothing yet is exactly the case where the player
	// still has to press it -- the attempt then reports where the file was
	// looked for. It also survives a link because re-importing is how a
	// console renews an expired sign-in after the launcher refreshed the
	// file.
	const int_t buttonX = width / 2 - 100;
	std::vector<GuiButton *> actions;
	if (!linked && canLogin)
		actions.push_back(new GuiButton(BUTTON_LOGIN, buttonX, 0, uiText("Sign in with Microsoft...")));
	actions.push_back(new GuiButton(BUTTON_IMPORT, buttonX, 0, uiText("Import account")));
	if (linked)
		actions.push_back(new GuiButton(BUTTON_UNLINK, buttonX, 0, uiText("Unlink")));
	const int_t doneY = height - 28;
	int_t actionY = doneY - 24 * static_cast<int_t>(actions.size());
	for (GuiButton *action : actions)
	{
		action->yPosition = actionY;
		actionY += 24;
		controlList.push_back(action);
	}
	controlList.push_back(new GuiButton(BUTTON_DONE, buttonX, doneY, uiText("Done")));
}

void GuiPlayerSettings::updateScreen()
{
	GuiScreen::updateScreen();
	if (nameField != nullptr)
		nameField->updateCursorCounter();
}

void GuiPlayerSettings::onGuiClosed()
{
	if (nameField != nullptr)
		nameField->setFocused(false);
}

std::string GuiPlayerSettings::sanitizeName(const std::string &name)
{
	std::string result;
	for (char c : name)
	{
		bool valid = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
			(c >= '0' && c <= '9') || c == '_';
		if (valid && result.size() < 16)
			result.push_back(c);
	}
	return result.empty() ? "Player" : result;
}

void GuiPlayerSettings::saveOfflineName()
{
	if (settings == nullptr)
		return;
	const std::string rawName = nameField != nullptr
		? static_cast<const std::string &>(nameField->getText())
		: settings->playerName;
	const std::string name = sanitizeName(rawName);
	settings->playerName = name;
	if (nameField != nullptr)
		nameField->setText(name);
	if (mc == nullptr || mc->session == nullptr)
		return;
	// A linked account owns the visible name: the offline name is stored for
	// after the unlink, not applied over the account's profile name.
	if (MicrosoftAccounts::hasAccount())
		MicrosoftAccounts::applyToSession(mc->session);
	else
		mc->session->username = name;
}

void GuiPlayerSettings::saveAndClose()
{
	saveOfflineName();
	if (settings != nullptr)
		settings->saveOptions();
	if (mc != nullptr)
		mc->displayGuiScreen(parentScreen);
}

void GuiPlayerSettings::actionPerformed(GuiButton *button)
{
	if (button == nullptr || !button->enabled)
		return;

	if (button->id == BUTTON_OFFLINE_NAME)
	{
		if (nameField != nullptr && nameField->isEnabled)
			nameField->setFocused(true);
		return;
	}
	if (button->id == BUTTON_IMPORT)
	{
		// The launcher already ran the whole Xbox/Minecraft sign-in chain and
		// wrote the tokens, so this is the same pure file IO on every
		// platform. The reader takes the first usable Microsoft account in
		// the file, whatever the launcher marked active.
		std::string error;
		ImportedLauncherAccount imported;
		if (!LauncherAccounts::findAndRead(MicrosoftAccounts::dataDirectory(), imported, error) ||
		    !MicrosoftAccounts::importLauncherAccount(imported, error))
		{
			feedbackText = error;
			feedbackIsError = true;
		}
		else
		{
			feedbackText = uiText("Account imported") + ": " + imported.username;
			feedbackIsError = false;
			// The join handshake reads the stored account directly, but the
			// name every screen shows lives on the session.
			MicrosoftAccounts::applyToSession(mc != nullptr ? mc->session : nullptr);
		}
		rebuildControls();
		return;
	}
	if (button->id == BUTTON_LOGIN)
	{
		if (mc != nullptr)
			mc->displayGuiScreen(new GuiMicrosoftLogin(this));
		return;
	}
	if (button->id == BUTTON_UNLINK)
	{
		if (mc == nullptr)
			return;
		StringTranslate *translate = StringTranslate::getInstance();
		mc->displayGuiScreen(new GuiYesNo(this,
			uiText("Unlink the Microsoft account?"),
			uiText("The offline name is used again."),
			uiText("Unlink"),
			translate->translateKey("gui.cancel"),
			BUTTON_UNLINK));
		return;
	}
	if (button->id == BUTTON_DONE)
		saveAndClose();
}

void GuiPlayerSettings::confirmClicked(bool confirmed, int_t id)
{
	if (id != BUTTON_UNLINK)
		return;
	if (confirmed)
	{
		MicrosoftAccounts::clear();
		feedbackText.clear();
		feedbackIsError = false;
		if (mc != nullptr && mc->session != nullptr && settings != nullptr)
			mc->session->username = settings->playerName;
	}
	if (mc != nullptr)
		mc->displayGuiScreen(this);
}

void GuiPlayerSettings::keyTyped(char_t c, int_t key)
{
	if (key == lwjgl::Keyboard::KEY_ESCAPE || c == '\r' || key == lwjgl::Keyboard::KEY_RETURN)
	{
		saveAndClose();
		return;
	}
	if (nameField != nullptr)
		nameField->textboxKeyTyped(c, key);
}

void GuiPlayerSettings::mouseClicked(int_t x, int_t y, int_t button)
{
	GuiScreen::mouseClicked(x, y, button);
	if (nameField != nullptr)
		nameField->mouseClicked(x, y, button);
}

int_t GuiPlayerSettings::drawWrapped(const std::string &text, int_t x, int_t y, int_t maxWidth, int_t color)
{
	std::size_t position = 0;
	int_t lineY = y;
	while (position < text.size())
	{
		std::size_t end = position;
		std::size_t lastSpace = std::string::npos;
		while (end < text.size() && text[end] != '\n')
		{
			if (text[end] == ' ')
				lastSpace = end;
			end++;
			if (lastSpace != std::string::npos &&
			    fontRenderer->getStringWidth(text.substr(position, end - position)) > maxWidth)
			{
				end = lastSpace;
				break;
			}
		}
		drawString(fontRenderer, text.substr(position, end - position), x, lineY, color);
		lineY += 12;
		if (end < text.size() && text[end] == '\n')
			end++;
		position = end;
	}
	return lineY;
}

void GuiPlayerSettings::drawScreen(int_t mouseX, int_t mouseY, float_t partialTick)
{
	drawDefaultBackground();

	const bool linked = MicrosoftAccounts::hasAccount();
	const bool canImport = importCandidateFound;
	const bool canLogin = MicrosoftAccounts::loginSupported();
	const int_t labelX = width / 2 - 100;
	const int_t left = width / 2 - NOTE_MAX_WIDTH / 2;

	int_t topY = height / 6 - 8;
	if (topY < 18) topY = 18;
	drawCenteredString(fontRenderer, uiText("Player Settings"), width / 2, topY - 12, 0xffffff);

	drawString(fontRenderer, uiText("Offline name"), labelX, topY + 2, 0xa0a0a0);
	if (nameField != nullptr)
		nameField->drawTextBox();

	int_t y = topY + 38;
	if (linked)
		y = drawWrapped(uiText("The account name is in use while it is linked."),
		                left, y, NOTE_MAX_WIDTH, 0x808080);
	else
		y = drawWrapped(uiText("Used in singleplayer and on offline servers."),
		                left, y, NOTE_MAX_WIDTH, 0x808080);

	y += 4;
	drawString(fontRenderer, uiText("Microsoft account"), labelX, y, 0xa0a0a0);
	y += 14;

	if (linked)
	{
		const std::string name = MicrosoftAccounts::account().username;
		const std::string label = uiText("Linked as") + ": ";
		drawString(fontRenderer, label, left, y, 0xa0a0a0);
		drawString(fontRenderer, name, left + fontRenderer->getStringWidth(label), y, 0xffffff);
		y += 14;
	}
	else
	{
		drawString(fontRenderer, uiText("No account linked"), left, y, 0x808080);
		y += 14;
	}

	if (!feedbackText.empty())
	{
		y = drawWrapped(feedbackText, left, y, NOTE_MAX_WIDTH, feedbackIsError ? 0xff5555 : 0x55ff55);
	}
	else if (linked)
	{
		const MicrosoftAccount &account = MicrosoftAccounts::account();
		const bool refreshable = canLogin && !account.msaRefreshToken.empty();
		if (canImport)
		{
			y = drawWrapped(uiText("Imports the first Microsoft account in accounts.json."),
			                left, y, NOTE_MAX_WIDTH, 0x808080);
			y = drawWrapped(uiText("Replaces the linked account."),
			                left, y, NOTE_MAX_WIDTH, 0x808080);
		}
		if (refreshable)
			y = drawWrapped(uiText("Refreshes automatically when it expires."),
			                left, y, NOTE_MAX_WIDTH, 0x808080);
		else if (canImport)
			y = drawWrapped(uiText("Lasts about a day; re-import to renew it."),
			                left, y, NOTE_MAX_WIDTH, 0x808080);
		else
			y = drawWrapped(uiText("Lasts about a day; copy accounts.json to renew it."),
			                left, y, NOTE_MAX_WIDTH, 0x808080);
	}
	else if (canImport)
	{
		y = drawWrapped(uiText("Imports the first Microsoft account in accounts.json."),
		                left, y, NOTE_MAX_WIDTH, 0x808080);
		y = drawWrapped(uiText("Lasts about a day; re-import to renew it."),
		                left, y, NOTE_MAX_WIDTH, 0x808080);
	}
	else if (canLogin)
	{
		y = drawWrapped(uiText("Sign in with a Microsoft account to use your profile name "
		                       "and join online-mode servers."),
		                left, y, NOTE_MAX_WIDTH, 0x808080);
	}
	else
	{
		y = drawWrapped(uiText("Copy accounts.json from your launcher next to the game, "
		                       "then press Import account."),
		                left, y, NOTE_MAX_WIDTH, 0x808080);
	}

	GuiScreen::drawScreen(mouseX, mouseY, partialTick);
}
