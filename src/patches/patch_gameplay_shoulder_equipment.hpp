#pragma once

#include <string>

#include "game_patch.hpp"
#include "../tools/byte_array.hpp"
#include "../tools/exception.hpp"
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
    void alter_exe_file(PsxExeFile& exe, const GameData& game_data, const RandomizerWorld& world) override
    {
        (void)game_data;
        (void)world;

        if(exe.get_long_le(UPDATE_WORLD_JAL) != UPDATE_WORLD_JAL_WORD)
        {
            throw RandomizerException(
                    "Main loop UpdateWorld call does not match this executable.");
        }
        if(exe.get_long_le(OPEN_INVENTORY_ANDI) != OPEN_INVENTORY_ANDI_WORD)
        {
            throw RandomizerException(
                    "Main loop inventory-open pad mask does not match this executable.");
        }

        const uint32_t func_addr = inject_cycle_func(exe);
        exe.set_code(UPDATE_WORLD_JAL, MipsCode().jal(func_addr));
        exe.set_long_le(OPEN_INVENTORY_ANDI, OPEN_INVENTORY_START_ONLY_WORD);
    }

private:
    // jal UpdateWorld at 0x8002BD94. File offset = RAM - 0x8001F800.
    static constexpr uint32_t UPDATE_WORLD_JAL = 0xC594;
    static constexpr uint32_t UPDATE_WORLD_JAL_WORD = 0x0C00B8ED;
    static constexpr uint32_t FUNC_UPDATE_WORLD = 0x8002E3B4;

    // andi v0, v0, 0x0803 (Start|L2|R2). Become Start only so L2/R2 can cycle.
    static constexpr uint32_t OPEN_INVENTORY_ANDI = 0xC600;
    static constexpr uint32_t OPEN_INVENTORY_ANDI_WORD = 0x30420803;
    static constexpr uint32_t OPEN_INVENTORY_START_ONLY_WORD = 0x30420800;

    static constexpr uint32_t FUNC_SET_WEAPON = 0x8004FB28;
    static constexpr uint32_t FUNC_SET_ITEM = 0x8004FB84;
    static constexpr uint32_t FUNC_GET_QUANTITY = 0x8004FAC4;
    static constexpr uint32_t FUNC_GET_ITEM_ID_FROM_SLOT = 0x8004F810;
    static constexpr uint32_t FUNC_CURRENT_ITEM_ID = 0x8004F784;
    static constexpr uint32_t FUNC_PLAY_SOUND = 0x8004A128;
    static constexpr uint32_t FUNC_AFTER_EQUIP_ITEM = 0x8005CE4C;

    static constexpr uint32_t STAT_BLOCK_PTR = 0x80119AE8;
    static constexpr uint32_t ITEM_ID_BY_SLOT = 0x800BBD30;

    static constexpr uint16_t PAD_JUST_OFF = 0xDA4A;
    static constexpr uint16_t PAD_HOLD_OFF = 0xDA48;
    static constexpr uint16_t PAD_SELECT = 0x0100;
    static constexpr uint16_t PAD_L2 = 0x0001;
    static constexpr uint16_t PAD_R2 = 0x0002;
    static constexpr uint16_t PAD_L1 = 0x0004;
    static constexpr uint16_t PAD_R1 = 0x0008;

    // Items on L1/R1, weapons on L2/R2. Swap the two pairs to reverse that.
    static constexpr uint16_t PAD_ITEM_LEFT = PAD_L1;
    static constexpr uint16_t PAD_ITEM_RIGHT = PAD_R1;
    static constexpr uint16_t PAD_WEAPON_LEFT = PAD_L2;
    static constexpr uint16_t PAD_WEAPON_RIGHT = PAD_R2;

    static constexpr int ITEM_CELL_COUNT = 18;
    static constexpr int WEAPON_CELL_COUNT = 6;

    // Pause-menu item row, left to right, for the 18 item cells.
    // 0 means the cell uses a fixed item id from ITEM_ID_BY_SLOT.
    static constexpr int8_t ITEM_SLOT_BY_GRID[ITEM_CELL_COUNT] = {
        0, 0, 0, 0, 0, 11,
        16, 17, 18, 19, 0, 0,
        0, 0, 0, 20, 21, 22
    };

    static uint32_t inject_cycle_func(PsxExeFile& exe)
    {
        MipsCode probe = build_code(0x80000000);
        const uint32_t code_size = static_cast<uint32_t>(probe.size());
        const uint32_t code_pad = (4 - (code_size % 4)) % 4;
        const uint32_t table_size = static_cast<uint32_t>(sizeof(ITEM_SLOT_BY_GRID));
        const uint32_t table_pad = (4 - ((code_size + code_pad + table_size) % 4)) % 4;
        const uint32_t total = code_size + code_pad + table_size + table_pad;
        const uint32_t addr = exe.next_inject_address(total);
        const uint32_t table_addr = addr + code_size + code_pad;

        MipsCode func = build_code(table_addr);
        while(func.size() % 4)
            func.add_byte(0);
        for(int8_t slot : ITEM_SLOT_BY_GRID)
            func.add_byte(static_cast<uint8_t>(slot));
        while(func.size() % 4)
            func.add_byte(0);

        if(func.size() != total)
            throw RandomizerException("Gameplay shoulder-equipment code size mismatch.");
        if(addr & 3)
            throw RandomizerException("Gameplay shoulder-equipment code is not word-aligned.");
        if(exe.inject_code(func) != addr)
            throw RandomizerException("Gameplay shoulder-equipment code was injected at an unexpected address.");
        return addr;
    }

    static MipsCode build_code(uint32_t table_addr)
    {
        MipsCode func;
        emit_prologue(func);
        func.jal(FUNC_UPDATE_WORLD);
        emit_return_unless_gameplay(func);
        emit_dispatch_shoulder_buttons(func);
        emit_cycle_equipped_item(func, table_addr);
        emit_cycle_equipped_weapon(func);
        emit_epilogue(func);
        return func;
    }

    static void emit_prologue(MipsCode& func)
    {
        func.addiu(reg_SP, 0xFFE0);
        func.sw(reg_RA, reg_SP, 28);
        func.sw(reg_S0, reg_SP, 24);
        func.sw(reg_S1, reg_SP, 20);
        func.sw(reg_S2, reg_SP, 16);
        func.sw(reg_S3, reg_SP, 12);
        func.sw(reg_S4, reg_SP, 8);
    }

    // Same gates as the inventory-open check in the main loop.
    static void emit_return_unless_gameplay(MipsCode& func)
    {
        emit_return_if_word_nonzero(func, 0x801F, 0x0060);
        emit_return_if_word_nonzero(func, 0x801B, 0xC718);
        emit_return_if_word_nonzero(func, 0x801F, 0x121C);
        emit_return_if_word_nonzero(func, 0x801F, 0xFBF8);

        func.lui(reg_T0, 0x801E);
        func.lh(reg_T0, reg_T0, PAD_HOLD_OFF);
        func.andi(reg_T1, reg_T0, PAD_SELECT);
        func.bne(reg_T1, reg_ZERO, "return");
    }

    static void emit_return_if_word_nonzero(MipsCode& func, uint16_t lui_hi, uint16_t offset)
    {
        func.lui(reg_T0, lui_hi);
        func.lw(reg_T0, reg_T0, offset);
        func.bne(reg_T0, reg_ZERO, "return");
    }

    // s4 = just-pressed pad. Branches to item_left/right, weapon_left/right, or return.
    static void emit_dispatch_shoulder_buttons(MipsCode& func)
    {
        func.lui(reg_T0, 0x801E);
        func.lh(reg_S4, reg_T0, PAD_JUST_OFF);

        func.andi(reg_T0, reg_S4, PAD_ITEM_LEFT);
        func.bne(reg_T0, reg_ZERO, "item_left");
        func.andi(reg_T0, reg_S4, PAD_ITEM_RIGHT);
        func.bne(reg_T0, reg_ZERO, "item_right");
        func.andi(reg_T0, reg_S4, PAD_WEAPON_LEFT);
        func.bne(reg_T0, reg_ZERO, "weapon_left");
        func.andi(reg_T0, reg_S4, PAD_WEAPON_RIGHT);
        func.bne(reg_T0, reg_ZERO, "weapon_right");
        func.bra_("return");
    }

    static void emit_cycle_equipped_item(MipsCode& func, uint32_t table_addr)
    {
        func.label_("item_left");
        func.set_(reg_S0, 0xFFFFFFFF);
        func.bra_("cycle_items");
        func.label_("item_right");
        func.set_(reg_S0, 1);

        func.label_("cycle_items");
        emit_find_current_item_cell(func, table_addr);
        emit_equip_next_owned_item(func, table_addr);
    }

    // s3 = current item's grid cell, or -1 if none is equipped.
    static void emit_find_current_item_cell(MipsCode& func, uint32_t table_addr)
    {
        func.jal(FUNC_CURRENT_ITEM_ID);
        func.set_(reg_S3, 0xFFFFFFFF);
        func.beq_(reg_V0, 0xFFFFFFFF, "item_have_start");
        func.set_(reg_S4, reg_V0);
        func.set_(reg_S1, 0);
        func.label_("item_find_start");
        {
            emit_resolve_item(func, table_addr, "find");
            func.beq(reg_V0, reg_S4, "item_found_start");
            func.addiu(reg_S1, 1);
            func.blt_(reg_S1, ITEM_CELL_COUNT, "item_find_start");
            func.bra_("item_have_start");
            func.label_("item_found_start");
            func.set_(reg_S3, reg_S1);
        }
        func.label_("item_have_start");
    }

    static void emit_equip_next_owned_item(MipsCode& func, uint32_t table_addr)
    {
        emit_prepare_walk(func, ITEM_CELL_COUNT);
        func.set_(reg_S2, ITEM_CELL_COUNT);
        func.label_("item_loop");
        {
            emit_advance_n(func, ITEM_CELL_COUNT, "item");
            emit_resolve_item(func, table_addr, "walk");
            func.beq_(reg_V0, 0xFFFFFFFF, "item_next");
            func.beq(reg_S1, reg_S3, "return");
            func.set_(reg_A0, reg_V0);
            func.jal(FUNC_SET_ITEM);
            func.jal(FUNC_AFTER_EQUIP_ITEM);
            func.set_(reg_A0, 2);
            func.jal(FUNC_PLAY_SOUND);
            func.bra_("return");
            func.label_("item_next");
            func.addiu(reg_S2, 0xFFFF);
            func.bne(reg_S2, reg_ZERO, "item_loop");
            func.bra_("return");
        }
    }

    static void emit_cycle_equipped_weapon(MipsCode& func)
    {
        func.label_("weapon_left");
        func.set_(reg_S0, 0xFFFFFFFF);
        func.bra_("cycle_weapons");
        func.label_("weapon_right");
        func.set_(reg_S0, 1);

        func.label_("cycle_weapons");
        emit_find_current_weapon_cell(func);
        emit_equip_next_owned_weapon(func);
    }

    // s3 = current weapon's grid cell, or -1 if none is equipped.
    static void emit_find_current_weapon_cell(MipsCode& func)
    {
        func.set_(reg_AT, STAT_BLOCK_PTR);
        func.lw(reg_AT, reg_AT);
        func.lh(reg_S4, reg_AT, 10);
        func.set_(reg_S3, 0xFFFFFFFF);
        func.beq_(reg_S4, 0xFFFFFFFF, "weapon_have_start");
        func.set_(reg_S1, 0);
        func.label_("weapon_find_start");
        {
            emit_weapon_category(func, "find");
            func.beq(reg_A0, reg_S4, "weapon_found_start");
            func.addiu(reg_S1, 1);
            func.blt_(reg_S1, WEAPON_CELL_COUNT, "weapon_find_start");
            func.bra_("weapon_have_start");
            func.label_("weapon_found_start");
            func.set_(reg_S3, reg_S1);
        }
        func.label_("weapon_have_start");
    }

    static void emit_equip_next_owned_weapon(MipsCode& func)
    {
        emit_prepare_walk(func, WEAPON_CELL_COUNT);
        func.set_(reg_S2, WEAPON_CELL_COUNT);
        func.label_("weapon_loop");
        {
            emit_advance_n(func, WEAPON_CELL_COUNT, "weapon");
            emit_weapon_category(func, "walk");
            func.set_(reg_S4, reg_A0);
            func.jal(FUNC_GET_ITEM_ID_FROM_SLOT);
            func.beq_(reg_V0, 0xFFFFFFFF, "weapon_next");
            func.beq(reg_S1, reg_S3, "return");
            func.set_(reg_A0, reg_S4);
            func.jal(FUNC_SET_WEAPON);
            func.set_(reg_A0, 2);
            func.jal(FUNC_PLAY_SOUND);
            func.bra_("return");
            func.label_("weapon_next");
            func.addiu(reg_S2, 0xFFFF);
            func.bne(reg_S2, reg_ZERO, "weapon_loop");
        }
    }

    static void emit_epilogue(MipsCode& func)
    {
        func.label_("return");
        func.lw(reg_RA, reg_SP, 28);
        func.lw(reg_S0, reg_SP, 24);
        func.lw(reg_S1, reg_SP, 20);
        func.lw(reg_S2, reg_SP, 16);
        func.lw(reg_S3, reg_SP, 12);
        func.lw(reg_S4, reg_SP, 8);
        func.addiu(reg_SP, 0x20);
        func.jr(reg_RA);
    }

    // s0 = direction, s3 = start index. Sets s1 to the cell before the first
    // probe so emit_advance lands on the first candidate.
    static void emit_prepare_walk(MipsCode& func, int count)
    {
        func.bgez(reg_S3, "walk_from_start_" + std::to_string(count));
        func.bgt_(reg_S0, 0, "walk_empty_right_" + std::to_string(count));
        func.set_(reg_S1, 0);
        func.bra_("walk_ready_" + std::to_string(count));
        func.label_("walk_empty_right_" + std::to_string(count));
        func.set_(reg_S1, static_cast<uint32_t>(count - 1));
        func.bra_("walk_ready_" + std::to_string(count));
        func.label_("walk_from_start_" + std::to_string(count));
        func.set_(reg_S1, reg_S3);
        func.label_("walk_ready_" + std::to_string(count));
    }

    static void emit_advance_n(MipsCode& func, int n, const std::string& tag)
    {
        func.addu(reg_S1, reg_S1, reg_S0);
        func.blt_(reg_S1, 0, "adv_neg_" + tag);
        func.blt_(reg_S1, static_cast<uint32_t>(n), "adv_done_" + tag);
        func.set_(reg_S1, 0);
        func.bra_("adv_done_" + tag);
        func.label_("adv_neg_" + tag);
        func.set_(reg_S1, static_cast<uint32_t>(n - 1));
        func.label_("adv_done_" + tag);
    }

    // Grid 0,3,4,5 -> category i+1; grid 1 (flail) -> 3; grid 2 (bow) -> 2.
    static void emit_weapon_category(MipsCode& func, const std::string& tag)
    {
        func.bne_(reg_S1, 1, "wcat_not_flail_" + tag);
        func.set_(reg_A0, 3);
        func.bra_("wcat_done_" + tag);
        func.label_("wcat_not_flail_" + tag);
        func.bne_(reg_S1, 2, "wcat_not_bow_" + tag);
        func.set_(reg_A0, 2);
        func.bra_("wcat_done_" + tag);
        func.label_("wcat_not_bow_" + tag);
        func.addiu(reg_A0, reg_S1, 1);
        func.label_("wcat_done_" + tag);
    }

    // s1 = item grid 0..17. Returns the owned item id in v0, or -1.
    static void emit_resolve_item(MipsCode& func, uint32_t table_addr, const std::string& tag)
    {
        func.addiu(reg_T0, reg_S1, 6);
        func.addu(reg_T0, reg_T0, reg_T0);
        func.addu(reg_T0, reg_T0, reg_T0);
        func.set_(reg_AT, ITEM_ID_BY_SLOT);
        func.addu(reg_AT, reg_AT, reg_T0);
        func.lw(reg_T0, reg_AT);
        func.beq_(reg_T0, 0xFFFFFFFF, "item_by_slot_" + tag);
        func.sw(reg_T0, reg_SP, 4);
        func.set_(reg_A0, reg_T0);
        func.jal(FUNC_GET_QUANTITY);
        func.ble_(reg_V0, 0, "item_none_" + tag);
        func.lw(reg_V0, reg_SP, 4);
        func.bra_("item_resolved_" + tag);
        func.label_("item_by_slot_" + tag);
        func.set_(reg_AT, table_addr);
        func.addu(reg_AT, reg_AT, reg_S1);
        func.lb(reg_A0, reg_AT);
        func.jal(FUNC_GET_ITEM_ID_FROM_SLOT);
        func.bra_("item_resolved_" + tag);
        func.label_("item_none_" + tag);
        func.set_(reg_V0, 0xFFFFFFFF);
        func.label_("item_resolved_" + tag);
    }
};
