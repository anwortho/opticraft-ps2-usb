#pragma once

#include "GuiContainer.h"
#include "ContainerCreative.h"

class EntityPlayer;
class GuiTextField;
class ItemStack;
class RenderItem;
class Slot;

// Minecraft 26.3 Creative inventory (ItemPickerMenu) used when the legacy
// Creative option is enabled. The default Creative screen is left untouched.
class GuiContainerCreative26 : public GuiContainer
{
public:
    explicit GuiContainerCreative26(EntityPlayer *player);
    ~GuiContainerCreative26() override;

    void updateScreen() override;
    void initGui() override;
    void onGuiClosed() override;
    void handleMouseInput() override;
    void mouseClicked(int_t mouseX, int_t mouseY, int_t button) override;
    void keyTyped(char_t c, int_t key) override;
    void drawScreen(int_t mouseX, int_t mouseY, float_t partialTick) override;
    Slot *getControllerNavigationTarget(Slot *selected, int_t dirX, int_t dirY) override;

    // Used by the split-screen input path.
    bool scrollRows(int_t direction);
    void cycleTab(int_t direction);
    void setTab(int_t tab);
    int_t getActiveTab() const { return activeTab; }
    bool isInventoryTab() const;

protected:
    void handleMouseClick(Slot *slot, int_t slotId, int_t button, bool shift) override;
    void drawGuiContainerForegroundLayer() override;
    void drawGuiContainerBackgroundLayer(float_t partialTick) override;
    float_t getSlotItemScale(Slot *slot) const override;
#if defined(CTR_PLATFORM)
    // The 26.3 tabs extend 28 px above and 4 px below the 136 px body.
    int_t containerPanelFitTopReserve() const override { return 32; }
#endif

private:
    ContainerCreative *creativeContainer() const;
    void refreshSlotVisibility();
    void applySearchFromField();

    int_t tabAt(int_t mouseX, int_t mouseY) const;
    void tabPosition(int_t tab, int_t &x, int_t &y) const;
    bool tabVisible(int_t tab) const;

    void ensureTabTextures();
    void drawSprite(int_t texture, int_t x, int_t y, int_t w, int_t h);
    void drawTab(int_t tab, bool selected);
    void drawTabIcon(int_t tab, int_t x, int_t y, bool top);
    void drawTabFallback(int_t x, int_t y, bool selected);
    void drawPanel(int_t x, int_t y, int_t w, int_t h);
    void drawSearchBox(int_t x, int_t y);
    void drawTrashSlot(int_t x, int_t y);
    void drawScrollbar(int_t guiLeft, int_t guiTop);
    void drawPlayerPreview(int_t guiLeft, int_t guiTop);
    void drawCreativeTabTooltip(const char *text, int_t x, int_t y);

    void handleTrashClick(int_t button, bool shift);
    int_t mapToPlayerContainerSlot(const Slot *slot) const;
    void syncPlayerInventory(const int_t *beforeIds, const int_t *beforeCounts,
                             const int_t *beforeDamage);

private:
    static ItemStack *s_tabIcons[CT26_COUNT];
    static RenderItem *s_itemRenderer;

    int_t activeTab;
    GuiTextField *searchField;
    float_t currentScroll;
    bool isScrolling;
    bool wasClicking;
    int_t lastMouseX;
    int_t lastMouseY;
};
