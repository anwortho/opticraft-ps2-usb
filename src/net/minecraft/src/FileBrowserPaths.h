#pragma once

#include <string>
#include <vector>

// The path rules of the in-game file browser (spec 036). They live apart from
// the screen itself so the rules can be checked without a window: the screen
// only decides what to show, these decide what a path means.
namespace FileBrowserPaths
{
    // The file name of a path: its last segment, whatever separator it uses.
    std::string baseName(const std::string &path);

    // The folder one level above the given path. A volume keeps its slash
    // ("C:" becomes "C:/", "sdmc:" becomes "sdmc:/") and the root of a POSIX
    // tree stays "/". An empty string means the path has no parent at all.
    std::string parentPath(const std::string &path);

    // Whether the name carries one of the accepted extensions. The
    // comparison ignores case, so ".OCHPACK" is accepted like ".ochpack",
    // and an extension without its dot never matches.
    bool hasAcceptedExtension(const std::string &name, const std::vector<std::string> &extensions);
}
