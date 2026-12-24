#include "GuiScreenAddServer.h"

#include "GuiButton.h"
#include "GuiTextField.h"
#include "GuiTextFieldSelector.h"
#include "ProtocolVersion.h"
#include "ServerNBTStorage.h"
#include "StringTranslate.h"
#include "UiStrings.h"
#include "java/String.h"
#include "pc/lwjgl/Keyboard.h"

GuiScreenAddServer::GuiScreenAddServer(GuiScreen *parent, ServerNBTStorage *server)
    : parentGui(parent), serverAddress(nullptr), serverName(nullptr), buttonAdd(nullptr),
      buttonEra(nullptr), buttonVersion(nullptr), serverNBTStorage(server),
      selectedEra(protocol::ProtocolEra::Auto),
      selectedVersion(server != nullptr ? server->version : ProtocolVersions::kAutoVersion)
{
    if (selectedVersion != ProtocolVersions::kAutoVersion)
    {
        if (const auto *d = protocol::findProtocol(static_cast<int>(selectedVersion)))
            selectedEra = d->era;
    }
}

GuiScreenAddServer::~GuiScreenAddServer()
{
    delete serverAddress;
    delete serverName;
}

void GuiScreenAddServer::updateScreen()
{
    if (serverName != nullptr) serverName->updateCursorCounter();
    if (serverAddress != nullptr) serverAddress->updateCursorCounter();
    // The console software keyboard fills the focused field without key
    // events, so keyTyped()'s per-character call is not guaranteed to run
    // for the text it leaves behind: re-derive the Add button every frame
    // instead, or it stays disabled after a complete address was entered.
    updateAddButtonState();
}

void GuiScreenAddServer::initGui()
{
#if !defined(PS2_PLATFORM) && !defined(WII_PLATFORM)
    lwjgl::Keyboard::enableRepeatEvents(true);
#endif
    StringTranslate *translate = StringTranslate::getInstance();
    controlList.clear();
    delete serverName;
    delete serverAddress;
    serverName = new GuiTextField(this, fontRenderer, width / 2 - 100, 76, 200, 20,
                                  serverNBTStorage != nullptr ? serverNBTStorage->name : "");
    serverName->setFocused(true);
    serverAddress = new GuiTextField(this, fontRenderer, width / 2 - 100, 116, 200, 20,
                                     serverNBTStorage != nullptr ? serverNBTStorage->host : "");
    serverAddress->setMaxStringLength(128);

    // Keep fields and buttons in their visual top-to-bottom order so D-pad
    // focus follows the screen instead of skipping directly to Add/Cancel.
    controlList.push_back(new GuiTextFieldSelector(10, width / 2 - 100, 76, 200, 20));
    controlList.push_back(new GuiTextFieldSelector(11, width / 2 - 100, 116, 200, 20));
    // Era + Version buttons sit side by side between the address field and
    // Add/Cancel so D-pad/mouse selection never scrolls past 40 versions blindly.
    controlList.push_back(buttonEra = new GuiButton(3, width / 2 - 100, height / 4 + 84,
                                                    78, 20, ""));
    controlList.push_back(buttonVersion = new GuiButton(2, width / 2 - 18, height / 4 + 84,
                                                        118, 20, ""));
    updateVersionButtonLabel();
    controlList.push_back(buttonAdd = new GuiButton(0, width / 2 - 100, height / 4 + 108,
                                                    translate->translateKey("addServer.add")));
    controlList.push_back(new GuiButton(1, width / 2 - 100, height / 4 + 132,
                                        translate->translateKey("gui.cancel")));
    updateAddButtonState();
}

void GuiScreenAddServer::onGuiClosed()
{
#if !defined(PS2_PLATFORM) && !defined(WII_PLATFORM)
    lwjgl::Keyboard::enableRepeatEvents(false);
#endif
    if (serverName != nullptr) serverName->setFocused(false);
    if (serverAddress != nullptr) serverAddress->setFocused(false);
}

void GuiScreenAddServer::actionPerformed(GuiButton *button)
{
    if (button == nullptr || !button->enabled)
        return;
    if (button->id == 10)
    {
        if (serverName != nullptr) serverName->setFocused(true);
    }
    else if (button->id == 11)
    {
        if (serverAddress != nullptr) serverAddress->setFocused(true);
    }
    else if (button->id == 1)
    {
        if (parentGui != nullptr) parentGui->confirmClicked(false, 0);
    }
    else if (button->id == 3)
    {
        cycleEra();
        updateVersionButtonLabel();
    }
    else if (button->id == 2)
    {
        cycleVersion();
        updateVersionButtonLabel();
    }
    else if (button->id == 0)
    {
        if (serverNBTStorage != nullptr)
        {
            serverNBTStorage->name = serverName != nullptr ? serverName->getText() : "";
            serverNBTStorage->host = serverAddress != nullptr ? serverAddress->getText() : "";
            serverNBTStorage->version = selectedVersion;
        }
        if (parentGui != nullptr) parentGui->confirmClicked(true, 0);
    }
}

void GuiScreenAddServer::keyTyped(char_t c, int_t key)
{
#if defined(PS2_PLATFORM) || defined(WII_PLATFORM) || defined(CTR_PLATFORM)
    if (c == '\r' || key == lwjgl::Keyboard::KEY_RETURN)
    {
        if (serverName != nullptr && serverName->getFocused())
        {
            serverName->setFocused(false);
            if (serverAddress != nullptr) serverAddress->setFocused(true);
            updateAddButtonState();
            return;
        }
        if (serverAddress != nullptr && serverAddress->getFocused())
        {
            updateAddButtonState();
            if (buttonAdd != nullptr && buttonAdd->enabled)
                actionPerformed(buttonAdd);
            return;
        }
    }
#endif
    if (key == lwjgl::Keyboard::KEY_ESCAPE)
    {
        if (parentGui != nullptr) parentGui->confirmClicked(false, 0);
        return;
    }
    if (c == '\t')
    {
        const bool nameFocused = serverName != nullptr && serverName->isFocused;
        if (serverName != nullptr) serverName->setFocused(!nameFocused);
        if (serverAddress != nullptr) serverAddress->setFocused(nameFocused);
    }
    else
    {
        if (serverName != nullptr) serverName->textboxKeyTyped(c, key);
        if (serverAddress != nullptr) serverAddress->textboxKeyTyped(c, key);
    }
#if !defined(PS2_PLATFORM) && !defined(WII_PLATFORM) && !defined(CTR_PLATFORM)
    if ((c == '\r' || key == 28) && !controlList.empty())
        actionPerformed(buttonAdd);
#endif
    updateAddButtonState();
}

void GuiScreenAddServer::mouseClicked(int_t x, int_t y, int_t button)
{
    GuiScreen::mouseClicked(x, y, button);
    if (serverAddress != nullptr) serverAddress->mouseClicked(x, y, button);
    if (serverName != nullptr) serverName->mouseClicked(x, y, button);
}

void GuiScreenAddServer::updateAddButtonState()
{
    if (buttonAdd == nullptr || serverAddress == nullptr || serverName == nullptr)
        return;
    const std::string address = serverAddress->getText();
    bool valid = !address.empty() && !serverName->getText().empty();
    if (valid && address.front() != '[')
    {
        const std::vector<jstring> parts = String::splitJava(address, ':');
        if (parts.size() > 2)
            valid = false;
    }
    buttonAdd->enabled = valid;
}

void GuiScreenAddServer::cycleEra()
{
    switch (selectedEra)
    {
    case protocol::ProtocolEra::Auto:
        selectedEra = protocol::ProtocolEra::ModernJava;
        break;
    case protocol::ProtocolEra::ModernJava:
        selectedEra = protocol::ProtocolEra::PreFlattening;
        break;
    case protocol::ProtocolEra::PreFlattening:
        selectedEra = protocol::ProtocolEra::Legacy;
        break;
    case protocol::ProtocolEra::Legacy:
        selectedEra = protocol::ProtocolEra::Bedrock;
        break;
    case protocol::ProtocolEra::Bedrock:
    default:
        selectedEra = protocol::ProtocolEra::Auto;
        break;
    }

    if (selectedEra == protocol::ProtocolEra::Auto)
    {
        selectedVersion = ProtocolVersions::kAutoVersion;
        return;
    }

    const auto *cur = protocol::findProtocol(static_cast<int>(selectedVersion));
    if (cur != nullptr && cur->era == selectedEra &&
        ProtocolVersions::isEnabledForAdapter(cur->id))
        return;

    for (const auto &d : protocol::allProtocols())
    {
        if (d.id != protocol::kAutoProtocol && d.era == selectedEra &&
            ProtocolVersions::isEnabledForAdapter(d.id))
        {
            selectedVersion = static_cast<int_t>(d.id);
            return;
        }
    }
}

void GuiScreenAddServer::cycleVersion()
{
    const auto &all = protocol::allProtocols();
    const bool allowAuto = (selectedEra == protocol::ProtocolEra::Auto);
    int_t next = allowAuto ? ProtocolVersions::kAutoVersion : selectedVersion;
    int_t firstInEra = ProtocolVersions::kAutoVersion;
    bool takeNext = (selectedVersion == ProtocolVersions::kAutoVersion);
    bool wrapped = false;

    for (const auto &d : all)
    {
        if (d.id == protocol::kAutoProtocol || !ProtocolVersions::isEnabledForAdapter(d.id))
            continue;
        if (!allowAuto && d.era != selectedEra)
            continue;
        if (firstInEra == ProtocolVersions::kAutoVersion)
            firstInEra = static_cast<int_t>(d.id);
        if (takeNext)
        {
            next = static_cast<int_t>(d.id);
            wrapped = true;
            break;
        }
        if (static_cast<int_t>(d.id) == selectedVersion)
            takeNext = true;
    }

    if (!wrapped && !allowAuto && firstInEra != ProtocolVersions::kAutoVersion)
        next = firstInEra;

    selectedVersion = next;
}

void GuiScreenAddServer::updateVersionButtonLabel()
{
    if (buttonEra != nullptr)
        buttonEra->displayString = std::string(uiText("Era")) + ": " + ProtocolVersions::eraLabel(selectedEra);
    if (buttonVersion == nullptr)
        return;
    const std::string badge = ProtocolVersions::displayBadge(selectedVersion);
    buttonVersion->displayString = std::string(uiText("Ver")) + ": " + badge;
}

void GuiScreenAddServer::drawScreen(int_t mouseX, int_t mouseY, float_t partialTick)
{
    StringTranslate *translate = StringTranslate::getInstance();
    drawDefaultBackground();
    drawCenteredString(fontRenderer, translate->translateKey("addServer.title"), width / 2, height / 4 - 40, 0xffffff);
    drawString(fontRenderer, translate->translateKey("addServer.enterName"), width / 2 - 100, 63, 0xa0a0a0);
    drawString(fontRenderer, translate->translateKey("addServer.enterIp"), width / 2 - 100, 104, 0xa0a0a0);
    if (serverName != nullptr) serverName->drawTextBox();
    if (serverAddress != nullptr) serverAddress->drawTextBox();
    GuiScreen::drawScreen(mouseX, mouseY, partialTick);
}
