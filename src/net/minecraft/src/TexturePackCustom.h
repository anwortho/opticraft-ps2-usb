#pragma once

#include "TexturePackBase.h"
#include <memory>
#include <string>
#include <vector>
#include <unordered_map>

// minizip's opaque zip handle ("typedef void* unzFile" in unzip.h). minizip is
// compiled into every target of this project -- desktop through the root
// CMakeLists (OPTICRAFT_MINIZIP_SOURCES), 3DS/PS2/Wii through their cmake/
// platform files, all for the mods system's OchPackReader -- so the texture
// pack path shares it instead of vendoring a second zip library.
#include "unzip.h"

class BufferedImage;
class Minecraft;

// net.minecraft.src.TexturePackCustom
class TexturePackCustom : public TexturePackBase
{
public:
	TexturePackCustom(const std::string &file);
	~TexturePackCustom() override;

	void getTexturePackFolder(Minecraft *minecraft) override;
	void getResourceAsStream(Minecraft *minecraft) override;
	void bindThumbnailTexture(Minecraft *minecraft) override;
	void loadTexturePack() override;
	void closeTexturePackFile() override;
	std::istream* getResourceAsStream(const std::string &s) override;
	std::vector<std::string> listResources(const std::string &prefix, const std::string &suffix) override;
	bool isDefault() const override { return false; }
	bool isValid() const override { return texturePackZipFile != nullptr ? !entryIndex.empty() : isFileValid; }
	std::string getFilePath() const override { return texturePackFile; }

private:
	std::string truncateString(const std::string &s);
	void buildIndex();

	void *texturePackZipFile; // unzFile handle
	int_t texturePackName; // Renderer texture handle
	std::unique_ptr<BufferedImage> texturePackThumbnail;
	std::string texturePackFile;
	bool isFileValid = false;

	struct FilePosData {
		uint64_t pos_in_zip_directory;
		uint64_t num_of_file;
	};
	std::unordered_map<std::string, FilePosData> entryIndex;
};
