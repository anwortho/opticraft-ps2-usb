#include "client/GuiSplitScreenWarning.h"

#ifdef PS2_PLATFORM

#include "client/Minecraft.h"
#include "client/Ps2SplitScreen.h"
#include "net/minecraft/src/FontRenderer.h"
#include "net/minecraft/src/GuiButton.h"
#include "ps2/input/Ps2PadState.h"

#include <string>
#include <vector>

namespace
{
const char *const kTitulo = "SPLIT-SCREEN IS EXPERIMENTAL";
const char *const kCuerpo =
    "This mode has not been deeply tested and is prone to errors, world corruption, etc. "
    "Continue with 2 players, or cancel to keep playing alone.";
const char *const kBotonContinuar = "Continue";
const char *const kBotonCancelar = "Cancel";

std::vector<std::string> envolverTexto(FontRenderer *font, const std::string &texto, int_t anchoMax)
{
    std::vector<std::string> lineas;
    std::string linea;
    size_t inicio = 0;
    while (inicio < texto.size())
    {
        size_t fin = texto.find(' ', inicio);
        if (fin == std::string::npos)
            fin = texto.size();

        const std::string palabra = texto.substr(inicio, fin - inicio);
        const std::string prueba = linea.empty() ? palabra : linea + " " + palabra;
        if (!linea.empty() && font->getStringWidth(prueba) > anchoMax)
        {
            lineas.push_back(linea);
            linea = palabra;
        }
        else
        {
            linea = prueba;
        }
        inicio = fin + 1;
    }
    if (!linea.empty())
        lineas.push_back(linea);
    return lineas;
}
} // namespace

GuiSplitScreenWarning::GuiSplitScreenWarning()
    : GuiYesNo(nullptr, "", "", kBotonContinuar, kBotonCancelar, 0)
{
}

void GuiSplitScreenWarning::drawScreen(int_t mouseX, int_t mouseY, float_t partialTick)
{
    drawDefaultBackground();

    const int_t centro = width / 2;
    int_t y = height / 6 + 12;
    drawCenteredString(fontRenderer, kTitulo, centro, y, 0xffff55);
    y += 20;

    const std::vector<std::string> lineas = envolverTexto(fontRenderer, kCuerpo, width - 40);
    for (const std::string &linea : lineas)
    {
        drawCenteredString(fontRenderer, linea, centro, y, 0xffffff);
        y += 11;
    }

    GuiScreen::drawScreen(mouseX, mouseY, partialTick);
}

void GuiSplitScreenWarning::actionPerformed(GuiButton *button)
{
    if (button == nullptr || mc == nullptr)
        return;

    Minecraft *minecraft = mc;
    const bool continuar = (button->id == 0);

    // Cerrar primero: onGuiClosed() restaura el pad de menú.
    minecraft->displayGuiScreen(nullptr);

    if (continuar)
        Ps2SplitScreen::joinPlayer2(minecraft);
}

void GuiSplitScreenWarning::onGuiClosed()
{
    GuiYesNo::onGuiClosed();

    if (mc != nullptr)
    {
        mc->setScreenOwnedByPlayer2(false);
        ps2SetMenuPad(0);
        ps2SetMenuOwnerPad(-1);
    }
}

#endif // PS2_PLATFORM
