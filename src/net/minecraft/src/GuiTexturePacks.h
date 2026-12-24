#pragma once

#include "GuiScreen.h"

#include <vector>

class GuiButton;
class LegacyGuiButton;
class TexturePackBase;

class GuiTexturePacks : public GuiScreen
{
    friend class GuiTexturePackSlot;

public:
    explicit GuiTexturePacks(GuiScreen *guiscreen);
    ~GuiTexturePacks() override;

    void initGui() override;
    void actionPerformed(GuiButton *guibutton) override;
    void confirmClicked(bool confirmed, int_t id) override;
    void drawScreen(int_t mouseX, int_t mouseY, float_t partialTick) override;
    void updateScreen() override;
    void keyTyped(char_t c, int_t key) override;
    void handleSpecializedMenuInput() override;
    void mouseClicked(int_t x, int_t y, int_t button) override;
    bool allowsPlatformPointerInput() const override { return true; }
    bool usesSpecializedMenuNavigation() const override { return true; }

    FontRenderer *getFont() { return fontRenderer; }
    int_t getSelectedPackIndex() const { return selectedIndex; }
    void setSelectedPackIndex(int_t index);
    void applySelectedPack();

private:
    struct Layout
    {
        int_t panelX = 0;
        int_t panelY = 0;
        int_t panelW = 0;
        int_t panelH = 0;
        int_t titleY = 0;
        int_t listX = 0;
        int_t listY = 0;
        int_t listW = 0;
        int_t rowPitch = 24;
        int_t rowH = 24;
        int_t visibleRows = 0;
        int_t contentH = 0;
        int_t buttonX = 0;
        int_t buttonY = 0;
        int_t buttonW = 200;
        int_t buttonH = 18;
    };

    Layout computeLayout() const;
    void reloadPacks();
    void clampSelection();
    void selectIndex(int_t index, bool ensureVisible);
    void updateControls(const Layout &layout);
    void deleteSelected();
    void openDownload();
    void closeScreen();
    bool isSpanish() const;
    std::string tr(const char *english, const char *spanish) const;
    void drawBackgroundScreen(float_t partialTick);
    void drawPanelFrame(const Layout &layout) const;
    void drawRow(const Layout &layout, int_t slot, int_t packIndex, bool selected);
    void drawScrollBar(const Layout &layout, int_t totalRows, int_t scrollRow) const;
    void drawEmbossed(const std::string &text, int_t x, int_t y, int_t color) const;
    std::string fitText(const std::string &text, int_t maxWidth) const;

    GuiScreen *guiScreen;
    LegacyGuiButton *downloadButton = nullptr;
    int_t selectedIndex = 0;
    int_t scrollRow = 0;
    std::vector<TexturePackBase *> packs;
};
