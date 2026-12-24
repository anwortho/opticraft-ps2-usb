#ifdef PS2_PLATFORM

#include "ps2/audio/Ps2MusicLibrary.h"

#include "net/minecraft/src/GameResources.h"
#include "platform/Log.h"
#include "platform/Storage.h"
#include "platform/audio/AudioAssetFormat.h"
#include "platform/storage/AssetPak.h"

#include <algorithm>
#include <cstddef>
#include <utility>

namespace
{
std::vector<Ps2MusicLibrary::Track> s_tracks;
bool s_loaded = false;
bool s_randomPlaybackSuppressed = false;

const char *const kFolders[] = {"music", "newmusic"};

std::string trackStem(const std::string &fileName)
{
    const std::size_t dot = fileName.find_last_of('.');
    return dot == std::string::npos ? fileName : fileName.substr(0, dot);
}

void addTrack(const std::string &path, const std::string &folder, const std::string &fileName)
{
    Ps2MusicLibrary::Track track;
    track.path = path;
    track.fileName = fileName;
    track.folder = folder;
    track.label = folder + "/" + trackStem(fileName);
    s_tracks.push_back(std::move(track));
}

bool scanPakFolder(const std::string &folder)
{
    const std::string directoryKey = "resources/" + folder;
    std::vector<std::string> names;
    if (!AssetPak::listChildren(directoryKey, names))
        return false;

    const std::size_t before = s_tracks.size();
    std::sort(names.begin(), names.end());
    for (const std::string &name : names)
    {
        if (!audioPathHasExtension(name, ".pcm"))
            continue;

        const std::string key = directoryKey + "/" + name;
        if (AssetPak::isDirectory(key) || !AssetPak::exists(key))
            continue;

        addTrack(AssetPak::makePath(key), folder, name);
    }
    return s_tracks.size() > before;
}

bool scanLooseFolder(const std::string &folder)
{
    const std::string directory = PlatformStorage::join(
        GameResources::getAudioResourcesDir(), folder);
    std::vector<std::string> names;
    if (!PlatformStorage::listPathEntries(directory, names))
        return false;

    const std::size_t before = s_tracks.size();
    std::sort(names.begin(), names.end());
    for (const std::string &name : names)
    {
        if (!audioPathHasExtension(name, ".pcm"))
            continue;

        const std::string path = PlatformStorage::join(directory, name);
        if (PlatformStorage::pathIsDirectory(path))
            continue;

        addTrack(path, folder, name);
    }
    return s_tracks.size() > before;
}

int folderOrder(const std::string &folder)
{
    if (folder == "music")
        return 0;
    if (folder == "newmusic")
        return 1;
    return 2;
}
} // namespace

namespace Ps2MusicLibrary
{
void refresh()
{
    s_tracks.clear();

    for (const char *folder : kFolders)
    {
        const std::string name(folder);
        if (AssetPak::mounted() && scanPakFolder(name))
            continue;
        scanLooseFolder(name);
    }

    std::stable_sort(s_tracks.begin(), s_tracks.end(),
                     [](const Track &a, const Track &b)
                     {
                         const int aOrder = folderOrder(a.folder);
                         const int bOrder = folderOrder(b.folder);
                         if (aOrder != bOrder)
                             return aOrder < bOrder;
                         if (a.fileName != b.fileName)
                             return a.fileName < b.fileName;
                         return a.path < b.path;
                     });

    std::size_t musicCount = 0;
    for (const Track &track : s_tracks)
    {
        if (track.folder == "music")
            ++musicCount;
    }

    MC_LOG_INFO("audio", "[PS2] music library: %u tracks (music=%u newmusic=%u)\n",
                static_cast<unsigned>(s_tracks.size()),
                static_cast<unsigned>(musicCount),
                static_cast<unsigned>(s_tracks.size() - musicCount));
    s_loaded = true;
}

const std::vector<Track> &tracks()
{
    if (!s_loaded)
        refresh();
    return s_tracks;
}

void setRandomPlaybackSuppressed(bool suppressed)
{
    s_randomPlaybackSuppressed = suppressed;
}

bool randomPlaybackSuppressed()
{
    return s_randomPlaybackSuppressed;
}
} // namespace Ps2MusicLibrary

#endif // PS2_PLATFORM
