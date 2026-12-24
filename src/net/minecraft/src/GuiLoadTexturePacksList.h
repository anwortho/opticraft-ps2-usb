#pragma once

#include "GuiScreen.h"
#include <memory>
#include <string>
#include <vector>

class GuiSlotLoadTexturePacks;
class GuiButton;
struct GuiTexturePackDialogState;

struct TexturePackCandidate
{
    std::string filePath;
    std::string fileName;
    std::string name;
    std::string author;
    std::string version;
    std::string description;
    std::string type; // "texturepack" or "mod"
    bool isInstalled = false;
};

class GuiLoadTexturePacksList : public GuiScreen
{
public:
    enum class Source
    {
        Device,
        USB
    };

    GuiLoadTexturePacksList(GuiScreen *parent, Source source);
    ~GuiLoadTexturePacksList() override;

    void initGui() override;
    void updateScreen() override;
    void actionPerformed(GuiButton *button) override;
    void drawScreen(int_t mouseX, int_t mouseY, float_t partialTick) override;
    void keyTyped(char_t c, int_t key) override;
    void handleSpecializedMenuInput() override;
    bool allowsPlatformPointerInput() const override { return true; }

    FontRenderer *getFont() { return fontRenderer; }
    const std::vector<TexturePackCandidate> &getPacks() const { return availablePacks; }
    int_t getSelectedPackIndex() const { return selectedIndex; }
    void setSelectedPackIndex(int_t index);
    void setPendingConfirmIndex(int_t index) { pendingConfirmIndex = index; }
    void acceptBrowserFile(const std::string &path);
    GuiScreen *getParent() const { return parentScreen; }

private:
    void scanPacks();
    void choosePackFile();
    void pollPackFileDialog();

    GuiScreen *parentScreen;
    Source loadSource;
    GuiSlotLoadTexturePacks *slotList = nullptr;
    std::vector<TexturePackCandidate> availablePacks;
    std::string screenTitle;
    std::string emptyMessage1;
    std::string emptyMessage2;
    std::vector<std::string> debugLogs;
    int_t selectedIndex = -1;
    int_t pendingConfirmIndex = -1;
    std::shared_ptr<GuiTexturePackDialogState> fileDialogState_;
    std::string fileDialogMessage_;
    bool scanned_ = false;

    friend class GuiSlotLoadTexturePacks;
};
