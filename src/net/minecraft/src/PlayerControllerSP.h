#pragma once

#include "PlayerController.h"

// net.minecraft.src.PlayerControllerSP
class PlayerControllerSP : public PlayerController
{
public:
	PlayerControllerSP(Minecraft *minecraft);

	void flipPlayer(EntityPlayer *entityplayer) override;
	bool sendBlockRemoved(int_t i, int_t j, int_t k, int_t l) override;
	void clickBlock(int_t i, int_t j, int_t k, int_t l) override;
	void resetBlockRemoving() override;
	void sendBlockRemoving(int_t i, int_t j, int_t k, int_t l) override;
	void setPartialTime(float f) override;
	float getBlockReachDistance() override;
	void onWorldChanged(World *world) override;
	void updateController() override;
	bool func_35642_f() override;

private:
	// Block-breaking (damage-accumulation) state. Split-screen shares a single
	// PlayerControllerSP, so each player must track their own breaking progress
	// and target block; otherwise Player 1 and Player 2 reset each other's
	// damage when mining different blocks (the "P2 can't break blocks"
	// split-screen bug). Index 0 = Player 1, index 1 = Player 2.
	int_t field_1074_c[2] = {-1, -1};
	int_t field_1073_d[2] = {-1, -1};
	int_t field_1072_e[2] = {-1, -1};
	float curBlockDamage[2] = {0.0f, 0.0f};
	float prevBlockDamage[2] = {0.0f, 0.0f};
	float field_1069_h[2] = {0.0f, 0.0f};
	int_t blockHitWait[2] = {0, 0};

	// Which player's block-breaking state is active. During split-screen input
	// ticks Minecraft swaps mc->thePlayer to thePlayer2 before calling
	// clickMouse/sendBlockRemoving, so the active player is read from there.
	int blockDamageIndex() const;
};
