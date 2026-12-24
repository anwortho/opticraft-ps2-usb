#pragma once

#include "GuiScreen.h"
#include "MicrosoftAuthFlow.h"

// net.minecraft.src.GuiMicrosoftLogin -- the device-code sign-in screen
// reached from Player Settings (GuiPlayerSettings). It runs the device-code
// flow (MicrosoftAuthFlow) on its own worker thread and shows the user code
// + link until Microsoft answers; no browser is embedded anywhere, which is
// exactly what makes the flow usable on every platform that has the
// transport (desktop with a client id, 3DS with a client id). Where the
// transport is missing (PS2, Wii), the same screen imports an account from
// a PrismLauncher/MultiMC accounts.json -- pure file IO, so it works
// offline on every platform (LauncherAccounts.h).
class GuiMicrosoftLogin : public GuiScreen
{
public:
	explicit GuiMicrosoftLogin(GuiScreen *parent);
	~GuiMicrosoftLogin() override;

	void initGui() override;
	void updateScreen() override;
	void drawScreen(int_t mouseX, int_t mouseY, float_t partialTick) override;

protected:
	void actionPerformed(GuiButton *button) override;
	void keyTyped(char_t c, int_t key) override;

private:
	void rebuildControls();
	void stopFlow();
	void drawWrapped(const std::string &text, int_t x, int_t y, int_t maxWidth, int_t color);

	GuiScreen *parentGui;
	MicrosoftAuthFlow *flow = nullptr;
	MicrosoftAuthFlow::Snapshot lastSnapshot;
	std::string failureText;
	std::string successLabel; // source text of the line shown on success
	bool flowRunning = false;
	bool succeeded = false;
};
