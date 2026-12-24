#pragma once

#include "java/Type.h"

class Minecraft;

// Legacy Console-style corner character: while the player is flying, sneaking,
// sprinting or riding, a small copy of their skin's model stands in the top left
// of the screen. Only drawn on the Legacy UI. Ported from Wii Heritage; on PS2
// it is gated by the "Paper Doll" option and renders through the existing
// persistent-mesh player model renderer so skin, armor, held item and poses all
// match the inventory preview without extra asset memory.
class LegacyPlayerIndicator
{
public:
    static void render(Minecraft *mc, int_t screenWidth, int_t screenHeight);
};
