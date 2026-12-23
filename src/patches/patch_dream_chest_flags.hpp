#pragma once

#include "game_patch.hpp"

/**
 * Collected flags for two dream chests whose retail halfwords cannot be
 * watched as separate checks. Runs on every seed, the same way Fairy Pond does.
 */
class PatchDreamChestFlags : public GamePatch
{
public:
    void alter_datas_file(BinaryFile& data, const GameData& game_data, const RandomizerWorld& world) override;

private:
    static void give_olens_falcon_a_collected_flag(BinaryFile& data);
    static void split_elenes_shared_herb_flag(BinaryFile& data);
};
