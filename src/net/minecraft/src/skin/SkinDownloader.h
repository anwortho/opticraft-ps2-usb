#pragma once

#include <string>
#include <vector>
#include <functional>

struct SkinDownloadResult
{
    bool success = false;
    std::string errorMessage;
    std::string skinName;
    std::string lastStatus;
    std::vector<unsigned char> pngData;
};

namespace SkinDownloader
{
    SkinDownloadResult downloadSkin(const std::string &username,
                                    std::function<void(const std::string&)> onProgress = nullptr);
}
