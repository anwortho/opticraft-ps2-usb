#pragma once

#include "GuiScreen.h"

#include <cstdint>
#include <string>
#include <vector>

class GuiTextField;

// What a row of the browser points at. The rows are the entries the current
// folder holds; the two fixed controls (the path field and Cancel) sit above
// them and are not part of this list.
enum class FileBrowserRowKind
{
    Location,   // a storage location of the platform (the starting list)
    Parent,     // one level up
    Folder,     // a directory to enter
    File,       // a file to pick
};

struct FileBrowserRow
{
    FileBrowserRowKind kind = FileBrowserRowKind::Folder;
    std::string label;
    std::string fullPath;
    std::int64_t lastPlayed = 0;
    int_t gameType = 0;
    bool hardcore = false;
    // A folder that holds level.dat: it can be opened as a Minecraft world
    // instead of being entered. Only set in the world-selection modes.
    bool isWorld = false;
};

// What the player may pick in the browser. Files keeps the original contract
// (choose a file with one of the accepted extensions). The world modes make a
// folder that contains level.dat directly selectable, which is what loading a
// save in place -- without copying it -- needs.
enum class FileBrowserMode
{
    Files,
    WorldFolders,
    WorldsAndPackages,
};

// The file browser: the player picks a file from anywhere the platform can
// reach, instead of only from the folders the game scans on its own. Its
// custom list rows support mouse, keyboard, and D-pad selection.
//
// The screen never installs anything by itself. It hands the chosen path back
// to the screen that opened it, which owns the rules about what a valid
// file is and what happens with it.
class GuiFileBrowser : public GuiScreen
{
public:
    // Called with the path the player picked. An empty path means the player
    // cancelled: the caller leaves its own list untouched.
    using SelectionHandler = void (*)(void *userData, const std::string &path);

    GuiFileBrowser(GuiScreen *parent, SelectionHandler handler, void *userData,
                   const std::vector<std::string> &extensions, const std::string &title,
                   FileBrowserMode mode = FileBrowserMode::Files,
                   const std::string &initialPath = std::string());
    ~GuiFileBrowser() override;

    void initGui() override;
    void updateScreen() override;
    void drawScreen(int_t mouseX, int_t mouseY, float_t partialTick) override;
    void keyTyped(char_t c, int_t key) override;
    void mouseClicked(int_t x, int_t y, int_t button) override;
    void mouseMovedOrUp(int_t x, int_t y, int_t button) override;
    void handleMouseInput() override;

    bool allowsPlatformPointerInput() const override { return true; }

protected:
    // The console navigation owns the focus here: the Java-UI ring only
    // walks buttons, and this screen has a list of rows above its buttons.
    bool usesSpecializedMenuNavigation() const override { return true; }

    // A world folder was chosen in one of the world-selection modes. Return
    // true when the subclass handled it (for example by starting the world);
    // returning false hands the folder to the selection handler, which is what
    // the importer uses to copy a world the player picked.
    virtual bool onWorldFolderChosen(const std::string &path);
    void setStatusMessage(const std::string &message, bool isError);

private:
    // The first two rows are the fixed ones; the entries start right after.
    static constexpr int_t FIXED_ROW_COUNT = 2;

    void rebuildRows();
    void listLocations();
    void listFolder(const std::string &path);
    void openLocation(int_t index);
    void enterFolder(const std::string &path);
    void goUp();
    void pickFile(const std::string &path);
    void applyTypedPath();
    void focusPathField();
    void cancel();
    void finish(const std::string &path);

    void moveSelection(int_t direction);
    void activateSelection();
    void selectRow(int_t index);
    void setPage(int_t value);
    void setPageFromScrollbar(int_t mouseY);
    int_t visibleRowCount() const;
    int_t maxPage() const;

    void playFocusSound();
    void playScrollSound();

    bool isAcceptedFile(const std::string &name) const;
    static std::string parentPath(const std::string &path);

    GuiScreen *parentScreen;
    SelectionHandler handler;
    void *userData;
    std::vector<std::string> extensions;
    std::string screenTitle;
    FileBrowserMode mode;
    std::string initialPath;

    std::vector<FileBrowserRow> rows;
    int_t page = 0;
    bool scrollbarDragging = false;
    int_t scrollbarDragOffset = 0;
    // The selected row in the virtual list: 0 is the path row, 1 the cancel
    // row, and the entries follow.
    int_t selectedRow = 0;

    // Where the browser is: the list of the platform's storage locations, or
    // the content of one of them.
    bool showingLocations = true;
    std::string locationRoot;
    std::string currentPath;

    GuiTextField *pathField = nullptr;
    std::string statusMessage;
    bool statusIsError = false;
    // 3DS: the system keyboard confirmed the field and left it unfocused, so
    // the confirm press that follows submits the path it holds.
    bool nativePathReady = false;
};
