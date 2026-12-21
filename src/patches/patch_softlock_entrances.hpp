#pragma once

#include "game_patch.hpp"
#include "../constants/item_codes.hpp"
#include "../constants/map_codes.hpp"
#include "../tools/byte_array.hpp"
#include "../tools/mips_tools.hpp"

#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <vector>

/**
 * Exit-softlock entrances show one dismissable warning and refuse the step
 * until the exit items are owned. Items that already block the way in are
 * left out of the sentence.
 *
 * Portal steps are one row in GATES. A future dream that warps with a scripted
 * ChangeMap needs a stub like Magyscar instead of a row. The warning always
 * names the whole exit set.
 */
class PatchSoftlockEntrances : public GamePatch
{
public:
    void alter_datas_file(BinaryFile& data, const GameData&, const RandomizerWorld&) override;
    void alter_exe_file(PsxExeFile& exe, const GameData&, const RandomizerWorld&) override;

private:
    static constexpr uint32_t PORTAL_USE = 0x12098;
    static constexpr uint32_t PORTAL_USE_PROLOGUE = 0x27BDFFD8;
    static constexpr uint32_t PORTAL_USE_LUI = 0x3C02801F;
    static constexpr uint32_t PORTAL_RESUME = 0x800318A0;

    static constexpr uint32_t CHECK_PORTALS = 0xFD34;
    static constexpr uint32_t CHECK_LUI = 0x3C02801B;
    static constexpr uint32_t CHECK_LOAD = 0x8C42C6C8;
    static constexpr uint32_t CHECK_RESUME = 0x8002F53C;

    static constexpr uint32_t FUNC_GET_QUANTITY = 0x8004FAC4;
    static constexpr uint32_t FUNC_TRY_OPEN_DIALOG = 0x80042F74;

    static constexpr uint32_t ADDR_STRING_BASE = 0x801F4050;
    static constexpr uint32_t ADDR_CURRENT_MAP = 0x801F5358;
    static constexpr uint32_t ADDR_WARP_RUNNING = 0x801F11F0;
    // Portal finder: lui 0x801B, then a negative offset. The words are these.
    static constexpr uint32_t ADDR_PLAYER_X = 0x801AC818;
    static constexpr uint32_t ADDR_PLAYER_Y = 0x801AC81C;

    static constexpr uint32_t STUB = 0x2122C3B;
    static constexpr uint32_t LOOP = 0x2122CBD;
    static constexpr uint32_t AREA_BRANCH = 0x2122CC6;
    static constexpr uint32_t WARP_SITE = 0x2122CD4;
    static constexpr uint32_t BLOCK_END = 0x2122C67;

    static constexpr uint32_t OP_HAS = STUB;
    static constexpr uint32_t OP_TRUE = OP_HAS + 3;
    static constexpr uint32_t OP_FLAG = OP_TRUE + 3;
    static constexpr uint32_t OP_DIALOG = OP_FLAG + 5;
    static constexpr uint32_t OP_WAIT = OP_DIALOG + 3;
    static constexpr uint32_t OP_GAIN = OP_WAIT + 1;
    static constexpr uint32_t OP_FLAG_ON = OP_GAIN + 1;
    static constexpr uint32_t OP_GOTO = OP_FLAG_ON + 3;
    static constexpr uint32_t OP_WARP = OP_GOTO + 3;
    static constexpr uint32_t OP_WARP_END = OP_WARP + 8;
    static constexpr uint32_t OP_CLEAR = OP_WARP_END + 1;
    static constexpr uint32_t OP_CLEAR_GOTO = OP_CLEAR + 3;
    static constexpr uint32_t OP_CLEAR_END = OP_CLEAR_GOTO + 3;

    static constexpr uint16_t FLAG_MAGYSCAR_WARNED = 0x80FE;
    static constexpr size_t MAGYSCAR_STRING = 16;

    static_assert(MAGYSCAR_STRING < 0x80);
    static_assert(OP_CLEAR_END + 7 == BLOCK_END);
    static_assert(OP_WARP - OP_TRUE == 0x13);
    static_assert(LOOP - OP_FLAG == 0x7C);
    static_assert(LOOP - OP_GOTO == 0x6F);
    static_assert(LOOP - OP_CLEAR_GOTO == 0x60);
    static_assert(AREA_BRANCH - OP_CLEAR == 0x6C);
    static_assert(WARP_SITE - OP_HAS == 0x99);

    static int32_t rel(uint32_t target, uint32_t origin);

    // Text 0 is unused by the current portal rows. A bomb-only portal can use it.
    static constexpr const char* MESSAGES[] = {
        "\\CIt's dangerous to go alone!\\NTake Bombs.",
        "\\CIt's dangerous to go alone!\\NTake Merman Boots and Bombs.",
        "\\CIt's dangerous to go alone!\\NTake the Sand Cape.",
        "\\CIt's dangerous to go alone!\\NTake Spring Beans.",
        "\\CIt's dangerous to go alone!\\NTake the Fire Wand.",
    };
    static constexpr size_t MESSAGE_COUNT = sizeof(MESSAGES) / sizeof(MESSAGES[0]);
    static constexpr uint8_t FIRE_WAND_TEXT = 4;
    static_assert(FIRE_WAND_TEXT < 0x80);
    static_assert(FIRE_WAND_TEXT + 1 == MESSAGE_COUNT);

    struct Gate
    {
        uint16_t source_map;
        uint16_t dest_map;
        uint8_t text_id;
        uint8_t item_count;
        uint8_t items[4];
    };

    // Match source map plus portal destination. Return doors and in-dungeon
    // doors are absent, so they stay open. 429/430/431 have no map_codes name.
    static constexpr Gate GATES[] = {
        { MAP_OVERWORLD_D4, MAP_REPTILE_LAIR_80, 1, 2, { ITEM_MERMAN_BOOTS, ITEM_BOMB, 0, 0 } },
        { MAP_NAVAS_CABIN, 429, 1, 2, { ITEM_MERMAN_BOOTS, ITEM_BOMB, 0, 0 } },
        { MAP_NAVAS_CABIN, 430, 1, 2, { ITEM_MERMAN_BOOTS, ITEM_BOMB, 0, 0 } },
        { MAP_NAVAS_CABIN, 431, 1, 2, { ITEM_MERMAN_BOOTS, ITEM_BOMB, 0, 0 } },
        { MAP_OVERWORLD_E3, MAP_402, 2, 1, { ITEM_SAND_CAPE, 0, 0, 0 } },
        // Power Glove and Fire Wand already block the other ways into the cave.
        { MAP_OVERWORLD_A3, MAP_380, 3, 1, { ITEM_SPRING_BEAN, 0, 0, 0 } },
        // The garden opens into this hall. The other doors into the boss room stay open.
        { MAP_337, MAP_347, FIRE_WAND_TEXT, 1, { ITEM_FIRE_WAND, 0, 0, 0 } },
    };
    static constexpr size_t GATE_COUNT = sizeof(GATES) / sizeof(GATES[0]);
    static void expect_bytes(const BinaryFile& data, uint32_t address, std::initializer_list<uint8_t> expected, const char* label);
    static void append_u16(std::vector<uint8_t>& bytes, uint16_t value);
    static void append_rel(std::vector<uint8_t>& bytes, int32_t value);
    static void append_if_has_item(std::vector<uint8_t>& bytes, uint8_t item);
    static void append_if_true_goto(std::vector<uint8_t>& bytes, uint32_t origin, uint32_t target);
    static void append_if_flag_on(std::vector<uint8_t>& bytes, uint16_t flag, uint32_t origin, uint32_t target);

    static void append_map_dialog(std::vector<uint8_t>& bytes, size_t index);
    static void append_wait_and_release(std::vector<uint8_t>& bytes);
    static void append_flag_on(std::vector<uint8_t>& bytes, uint16_t flag);
    static void append_flag_off(std::vector<uint8_t>& bytes, uint16_t flag);
    static void append_goto(std::vector<uint8_t>& bytes, uint32_t origin, uint32_t target);
    static void append_outside_goto(std::vector<uint8_t>& bytes, uint32_t origin, uint32_t target);
    static void expect_magyscar_anchors(const BinaryFile& data);
    static void write_magyscar_line(BinaryFile& data);

    static std::vector<uint8_t> magyscar_stub(const ByteArray& warp);
    static void retarget_magyscar_entries(BinaryFile& data);

    static void guard_magyscar(BinaryFile& data);
    static ByteArray build_gate_table();

    static ByteArray build_string_table();
    static void load_word(MipsCode& code, const MipsRegister& dest, uint32_t address);
    static void emit_save_frame(MipsCode& code);
    static void emit_restore(MipsCode& code);
    static void emit_allow_running_warp(MipsCode& code);
    static void emit_select_matching_gate(MipsCode& code, uint32_t gate_addr);
    static void emit_require_exit_items(MipsCode& code);
    static void emit_advance_gate(MipsCode& code);

    static void emit_hold_dismissed_warning(MipsCode& code, uint32_t latch_addr);

    static void emit_show_warning(MipsCode& code, uint32_t latch_addr, uint32_t string_addr);

    static void emit_block_portal(MipsCode& code);

    static void emit_resume_portal(MipsCode& code);
    static void emit_hook(MipsCode& code, uint32_t latch_addr, uint32_t gate_addr, uint32_t string_addr);
    static void emit_clear_if_outside_span(MipsCode& code, uint32_t player_axis, uint16_t low, uint16_t high);

    static void emit_release_latch(MipsCode& code, uint32_t latch_addr);
    static void emit_resume_portal_check(MipsCode& code);

    static void emit_tick(MipsCode& code, uint32_t latch_addr);
    static uint32_t build_code(MipsCode& code, uint32_t latch_addr, uint32_t gate_addr, uint32_t string_addr);

    struct PortalImage
    {
        ByteArray gates;
        ByteArray strings;
        uint32_t code_size;
        uint32_t tick_offset;
        uint32_t total;
    };
    static void expect_portal_prologues(const PsxExeFile& exe);
    static PortalImage measure_portal_image();
    static void inject_portal_image(PsxExeFile& exe, const PortalImage& image);
    static void guard_portals(PsxExeFile& exe);
};
