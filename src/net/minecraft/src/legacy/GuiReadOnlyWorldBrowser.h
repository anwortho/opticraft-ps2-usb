#pragma once

#include "GuiFileBrowser.h"

// A file-browser screen that treats any folder with a level.dat as a world.
// Selecting such a folder opens it in place, read-only, instead of copying it
// into the active save target. Used by the console play menu for USB drives.
class GuiReadOnlyWorldBrowser : public GuiFileBrowser
{
public:
    explicit GuiReadOnlyWorldBrowser(GuiScreen *parent);

protected:
    bool onWorldFolderChosen(const std::string &path) override;
};
