#ifdef PS2_PLATFORM

#include "ps2/storage/save/Ps2SaveStorage.h"
#include "ps2/storage/Ps2Storage.h"
#include "ps2/storage/assets/Ps2Assets.h"
#include "platform/storage/PathUtils.h"

namespace
{

struct SaveStorageState
{
    Ps2SaveStorage::Target target = Ps2SaveStorage::Target::Disabled;
    std::string displayRoot;
};

SaveStorageState& state()
{
    static SaveStorageState value;
    return value;
}

// Saves live inside the install folder, next to data/. Following the resolved
// install directory rather than a fixed name is what lets the folder be called
// anything: rename it and the saves inside travel with it, so there is nothing
// to migrate.
//
// Only when the install cannot hold them -- a read-only disc, or a host: launch
// -- do saves need a home of their own, and then the conventional name on mass
// storage is the one place both a disc build and a USB build will agree on.
std::string resolveMassSaveRoot()
{
    std::string massRoot = Ps2Storage::massRoot();
    if (massRoot.empty())
        massRoot = "mass:/";

    const bool installIsWritable = Ps2Assets::source() == Ps2Assets::Source::UsbMass ||
                                   Ps2Assets::source() == Ps2Assets::Source::HardDisk;
    const std::string installDir = Ps2Assets::installDir();
    if (installIsWritable && !installDir.empty())
        return installDir;

    return PlatformStorage::join(massRoot, Ps2AssetLocator::INSTALL_FOLDER);
}

} // namespace

namespace Ps2SaveStorage
{

void setTarget(Target targetValue)
{
    state().target = targetValue;
    state().displayRoot.clear();

    if (targetValue == Target::MassStorage)
        state().displayRoot = resolveMassSaveRoot();
}

Target target()
{
    return state().target;
}

bool enabled()
{
    return state().target != Target::Disabled;
}

std::string rootFor(Target targetValue)
{
    switch (targetValue)
    {
        case Target::MemoryCard:
            return "mc0:";
        case Target::MassStorage:
            // The active target already resolved and cached its root; reuse it
            // so every save operation keeps using the same directory even if a
            // probe is temporarily slow. An inactive target is resolved fresh.
            if (state().target == Target::MassStorage && !state().displayRoot.empty())
                return state().displayRoot;
            return resolveMassSaveRoot();
        case Target::Disabled:
        default:
            return "nosave:";
    }
}

std::string root()
{
    return rootFor(state().target);
}

const char* displayRoot()
{
    switch (state().target)
    {
        case Target::MemoryCard:
            return "mc0:";
        case Target::MassStorage:
            return state().displayRoot.c_str();
        case Target::Disabled:
        default:
            return "(disabled)";
    }
}

} // namespace Ps2SaveStorage

#endif // PS2_PLATFORM
