#pragma once

#include "mods/IMod.h"

// Server Utils: owns the optional Server Information and Player List buttons
// in the multiplayer server list. Disabling it leaves the rows clean while
// the normal server polling (MOTD and player counts) still runs.
class ServerUtilsMod : public IMod
{
public:
    ServerUtilsMod() = default;

    std::string getId() const override { return "serverutils"; }
    std::string getName() const override { return "Server Utils"; }
    std::string getVersion() const override { return "v1.0"; }
    std::string getDescription() const override
    {
        return "Server Information and Player List buttons in the multiplayer server list";
    }
    std::string getAuthor() const override { return "OptiCraft"; }

    bool isEnabled() const override { return m_enabled; }
    void setEnabled(bool enabled) override { m_enabled = enabled; }

    // Built-in: the Mods menu may disable it, but it cannot be removed.
    bool isRemovable() const override { return false; }

    // True when the row buttons should be shown. A missing registration
    // (very early startup) keeps the default UI, so the feature stays on
    // until the Mod Manager explicitly disables it.
    static bool isActive();

private:
    bool m_enabled = false;
};
