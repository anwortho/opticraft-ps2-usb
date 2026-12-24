#include "platform/Log.h"
#include "TexturePackList.h"
#include "platform/Storage.h"
#include "mods/OchPackReader.h"

#include <algorithm>
#include <cctype>
#include <iostream>
#include "TexturePackDefault.h"
#include "TexturePackCustom.h"
#include "Minecraft.h"
#include "GameSettings.h"
#include "java/String.h"
#ifdef PS2_PLATFORM
#include "ps2/storage/assets/Ps2Assets.h"
#endif

TexturePackList::TexturePackList(Minecraft *minecraft, const std::string &file) :
	mc(minecraft),
	defaultTexturePack(new TexturePackDefault()),
	selectedTexturePack(nullptr)
{
#ifdef PS2_PLATFORM
	std::string inst = Ps2Assets::installDir();
	if (!inst.empty() && inst.compare(0, 4, "mc0:") != 0 && inst.compare(0, 4, "mc1:") != 0 &&
	    inst.compare(0, 6, "cdrom0") != 0 && inst.compare(0, 5, "cdrom") != 0)
		texturePackDir = PlatformStorage::join(inst, "texturepacks");
	else if (PlatformStorage::exists("mass:/OptiCraftHeritage") || PlatformStorage::exists("mass:/"))
		texturePackDir = "mass:/OptiCraftHeritage/texturepacks";
	else
		texturePackDir = "mass:/texturepacks";
#else
	texturePackDir = file + "/texturepacks";
#endif
	PlatformStorage::mkdirs(texturePackDir);
	currentTexturePack = minecraft->gameSettings->skin;
	updateAvailableTexturePacks();
	if (selectedTexturePack != nullptr)
	{
		selectedTexturePack->loadTexturePack();
		if (!selectedTexturePack->isValid())
		{
			MC_LOG_WARN("texturepacks", "Selected pack '%s' is invalid, resetting to Default.\n",
						selectedTexturePack->texturePackFileName.c_str());
			selectedTexturePack->closeTexturePackFile();
			selectedTexturePack = defaultTexturePack;
			currentTexturePack = "Default";
			if (mc != nullptr && mc->gameSettings != nullptr)
			{
				mc->gameSettings->skin = "Default";
				mc->gameSettings->saveOptions();
			}
			selectedTexturePack->loadTexturePack();
		}
	}
	else
	{
		selectedTexturePack = defaultTexturePack;
		currentTexturePack = "Default";
		if (mc != nullptr && mc->gameSettings != nullptr)
		{
			mc->gameSettings->skin = "Default";
			mc->gameSettings->saveOptions();
		}
		selectedTexturePack->loadTexturePack();
	}
}

TexturePackList::~TexturePackList()
{
	if (selectedTexturePack != nullptr)
		selectedTexturePack->closeTexturePackFile();
	for (auto &entry : soundPool)
		delete entry.second;
	soundPool.clear();
	availableTexturePacks.clear();
	delete defaultTexturePack;
	defaultTexturePack = nullptr;
	selectedTexturePack = nullptr;
}

bool TexturePackList::setTexturePack(TexturePackBase *texturepackbase)
{
	if (texturepackbase == nullptr)
		texturepackbase = defaultTexturePack;

	MC_LOG_INFO("texturepacks", "[PackList] setTexturePack requested: '%s'\n",
	            texturepackbase->texturePackFileName.c_str());

	if (texturepackbase == selectedTexturePack)
	{
		selectedTexturePack->loadTexturePack();
		return false;
	}
	else
	{
		if (selectedTexturePack != nullptr)
			selectedTexturePack->closeTexturePackFile();
		currentTexturePack = texturepackbase->texturePackFileName;
		selectedTexturePack = texturepackbase;
		mc->gameSettings->skin = currentTexturePack;
		mc->gameSettings->saveOptions();
		selectedTexturePack->loadTexturePack();
		if (!selectedTexturePack->isValid())
		{
			MC_LOG_WARN("texturepacks", "[PackList] Selected pack '%s' is invalid, resetting to Default.\n",
						selectedTexturePack->texturePackFileName.c_str());
			selectedTexturePack->closeTexturePackFile();
			selectedTexturePack = defaultTexturePack;
			currentTexturePack = "Default";
			if (mc != nullptr && mc->gameSettings != nullptr)
			{
				mc->gameSettings->skin = "Default";
				mc->gameSettings->saveOptions();
			}
			selectedTexturePack->loadTexturePack();
		}
		MC_LOG_INFO("texturepacks", "[PackList] Pack active: '%s' (isValid=%d)\n",
		            selectedTexturePack->texturePackFileName.c_str(), (int)selectedTexturePack->isValid());
		return true;
	}
}

void TexturePackList::updateAvailableTexturePacks()
{
	std::vector<TexturePackBase*> arraylist;
	selectedTexturePack = nullptr;
	arraylist.push_back(defaultTexturePack);

	std::vector<std::string> scanDirs;
	if (!texturePackDir.empty())
		scanDirs.push_back(texturePackDir);

#ifdef PS2_PLATFORM
	std::string inst = Ps2Assets::installDir();
	if (!inst.empty())
	{
		scanDirs.push_back(PlatformStorage::join(inst, "texturepacks"));
		scanDirs.push_back(PlatformStorage::join(inst, "TEXTUREPACKS"));
		if (inst.back() == ':')
		{
			scanDirs.push_back(inst + "texturepacks");
			scanDirs.push_back(inst + "/texturepacks");
		}
	}
	scanDirs.push_back("mass:/OptiCraftHeritage/texturepacks");
	scanDirs.push_back("mass:/texturepacks");
	scanDirs.push_back("mass:/TEXTUREPACKS");
	scanDirs.push_back("mass0:/OptiCraftHeritage/texturepacks");
	scanDirs.push_back("mass0:/texturepacks");
	scanDirs.push_back("usb/texturepacks");
	scanDirs.push_back("host:texturepacks");
	scanDirs.push_back("host:/texturepacks");
	scanDirs.push_back("cdrom0:/texturepacks");
	scanDirs.push_back("cdrom0:/TEXTUREPACKS");
#endif
	scanDirs.push_back("./texturepacks");
	scanDirs.push_back("texturepacks");
	scanDirs.push_back("usb/texturepacks");
	scanDirs.push_back("./usb/texturepacks");

	std::vector<std::string> uniqueScanDirs;
	for (const auto &d : scanDirs)
	{
		if (!d.empty() && std::find(uniqueScanDirs.begin(), uniqueScanDirs.end(), d) == uniqueScanDirs.end())
			uniqueScanDirs.push_back(d);
	}

	MC_LOG_INFO("texturepacks", "[PackList] updateAvailableTexturePacks started. texturePackDir='%s'\n", texturePackDir.c_str());

	for (const auto &dir : uniqueScanDirs)
	{
		std::vector<std::string> entries;
		if (!PlatformStorage::listPathEntries(dir, entries) || entries.empty())
			continue;

		MC_LOG_INFO("texturepacks", "[PackList] Scanning dir: '%s' (%zu entries)\n", dir.c_str(), entries.size());

		for (const auto &filename : entries)
		{
			std::string lowerName = filename;
			std::transform(lowerName.begin(), lowerName.end(), lowerName.begin(), ::tolower);
			bool isZip = (lowerName.size() >= 4 && lowerName.substr(lowerName.size() - 4) == ".zip");
			bool isOch = (lowerName.size() >= 8 && lowerName.substr(lowerName.size() - 8) == ".ochpack");
			if (!isZip && !isOch)
				continue;

			std::string fullPath = PlatformStorage::join(dir, filename);
			if (PlatformStorage::pathIsDirectory(fullPath))
			{
				MC_LOG_WARN("texturepacks", "[PackList] Skipping directory with pack extension: '%s'\n", fullPath.c_str());
				continue;
			}

			std::int64_t fsize = PlatformStorage::getFileSize(fullPath);
			if (fsize <= 22)
			{
				MC_LOG_WARN("texturepacks", "[PackList] Skipping tiny/empty file '%s' (size=%lld)\n", fullPath.c_str(), (long long)fsize);
				continue;
			}

			if (isOch)
			{
				OchPackInfo info;
				if (OchPackReader::readInfo(fullPath, info))
				{
					if (info.type == "mod")
					{
						// Skip gameplay code mods unless filename indicates a texture pack
						if (lowerName.find("pack") == std::string::npos && lowerName.find("texture") == std::string::npos)
							continue;
					}
				}
			}

			bool alreadyAdded = false;
			for (auto *existing : arraylist)
			{
				if (existing && (existing->texturePackFileName == jstring(filename) || existing->texturePackFileName == jstring(fullPath)))
				{
					alreadyAdded = true;
					break;
				}
			}
			if (alreadyAdded)
				continue;

			std::string s = filename + ":" + std::to_string(fsize);

			try
			{
				auto it = soundPool.find(s);
				if (it == soundPool.end())
				{
					TexturePackCustom *texturepackcustom = new TexturePackCustom(fullPath);
					texturepackcustom->texturePackFolder = s;
					soundPool[s] = texturepackcustom;
					texturepackcustom->getTexturePackFolder(mc);
				}
				TexturePackBase *texturepackbase1 = soundPool[s];
				if (texturepackbase1->texturePackFileName == currentTexturePack || jstring(fullPath) == currentTexturePack)
				{
					selectedTexturePack = texturepackbase1;
				}
				arraylist.push_back(texturepackbase1);
				MC_LOG_INFO("texturepacks", "[PackList]   Added '%s' (size=%lld, valid=%d, desc='%s')\n",
				            texturepackbase1->texturePackFileName.c_str(), (long long)fsize,
				            (int)texturepackbase1->isValid(), texturepackbase1->firstDescriptionLine.c_str());
			}
			catch (std::exception &ioexception)
			{
				MC_LOG_ERROR("texturepacks", "[PackList] Exception reading '%s': %s\n", fullPath.c_str(), ioexception.what());
			}
		}
	}

	if (selectedTexturePack == nullptr || !selectedTexturePack->isValid())
	{
		selectedTexturePack = defaultTexturePack;
		currentTexturePack = "Default";
		if (mc != nullptr && mc->gameSettings != nullptr && mc->gameSettings->skin != "Default")
		{
			mc->gameSettings->skin = "Default";
			mc->gameSettings->saveOptions();
		}
	}

	for (auto *tp : availableTexturePacks)
	{
		bool found = false;
		for (auto *tp2 : arraylist)
		{
			if (tp == tp2) { found = true; break; }
		}
		if (!found)
		{
			soundPool.erase(tp->texturePackFolder);
			delete tp;
		}
	}

	availableTexturePacks = arraylist;

	MC_LOG_INFO("texturepacks", "[PackList] Finished update. Total available packs: %zu, Active: '%s'\n",
	            availableTexturePacks.size(), selectedTexturePack ? selectedTexturePack->texturePackFileName.c_str() : "none");
	for (size_t i = 0; i < availableTexturePacks.size(); ++i)
	{
		MC_LOG_INFO("texturepacks", "[PackList]   [%zu] '%s'%s\n",
		            i, availableTexturePacks[i]->texturePackFileName.c_str(),
		            availableTexturePacks[i] == selectedTexturePack ? " [SELECTED]" : "");
	}
}

const std::vector<TexturePackBase*> &TexturePackList::getAvailableTexturePacks() const
{
	return availableTexturePacks;
}

TexturePackBase *TexturePackList::getSelectedTexturePack() const
{
	return selectedTexturePack;
}

bool TexturePackList::deleteTexturePack(TexturePackBase *pack)
{
	if (pack == nullptr || pack == defaultTexturePack)
		return false;

	if (pack == selectedTexturePack)
	{
		setTexturePack(defaultTexturePack);
	}

	std::string path = pack->getFilePath();
	pack->closeTexturePackFile();

	// Remove from soundPool so the stale/closed object is completely purged
	for (auto it = soundPool.begin(); it != soundPool.end(); )
	{
		if (it->second == pack)
			it = soundPool.erase(it);
		else
			++it;
	}

	auto itAvail = std::find(availableTexturePacks.begin(), availableTexturePacks.end(), pack);
	if (itAvail != availableTexturePacks.end())
		availableTexturePacks.erase(itAvail);

	delete pack;

	if (!path.empty())
	{
		PlatformStorage::removeFile(path);
		std::remove(path.c_str());
	}

	updateAvailableTexturePacks();
	return true;
}

void TexturePackList::purgeCachedPack(const std::string &fileName)
{
	std::string base = fileName;
	size_t sep = base.find_last_of("/\\");
	if (sep != std::string::npos)
		base = base.substr(sep + 1);

	for (auto it = soundPool.begin(); it != soundPool.end(); )
	{
		std::string key = it->first;
		if (key.find(base) != std::string::npos || (it->second && it->second->texturePackFileName == jstring(base)))
		{
			delete it->second;
			it = soundPool.erase(it);
		}
		else
		{
			++it;
		}
	}
}

bool TexturePackList::isPackInstalled(const std::string &fileName) const
{
	std::string target = fileName;
	size_t sep = target.find_last_of("/\\");
	if (sep != std::string::npos)
		target = target.substr(sep + 1);

	std::string lowerTarget = target;
	std::transform(lowerTarget.begin(), lowerTarget.end(), lowerTarget.begin(), ::tolower);

	for (const auto *pack : availableTexturePacks)
	{
		if (pack == nullptr || pack == defaultTexturePack)
			continue;

		std::string packName = pack->texturePackFileName;
		size_t pSep = packName.find_last_of("/\\");
		if (pSep != std::string::npos)
			packName = packName.substr(pSep + 1);

		std::string lowerPackName = packName;
		std::transform(lowerPackName.begin(), lowerPackName.end(), lowerPackName.begin(), ::tolower);

		if (lowerPackName == lowerTarget)
			return true;
	}
	return false;
}
