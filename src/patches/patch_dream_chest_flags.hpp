#pragma once

#include "game_patch.hpp"

/**
 * Collected flag for Olen's Nightmare falcon, whose retail halfword is 0 and
 * cannot be watched. Runs on every seed, the same way Fairy Pond does.
 */
class PatchDreamChestFlags : public GamePatch
{
public:
    void alter_datas_file(BinaryFile& data, const GameData& game_data, const RandomizerWorld& world) override;

private:
    static void give_olens_falcon_a_collected_flag(BinaryFile& data);
};
