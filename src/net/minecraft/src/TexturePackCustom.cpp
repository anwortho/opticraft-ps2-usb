#include "platform/Log.h"
#include "TexturePackCustom.h"
#include "java/String.h"
#include "java/BufferedImage.h"
#include "mods/OchPackReader.h"
#include "unzip.h"
#include "stb_image.h"

#include <iostream>
#include <algorithm>
#include <fstream>
#include <sstream>
#include <vector>
#include <cstdio>
#include <cstring>
#include <streambuf>
#include <istream>
#include "Minecraft.h"
#include "RenderEngine.h"
#include "platform/RenderAPI.h"



static std::string resolveZipPath(const std::string &path)
{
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
		FILE *f = std::fopen(cand.c_str(), "rb");
		if (f)
		{
			unsigned char sig[4];
			size_t n = std::fread(sig, 1, 4, f);
			std::fclose(f);
			if (n >= 2 && sig[0] == 0x50 && sig[1] == 0x4B)
			{
				return cand;
			}
		}
	}
	return path;
}

class MemoryStreamBuffer : public std::streambuf
{
public:
	MemoryStreamBuffer(char *data, size_t size)
		: begin_(data), end_(data + size)
	{
		setg(begin_, begin_, end_);
	}

protected:
	pos_type seekoff(off_type off, std::ios_base::seekdir dir, std::ios_base::openmode which = std::ios_base::in) override
	{
		if (!(which & std::ios_base::in)) return pos_type(off_type(-1));
		char *target = nullptr;
		if (dir == std::ios_base::beg) target = begin_ + off;
		else if (dir == std::ios_base::cur) target = gptr() + off;
		else if (dir == std::ios_base::end) target = end_ + off;
		if (!target || target < begin_ || target > end_) return pos_type(off_type(-1));
		setg(begin_, target, end_);
		return pos_type(target - begin_);
	}

	pos_type seekpos(pos_type sp, std::ios_base::openmode which = std::ios_base::in) override
	{
		return seekoff(off_type(sp), std::ios_base::beg, which);
	}

private:
	char *begin_;
	char *end_;
};

class MemoryInputStream : public std::istream
{
public:
	MemoryInputStream(std::vector<char> &&buffer)
		: std::istream(&buf_)
		, storage_(std::move(buffer))
		, buf_(storage_.data(), storage_.size())
	{
	}

private:
	std::vector<char> storage_;
	MemoryStreamBuffer buf_;
};

static bool readZipEntryDirect(unzFile uf, const std::string &entryName, std::vector<char> &out)
{
	if (!uf)
		return false;

	if (unzLocateFile(uf, entryName.c_str(), 2) != UNZ_OK)
		return false;

	unz_file_info fileInfo;
	if (unzGetCurrentFileInfo(uf, &fileInfo, nullptr, 0, nullptr, 0, nullptr, 0) != UNZ_OK)
		return false;

	if (unzOpenCurrentFile(uf) != UNZ_OK)
		return false;

	out.resize(fileInfo.uncompressed_size);
	int readBytes = unzReadCurrentFile(uf, out.data(), static_cast<unsigned int>(fileInfo.uncompressed_size));
	unzCloseCurrentFile(uf);

	if (readBytes < 0)
	{
		out.clear();
		return false;
	}
	out.resize(readBytes);
	return true;
}

TexturePackCustom::TexturePackCustom(const std::string &file) :
	texturePackZipFile(nullptr),
	texturePackName(-1),
	texturePackThumbnail(nullptr),
	texturePackFile(file)
{
	size_t lastSep = file.find_last_of("/\\");
	texturePackFileName = (lastSep != std::string::npos) ? file.substr(lastSep + 1) : file;
}

TexturePackCustom::~TexturePackCustom()
{
	closeTexturePackFile();
}

std::string TexturePackCustom::truncateString(const std::string &s)
{
	const jstring value(s);
	return String::utf16Length(value) > 34 ? String::substringUtf16(value, 0, 34) : value;
}

void TexturePackCustom::buildIndex()
{
	entryIndex.clear();

	if (!texturePackZipFile)
		return;

	unzFile uf = static_cast<unzFile>(texturePackZipFile);
	if (unzGoToFirstFile(uf) != UNZ_OK)
		return;

	do
	{
		char filename[256];
		unz64_file_pos filePos;
		if (unzGetFilePos64(uf, &filePos) == UNZ_OK &&
		    unzGetCurrentFileInfo(uf, nullptr, filename, sizeof(filename), nullptr, 0, nullptr, 0) == UNZ_OK)
		{
			std::string name(filename);
			std::string lowerName = name;
			std::transform(lowerName.begin(), lowerName.end(), lowerName.begin(), ::tolower);
			for (char &c : lowerName) if (c == '\\') c = '/';
			while (!lowerName.empty() && lowerName.front() == '/')
				lowerName.erase(lowerName.begin());

			FilePosData d;
			d.pos_in_zip_directory = filePos.pos_in_zip_directory;
			d.num_of_file = filePos.num_of_file;
			entryIndex[lowerName] = d;
		}
	} while (unzGoToNextFile(uf) == UNZ_OK);
}

void TexturePackCustom::getTexturePackFolder(Minecraft *minecraft)
{
	(void)minecraft;
	std::string resolved = resolveZipPath(texturePackFile);
	unzFile zipfile = unzOpen(resolved.c_str());
	if (zipfile)
	{
		texturePackFile = resolved;
	}
	else
	{
		MC_LOG_ERROR("resources", "Failed to open texture pack: %s\n", texturePackFile.c_str());
		return;
	}

	isFileValid = true;

	// 1. Read pack.txt if present
	std::vector<char> packTxtBuf;
	if (!readZipEntryDirect(zipfile, "pack.txt", packTxtBuf))
	{
		// Check nested entries ending in /pack.txt
		if (unzGoToFirstFile(zipfile) == UNZ_OK)
		{
			do {
				char fn[256];
				if (unzGetCurrentFileInfo(zipfile, nullptr, fn, sizeof(fn), nullptr, 0, nullptr, 0) == UNZ_OK)
				{
					std::string s(fn);
					std::transform(s.begin(), s.end(), s.begin(), ::tolower);
					if (s.size() >= 8 && s.compare(s.size() - 8, 8, "pack.txt") == 0)
					{
						readZipEntryDirect(zipfile, fn, packTxtBuf);
						break;
					}
				}
			} while (unzGoToNextFile(zipfile) == UNZ_OK);
		}
	}

	if (!packTxtBuf.empty())
	{
		packTxtBuf.push_back('\0');
		std::istringstream iss(packTxtBuf.data());
		std::string line;
		if (std::getline(iss, line))
			firstDescriptionLine = truncateString(line);
		if (std::getline(iss, line))
			secondDescriptionLine = truncateString(line);
	}
	else
	{
		// Fallback: check mod.info / manifest.txt for .ochpack texture packs
		std::vector<char> modInfoBuf;
		if (readZipEntryDirect(zipfile, "mod.info", modInfoBuf) || readZipEntryDirect(zipfile, "manifest.txt", modInfoBuf))
		{
			if (!modInfoBuf.empty())
			{
				modInfoBuf.push_back('\0');
				std::istringstream iss(modInfoBuf.data());
				std::string line;
				std::string name, desc;
				while (std::getline(iss, line))
				{
					size_t eq = line.find('=');
					if (eq == std::string::npos) eq = line.find(':');
					if (eq != std::string::npos)
					{
						std::string k = line.substr(0, eq);
						std::string v = line.substr(eq + 1);
						while (!k.empty() && (k.back() == ' ' || k.back() == '\r' || k.back() == '\t')) k.pop_back();
						while (!v.empty() && (v.front() == ' ' || v.front() == '\t')) v.erase(v.begin());
						while (!v.empty() && (v.back() == '\r' || v.back() == ' ')) v.pop_back();
						std::transform(k.begin(), k.end(), k.begin(), ::tolower);
						if (k == "name") name = v;
						else if (k == "description") desc = v;
					}
				}
				if (!name.empty()) firstDescriptionLine = truncateString(name);
				if (!desc.empty()) secondDescriptionLine = truncateString(desc);
			}
		}
		if (firstDescriptionLine.empty())
		{
			firstDescriptionLine = truncateString(texturePackFileName);
			secondDescriptionLine = "Custom Texture Pack";
		}
	}

	// 2. Read pack.png (or icon.png) for thumbnail
	texturePackThumbnail.reset();
	std::vector<char> packPngBuf;
	if (!readZipEntryDirect(zipfile, "pack.png", packPngBuf) && !readZipEntryDirect(zipfile, "icon.png", packPngBuf))
	{
		// Check nested entries ending in /pack.png or /icon.png
		if (unzGoToFirstFile(zipfile) == UNZ_OK)
		{
			do {
				char fn[256];
				if (unzGetCurrentFileInfo(zipfile, nullptr, fn, sizeof(fn), nullptr, 0, nullptr, 0) == UNZ_OK)
				{
					std::string s(fn);
					std::transform(s.begin(), s.end(), s.begin(), ::tolower);
					if ((s.size() >= 8 && s.compare(s.size() - 8, 8, "pack.png") == 0) ||
					    (s.size() >= 8 && s.compare(s.size() - 8, 8, "icon.png") == 0))
					{
						readZipEntryDirect(zipfile, fn, packPngBuf);
						break;
					}
				}
			} while (unzGoToNextFile(zipfile) == UNZ_OK);
		}
	}

	if (!packPngBuf.empty())
	{
		try
		{
			int w = 0, h = 0, comp = 0;
			if (stbi_info_from_memory(reinterpret_cast<const stbi_uc*>(packPngBuf.data()), static_cast<int>(packPngBuf.size()), &w, &h, &comp))
			{
#ifdef PS2_PLATFORM
				constexpr int MAX_THUMB_SOURCE_DIM = 256;
#else
				constexpr int MAX_THUMB_SOURCE_DIM = 512;
#endif
				if (w > 0 && h > 0 && w <= MAX_THUMB_SOURCE_DIM && h <= MAX_THUMB_SOURCE_DIM)
				{
					stbi_uc *raw_data = stbi_load_from_memory(
						reinterpret_cast<const stbi_uc*>(packPngBuf.data()),
						static_cast<int>(packPngBuf.size()),
						&w, &h, &comp, STBI_rgb_alpha);
					if (raw_data != nullptr)
					{
						const std::size_t byteCount = static_cast<std::size_t>(w) * static_cast<std::size_t>(h) * 4u;
						auto rawBuf = Util::make_unique<unsigned char[]>(byteCount);
						std::memcpy(rawBuf.get(), raw_data, byteCount);
						stbi_image_free(raw_data);

						BufferedImage img(w, h, std::move(rawBuf));
						if (img.getWidth() > 64 || img.getHeight() > 64)
							img = img.downscaleToMax(64);
						texturePackThumbnail = Util::make_unique<BufferedImage>(std::move(img));
					}
				}
				else
				{
					MC_LOG_INFO("texturepacks", "[TexturePackCustom] Thumbnail %dx%d exceeds limit (%d), skipping to conserve RAM\n",
					            w, h, MAX_THUMB_SOURCE_DIM);
				}
			}
		}
		catch (...)
		{
			texturePackThumbnail.reset();
		}
	}

	unzClose(zipfile);
}

void TexturePackCustom::getResourceAsStream(Minecraft *minecraft)
{
	if (minecraft != nullptr && minecraft->renderEngine != nullptr && texturePackName >= 0)
	{
		minecraft->renderEngine->deleteTexture(texturePackName);
		texturePackName = -1;
	}
	closeTexturePackFile();
}

void TexturePackCustom::bindThumbnailTexture(Minecraft *minecraft)
{
	if (minecraft == nullptr || minecraft->renderEngine == nullptr)
		return;

	if (texturePackThumbnail != nullptr && texturePackName < 0)
	{
		texturePackName = minecraft->renderEngine->allocateAndSetupTexture(texturePackThumbnail.get());
		texturePackThumbnail.reset(); // Free EE RAM buffer immediately after GPU upload
	}
	if (texturePackName >= 0)
	{
		minecraft->renderEngine->bindTexture(texturePackName);
		return;
	}

	renderBindTexture(minecraft->renderEngine->getTexture("/gui/unknown_pack.png"));
}

void TexturePackCustom::loadTexturePack()
{
	closeTexturePackFile();
	std::string resolved = resolveZipPath(texturePackFile);
	texturePackZipFile = unzOpen(resolved.c_str());
	if (texturePackZipFile)
	{
		texturePackFile = resolved;
	}
	else
	{
		MC_LOG_ERROR("resources", "Failed to open texture pack: %s\n", texturePackFile.c_str());
		return;
	}

	buildIndex();
	if (texturePackZipFile && !entryIndex.empty())
		isFileValid = true;
}

void TexturePackCustom::closeTexturePackFile()
{
	if (texturePackZipFile)
	{
		unzClose(static_cast<unzFile>(texturePackZipFile));
		texturePackZipFile = nullptr;
	}
	entryIndex.clear();
}

std::istream* TexturePackCustom::getResourceAsStream(const std::string &s)
{
	if (texturePackZipFile)
	{
		std::string entryName = s;
		while (!entryName.empty() && (entryName.front() == '/' || entryName.front() == '\\'))
			entryName.erase(entryName.begin());
		for (char &c : entryName) if (c == '\\') c = '/';

		std::string lowerName = entryName;
		std::transform(lowerName.begin(), lowerName.end(), lowerName.begin(), ::tolower);

		auto it = entryIndex.find(lowerName);
		if (it == entryIndex.end())
		{
			// Check if entry was nested inside a root folder (e.g. MyPack/terrain.png)
			std::string suffix = "/" + lowerName;
			for (auto pair = entryIndex.begin(); pair != entryIndex.end(); ++pair)
			{
				if (pair->first.size() >= suffix.size() &&
				    pair->first.compare(pair->first.size() - suffix.size(), suffix.size(), suffix) == 0)
				{
					it = pair;
					break;
				}
			}
		}

		if (it != entryIndex.end())
		{
			unzFile uf = static_cast<unzFile>(texturePackZipFile);
			unz64_file_pos fpos;
			fpos.pos_in_zip_directory = it->second.pos_in_zip_directory;
			fpos.num_of_file = it->second.num_of_file;
			if (unzGoToFilePos64(uf, &fpos) == UNZ_OK)
			{
				unz_file_info fileInfo;
				if (unzGetCurrentFileInfo(uf, &fileInfo, nullptr, 0, nullptr, 0, nullptr, 0) == UNZ_OK)
				{
					if (unzOpenCurrentFile(uf) == UNZ_OK)
					{
						std::vector<char> buf(fileInfo.uncompressed_size);
						int readBytes = unzReadCurrentFile(uf, buf.data(), static_cast<unsigned int>(fileInfo.uncompressed_size));
						unzCloseCurrentFile(uf);
						if (readBytes > 0)
						{
							buf.resize(readBytes);
							return new MemoryInputStream(std::move(buf));
						}
					}
				}
			}
		}
	}
	return TexturePackBase::getResourceAsStream(s);
}

std::vector<std::string> TexturePackCustom::listResources(const std::string &prefix, const std::string &suffix)
{
	if (texturePackZipFile == nullptr || entryIndex.empty())
		return TexturePackBase::listResources(prefix, suffix);

	std::vector<std::string> result;
	std::string normalizedPrefix = prefix;
	while (!normalizedPrefix.empty() && (normalizedPrefix.front() == '/' || normalizedPrefix.front() == '\\'))
		normalizedPrefix.erase(normalizedPrefix.begin());
	std::transform(normalizedPrefix.begin(), normalizedPrefix.end(), normalizedPrefix.begin(), ::tolower);

	std::string lowerSuffix = suffix;
	std::transform(lowerSuffix.begin(), lowerSuffix.end(), lowerSuffix.begin(), ::tolower);

	for (const auto &pair : entryIndex)
	{
		const std::string &name = pair.first;
		if (name.rfind(normalizedPrefix, 0) == 0)
		{
			if (lowerSuffix.empty() || (name.size() >= lowerSuffix.size() && name.compare(name.size() - lowerSuffix.size(), lowerSuffix.size(), lowerSuffix) == 0))
			{
				result.push_back("/" + name);
			}
		}
	}
	std::sort(result.begin(), result.end());
	return result;
}
