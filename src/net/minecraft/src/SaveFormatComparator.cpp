#include "SaveFormatComparator.h"

SaveFormatComparator::SaveFormatComparator(const std::string &fileName, const std::string &displayName,
                                           long_t lastPlayed, long_t sizeOnDisk, bool needsConversion) :
    fileName(fileName),
    displayName(displayName),
    lastTimePlayed(lastPlayed),
    sizeOnDisk_(sizeOnDisk),
    conversionRequired(needsConversion),
    gameType_(0),
    hardcore_(false),
    seed_(0LL)
{
}


SaveFormatComparator::SaveFormatComparator(const std::string &fileName, const std::string &displayName,
                                           long_t lastPlayed, long_t sizeOnDisk, int_t gameType,
                                           bool needsConversion, bool hardcore, int64_t seed) :
    fileName(fileName),
    displayName(displayName),
    lastTimePlayed(lastPlayed),
    sizeOnDisk_(sizeOnDisk),
    conversionRequired(needsConversion),
    gameType_(gameType),
    hardcore_(hardcore),
    seed_(seed)
{
}

const std::string& SaveFormatComparator::getFileName() const { return fileName; }
const std::string& SaveFormatComparator::getDisplayName() const { return displayName; }
long_t SaveFormatComparator::getSizeOnDisk() const { return sizeOnDisk_; }
bool SaveFormatComparator::requiresConversion() const { return conversionRequired; }
long_t SaveFormatComparator::getLastTimePlayed() const { return lastTimePlayed; }
int_t SaveFormatComparator::getGameType() const { return gameType_; }
bool SaveFormatComparator::isHardcoreModeEnabled() const { return hardcore_; }

#include <algorithm>
#include <cctype>

namespace
{
int compareIgnoreCaseAscii(const std::string &a, const std::string &b)
{
    const std::size_t n = std::min(a.size(), b.size());
    for (std::size_t i = 0; i < n; ++i)
    {
        const unsigned char ca = static_cast<unsigned char>(std::tolower(static_cast<unsigned char>(a[i])));
        const unsigned char cb = static_cast<unsigned char>(std::tolower(static_cast<unsigned char>(b[i])));
        if (ca != cb)
            return ca < cb ? -1 : 1;
    }
    if (a.size() != b.size())
        return a.size() < b.size() ? -1 : 1;
    return 0;
}
}

int SaveFormatComparator::compareTo(const SaveFormatComparator &other) const
{
    if (lastTimePlayed < other.lastTimePlayed) return 1;
    if (lastTimePlayed > other.lastTimePlayed) return -1;

    const std::string &nameA = displayName.empty() ? fileName : displayName;
    const std::string &nameB = other.displayName.empty() ? other.fileName : other.displayName;
    const int ciCmp = compareIgnoreCaseAscii(nameA, nameB);
    if (ciCmp != 0)
        return ciCmp;
    const int exactNameCmp = nameA.compare(nameB);
    if (exactNameCmp != 0)
        return exactNameCmp;
    return fileName.compare(other.fileName);
}

bool SaveFormatComparator::operator<(const SaveFormatComparator &other) const
{
    return compareTo(other) < 0;
}

int64_t SaveFormatComparator::getSeed() const
{
    return seed_;
}