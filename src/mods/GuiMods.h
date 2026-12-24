#pragma once

#include "GuiScreen.h"

#include <string>
#include <vector>

class GuiButton;
class GuiTextField;
class LegacyGuiButton;

// Mods & Textures screen (ported from the xeodeo reference build).
// Layout, icons, search and texture-pack selection mirror that menu while the
// entries come from this tree's compiled + installed mods.
class GuiMods : public GuiScreen
{
public:
    explicit GuiMods(GuiScreen *parent);
    ~GuiMods() override;

    void initGui() override;
    void actionPerformed(GuiButton *button) override;
    void drawScreen(int_t mouseX, int_t mouseY, float_t partialTick) override;
    void updateScreen() override;
    void keyTyped(char_t c, int_t key) override;
    void handleSpecializedMenuInput() override;
    void mouseClicked(int_t x, int_t y, int_t button) override;
    void onGuiClosed() override;
    bool allowsPlatformPointerInput() const override { return true; }
    bool usesSpecializedMenuNavigation() const override { return true; }

    FontRenderer *getFont() { return fontRenderer; }

private:
    struct Entry
    {
        std::string id;
        std::string name;
        std::string version;
        std::string description;
        std::string author;
        bool enabled = false;
        bool hasSettings = false;
    };

    struct Layout
    {
        bool full = true;
        int_t panelX = 0;
        int_t panelY = 0;
        int_t panelW = 0;
        int_t panelH = 0;
        int_t titleX = 0;
        int_t titleY = 0;
        int_t tabY = 0;
        int_t tabH = 14;
        int_t searchX = 0;
        int_t searchY = 0;
        int_t searchW = 0;
        int_t searchH = 0;
        int_t listX = 0;
        int_t listY = 0;
        int_t listW = 0;
        int_t rowPitch = 24;
        int_t rowH = 22;
        int_t contentH = 70;
        int_t visibleRows = 0;
        int_t detailX = 0;
        int_t detailY = 0;
        int_t detailW = 0;
        int_t detailH = 0;
        int_t scrollBarX = 0;
        int_t scrollBarW = 4;
        int_t footerHintY = 0;
    };

    Layout computeLayout() const;
    void rebuildEntries();
    void clampSelection();
    void updateControls(const Layout &layout);
    void selectIndex(int_t index, bool ensureVisible);
    void changeTab(int_t direction);
    void activateSelected();
    void activateRow(int_t filteredIndex);
    void toggleSelected();
    void openSearch();
    void closeSearch();
    void openOptions();
    void syncSearchText();
    bool isSpanish() const;
    std::string tr(const char *english, const char *spanish) const;
    void drawBackgroundScreen(float_t partialTick);
    void drawPanelFrame(const Layout &layout) const;
    void drawDetail(const Layout &layout) const;
    void drawRow(const Layout &layout, int_t rowIndex, int_t filteredIndex, bool selected);
    void drawScrollBar(const Layout &layout, int_t totalRows, int_t scrollRow) const;
    void drawFooterHints(const Layout &layout) const;
    void drawSearchBar(const Layout &layout) const;
    void drawEmbossed(const std::string &text, int_t x, int_t y, int_t color) const;
    std::string fitText(const std::string &text, int_t maxWidth) const;
    std::vector<std::string> wrapText(const std::string &text, int_t maxWidth) const;

    GuiScreen *parentScreen;
    GuiTextField *searchField = nullptr;
    LegacyGuiButton *tabButtons[3] = {nullptr, nullptr, nullptr};
    LegacyGuiButton *actionButton = nullptr;
    int_t selectedTab = 0;
    int_t selectedIndex = -1;
    int_t scrollRow = 0;
    int_t searchCursorCounter = 0;
    std::string searchQuery;
    std::string lastFieldText;
    std::vector<Entry> entries;
    Layout lastLayout;
};
