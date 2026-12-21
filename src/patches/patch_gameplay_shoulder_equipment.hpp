#pragma once

#include <cstdint>
#include <string>

#include "game_patch.hpp"
#include "../tools/mips_tools.hpp"

/**
 * During gameplay, L1/R1 cycle the equipped item and L2/R2 cycle the equipped
 * weapon, following the pause-menu grid in row-major order. Empty slots are
 * skipped. Start still opens the pause menu. L1/R1/L2/R2 still switch the two
 * status screens while paused.
 *
 * Swap PAD_ITEM_* with PAD_WEAPON_* if weapons should use L1/R1 instead of items.
 */
class PatchGameplayShoulderEquipment : public GamePatch
{
public:
    void alter_exe_file(PsxExeFile& exe, const GameData& game_data, const RandomizerWorld& world) override;

private:
    static uint32_t inject_cycle_func(PsxExeFile& exe);
    static MipsCode build_code(uint32_t table_addr);
    static void emit_prologue(MipsCode& func);
    static void emit_return_unless_gameplay(MipsCode& func);
    static void emit_return_if_word_nonzero(MipsCode& func, uint16_t lui_hi, uint16_t offset);
    static void emit_dispatch_shoulder_buttons(MipsCode& func);
    static void emit_cycle_equipped_item(MipsCode& func, uint32_t table_addr);
    static void emit_find_current_item_cell(MipsCode& func, uint32_t table_addr);
    static void emit_equip_next_owned_item(MipsCode& func, uint32_t table_addr);
    static void emit_cycle_equipped_weapon(MipsCode& func);
    static void emit_find_current_weapon_cell(MipsCode& func);
    static void emit_equip_next_owned_weapon(MipsCode& func);
    static void emit_epilogue(MipsCode& func);
    static void emit_prepare_walk(MipsCode& func, int count);
    static void emit_advance_n(MipsCode& func, int n, const std::string& tag);
    static void emit_weapon_category(MipsCode& func, const std::string& tag);
    static void emit_resolve_item(MipsCode& func, uint32_t table_addr, const std::string& tag);
};
