#pragma once

#include "game_patch.hpp"

/**
 * Fairy Pond datas changes. The reward chest gets a collected flag, and the
 * scene no longer seals the pond.
 */
class PatchFairyPond : public GamePatch
{
public:
    void alter_datas_file(BinaryFile& data, const GameData& game_data, const RandomizerWorld& world) override;

private:
    static void give_reward_chest_a_collected_flag(BinaryFile& data);
    static void keep_the_pond_open(BinaryFile& data);
};
