#pragma once

#ifdef PS2_PLATFORM

#include <string>
#include <vector>

// Music tracks available to the PS2 build. Both resources/music (the original
// calm tracks) and resources/newmusic are enumerated from the mounted pak, or
// from the loose data/resources tree when no pak is mounted. Keeping the list
// independent of SoundPool makes the player and the random in-game music use
// the same catalog even if a resource was registered under another key.
namespace Ps2MusicLibrary
{
struct Track
{
    std::string path;      // pak://... or loose filesystem path
    std::string fileName;  // e.g. "calm1.pcm"
    std::string folder;    // "music" or "newmusic"
    std::string label;     // e.g. "music/calm1"
};

void refresh();
const std::vector<Track> &tracks();

// While the track list is open, do not let the random background scheduler
// start a new song behind it. Manual playback through playMusicFileNow() is
// unaffected, so the Play button still works.
void setRandomPlaybackSuppressed(bool suppressed);
bool randomPlaybackSuppressed();

} // namespace Ps2MusicLibrary

#endif // PS2_PLATFORM
