#pragma once

#ifdef PS2_PLATFORM

#include "net/minecraft/src/GuiYesNo.h"

class GuiButton;

// Aviso previo al splitscreen: el modo es experimental. "Continue" arranca la
// partida de 2 jugadores; "Cancel" sigue en 1 jugador. El modal lo controla el
// pad 2 (el mismo que lo abrió).
class GuiSplitScreenWarning : public GuiYesNo
{
public:
    GuiSplitScreenWarning();
    void drawScreen(int_t mouseX, int_t mouseY, float_t partialTick) override;
    void onGuiClosed() override;

protected:
    void actionPerformed(GuiButton *button) override;
};

#endif // PS2_PLATFORM
