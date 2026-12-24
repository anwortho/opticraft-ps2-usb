#include "GuiCompiledMods.h"

#include "GuiButton.h"
#include "GuiSlot.h"
#include "Minecraft.h"
#include "FontRenderer.h"
#include "SoundManager.h"
#include "ModManager.h"

#include <algorithm>

#if PLATFORM_PS2 || PLATFORM_WII || PLATFORM_PSP
#include "platform/Input.h"
#endif

#include "pc/lwjgl/Keyboard.h"

class GuiSlotCompiledMods : public GuiSlot
{
public:
    explicit GuiSlotCompiledMods(GuiCompiledMods *parentScreen)
        : GuiSlot(parentScreen->mc, parentScreen->width, parentScreen->height,
            36, parentScreen->height - 38, 36)
        , parent(parentScreen)
    {
        setShowSelectionBox(true);
    }

    int_t getSize() override
    {
        return static_cast<int_t>(parent->getCompiledMods().size());
    }

    void elementClicked(int_t index, bool doubleClicked) override
    {
        if (index < 0 || index >= getSize())
            return;
        parent->selectIndex(index);
        if (parent->mc != nullptr && parent->mc->sndManager != nullptr)
            parent->mc->sndManager->playSoundFX("random.click", 1.0f, 1.0f);
        if (doubleClicked)
            parent->addSelectedMod();
    }

    bool isSelected(int_t index) override
    {
        return index == parent->getSelectedIndex();
    }

    int_t getContentHeight() override
    {
        return getSize() * 36;
    }

    void drawBackground() override
    {
        parent->drawDefaultBackground();
    }

    void drawSlot(int_t index, int_t x, int_t y, int_t height, Tessellator *tess) override
    {
        (void)height;
        (void)tess;
        const auto &mods = parent->getCompiledMods();
        if (index < 0 || index >= static_cast<int_t>(mods.size()))
            return;

        const CompiledModInfo &mod = mods[static_cast<std::size_t>(index)];
        FontRenderer *font = parent->getFont();
        if (font == nullptr)
            return;

        std::string title = mod.name + " " + std::string("\xc2\xa7") + "7" + mod.version;
        parent->drawString(font, font->trimStringToWidth(title, 150), x + 4, y + 4, 0xFFFFFF);

        std::string description = mod.description;
        if (!mod.author.empty())
            description += " " + std::string("\xc2\xa7") + "8(" + mod.author + ")";
        parent->drawString(font, font->trimStringToWidth(description, 212), x + 4, y + 18, 0x888888);

        constexpr int_t badgeWidth = 76;
        constexpr int_t badgeHeight = 18;
        const int_t badgeX = x + 216 - badgeWidth;
        const int_t badgeY = y + 6;
        const int_t fill = mod.added ? 0x80104510 : 0x80202030;
        const int_t border = mod.added ? 0xFF28A828 : 0xFF405070;
        parent->drawRect(badgeX, badgeY, badgeX + badgeWidth, badgeY + badgeHeight, fill);
        parent->drawRect(badgeX, badgeY, badgeX + badgeWidth, badgeY + 1, border);
        parent->drawRect(badgeX, badgeY + badgeHeight - 1, badgeX + badgeWidth, badgeY + badgeHeight, border);
        parent->drawRect(badgeX, badgeY, badgeX + 1, badgeY + badgeHeight, border);
        parent->drawRect(badgeX + badgeWidth - 1, badgeY, badgeX + badgeWidth, badgeY + badgeHeight, border);
        parent->drawCenteredString(font, mod.added
            ? (mod.removable ? std::string("\xc2\xa7") + "e[ ADDED ]" : std::string("\xc2\xa7") + "a[ MANAGED ]")
            : std::string("\xc2\xa7") + "b[ AVAILABLE ]",
            badgeX + badgeWidth / 2, badgeY + 5, 0xFFFFFF);
    }

private:
    GuiCompiledMods *parent;
};

GuiCompiledMods::GuiCompiledMods(GuiScreen *parent)
    : parentScreen(parent)
{
}

GuiCompiledMods::~GuiCompiledMods()
{
    delete slotList;
    slotList = nullptr;
}

void GuiCompiledMods::initGui()
{
    compiledMods = ModManager::getInstance().getCompiledMods();
    delete slotList;
    slotList = new GuiSlotCompiledMods(this);
    clearControlList();
    slotList->registerScrollButtons(controlList, 7, 8);

    controlList.push_back(new GuiButton(1, width / 2 - 155, height - 32, 150, 20, "Add to Mod List"));
    addButton = controlList.back();
    controlList.push_back(new GuiButton(2, width / 2 + 5, height - 32, 150, 20, "Back"));
    selectIndex(compiledMods.empty() ? -1 : std::max<int_t>(0, selectedIndex));
}

void GuiCompiledMods::selectIndex(int_t index)
{
    if (compiledMods.empty())
        selectedIndex = -1;
    else
        selectedIndex = std::max<int_t>(0, std::min<int_t>(index,
            static_cast<int_t>(compiledMods.size()) - 1));
    const bool canAdd = selectedIndex >= 0 && selectedIndex < static_cast<int_t>(compiledMods.size()) &&
        (!compiledMods[static_cast<std::size_t>(selectedIndex)].added ||
            compiledMods[static_cast<std::size_t>(selectedIndex)].removable);
    if (addButton != nullptr)
    {
        addButton->enabled = canAdd;
        if (selectedIndex < 0)
            addButton->displayString = "Add to Mod List";
        else
        {
            const CompiledModInfo &mod = compiledMods[static_cast<std::size_t>(selectedIndex)];
            addButton->displayString = !mod.added ? "Add to Mod List" :
                (mod.removable ? "Remove from Mod List" : "Managed Mod");
        }
    }
    if (slotList != nullptr && selectedIndex >= 0)
        slotList->scrollToElement(selectedIndex);
}

void GuiCompiledMods::addSelectedMod()
{
    if (selectedIndex < 0 || selectedIndex >= static_cast<int_t>(compiledMods.size()))
        return;

    CompiledModInfo &mod = compiledMods[static_cast<std::size_t>(selectedIndex)];
    if (mod.added)
    {
        removeSelectedMod();
        return;
    }
    if (mod.added || !ModManager::getInstance().addCompiledMod(mod.id))
        return;
    mod.added = true;
    selectIndex(selectedIndex);
    if (mc != nullptr && mc->sndManager != nullptr)
        mc->sndManager->playSoundFX("random.click", 1.0f, 1.0f);
}

void GuiCompiledMods::removeSelectedMod()
{
    if (selectedIndex < 0 || selectedIndex >= static_cast<int_t>(compiledMods.size()))
        return;

    CompiledModInfo &mod = compiledMods[static_cast<std::size_t>(selectedIndex)];
    if (!mod.added || !mod.removable || !ModManager::getInstance().removeCompiledMod(mod.id))
        return;
    mod.added = false;
    mod.removable = false;
    selectIndex(selectedIndex);
    if (mc != nullptr && mc->sndManager != nullptr)
        mc->sndManager->playSoundFX("random.click", 1.0f, 1.0f);
}

void GuiCompiledMods::actionPerformed(GuiButton *button)
{
    if (button == nullptr || !button->enabled)
        return;
    if (button->id == 1)
    {
        addSelectedMod();
        return;
    }
    if (button->id == 2)
    {
        mc->displayGuiScreen(parentScreen);
        return;
    }
    if (slotList != nullptr)
        slotList->actionPerformed(button);
}

void GuiCompiledMods::keyTyped(char_t c, int_t key)
{
    if (key == 1)
    {
        mc->displayGuiScreen(parentScreen);
        return;
    }
    if (key == lwjgl::Keyboard::KEY_UP)
    {
        selectIndex(selectedIndex - 1);
        return;
    }
    if (key == lwjgl::Keyboard::KEY_DOWN)
    {
        selectIndex(selectedIndex + 1);
        return;
    }
    if (key == lwjgl::Keyboard::KEY_RETURN || key == lwjgl::Keyboard::KEY_SPACE)
    {
        addSelectedMod();
        return;
    }
    GuiScreen::keyTyped(c, key);
}

void GuiCompiledMods::handleSpecializedMenuInput()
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
        mc->displayGuiScreen(parentScreen);
        return;
    }
#endif
    if ((pad.pressed & PLATFORM_TEXT_UP) != 0)
        selectIndex(selectedIndex - 1);
    else if ((pad.pressed & PLATFORM_TEXT_DOWN) != 0)
        selectIndex(selectedIndex + 1);

#if PLATFORM_PS2 || PLATFORM_PSP
    if ((pad.pressed & PLATFORM_TEXT_TYPE) != 0)
        addSelectedMod();
#elif PLATFORM_WII
    if (!platformMenuPointerActive() && (pad.pressed & PLATFORM_TEXT_TYPE) != 0)
        addSelectedMod();
    if ((pad.pressed & PLATFORM_TEXT_BACK) != 0)
        mc->displayGuiScreen(parentScreen);
#endif
#endif
}

void GuiCompiledMods::drawScreen(int_t mouseX, int_t mouseY, float_t partialTick)
{
    if (slotList != nullptr)
        slotList->drawScreen(mouseX, mouseY, partialTick);

    drawCenteredString(fontRenderer, "Compiled Mods", width / 2, 10, 0xFFFFFF);
    drawCenteredString(fontRenderer, std::string("\xc2\xa7") + "7Built into this game binary", width / 2, 23, 0x888888);
    if (compiledMods.empty())
        drawCenteredString(fontRenderer, "No compiled mods are available on this platform.",
            width / 2, height / 2, 0xAAAAAA);

    GuiScreen::drawScreen(mouseX, mouseY, partialTick);
}