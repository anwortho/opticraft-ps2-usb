#include "GuiPlayerList.h"

#include <algorithm>
#include <mutex>

#include "FontRenderer.h"
#include "Gui.h"
#include "GuiButton.h"
#include "GuiSlot.h"
#include "Minecraft.h"
#include "ServerNBTStorage.h"
#include "UiStrings.h"
#include "pc/lwjgl/Keyboard.h"

namespace
{
constexpr int_t BUTTON_DONE = 0;
constexpr int_t BUTTON_PREVIOUS = 1;
constexpr int_t BUTTON_NEXT = 2;
constexpr int_t LIST_TOP = 32;
constexpr int_t LIST_BOTTOM_MARGIN = 64;
constexpr int_t PLAYER_ROW_HEIGHT = 20;
constexpr int_t PLAYER_ROW_WIDTH = 218;
// Even if another producer fills playerNames, the GUI never holds more rows
// than this: the list only draws the visible slice, and the cap keeps the
// snapshot cheap on the memory-tight console targets.
constexpr std::size_t MAX_PLAYER_ROWS = 1024;
} // namespace

class GuiPlayerList::GuiSlotPlayer : public GuiSlot
{
public:
    GuiSlotPlayer(Minecraft *minecraft, int_t width, int_t height, int_t top, int_t bottom,
                  const std::vector<jstring> &players)
        : GuiSlot(minecraft, width, height, top, bottom, PLAYER_ROW_HEIGHT),
          names(players)
    {
    }

    void setPlayers(const std::vector<jstring> &players)
    {
        names = players;
    }

protected:
    int_t getSize() override
    {
        return static_cast<int_t>(names.size());
    }

    void elementClicked(int_t, bool) override
    {
    }

    bool isSelected(int_t) override
    {
        return false;
    }

    void drawBackground() override
    {
        // GuiPlayerList::drawScreen already painted the screen background.
    }

    void drawSlot(int_t index, int_t x, int_t y, int_t height, Tessellator *) override
    {
        if (index < 0 || index >= static_cast<int_t>(names.size()))
            return;

        if ((index & 1) != 0)
            Gui::drawRect(x, y, x + PLAYER_ROW_WIDTH, y + height, 0x24ffffff);

        FontRenderer *font = mc != nullptr ? mc->fontRenderer : nullptr;
        if (font == nullptr)
            return;
        font->drawStringWithShadow(font->trimStringToWidth(names[(std::size_t)index], 200),
                                   x + 4, y + (height - 8) / 2, 0xffffff);
    }

private:
    std::vector<jstring> names;
};

GuiPlayerList::GuiPlayerList(GuiScreen *parent,
                             const std::shared_ptr<ServerNBTStorage> &serverEntry)
    : parentScreen(parent), server(serverEntry), playerSlot(nullptr),
      buttonPrevious(nullptr), buttonNext(nullptr)
{
    refreshPlayers();
}

GuiPlayerList::~GuiPlayerList()
{
    delete playerSlot;
    playerSlot = nullptr;
}

void GuiPlayerList::refreshPlayers()
{
    playerNames.clear();
    serverName.clear();
    playerNamesRevision = 0;
    if (server == nullptr)
        return;

    std::lock_guard<std::mutex> guard(server->stateMutex);
    serverName = server->name;
    playerNamesRevision = server->playerNamesRevision;
    const std::size_t count = std::min(server->playerNames.size(), MAX_PLAYER_ROWS);
    playerNames.reserve(count);
    for (std::size_t i = 0; i < count; ++i)
        playerNames.push_back(server->playerNames[i]);
}

void GuiPlayerList::updateScreen()
{
    if (server == nullptr)
        return;

    std::uint64_t revision = 0;
    {
        std::lock_guard<std::mutex> guard(server->stateMutex);
        revision = server->playerNamesRevision;
    }
    if (revision == playerNamesRevision)
        return;

    refreshPlayers();
    if (playerSlot != nullptr)
        playerSlot->setPlayers(playerNames);
    updateNavigationButtons();
}

void GuiPlayerList::initGui()
{
    clearControlList();
    delete playerSlot;
    playerSlot = nullptr;

    refreshPlayers();

    int_t listBottom = height - LIST_BOTTOM_MARGIN;
    if (listBottom < LIST_TOP + PLAYER_ROW_HEIGHT * 2)
        listBottom = LIST_TOP + PLAYER_ROW_HEIGHT * 2;
    playerSlot = new GuiSlotPlayer(mc, width, height, LIST_TOP, listBottom, playerNames);

    buttonPrevious = new GuiButton(BUTTON_PREVIOUS, width / 2 - 154, height - 52, 150, 20,
                                   uiText("Previous"));
    buttonNext = new GuiButton(BUTTON_NEXT, width / 2 + 4, height - 52, 150, 20,
                               uiText("Next"));
    controlList.push_back(buttonPrevious);
    controlList.push_back(buttonNext);
    controlList.push_back(new GuiButton(BUTTON_DONE, width / 2 - 50, height - 28, 100, 20,
                                        uiText("Done")));
    updateNavigationButtons();
}

void GuiPlayerList::drawScreen(int_t mouseX, int_t mouseY, float_t partialTick)
{
    drawDefaultBackground();

    std::string title = uiText("Players");
    if (!serverName.empty())
        title += " - " + serverName;
    title = fontRenderer->trimStringToWidth(title, width - 40);
    drawCenteredString(fontRenderer, title, width / 2, 20, 0xffffff);

    if (playerSlot != nullptr)
        playerSlot->drawScreen(mouseX, mouseY, partialTick);

    if (playerNames.empty())
    {
        const int_t centerY = (LIST_TOP + height - LIST_BOTTOM_MARGIN) / 2 - 8;
        drawCenteredString(fontRenderer, uiText("No player names available."),
                           width / 2, centerY, 0xa0a0a0);
        drawCenteredString(fontRenderer, uiText("This server only reports the player count."),
                           width / 2, centerY + 12, 0x808080);
    }

    updateNavigationButtons();
    GuiScreen::drawScreen(mouseX, mouseY, partialTick);
}

void GuiPlayerList::updateNavigationButtons()
{
    if (buttonPrevious != nullptr)
        buttonPrevious->enabled = playerSlot != nullptr && playerSlot->canScrollUp();
    if (buttonNext != nullptr)
        buttonNext->enabled = playerSlot != nullptr && playerSlot->canScrollDown();
}

void GuiPlayerList::scrollPage(int_t direction)
{
    if (playerSlot == nullptr)
        return;
    int_t rows = playerSlot->getVisibleRowCount();
    if (rows < 1)
        rows = 1;
    playerSlot->scrollBy(direction * rows);
    updateNavigationButtons();
}

void GuiPlayerList::actionPerformed(GuiButton *button)
{
    if (button == nullptr || !button->enabled)
        return;
    if (button->id == BUTTON_DONE)
    {
        if (mc != nullptr)
            mc->displayGuiScreen(parentScreen);
        return;
    }
    if (button->id == BUTTON_PREVIOUS)
        scrollPage(-1);
    else if (button->id == BUTTON_NEXT)
        scrollPage(1);
}

void GuiPlayerList::keyTyped(char_t c, int_t key)
{
    if (c == 1 || key == lwjgl::Keyboard::KEY_ESCAPE)
    {
        if (mc != nullptr)
            mc->displayGuiScreen(parentScreen);
        return;
    }
    GuiScreen::keyTyped(c, key);
}
