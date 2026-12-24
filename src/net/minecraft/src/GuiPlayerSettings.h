#pragma once

#include "GuiScreen.h"

#include <string>

class GameSettings;
class GuiTextField;

// net.minecraft.src.GuiPlayerSettings -- the player identity hub reached from
// the main menu, the multiplayer screen and OptiCraft Options. It owns both
// halves of the identity in one place:
//   - the offline player name (GameSettings::playerName), used in
//     singleplayer and on offline servers whenever no Microsoft account is
//     linked;
//   - the linked Microsoft account, imported from a launcher's
//     accounts.json or signed in through the device-code flow, whose
//     profile name keeps replacing the offline name until the account is
//     unlinked.
// The import is pure file IO (the launcher already ran the sign-in chain),
// so the screen works identically on every platform, online transport or
// not.
class GuiPlayerSettings : public GuiScreen
{
public:
	GuiPlayerSettings(GuiScreen *parent, GameSettings *settings);
	~GuiPlayerSettings() override;

	void initGui() override;
	void updateScreen() override;
	void onGuiClosed() override;
	void drawScreen(int_t mouseX, int_t mouseY, float_t partialTick) override;

protected:
	void actionPerformed(GuiButton *button) override;
	void keyTyped(char_t c, int_t key) override;
	void mouseClicked(int_t x, int_t y, int_t button) override;
	void confirmClicked(bool confirmed, int_t id) override;

private:
	void rebuildControls();
	void saveOfflineName();
	void saveAndClose();
	static std::string sanitizeName(const std::string &name);
	int_t drawWrapped(const std::string &text, int_t x, int_t y, int_t maxWidth, int_t color);

	GuiScreen *parentScreen;
	GameSettings *settings;
	GuiTextField *nameField = nullptr;
	// Result of the last import attempt, shown in place of the account
	// notes (green success, red failure) until the screen is rebuilt.
	std::string feedbackText;
	bool feedbackIsError = false;
	// Whether an accounts.json candidate existed when the controls were
	// rebuilt. Only picks the copy under the account state; the Import
	// button itself is always present (probing storage every frame would
	// hammer the memory card / USB stick for a note).
	bool importCandidateFound = false;
};
