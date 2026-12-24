#include "StringTranslate.h"

#include "GameResources.h"
#include "platform/Log.h"
#include "NewFeatures.h"
#include <memory>

namespace
{
std::unique_ptr<std::istream> openLanguageResource(const std::string &path)
{
    return GameResources::open(path);
}

bool hasCodepointAtLeast256(const std::string &text)
{
    for (std::size_t i = 0; i < text.size();)
    {
        unsigned char c = (unsigned char)text[i];
        unsigned int codepoint = 0;
        std::size_t length = 1;
        if (c < 0x80)
        {
            codepoint = c;
        }
        else if ((c & 0xe0) == 0xc0 && i + 1 < text.size())
        {
            codepoint = ((c & 0x1f) << 6) | ((unsigned char)text[i + 1] & 0x3f);
            length = 2;
        }
        else if ((c & 0xf0) == 0xe0 && i + 2 < text.size())
        {
            codepoint = ((c & 0x0f) << 12) | (((unsigned char)text[i + 1] & 0x3f) << 6)
                      | ((unsigned char)text[i + 2] & 0x3f);
            length = 3;
        }
        else if ((c & 0xf8) == 0xf0 && i + 3 < text.size())
        {
            codepoint = ((c & 0x07) << 18) | (((unsigned char)text[i + 1] & 0x3f) << 12)
                      | (((unsigned char)text[i + 2] & 0x3f) << 6)
                      | ((unsigned char)text[i + 3] & 0x3f);
            length = 4;
        }
        else
        {
            codepoint = 0x100;
        }
        if (codepoint >= 0x100)
            return true;
        i += length;
    }
    return false;
}

#ifdef PS2_PLATFORM
// Whole-file version of hasCodepointAtLeast256: true only if every value in
// the file (key=value lines; keys are always plain-ASCII identifiers, so
// only values are worth checking) stays inside codepoints 0..255. A missing
// or unreadable file returns false -- exclude rather than guess.
bool languageFileIsLatin1Only(const std::string &path)
{
    std::unique_ptr<std::istream> owned = openLanguageResource(path);
    std::istream *input = owned.get();
    if (input == nullptr || !(*input))
        return false;

    std::string line;
    while (std::getline(*input, line))
    {
        if (!line.empty() && line.back() == '\r')
            line.pop_back();
        if (line.empty() || line[0] == '#')
            continue;
        if (hasCodepointAtLeast256(line))
            return false;
    }
    return true;
}
#endif
}

StringTranslate *StringTranslate::instance = nullptr;

StringTranslate::StringTranslate()
    : currentLanguage()
    , unicode(false)
{
    loadLanguageList();
    setLanguage("en_US");
}

StringTranslate *StringTranslate::getInstance()
{
    if (instance == nullptr)
        instance = new StringTranslate();
    return instance;
}

const std::map<std::string, std::string> &StringTranslate::getLanguageList() const
{
    return languageList;
}

void StringTranslate::filterToLatinLanguagesOnPs2()
{
#ifdef PS2_PLATFORM
    if (latinFiltered)
        return;
    latinFiltered = true;

    for (auto it = languageList.begin(); it != languageList.end(); )
    {
        // en_US is always ASCII by construction (it's the mandatory fallback
        // loaded first in setLanguage()); skip the redundant file read.
        if (it->first == "en_US" || languageFileIsLatin1Only("/lang/" + it->first + ".lang"))
            ++it;
        else
            it = languageList.erase(it);
    }

    if (languageList.find("en_US") == languageList.end())
        languageList["en_US"] = "English (US)";
#endif
}

bool StringTranslate::isLatin1SafeLanguageOnPs2(const std::string &language)
{
#ifdef PS2_PLATFORM
    if (language == "en_US")
        return true;
    return languageFileIsLatin1Only("/lang/" + language + ".lang");
#else
    (void)language;
    return true;
#endif
}

void StringTranslate::loadLanguageList()
{
    languageList.clear();
    std::unique_ptr<std::istream> owned = openLanguageResource("/lang/languages.txt");
    std::istream *input = owned.get();
    if (input != nullptr)
    {
        std::string line;
        while (std::getline(*input, line))
        {
            if (!line.empty() && line.back() == '\r')
                line.pop_back();
            std::size_t equals = line.find('=');
            if (equals == std::string::npos)
                continue;
            std::string key = trim(line.substr(0, equals));
            std::string value = trim(line.substr(equals + 1));
            if (!key.empty() && !value.empty())
                languageList[key] = value;
        }
    }
    if (languageList.empty())
        languageList["en_US"] = "English (US)";
}

void StringTranslate::setLanguage(const std::string &language)
{
    if (language == currentLanguage && !translateTable.empty())
        return;

    translateTable.clear();
    englishUiKeys.clear();
    loadLanguageFile("/lang/en_US.lang");
    for (const auto &entry : translateTable)
    {
        const auto dot = entry.first.find('.');
        const std::string group = entry.first.substr(0, dot);
        if (group == "gui" || group == "menu" || group == "options" || group == "controls" ||
            group == "selectWorld" || group == "createWorld" || group == "gameMode" ||
            group == "multiplayer" || group == "disconnect" || group == "connect" ||
            group == "container" || group == "key" || group == "deathScreen")
            englishUiKeys.emplace(entry.second, entry.first);
    }
    const char *aliases[][2] = {
        {"Play Game", "menu.singleplayer"}, {"Help & Options", "menu.options"},
        {"Start Game", "selectWorld.title"}, {"Create New World", "selectWorld.create"},
        {"Resume Game", "menu.returnToGame"}, {"Save & Quit", "menu.returnToMenu"},
        {"Video", "options.video"}, {"Controls", "options.controls"},
        {"Language", "options.language"}, {"Fancy Graphics", "options.graphics"},
        {"Smooth Lighting", "options.ao"}, {"View Bobbing", "options.viewBobbing"},
        {"Render Clouds", "options.renderClouds"}, {"Render Distance", "options.renderDistance"},
        {"FOV", "options.fov"}, {"Sensitivity", "options.sensitivity"},
        {"Invert Mouse", "options.invertMouse"}, {"Attack", "key.attack"},
        {"Use", "key.use"}, {"Jump", "key.jump"}, {"Sneak", "key.sneak"},
        {"Drop", "key.drop"}, {"Inventory", "key.inventory"},
        {"ON", "options.on"}, {"OFF", "options.off"}
    };
    for (const auto &alias : aliases)
        if (translateTable.find(alias[1]) != translateTable.end())
            englishUiKeys[alias[0]] = alias[1];
    englishUiKeys["Crafting"] = "key.crafting";
    currentLanguage = "en_US";
    if (language != "en_US" && loadLanguageFile("/lang/" + language + ".lang"))
        currentLanguage = language;
    // Supplemental files use English labels as keys and do not alter the
    // existing resource files. Missing files/entries keep the English text.
    loadLanguageFile("/lang/ui/" + currentLanguage + ".lang", true);
    updateUnicodeFlag();
}

const std::string &StringTranslate::getCurrentLanguage() const
{
    return currentLanguage;
}

bool StringTranslate::isUnicode() const
{
    return unicode;
}

bool StringTranslate::isBidirectional(const std::string &language)
{
    return language == "ar_SA" || language == "he_IL";
}

std::string StringTranslate::translateUi(const std::string &english)
{
    auto extra = translateTable.find("ui." + english);
    if (extra != translateTable.end() && !extra->second.empty())
        return extra->second;
    auto key = englishUiKeys.find(english);
    if (key != englishUiKeys.end())
        return translateKey(key->second);
    // Source labels may have an ellipsis or a colon that the vanilla key lacks.
    const std::string suffix = english.size() >= 3 && english.compare(english.size() - 3, 3, "...") == 0
        ? "..." : (english.size() >= 2 && english.compare(english.size() - 2, 2, ": ") == 0 ? ": " : "");
    if (!suffix.empty())
        return translateUi(english.substr(0, english.size() - suffix.size())) + suffix;
    if (currentLanguage.rfind("es_", 0) == 0)
    {
        if (english == "Change Skin") return "Cambiar aspecto";
        if (english == "Dynamic Lights") return "Luces dinámicas";
        if (english == "Split Screen") return "Pantalla dividida";
        if (english == "Horizontal") return "Horizontal";
        if (english == "Vertical") return "Vertical";
        if (english == "Toggle") return "Alternar";
        if (english == "Delete") return "Eliminar";
        if (english == "QR Download") return "Descarga QR";
        if (english == "Download") return "Descargar";
        if (english == "Cancel") return "Cancelar";
        if (english == "Back") return "Volver";
        if (english == "OK") return "OK";
        if (english == "Play World") return "Jugar";
        if (english == "Rename World") return "Renombrar";
        if (english == "Delete World") return "Eliminar";
        if (english == "Version") return "Versión";
        if (english == "Auto") return "Automática";
        if (english == "Microsoft Account") return "Cuenta Microsoft";
        if (english == "Account") return "Cuenta";
        if (english == "Login") return "Iniciar sesión";
        if (english == "Logout") return "Cerrar sesión";
        if (english == "Retry") return "Reintentar";
        if (english == "Logged in as") return "Sesión de";
        if (english == "Login complete") return "Sesión iniciada";
        if (english == "Import account") return "Importar cuenta";
        if (english == "Account imported") return "Cuenta importada";
        if (english == "Copy accounts.json from your launcher next to the game, then press Import account.") return "Copiá accounts.json de tu launcher junto al juego y presioná Importar cuenta.";
        if (english == "Player Settings") return "Ajustes del jugador";
        if (english == "Offline name") return "Nombre offline";
        if (english == "Used in singleplayer and on offline servers.") return "Se usa en un jugador y en servidores offline.";
        if (english == "The account name is in use while it is linked.") return "Mientras esté vinculada, se usa el nombre de la cuenta.";
        if (english == "Microsoft account") return "Cuenta de Microsoft";
        if (english == "No account linked") return "Sin cuenta vinculada";
        if (english == "Linked as") return "Vinculada como";
        if (english == "Sign in with Microsoft") return "Iniciar sesión con Microsoft";
        if (english == "Unlink") return "Desvincular";
        if (english == "Unlink the Microsoft account?") return "¿Desvincular la cuenta de Microsoft?";
        if (english == "The offline name is used again.") return "Se volverá a usar el nombre offline.";
        if (english == "Imports the first Microsoft account in accounts.json.") return "Importa la primera cuenta de Microsoft de accounts.json.";
        if (english == "Replaces the linked account.") return "Reemplaza la cuenta vinculada.";
        if (english == "Refreshes automatically when it expires.") return "Se renueva automáticamente al expirar.";
        if (english == "Lasts about a day; re-import to renew it.") return "Dura alrededor de un día; reimportá para renovarla.";
        if (english == "Lasts about a day; copy accounts.json to renew it.") return "Dura alrededor de un día; copiá accounts.json para renovarla.";
        if (english == "Contacting Microsoft") return "Contactando a Microsoft";
        if (english == "Open this address on any device") return "Abrí esta dirección en otro dispositivo";
        if (english == "and enter this code") return "e ingresá este código";
        if (english == "Signing in to Xbox and Minecraft") return "Iniciando sesión en Xbox y Minecraft";
        if (english == "Create New World") return "Crear Mundo";
        if (english == "Select World") return "Seleccionar Mundo";
        if (english == "Open World") return "Abrir Mundo";
        if (english == "Game Mode") return "Modo Juego";
        if (english == "Survival") return "Supervivencia";
        if (english == "Hardcore") return "Extremo";
        if (english == "Peaceful") return "Pacífico";
        if (english == "Difficulty") return "Dificultad";
        if (english == "More World Options") return "Más Opciones de Mundo";
        if (english == "World Size") return "Tamaño de Mundo";
        if (english == "World Type") return "Tipo de Mundo";
        if (english == "Generate Structures") return "Generar Estructuras";
        if (english == "Map Features") return "Características del Mapa";
        if (english == "Map Type") return "Tipo de Mapa";
        if (english == "View") return "Cámara";
        if (english == "Press START Button") return "Presiona START";
        if (english == "Initializing world") return "Iniciando mundo";
        if (english == "Play Tutorial") return "Jugar Tutorial";
        if (english == "ON") return "ACTIVADO";
        if (english == "OFF") return "DESACTIVADO";
        if (english == "Done") return "Hecho";
        if (english == "Cancel") return "Cancelar";
        if (english == "A") return "A";
        if (english == "B") return "B";
        if (english == "X") return "X";
        if (english == "Y") return "Y";
        if (english == "Select") return "Seleccionar";
        if (english == "Start") return "START";
        if (english == "Left Shoulder") return "L";
        if (english == "Right Shoulder") return "R";
    }
    return english;
}

std::string StringTranslate::translateKey(const std::string &s)
{
    const bool isEs = currentLanguage.rfind("es_", 0) == 0;

    // Portal block names must not depend on the base pak, which maps the
    // Nether portal to the generic "Portal" and has no End portal entry.
    if (s == "tile.portal.name") return isEs ? "Portal del Nether" : "Nether Portal";
    if (s == "tile.endPortal.name") return isEs ? "Portal del End" : "End Portal";
    if (s == "tile.endPortalFrame.name") return isEs ? "Marco del portal del End" : "End Portal Frame";

    auto it = translateTable.find(s);
    if (it != translateTable.end())
        return it->second;
    if (s == "key.crafting")
    {
        if (currentLanguage.rfind("es_", 0) == 0)
            return "Fabricar";
        return "Crafting";
    }

    // New features block names. The base assets.pak predates these blocks, so
    // they are answered here instead of forcing a 212 MB pak rebuild.
    if (s == "tile.cinnabar.name") return isEs ? "Cinabrio" : "Cinnabar";
    if (s == "tile.polished_cinnabar.name") return isEs ? "Cinabrio pulido" : "Polished Cinnabar";
    if (s == "tile.cinnabar_bricks.name") return isEs ? "Ladrillos de cinabrio" : "Cinnabar Bricks";
    if (s == "tile.chiseled_cinnabar.name") return isEs ? "Cinabrio cincelado" : "Chiseled Cinnabar";
    if (s == "tile.sulfur.name") return isEs ? "Azufre" : "Sulfur";
    if (s == "tile.polished_sulfur.name") return isEs ? "Azufre pulido" : "Polished Sulfur";
    if (s == "tile.sulfur_bricks.name") return isEs ? "Ladrillos de azufre" : "Sulfur Bricks";
    if (s == "tile.chiseled_sulfur.name") return isEs ? "Azufre cincelado" : "Chiseled Sulfur";
    if (s == "tile.resin_block.name") return isEs ? "Bloque de resina" : "Block of Resin";
    if (s == "tile.resin_bricks.name") return isEs ? "Ladrillos de resina" : "Resin Bricks";

    // Trading: the base pak predates the renamed merchant strings. The
    // currency is iron, so diamond keeps its normal item name.
    if (s == "item.diamond.name") return isEs ? "Diamante" : "Diamond";
    if (s == "merchant.trades") return isEs ? "Comercios" : "Trades";
    if (s == "merchant.locked") return isEs ? "Bloqueado" : "Locked";
    if (s == "merchant.out_of_stock") return isEs ? "Agotado" : "Out of stock";

    const std::string tilePrefix = "tile.";
    const std::string nameSuffix = ".name";
    if (s.size() > tilePrefix.size() + nameSuffix.size() &&
        s.compare(0, tilePrefix.size(), tilePrefix) == 0 &&
        s.compare(s.size() - nameSuffix.size(), nameSuffix.size(), nameSuffix) == 0)
    {
        const std::string key = s.substr(tilePrefix.size(),
            s.size() - tilePrefix.size() - nameSuffix.size());
        if (const char *translated = NewFeatures::translatedName(key, isEs))
            return translated;
    }

    const std::string itemPrefix = "item.";
    if (s.size() > itemPrefix.size() + nameSuffix.size() &&
        s.compare(0, itemPrefix.size(), itemPrefix) == 0 &&
        s.compare(s.size() - nameSuffix.size(), nameSuffix.size(), nameSuffix) == 0)
    {
        const std::string key = s.substr(itemPrefix.size(),
            s.size() - itemPrefix.size() - nameSuffix.size());
        if (const char *translated = NewFeatures::translatedName(key, isEs))
            return translated;
    }
    return s;
}

std::string StringTranslate::translateKeyFormat(const std::string &s, const std::vector<std::string> &args)
{
    std::string result = translateKey(s);
    std::size_t sequentialArg = 0;
    std::size_t searchFrom = 0;
    while (sequentialArg < args.size())
    {
        std::size_t pos = result.find("%s", searchFrom);
        if (pos == std::string::npos)
            break;
        result.replace(pos, 2, args[sequentialArg]);
        searchFrom = pos + args[sequentialArg].length();
        ++sequentialArg;
    }

    for (std::size_t i = 0; i < args.size(); ++i)
    {
        std::string token = "%" + std::to_string(i + 1) + "$s";
        std::size_t pos = 0;
        while ((pos = result.find(token, pos)) != std::string::npos)
        {
            result.replace(pos, token.length(), args[i]);
            pos += args[i].length();
        }
    }
    return result;
}

std::string StringTranslate::translateKeyFormat(const std::string &s, const std::string &arg)
{
    return translateKeyFormat(s, std::vector<std::string>{arg});
}

std::string StringTranslate::translateKeyFormat(const std::string &s, const char *arg)
{
    return translateKeyFormat(s, std::vector<std::string>{arg != nullptr ? arg : ""});
}

std::string StringTranslate::translateNamedKey(const std::string &s)
{
    // Keep the stats/tooltip path consistent with translateKey() for the
    // portal names that override the base pak.
    if (s == "tile.portal" || s == "tile.endPortal" || s == "tile.endPortalFrame")
        return translateKey(s + ".name");

    auto it = translateTable.find(s + ".name");
    if (it != translateTable.end())
        return it->second;
    // Hardcoded Spanish fallbacks for item names missing from lang files
    if (currentLanguage.rfind("es_", 0) == 0)
    {
        if (s == "item.beefRaw") return "Filete de vaca crudo";
        if (s == "item.beefCooked") return "Filete de vaca";
        if (s == "item.porkRaw") return "Filete de cerdo crudo";
        if (s == "item.porkCooked") return "Filete de cerdo";
        if (s == "item.chickenRaw") return "Pollo crudo";
        if (s == "item.chickenCooked") return "Pollo cocinado";
        if (s == "item.fishRaw") return "Pescado crudo";
        if (s == "item.fishCooked") return "Pescado cocinado";
    }
    // Tile names are answered by translateKey (including the new features
    // fallbacks); do not blank them just because they are absent from the
    // base assets.pak lang table.
    if (s.rfind("tile.", 0) == 0)
        return translateKey(s + ".name");
    return "";
}

bool StringTranslate::loadLanguageFile(const std::string &path, bool ui)
{
    std::unique_ptr<std::istream> owned = openLanguageResource(path);
    std::istream *input = owned.get();
    if (input == nullptr || !(*input))
    {
#ifdef PS2_PLATFORM
        MC_LOG_DEBUG("ps2", "language missing: %s\n", path.c_str());
#endif
        return false;
    }

    std::string line;
    while (std::getline(*input, line))
    {
        if (!line.empty() && line.back() == '\r')
            line.pop_back();
        line = trim(line);
        if (line.empty() || line[0] == '#')
            continue;
        std::size_t equals = line.find('=');
        if (equals == std::string::npos)
            continue;
        const std::string key = trim(line.substr(0, equals));
        const std::string value = trim(line.substr(equals + 1));
        // Empty overrides must not erase the English fallback.
        if (!key.empty() && !value.empty())
            translateTable[(ui ? "ui." : "") + key] = value;
    }
    return true;
}

std::string StringTranslate::trim(const std::string &s)
{
    std::size_t first = s.find_first_not_of(" \t\r\n");
    if (first == std::string::npos)
        return "";
    std::size_t last = s.find_last_not_of(" \t\r\n");
    return s.substr(first, last - first + 1);
}

void StringTranslate::updateUnicodeFlag()
{
    unicode = false;
    for (const auto &entry : translateTable)
    {
        if (hasCodepointAtLeast256(entry.second))
        {
            unicode = true;
            break;
        }
    }
}
