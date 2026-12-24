#include "FileBrowserPaths.h"

#include "platform/storage/PathUtils.h"

#include <algorithm>
#include <cctype>

namespace
{
std::string lowerCase(const std::string &text)
{
    std::string result = text;
    std::transform(result.begin(), result.end(), result.begin(),
        [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return result;
}
}

namespace FileBrowserPaths
{

std::string baseName(const std::string &path)
{
    const std::string normalized = PlatformStorage::normalizeSlashes(path);
    const std::size_t pos = normalized.find_last_of('/');
    if (pos == std::string::npos)
        return normalized;
    return normalized.substr(pos + 1);
}

std::string parentPath(const std::string &path)
{
    std::string normalized = PlatformStorage::normalizeSlashes(path);
    while (normalized.size() > 1 && normalized.back() == '/')
        normalized.pop_back();

    const std::size_t pos = normalized.find_last_of('/');
    if (pos == std::string::npos)
        return std::string();

    std::string result = normalized.substr(0, pos);
    if (result.empty())
        result = "/";
    // "C:" and "sdmc:" are volumes, not folders: they keep their slash.
    if (result.back() == ':')
        result += '/';
    return result;
}

bool hasAcceptedExtension(const std::string &name, const std::vector<std::string> &extensions)
{
    const std::string lower = lowerCase(name);
    for (const std::string &extension : extensions)
    {
        const std::string lowerExtension = lowerCase(extension);
        // An extension is a dot and what follows it: "zip" is not a suffix
        // that ".zip" would match, and a name without the dot is not one.
        if (lowerExtension.size() < 2 || lowerExtension.front() != '.')
            continue;
        if (lower.size() < lowerExtension.size())
            continue;
        if (lower.compare(lower.size() - lowerExtension.size(), lowerExtension.size(), lowerExtension) == 0)
            return true;
    }
    return false;
}

} // namespace FileBrowserPaths
