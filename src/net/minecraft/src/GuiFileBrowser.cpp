#include "GuiFileBrowser.h"

#include "FileBrowserPaths.h"
#include "FontRenderer.h"
#include "GuiTextField.h"
#include "Minecraft.h"
#include "SoundManager.h"
#include "WorldModeIconRenderer.h"
#include "WorldPackReader.h"
#include "java/String.h"
#include "net/minecraft/src/UiStrings.h"
#include "pc/lwjgl/Keyboard.h"
#include "platform/ClientPlatformPolicy.h"
#include "platform/PlatformConfig.h"
#include "platform/Storage.h"
#include "platform/storage/PathUtils.h"

#if PLATFORM_PC
#include "pc/lwjgl/Mouse.h"
#endif

#if PLATFORM_PS2 || PLATFORM_WII || PLATFORM_PSP
#include "platform/Input.h"
#endif

#if defined(CTR_PLATFORM)
#include "VirtualKeyboard.h"
#endif

#include <algorithm>
#include <cctype>
#include <string>
#include <vector>

namespace
{
// The screen's geometry. The layout is the one every platform can show: the
// scaled GUI is never smaller than 320x240, so the fixed rows and a handful
// of entries always fit.
constexpr int_t BROWSER_TITLE_Y = 8;
constexpr int_t BROWSER_WHERE_Y = 20;
constexpr int_t BROWSER_FIELD_Y = 30;
constexpr int_t BROWSER_FIELD_HEIGHT = 16;
constexpr int_t BROWSER_LIST_TOP = 52;
constexpr int_t BROWSER_ROW_HEIGHT = 20;
constexpr int_t BROWSER_MARGIN = 10;
constexpr int_t BROWSER_SCROLLBAR_WIDTH = 8;
constexpr int_t BROWSER_SCROLLBAR_GAP = 4;
// The room the status line needs below the last row.
constexpr int_t BROWSER_BOTTOM_MARGIN = 30;

struct NamedEntry
{
    std::string name;
    std::int64_t lastPlayed = 0;
    int_t gameType = 0;
    bool hardcore = false;
    bool directory = false;
    bool world = false;
};

std::string lowerCase(const std::string &text)
{
    std::string result = text;
    std::transform(result.begin(), result.end(), result.begin(),
        [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return result;
}

bool entryLess(const NamedEntry &a, const NamedEntry &b)
{
    // Folders first, then files. Detected world folders appear above plain
    // folders sorted by Last Played descending, then alphabetically.
    if (a.directory != b.directory)
        return a.directory;
    if (a.world != b.world)
        return a.world;
    if (a.world && b.world && a.lastPlayed != b.lastPlayed)
        return a.lastPlayed > b.lastPlayed;
    const std::string lowerA = lowerCase(a.name);
    const std::string lowerB = lowerCase(b.name);
    if (lowerA != lowerB)
        return lowerA < lowerB;
    return a.name < b.name;
}
} // namespace

GuiFileBrowser::GuiFileBrowser(GuiScreen *parent, SelectionHandler handler, void *userData,
    const std::vector<std::string> &extensions, const std::string &title,
    FileBrowserMode modeValue, const std::string &initialPathValue)
    : parentScreen(parent)
    , handler(handler)
    , userData(userData)
    , extensions(extensions)
    , screenTitle(title)
    , mode(modeValue)
    , initialPath(initialPathValue)
{
    // The extension list is compared in lower case, so the caller may spell
    // it however it likes.
    for (std::string &extension : this->extensions)
        extension = lowerCase(extension);
}

GuiFileBrowser::~GuiFileBrowser()
{
    delete pathField;
    pathField = nullptr;
}

void GuiFileBrowser::initGui()
{
    // initGui() runs again on every resize: the old field belongs to the
    // previous layout and would leak (and keep the console keyboard's focus).
    delete pathField;
    pathField = new GuiTextField(this, fontRenderer, BROWSER_MARGIN, BROWSER_FIELD_Y,
        width - BROWSER_MARGIN * 2, BROWSER_FIELD_HEIGHT, jstring(""));
    pathField->setMaxStringLength(200);

    // A caller that already knows where the interesting saves are (the PS2
    // read-only browser starts on the USB drive) skips the location list.
    if (!initialPath.empty() && PlatformStorage::pathIsDirectory(initialPath))
    {
        locationRoot = initialPath;
        listFolder(initialPath);
        initialPath.clear();
    }
    else
    {
        listLocations();
    }
}

void GuiFileBrowser::listLocations()
{
    showingLocations = true;
    locationRoot.clear();
    currentPath.clear();
    rows.clear();
    statusMessage.clear();
    statusIsError = false;
    scrollbarDragging = false;

    for (const std::string &root : ClientPlatformPolicy::storageRoots())
    {
        if (root.empty())
            continue;
        // A support that is not there right now is not offered: the list of
        // locations is the first thing the browser shows, and a card that is
        // not inserted is not a place the player can go.
        if (!PlatformStorage::pathIsDirectory(root))
            continue;
        FileBrowserRow row;
        row.kind = FileBrowserRowKind::Location;
        row.label = root;
        row.fullPath = root;
        rows.push_back(row);
    }

    page = 0;
    selectedRow = 0;
    rebuildRows();
}

void GuiFileBrowser::listFolder(const std::string &path)
{
    showingLocations = false;
    currentPath = path;

    std::vector<std::string> entries;
    const bool listed = PlatformStorage::listPathEntries(path, entries);

    rows.clear();
    statusMessage.clear();
    statusIsError = false;
    scrollbarDragging = false;

    // The way out comes first: at the top of a location it leads back to the
    // list of locations, deeper down it leads to the parent folder.
    {
        FileBrowserRow up;
        up.kind = FileBrowserRowKind::Parent;
        up.label = "..";
        up.fullPath = parentPath(path);
        rows.push_back(up);
    }

    if (!listed)
    {
        // The folder could not be read (a card that is not there, a folder
        // without permission): say so and leave the browser usable, so the
        // player can go somewhere else.
        statusMessage = uiText("This folder could not be read.");
        statusIsError = true;
        page = 0;
        selectedRow = FIXED_ROW_COUNT;
        rebuildRows();
        return;
    }

    std::vector<NamedEntry> folders;
    std::vector<NamedEntry> files;
    for (const std::string &entry : entries)
    {
        if (entry.empty())
            continue;
        NamedEntry named;
        named.name = entry;
        const std::string fullPath = PlatformStorage::join(path, entry);
        named.directory = PlatformStorage::pathIsDirectory(fullPath);
        if (named.directory)
        {
            // A save is a folder with level.dat; the world modes make those
            // selectable so they can be opened where they are.
            named.world = mode != FileBrowserMode::Files &&
                PlatformStorage::exists(PlatformStorage::join(fullPath, "level.dat"));
            if (named.world)
            {
                WorldPackInfo header;
                if (WorldPackReader::readDirectoryLevelMetadata(fullPath, header))
                {
                    named.lastPlayed = header.lastPlayed;
                    named.gameType = header.gameType;
                    named.hardcore = header.hardcore;
                }
            }
            folders.push_back(named);
        }
        else if (isAcceptedFile(entry))
        {
            files.push_back(named);
        }
    }

    std::sort(folders.begin(), folders.end(), entryLess);
    std::sort(files.begin(), files.end(), entryLess);

    for (const NamedEntry &folder : folders)
    {
        FileBrowserRow row;
        row.kind = FileBrowserRowKind::Folder;
        row.label = folder.name;
        row.fullPath = PlatformStorage::join(path, folder.name);
        row.lastPlayed = folder.lastPlayed;
        row.gameType = folder.gameType;
        row.hardcore = folder.hardcore;
        row.isWorld = folder.world;
        rows.push_back(row);
    }
    for (const NamedEntry &file : files)
    {
        FileBrowserRow row;
        row.kind = FileBrowserRowKind::File;
        row.label = file.name;
        row.fullPath = PlatformStorage::join(path, file.name);
        rows.push_back(row);
    }

    page = 0;
    selectedRow = FIXED_ROW_COUNT;
    rebuildRows();
}

void GuiFileBrowser::openLocation(int_t index)
{
    if (index < 0 || index >= static_cast<int_t>(rows.size()))
        return;
    locationRoot = rows[index].fullPath;
    listFolder(locationRoot);
}

void GuiFileBrowser::enterFolder(const std::string &path)
{
    if (path.empty())
        return;
    listFolder(path);
}

void GuiFileBrowser::goUp()
{
    if (showingLocations)
        return;
    if (currentPath == locationRoot)
    {
        // The top of a location: the way out is the list of locations.
        listLocations();
        return;
    }
    const std::string up = parentPath(currentPath);
    if (up.empty())
    {
        listLocations();
        return;
    }
    listFolder(up);
}

void GuiFileBrowser::pickFile(const std::string &path)
{
    if (!PlatformStorage::exists(path) || PlatformStorage::getFileSize(path) < 0)
    {
        // The file was removed or cannot be opened: nothing is installed.
        statusMessage = uiText("This file could not be read.");
        statusIsError = true;
        return;
    }
    finish(path);
}

void GuiFileBrowser::applyTypedPath()
{
    if (pathField == nullptr)
        return;

    const std::string typed = String::trimJava(pathField->getText());
    if (typed.empty())
    {
        statusMessage = uiText("Enter a path.");
        statusIsError = true;
        return;
    }

    const std::string normalized = PlatformStorage::normalizeSlashes(typed);
    if (PlatformStorage::pathIsDirectory(normalized))
    {
        // In the world modes a typed path can name the world directly; the
        // same folder stays a place to go when it has no level.dat.
        if (mode != FileBrowserMode::Files &&
            PlatformStorage::exists(PlatformStorage::join(normalized, "level.dat")))
        {
            pathField->setText(jstring(""));
            if (onWorldFolderChosen(normalized))
                return;
            finish(normalized);
            return;
        }
        // A folder is a place to go, not a file to pick.
        pathField->setText(jstring(""));
        enterFolder(normalized);
        return;
    }
    if (!PlatformStorage::exists(normalized))
    {
        statusMessage = uiText("The path does not exist.");
        statusIsError = true;
        return;
    }
    const std::string name = FileBrowserPaths::baseName(normalized);
    if (!isAcceptedFile(name))
    {
        statusMessage = uiText("That file type is not supported here.");
        statusIsError = true;
        return;
    }
    pathField->setText(jstring(""));
    pickFile(normalized);
}

void GuiFileBrowser::focusPathField()
{
    if (pathField == nullptr)
        return;
    pathField->setFocused(true);
    pathField->setCursorPositionEnd();
}

void GuiFileBrowser::cancel()
{
    if (mc != nullptr && mc->sndManager != nullptr)
        mc->sndManager->playSoundFX("random.back", 1.0f, 1.0f);
    finish(std::string());
}

void GuiFileBrowser::finish(const std::string &path)
{
    if (handler != nullptr)
        handler(userData, path);
    if (mc != nullptr)
        mc->displayGuiScreen(parentScreen);
}

bool GuiFileBrowser::onWorldFolderChosen(const std::string &path)
{
    (void)path;
    return false;
}

void GuiFileBrowser::setStatusMessage(const std::string &message, bool isError)
{
    statusMessage = message;
    statusIsError = isError;
}

bool GuiFileBrowser::isAcceptedFile(const std::string &name) const
{
    return FileBrowserPaths::hasAcceptedExtension(name, extensions);
}

std::string GuiFileBrowser::parentPath(const std::string &path)
{
    return FileBrowserPaths::parentPath(path);
}

int_t GuiFileBrowser::visibleRowCount() const
{
    const int_t available = (height - BROWSER_BOTTOM_MARGIN) - BROWSER_LIST_TOP -
        FIXED_ROW_COUNT * BROWSER_ROW_HEIGHT;
    return std::max<int_t>(1, available / BROWSER_ROW_HEIGHT);
}

int_t GuiFileBrowser::maxPage() const
{
    if (rows.empty())
        return 0;
    const int_t pageSize = visibleRowCount();
    return (static_cast<int_t>(rows.size()) - 1) / pageSize;
}

void GuiFileBrowser::rebuildRows()
{
    page = std::max<int_t>(0, std::min<int_t>(page, maxPage()));
}

void GuiFileBrowser::selectRow(int_t index)
{
    const int_t last = FIXED_ROW_COUNT + static_cast<int_t>(rows.size()) - 1;
    selectedRow = std::max<int_t>(0, std::min<int_t>(index, last));
}

void GuiFileBrowser::setPage(int_t value)
{
    page = std::max<int_t>(0, std::min<int_t>(value, maxPage()));
    if (selectedRow >= FIXED_ROW_COUNT)
    {
        const int_t firstVisible = page * visibleRowCount();
        const int_t lastVisible = std::min<int_t>(static_cast<int_t>(rows.size()),
            firstVisible + visibleRowCount()) - 1;
        const int_t selectedEntry = selectedRow - FIXED_ROW_COUNT;
        if (selectedEntry < firstVisible || selectedEntry > lastVisible)
            selectedRow = FIXED_ROW_COUNT + std::max<int_t>(firstVisible, 0);
    }
}

void GuiFileBrowser::setPageFromScrollbar(int_t mouseY)
{
#if PLATFORM_PC
    const int_t trackTop = BROWSER_LIST_TOP + FIXED_ROW_COUNT * BROWSER_ROW_HEIGHT;
    const int_t trackHeight = visibleRowCount() * BROWSER_ROW_HEIGHT;
    const int_t thumbHeight = std::max<int_t>(16,
        trackHeight * trackHeight / std::max<int_t>(1, static_cast<int_t>(rows.size()) * BROWSER_ROW_HEIGHT));
    const int_t thumbTravel = std::max<int_t>(0, trackHeight - thumbHeight);
    const int_t pageTravel = maxPage();
    if (thumbTravel == 0 || pageTravel == 0)
        return;

    const int_t thumbTop = std::max<int_t>(trackTop,
        std::min<int_t>(trackTop + thumbTravel, mouseY - scrollbarDragOffset));
    const int_t offset = thumbTop - trackTop;
    setPage((offset * pageTravel + thumbTravel / 2) / thumbTravel);
#else
    (void)mouseY;
#endif
}

void GuiFileBrowser::moveSelection(int_t direction)
{
    if (direction == 0)
        return;

    const int_t last = FIXED_ROW_COUNT + static_cast<int_t>(rows.size()) - 1;
    if (direction < 0)
    {
        const int_t pageSize = visibleRowCount();
        const int_t entryIndex = selectedRow - FIXED_ROW_COUNT;
        if (selectedRow >= FIXED_ROW_COUNT && entryIndex == page * pageSize && page > 0)
        {
            // The selection is on the first entry of the page: the page
            // before it holds the entries just above.
            --page;
            selectedRow = FIXED_ROW_COUNT + (page + 1) * pageSize - 1;
            rebuildRows();
            playScrollSound();
            return;
        }
        if (selectedRow > 0)
        {
            selectRow(selectedRow - 1);
            playFocusSound();
        }
        return;
    }

    if (selectedRow >= last)
        return;

    const int_t next = selectedRow + 1;
    const int_t pageSize = visibleRowCount();
    const int_t entryIndex = next - FIXED_ROW_COUNT;
    if (entryIndex >= (page + 1) * pageSize)
    {
        // The selection left the visible page: turn the page and keep it.
        page = entryIndex / pageSize;
        selectedRow = next;
        rebuildRows();
        playScrollSound();
        return;
    }

    selectRow(next);
    playFocusSound();
}

void GuiFileBrowser::activateSelection()
{
    if (mc != nullptr && mc->sndManager != nullptr)
        mc->sndManager->playSoundFX("random.action", 1.0f, 1.0f);
    if (selectedRow == 0)
    {
        focusPathField();
        return;
    }
    if (selectedRow == 1)
    {
        cancel();
        return;
    }

    const int_t index = selectedRow - FIXED_ROW_COUNT;
    if (index < 0 || index >= static_cast<int_t>(rows.size()))
        return;
    const FileBrowserRow row = rows[index];
    switch (row.kind)
    {
    case FileBrowserRowKind::Location:
        openLocation(index);
        break;
    case FileBrowserRowKind::Parent:
        goUp();
        break;
    case FileBrowserRowKind::Folder:
        if (row.isWorld)
        {
            // The subclass may open the world in place; otherwise hand the
            // folder to the caller's selection handler (the importer uses this
            // to copy a world folder the player picked).
            if (onWorldFolderChosen(row.fullPath))
                break;
            finish(row.fullPath);
            break;
        }
        enterFolder(row.fullPath);
        break;
    case FileBrowserRowKind::File:
        pickFile(row.fullPath);
        break;
    default:
        break;
    }
}

void GuiFileBrowser::playFocusSound()
{
    if (mc != nullptr && mc->sndManager != nullptr)
        mc->sndManager->playSoundFX("random.focus", 1.0f, 1.0f);
}

void GuiFileBrowser::playScrollSound()
{
    if (mc != nullptr && mc->sndManager != nullptr)
        mc->sndManager->playSoundFX("random.scroll", 1.0f, 1.0f);
}

void GuiFileBrowser::keyTyped(char_t c, int_t key)
{
    if (key == lwjgl::Keyboard::KEY_ESCAPE)
    {
        cancel();
        return;
    }

    if (pathField != nullptr && pathField->getFocused())
    {
        // The field owns the keyboard while it has the focus: the typed
        // characters go to it, and Enter hands the path over.
        if (key == lwjgl::Keyboard::KEY_RETURN || c == '\r')
        {
            applyTypedPath();
            return;
        }
        pathField->textboxKeyTyped(c, key);
        return;
    }

#if defined(CTR_PLATFORM)
    if (key == lwjgl::Keyboard::KEY_RETURN)
    {
        // The system keyboard of the 3DS fills the field and leaves it
        // unfocused when it closes, so the confirm press that follows is
        // what submits the path (the same contract the chat field has).
        if (nativePathReady)
        {
            nativePathReady = false;
            applyTypedPath();
            return;
        }
        if (pathField != nullptr && !pathField->getFocused() &&
            VirtualKeyboard::instance().takeNativeDialogClosed())
        {
            applyTypedPath();
            return;
        }
    }
#endif

    if (key == lwjgl::Keyboard::KEY_UP)
    {
        moveSelection(-1);
        return;
    }
    if (key == lwjgl::Keyboard::KEY_DOWN)
    {
        moveSelection(1);
        return;
    }
    if (key == lwjgl::Keyboard::KEY_RETURN || key == lwjgl::Keyboard::KEY_SPACE)
    {
        activateSelection();
        return;
    }
}

void GuiFileBrowser::mouseClicked(int_t x, int_t y, int_t button)
{
    // Let the field handle focus before resolving list-row clicks.
    if (pathField != nullptr)
        pathField->mouseClicked(x, y, button);

#if PLATFORM_PC
    const int_t scrollX = width - BROWSER_MARGIN - BROWSER_SCROLLBAR_WIDTH;
    const int_t trackTop = BROWSER_LIST_TOP + FIXED_ROW_COUNT * BROWSER_ROW_HEIGHT;
    const int_t trackBottom = trackTop + visibleRowCount() * BROWSER_ROW_HEIGHT;
    if (button == 0 && maxPage() > 0 && x >= scrollX && x < scrollX + BROWSER_SCROLLBAR_WIDTH &&
        y >= trackTop && y < trackBottom)
    {
        const int_t trackHeight = trackBottom - trackTop;
        const int_t thumbHeight = std::max<int_t>(16,
            trackHeight * trackHeight / std::max<int_t>(1, static_cast<int_t>(rows.size()) * BROWSER_ROW_HEIGHT));
        const int_t thumbTravel = std::max<int_t>(0, trackHeight - thumbHeight);
        const int_t thumbTop = trackTop + (maxPage() > 0 ? (thumbTravel * page) / maxPage() : 0);
        scrollbarDragOffset = (y >= thumbTop && y < thumbTop + thumbHeight)
            ? y - thumbTop : thumbHeight / 2;
        scrollbarDragging = true;
        setPageFromScrollbar(y);
        return;
    }
    if (button == 0)
        scrollbarDragging = false;
#endif

    if (button != 0 || x < BROWSER_MARGIN || x >= width - BROWSER_MARGIN ||
        y < BROWSER_LIST_TOP)
        return;

    const int_t visualRow = (y - BROWSER_LIST_TOP) / BROWSER_ROW_HEIGHT;
    if (visualRow < 0 || visualRow >= FIXED_ROW_COUNT + visibleRowCount())
        return;
    if (visualRow < FIXED_ROW_COUNT)
    {
        selectRow(visualRow);
        activateSelection();
        return;
    }

    const int_t index = page * visibleRowCount() + visualRow - FIXED_ROW_COUNT;
    if (index < 0 || index >= static_cast<int_t>(rows.size()))
        return;
    selectRow(FIXED_ROW_COUNT + index);
    activateSelection();
}

void GuiFileBrowser::mouseMovedOrUp(int_t x, int_t y, int_t button)
{
#if PLATFORM_PC
    if (scrollbarDragging)
    {
        if (lwjgl::Mouse::isButtonDown(0))
            setPageFromScrollbar(y);
        else
            scrollbarDragging = false;
    }
#endif
    GuiScreen::mouseMovedOrUp(x, y, button);
}

void GuiFileBrowser::handleMouseInput()
{
#if PLATFORM_PC
    const int_t wheel = lwjgl::Mouse::getEventDWheel();
    const int_t mouseX = mc != nullptr && mc->displayWidth > 0
        ? (lwjgl::Mouse::getEventX() * width) / mc->displayWidth : 0;
    const int_t mouseY = mc != nullptr && mc->displayHeight > 0
        ? height - (lwjgl::Mouse::getEventY() * height) / mc->displayHeight - 1 : 0;
    const int_t listTop = BROWSER_LIST_TOP + FIXED_ROW_COUNT * BROWSER_ROW_HEIGHT;
    const int_t listBottom = listTop + visibleRowCount() * BROWSER_ROW_HEIGHT;
    if (wheel != 0 && maxPage() > 0 && mouseX >= BROWSER_MARGIN &&
        mouseX < width - BROWSER_MARGIN && mouseY >= listTop && mouseY < listBottom)
        setPage(page + (wheel > 0 ? -1 : 1));
#endif
    GuiScreen::handleMouseInput();
}

void GuiFileBrowser::updateScreen()
{
    GuiScreen::updateScreen();

#if defined(CTR_PLATFORM)
    // The system keyboard concluded: its text is in the field and the field
    // was left unfocused. The confirm press that follows submits the path.
    if (pathField != nullptr && !pathField->getFocused() &&
        VirtualKeyboard::instance().takeNativeDialogClosed())
    {
        nativePathReady = true;
    }
#endif

#if PLATFORM_PS2 || PLATFORM_WII || PLATFORM_PSP
    // A focused path field gives the on-screen keyboard exclusive ownership
    // of the pad: do not move the menu underneath the overlay.
    if (platformTextInputExclusive())
        return;

    const PlatformTextInputSnapshot pad = platformTextInputSnapshot(platformMenuPad());
    if (!pad.connected)
        return;

#if PLATFORM_PS2 || PLATFORM_PSP
    if ((pad.pressed & (PLATFORM_TEXT_CLOSE | PLATFORM_TEXT_SHIFT)) != 0)
    {
        cancel();
        return;
    }
#endif
    if ((pad.pressed & PLATFORM_TEXT_UP) != 0)
        moveSelection(-1);
    else if ((pad.pressed & PLATFORM_TEXT_DOWN) != 0)
        moveSelection(1);

#if PLATFORM_PS2 || PLATFORM_PSP
    if ((pad.pressed & PLATFORM_TEXT_TYPE) != 0)
        activateSelection();
#elif PLATFORM_WII
    if (!platformMenuPointerActive() && (pad.pressed & PLATFORM_TEXT_TYPE) != 0)
        activateSelection();
#endif
#if PLATFORM_WII
    if ((pad.pressed & PLATFORM_TEXT_BACK) != 0)
        cancel();
#endif
#endif
}

void GuiFileBrowser::drawScreen(int_t mouseX, int_t mouseY, float_t partialTick)
{
    drawDefaultBackground();

    drawCenteredString(fontRenderer, screenTitle, width / 2, BROWSER_TITLE_Y, 0xFFFFFF);

    const std::string where = showingLocations ? uiText("Locations") : currentPath;
    if (fontRenderer != nullptr)
        drawCenteredString(fontRenderer, fontRenderer->trimStringToWidth(where, width - 20),
            width / 2, BROWSER_WHERE_Y, 0xAAAAAA);
    else
        drawCenteredString(fontRenderer, where, width / 2, BROWSER_WHERE_Y, 0xAAAAAA);

    if (pathField != nullptr)
        pathField->drawTextBox();

    const int_t rowX = BROWSER_MARGIN;
#if PLATFORM_PC
    const bool showScrollbar = maxPage() > 0;
#else
    const bool showScrollbar = false;
#endif
    const int_t rowRight = showScrollbar
        ? width - BROWSER_MARGIN - BROWSER_SCROLLBAR_WIDTH - BROWSER_SCROLLBAR_GAP
        : width - BROWSER_MARGIN;
    const int_t rowWidth = std::max<int_t>(40, rowRight - rowX);
    const auto drawListRow = [&](int_t displayRow, int_t selectionRow, const std::string &label,
        bool directory, bool file, bool world, int_t gameType, bool hardcore)
    {
        const int_t rowY = BROWSER_LIST_TOP + displayRow * BROWSER_ROW_HEIGHT;
        const bool selected = selectedRow == selectionRow;
        const bool hovered = mouseX >= rowX && mouseX < rowX + rowWidth &&
            mouseY >= rowY && mouseY < rowY + BROWSER_ROW_HEIGHT;
        const int_t fill = selected ? 0xB0406088 : (hovered ? 0x90405070 : 0x70303030);
        drawRect(rowX, rowY, rowX + rowWidth, rowY + BROWSER_ROW_HEIGHT, fill);
        drawRect(rowX, rowY + BROWSER_ROW_HEIGHT - 1, rowX + rowWidth, rowY + BROWSER_ROW_HEIGHT,
            selected ? 0xC0A0B8E8 : 0x60404040);

        if (world)
        {
            drawWorldModeIconTile(mc, gameType, hardcore, rowX + 4, rowY + 2, zLevel + 2.0f, 16);
            const std::string text = fontRenderer != nullptr
                ? fontRenderer->trimStringToWidth(label, rowWidth - 28)
                : label;
            drawString(fontRenderer, text, rowX + 24, rowY + 6,
                selected ? 0xFFFFFF : 0xE0E0A0);
            return;
        }

        std::string prefix;
        if (directory)
            prefix = "[DIR]  ";
        else if (file)
            prefix = "[FILE] ";
        const std::string text = fontRenderer != nullptr
            ? fontRenderer->trimStringToWidth(prefix + label, rowWidth - 16)
            : prefix + label;
        drawString(fontRenderer, text, rowX + 8, rowY + 6,
            selected ? 0xFFFFFF : (directory ? 0xE0E0A0 : 0xD0D0D0));
    };

    drawListRow(0, 0, uiText("Type path"), false, false, false, 0, false);
    drawListRow(1, 1, uiText("Cancel"), false, false, false, 0, false);
    const int_t first = page * visibleRowCount();
    const int_t count = std::min<int_t>(visibleRowCount(),
        std::max<int_t>(0, static_cast<int_t>(rows.size()) - first));
    for (int_t i = 0; i < count; ++i)
    {
        const FileBrowserRow &row = rows[first + i];
        drawListRow(FIXED_ROW_COUNT + i, FIXED_ROW_COUNT + first + i, row.label,
            row.kind == FileBrowserRowKind::Location || row.kind == FileBrowserRowKind::Folder ||
            row.kind == FileBrowserRowKind::Parent,
            row.kind == FileBrowserRowKind::File, row.isWorld, row.gameType, row.hardcore);
    }

#if PLATFORM_PC
    if (showScrollbar)
    {
        const int_t trackX = width - BROWSER_MARGIN - BROWSER_SCROLLBAR_WIDTH;
        const int_t trackTop = BROWSER_LIST_TOP + FIXED_ROW_COUNT * BROWSER_ROW_HEIGHT;
        const int_t trackHeight = visibleRowCount() * BROWSER_ROW_HEIGHT;
        const int_t contentHeight = static_cast<int_t>(rows.size()) * BROWSER_ROW_HEIGHT;
        const int_t thumbHeight = std::min<int_t>(trackHeight,
            std::max<int_t>(16, trackHeight * trackHeight / std::max<int_t>(1, contentHeight)));
        const int_t thumbTravel = trackHeight - thumbHeight;
        const int_t thumbTop = trackTop + (maxPage() > 0 ? (thumbTravel * page) / maxPage() : 0);
        drawRect(trackX, trackTop, trackX + BROWSER_SCROLLBAR_WIDTH, trackTop + trackHeight,
            static_cast<int_t>(0x90000000u));
        drawRect(trackX + 1, thumbTop, trackX + BROWSER_SCROLLBAR_WIDTH - 1,
            thumbTop + thumbHeight, static_cast<int_t>(0xFF909090u));
        drawRect(trackX + 1, thumbTop, trackX + BROWSER_SCROLLBAR_WIDTH - 1,
            thumbTop + 1, static_cast<int_t>(0xFFFFFFFFu));
    }
#endif

    if (!statusMessage.empty())
    {
        const std::string message = fontRenderer != nullptr
            ? fontRenderer->trimStringToWidth(statusMessage, width - 20)
            : statusMessage;
        drawCenteredString(fontRenderer, message, width / 2, height - BROWSER_BOTTOM_MARGIN + 4,
            statusIsError ? 0xFF5555 : 0x55FF55);
    }

    GuiScreen::drawScreen(mouseX, mouseY, partialTick);
}
