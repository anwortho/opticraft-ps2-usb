#include "GuiConfirmTexturePackInstall.h"
#include "platform/Log.h"
#include "GuiButton.h"
#include "Minecraft.h"
#include "FontRenderer.h"
#include "SoundManager.h"
#include "TexturePackList.h"
#include "GuiTexturePacks.h"
#include "GuiLoadTexturePacksList.h"
#include "GuiLoadTexturePacksMenu.h"
#include "platform/Storage.h"
#include "mods/OchPackReader.h"

#include <cstdio>
#include <vector>
#include <algorithm>
#include <cctype>

#if PLATFORM_PS2 || PLATFORM_WII
#include "platform/Input.h"
#endif

static std::string resolveSourcePath(const std::string &path)
{
    if (PlatformStorage::exists(path))
        return path;

    std::vector<std::string> candidates;
    candidates.push_back(path);

    size_t colon = path.find(':');
    if (colon != std::string::npos)
    {
        std::string scheme = path.substr(0, colon + 1);
        std::string rest = path.substr(colon + 1);
        while (!rest.empty() && (rest.front() == '/' || rest.front() == '\\'))
            rest.erase(rest.begin());

        std::string restSlash = rest;
        for (char &c : restSlash) if (c == '\\') c = '/';
        std::string restBs = rest;
        for (char &c : restBs) if (c == '/') c = '\\';

        candidates.push_back(scheme + restSlash);
        candidates.push_back(scheme + "/" + restSlash);
        candidates.push_back(scheme + "\\" + restBs);

        std::string altScheme = scheme;
        if (scheme == "mass:") altScheme = "mass0:";
        else if (scheme == "mass0:") altScheme = "mass:";
        if (altScheme != scheme)
        {
            candidates.push_back(altScheme + restSlash);
            candidates.push_back(altScheme + "/" + restSlash);
            candidates.push_back(altScheme + "\\" + restBs);
        }

        candidates.push_back(restSlash);
        candidates.push_back("./" + restSlash);
    }
    else
    {
        std::string slashPath = path;
        for (char &c : slashPath) if (c == '\\') c = '/';
        candidates.push_back(slashPath);
        std::string bsPath = path;
        for (char &c : bsPath) if (c == '/') c = '\\';
        candidates.push_back(bsPath);
        candidates.push_back("./" + slashPath);
    }

    for (const auto &cand : candidates)
    {
        if (PlatformStorage::exists(cand))
            return cand;
        FILE *f = std::fopen(cand.c_str(), "rb");
        if (f)
        {
            std::fclose(f);
            return cand;
        }
    }
    return path;
}

static bool copyFileChunked(const std::string &srcPath, const std::string &dstPath)
{
    std::string resolved = resolveSourcePath(srcPath);
    MC_LOG_INFO("texturepacks", "[Copy] Start: src='%s' (resolved='%s') -> dst='%s'\n",
                srcPath.c_str(), resolved.c_str(), dstPath.c_str());

    if (resolved.empty() || dstPath.empty())
    {
        MC_LOG_ERROR("texturepacks", "[Copy] Empty path error!\n");
        return false;
    }

    if (resolved == dstPath)
    {
        MC_LOG_INFO("texturepacks", "[Copy] Source and destination are identical, skipping copy.\n");
        return true;
    }

    if (PlatformStorage::pathIsDirectory(dstPath))
    {
        MC_LOG_WARN("texturepacks", "[Copy] Target exists as directory! Removing '%s'\n", dstPath.c_str());
        PlatformStorage::removeFile(dstPath);
    }
    else
    {
        PlatformStorage::removeFile(dstPath);
    }

    // Primary: direct C stdio streaming (fastest, lowest memory overhead, single handle)
    FILE *in = std::fopen(resolved.c_str(), "rb");
    if (in)
    {
        FILE *out = std::fopen(dstPath.c_str(), "wb");
        if (out)
        {
            std::vector<char> buffer(65536);
            size_t n = 0;
            size_t totalCopied = 0;
            bool ok = true;
            while ((n = std::fread(buffer.data(), 1, buffer.size(), in)) > 0)
            {
                if (std::fwrite(buffer.data(), 1, n, out) != n)
                {
                    ok = false;
                    break;
                }
                totalCopied += n;
            }
            std::fflush(out);
            std::fclose(out);
            std::fclose(in);

            int64_t finalDstSize = PlatformStorage::getFileSize(dstPath);
            int64_t srcSize = PlatformStorage::getFileSize(resolved);
            if (ok && totalCopied > 0 && (srcSize <= 0 || finalDstSize == srcSize))
            {
                MC_LOG_INFO("texturepacks", "[Copy] Stdio streaming copy succeeded! %zu bytes copied\n", totalCopied);
                return true;
            }
            MC_LOG_WARN("texturepacks", "[Copy] Stdio streaming copy incomplete (copied=%zu, dstSize=%lld, srcSize=%lld), trying chunked fallback\n",
                        totalCopied, (long long)finalDstSize, (long long)srcSize);
        }
        else
        {
            std::fclose(in);
            MC_LOG_WARN("texturepacks", "[Copy] std::fopen for write failed: '%s'\n", dstPath.c_str());
        }
    }
    else
    {
        MC_LOG_WARN("texturepacks", "[Copy] std::fopen for read failed: '%s'\n", resolved.c_str());
    }

    int64_t totalSize = PlatformStorage::getFileSize(resolved);
    MC_LOG_INFO("texturepacks", "[Copy] Chunked fallback source size: %lld bytes\n", (long long)totalSize);

    if (totalSize > 0)
    {
        const size_t chunkSize = 65536;
        std::vector<unsigned char> chunk(chunkSize);
        size_t offset = 0;
        bool ok = true;
        while (offset < static_cast<size_t>(totalSize))
        {
            size_t toRead = std::min(chunkSize, static_cast<size_t>(totalSize) - offset);
            if (!PlatformStorage::readFileRange(resolved, offset, chunk.data(), toRead))
            {
                MC_LOG_WARN("texturepacks", "[Copy] readFileRange failed at offset %zu\n", offset);
                ok = false;
                break;
            }
            if (!PlatformStorage::appendFile(dstPath, chunk.data(), toRead))
            {
                MC_LOG_WARN("texturepacks", "[Copy] appendFile failed at offset %zu\n", offset);
                ok = false;
                break;
            }
            offset += toRead;
        }

        int64_t finalDstSize = PlatformStorage::getFileSize(dstPath);
        if (ok && offset == static_cast<size_t>(totalSize) && finalDstSize == totalSize)
        {
            MC_LOG_INFO("texturepacks", "[Copy] Chunked copy success! Copied %zu bytes, verified on disk\n", offset);
            return true;
        }
        MC_LOG_WARN("texturepacks", "[Copy] Chunked copy incomplete (offset=%zu, dstSize=%lld)\n",
                    offset, (long long)finalDstSize);
    }

    return false;
}

GuiConfirmTexturePackInstall::GuiConfirmTexturePackInstall(GuiScreen *parent, const TexturePackCandidate &pack)
    : parentScreen(parent)
    , packInfo(pack)
{
}

void GuiConfirmTexturePackInstall::initGui()
{
    controlList.clear();

    std::string btnText = packInfo.isInstalled ? "Update / Reinstall" : "Install";
    GuiButton *installBtn = new GuiButton(1, width / 2 - 155, height / 4 + 115, 150, 20, btnText);

    std::string lowerFileName = packInfo.fileName;
    std::transform(lowerFileName.begin(), lowerFileName.end(), lowerFileName.begin(), ::tolower);
    if (packInfo.type == "mod" && (lowerFileName.find("pack") != std::string::npos || lowerFileName.find("texture") != std::string::npos))
    {
        packInfo.type = "texturepack";
    }

    installBtn->enabled = true;

    controlList.push_back(installBtn);
    controlList.push_back(new GuiButton(2, width / 2 + 5, height / 4 + 115, 150, 20, "Cancel"));
}

void GuiConfirmTexturePackInstall::actionPerformed(GuiButton *button)
{
    if (!button->enabled)
        return;

    if (button->id == 1) // Install
    {
        std::string targetDir = mc != nullptr && mc->texturePackList != nullptr
            ? mc->texturePackList->getTexturePackDir()
            : "texturepacks";

        MC_LOG_INFO("texturepacks", "[Install] Installing '%s' into '%s'\n", packInfo.fileName.c_str(), targetDir.c_str());

        PlatformStorage::mkdirs(targetDir);
        std::string destPath = PlatformStorage::join(targetDir, packInfo.fileName);

        bool ok = false;
        std::string resolvedSrc = resolveSourcePath(packInfo.filePath);
        if (resolvedSrc == destPath)
        {
            MC_LOG_INFO("texturepacks", "[Install] Source is already at destination '%s'\n", destPath.c_str());
            ok = true;
        }
        else
        {
            ok = copyFileChunked(packInfo.filePath, destPath);
        }

        if (ok)
        {
            MC_LOG_INFO("texturepacks", "[Install] File copy succeeded to '%s'\n", destPath.c_str());

            if (mc != nullptr && mc->sndManager != nullptr)
                mc->sndManager->playSoundFX("random.click", 1.0f, 1.0f);

            if (mc != nullptr && mc->texturePackList != nullptr)
            {
                mc->texturePackList->purgeCachedPack(packInfo.fileName);
                mc->texturePackList->updateAvailableTexturePacks();

                bool verified = mc->texturePackList->isPackInstalled(packInfo.fileName);
                MC_LOG_INFO("texturepacks", "[Install] Post-update verification: isPackInstalled('%s') = %d\n",
                            packInfo.fileName.c_str(), (int)verified);
            }

            // Return to the original GuiTexturePacks screen through the parent chain
            GuiScreen *target = parentScreen;
            auto *listScreen = dynamic_cast<GuiLoadTexturePacksList*>(target);
            if (listScreen && listScreen->getParent())
            {
                auto *menuScreen = dynamic_cast<GuiLoadTexturePacksMenu*>(listScreen->getParent());
                if (menuScreen && menuScreen->getParent())
                    target = menuScreen->getParent();
            }
            mc->displayGuiScreen(target);
        }
        else
        {
            statusMessage = "Error al copiar el archivo al directorio de texturas.";
            isError = true;
            MC_LOG_ERROR("texturepacks", "[Install] Failed to copy '%s' -> '%s'\n",
                         packInfo.filePath.c_str(), destPath.c_str());
        }
    }
    else if (button->id == 2) // Cancel
    {
        mc->displayGuiScreen(parentScreen);
    }
}

void GuiConfirmTexturePackInstall::keyTyped(char_t c, int_t key)
{
    if (key == 1) // ESC
    {
        mc->displayGuiScreen(parentScreen);
        return;
    }
    GuiScreen::keyTyped(c, key);
}

void GuiConfirmTexturePackInstall::handleSpecializedMenuInput()
{
#if PLATFORM_PS2 || PLATFORM_WII
    const PlatformTextInputSnapshot pad = platformTextInputSnapshot(platformMenuPad());
    if ((pad.pressed & (PLATFORM_TEXT_BACK | PLATFORM_TEXT_CLOSE)) != 0)
    {
        mc->displayGuiScreen(parentScreen);
        return;
    }
#endif
}

void GuiConfirmTexturePackInstall::drawScreen(int_t mouseX, int_t mouseY, float_t partialTick)
{
    drawDefaultBackground();

    // Title
    drawCenteredString(fontRenderer, "Install Texture Pack", width / 2, 20, 0xFFFFFF);

    // Box details
    int_t startY = height / 4 + 10;

    std::string nameLine = std::string("\xc2\xa7") + "e" + packInfo.name;
    drawCenteredString(fontRenderer, nameLine, width / 2, startY, 0xFFFFFF);

    std::string authorLine = std::string("\xc2\xa7") + "7" + "By: " + (packInfo.author.empty() ? "Unknown" : packInfo.author);
    drawCenteredString(fontRenderer, authorLine, width / 2, startY + 16, 0x888888);

    std::string descLine = std::string("\xc2\xa7") + "8" + packInfo.description;
    drawCenteredString(fontRenderer, descLine, width / 2, startY + 32, 0x888888);

    std::string pkgLine = std::string("\xc2\xa7") + "f" + "Package Version: " + std::string("\xc2\xa7") + "a" + packInfo.version;
    drawCenteredString(fontRenderer, pkgLine, width / 2, startY + 54, 0xFFFFFF);

    std::string instLine;
    if (!packInfo.isInstalled)
    {
        instLine = std::string("\xc2\xa7") + "f" + "Status: " + std::string("\xc2\xa7") + "c" + "Not Installed";
    }
    else
    {
        instLine = std::string("\xc2\xa7") + "f" + "Status: " + std::string("\xc2\xa7") + "a" + "Installed";
    }
    drawCenteredString(fontRenderer, instLine, width / 2, startY + 70, 0xFFFFFF);

    if (!statusMessage.empty())
    {
        int_t color = isError ? 0xFF5555 : 0x55FF55;
        drawCenteredString(fontRenderer, statusMessage, width / 2, startY + 92, color);
    }

    GuiScreen::drawScreen(mouseX, mouseY, partialTick);
}
