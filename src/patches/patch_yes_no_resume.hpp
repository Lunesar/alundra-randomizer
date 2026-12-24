#pragma once

#include "game_patch.hpp"

/**
 * One resume hook for every Yes/No warp built by yes_no_script::make.
 * Opcode 0x44 records the answer on a later interpreter pass, and an
 * F-interact only runs once. The hook supplies that later pass.
 */
class PatchYesNoResume : public GamePatch
{
public:
    void alter_exe_file(PsxExeFile& exe, const GameData& game_data, const RandomizerWorld& world) override;
};
