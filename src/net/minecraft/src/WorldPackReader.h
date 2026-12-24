#pragma once

#include <cstdint>
#include <string>
#include <vector>

// A world package is a ZIP archive (normally named .ochworld) whose payload is
// one Minecraft save. level.dat is the mandatory marker: it is what separates a
// world from a mod or a texture pack. An optional world.info file supplies the
// display metadata and may declare type=world explicitly.
struct WorldPackInfo
{
    std::string filePath;
    std::string fileName;
    std::string name;
    std::string author;
    std::string version;
    std::string description;
    std::string levelName;
    std::string rootPrefix; // internal directory that contains level.dat; "" for the archive root
    std::string error;
    int saveVersion = 0;
    std::int64_t lastPlayed = 0;
    int gameType = 0;
    bool hardcore = false;
    std::int64_t archiveSize = 0;
    std::int64_t worldBytes = 0;
    bool valid = false;
    // True when filePath names an unpacked world directory instead of a ZIP
    // package. Such a world can be imported by copying it, or played in place
    // through LegacyReadOnlyWorld.
    bool directory = false;
};

namespace WorldPackReader
{
    // Directories checked for .ochworld / .zip packages. The first entries are
    // the platform's real data directories, so impworlds lives next to mods and
    // texturepacks instead of in an arbitrary working directory.
    std::vector<std::string> importDirectories(const std::string& dataDir);

    // Creates the writable impworlds directories. Safe to call on every boot.
    void ensureImportDirectories(const std::string& dataDir);

    // The directory the save converter actually uses on this platform.
    std::string savesDirectory(const std::string& dataDir);

    // Reads metadata and validates the package without extracting it.
    bool readInfo(const std::string& filePath, WorldPackInfo& outInfo);

    // Reads only level.dat metadata from an unpacked world folder (fast).
    bool readDirectoryLevelMetadata(const std::string& directoryPath, WorldPackInfo& outInfo);

    // Reads an unpacked world directory (the shape a Java save has on a USB
    // drive). level.dat is the marker, exactly as it is for a package.
    bool readDirectoryInfo(const std::string& directoryPath, WorldPackInfo& outInfo);

    // Scans every candidate impworlds directory and removes duplicates by file
    // name. Invalid .ochworld packages are returned so the menu can explain why
    // they were rejected.
    std::vector<WorldPackInfo> scan(const std::string& dataDir,
                                    std::vector<std::string>* outDebugLogs = nullptr);

    // Extracts one validated package into a new save directory. The destination
    // name is made unique; an existing world is never overwritten.
    bool importTo(const WorldPackInfo& info, const std::string& savesDir,
                  const std::string& desiredName, std::string& outWorldDir,
                  std::string& outError);

    // Copies one validated unpacked world directory into a new save
    // directory. Files are streamed in chunks so a multi-megabyte region file
    // does not have to sit in RAM beside the running game.
    bool importDirectoryTo(const WorldPackInfo& info, const std::string& savesDir,
                           const std::string& desiredName, std::string& outWorldDir,
                           std::string& outError);
}
