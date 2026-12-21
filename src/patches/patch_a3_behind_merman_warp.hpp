#pragma once

#include "game_patch.hpp"

/**
 * Sign in the grass pocket by the top A3 dock. Yes warps to Inoa.
 * No closes the dialog and leaves the player in the yard.
 */
class PatchA3BehindMermanWarp : public GamePatch
{
public:
    void alter_datas_file(BinaryFile& data, const GameData& game_data, const RandomizerWorld& world) override;
    void alter_exe_file(PsxExeFile& exe, const GameData& game_data, const RandomizerWorld& world) override;
};
