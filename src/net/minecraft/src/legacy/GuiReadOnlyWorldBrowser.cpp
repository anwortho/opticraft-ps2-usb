#include "GuiReadOnlyWorldBrowser.h"

#include "LegacyReadOnlyWorld.h"
#include "platform/PlatformConfig.h"

#if PLATFORM_PS2
#include "ps2/storage/Ps2Storage.h"
#endif

namespace
{
std::string usbRoot()
{
#if PLATFORM_PS2
    // Start on the USB drive when one is mounted. The location list still
    // offers the memory card and the install folder if it is not.
    return Ps2Storage::massRoot();
#else
    return std::string();
#endif
}
}

GuiReadOnlyWorldBrowser::GuiReadOnlyWorldBrowser(GuiScreen *parent)
    : GuiFileBrowser(parent, nullptr, nullptr, {}, "USB Worlds (Read-Only)",
                     FileBrowserMode::WorldFolders, usbRoot())
{
}

bool GuiReadOnlyWorldBrowser::onWorldFolderChosen(const std::string &path)
{
    std::string error;
    if (!LegacyReadOnlyWorld::play(mc, path, error))
    {
        setStatusMessage(error.empty() ? "This world could not be opened." : error, true);
    }
    // Always handled: a world folder is not a directory to browse into. On
    // success the screen has already been replaced by gameplay.
    return true;
}
