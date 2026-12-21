#include "patch_softlock_entrances.hpp"

#include "../game/room_strings.hpp"
#include "../tools/exception.hpp"

#include <cstring>
#include <string>

void PatchSoftlockEntrances::alter_datas_file(BinaryFile& data, const GameData&, const RandomizerWorld&)
{
    guard_magyscar(data);
}

void PatchSoftlockEntrances::alter_exe_file(PsxExeFile& exe, const GameData&, const RandomizerWorld&)
{
    guard_portals(exe);
}

int32_t PatchSoftlockEntrances::rel(uint32_t target, uint32_t origin)
{
    return static_cast<int32_t>(target) - static_cast<int32_t>(origin);
}

void PatchSoftlockEntrances::expect_bytes(const BinaryFile& data, uint32_t address,
                         std::initializer_list<uint8_t> expected, const char* label)
{
    uint32_t index = 0;
    for(uint8_t byte : expected)
    {
        if(data.get_byte(address + index) != byte)
            throw RandomizerException(std::string("Softlock entrance patch did not find ") + label + ".");
        ++index;
    }
}

void PatchSoftlockEntrances::append_u16(std::vector<uint8_t>& bytes, uint16_t value)
{
    bytes.push_back(static_cast<uint8_t>(value & 0xFF));
    bytes.push_back(static_cast<uint8_t>(value >> 8));
}

void PatchSoftlockEntrances::append_rel(std::vector<uint8_t>& bytes, int32_t value)
{
    if(value < -32768 || value > 32767)
        throw RandomizerException("Softlock entrance branch does not fit in a script offset.");
    append_u16(bytes, static_cast<uint16_t>(value));
}

void PatchSoftlockEntrances::append_if_has_item(std::vector<uint8_t>& bytes, uint8_t item)
{
    bytes.insert(bytes.end(), { 0x83, item, 0x01 });
}

void PatchSoftlockEntrances::append_if_true_goto(std::vector<uint8_t>& bytes, uint32_t origin, uint32_t target)
{
    bytes.push_back(0x03);
    append_rel(bytes, rel(target, origin));
}

void PatchSoftlockEntrances::append_if_flag_on(std::vector<uint8_t>& bytes, uint16_t flag, uint32_t origin, uint32_t target)
{
    bytes.push_back(0x30);
    append_u16(bytes, flag);
    append_rel(bytes, rel(target, origin));
}

// Bit 0x80 selects this map's string table. Without it, index 16 is the
// shared rest line "Strength and Magic Power have been completely refreshed!"
void PatchSoftlockEntrances::append_map_dialog(std::vector<uint8_t>& bytes, size_t index)
{
    bytes.insert(bytes.end(), { 0x0D, static_cast<uint8_t>(0x80 | index), 0x00 });
}

void PatchSoftlockEntrances::append_wait_and_release(std::vector<uint8_t>& bytes)
{
    bytes.insert(bytes.end(), { 0x39, 0x11 });
}

void PatchSoftlockEntrances::append_flag_on(std::vector<uint8_t>& bytes, uint16_t flag)
{
    bytes.push_back(0x05);
    append_u16(bytes, flag);
}

void PatchSoftlockEntrances::append_flag_off(std::vector<uint8_t>& bytes, uint16_t flag)
{
    bytes.push_back(0x06);
    append_u16(bytes, flag);
}

void PatchSoftlockEntrances::append_goto(std::vector<uint8_t>& bytes, uint32_t origin, uint32_t target)
{
    bytes.push_back(0x02);
    append_rel(bytes, rel(target, origin));
}

void PatchSoftlockEntrances::append_outside_goto(std::vector<uint8_t>& bytes, uint32_t origin, uint32_t target)
{
    bytes.push_back(0x04);
    append_rel(bytes, rel(target, origin));
}

void PatchSoftlockEntrances::expect_magyscar_anchors(const BinaryFile& data)
{
    expect_bytes(data, 0x2122C20, { 0x02, 0x17, 0x00 }, "Magyscar cutscene entry skip");
    expect_bytes(data, 0x2122C38, { 0x02, 0x2F, 0x00 }, "Magyscar cutscene skip");
    expect_bytes(data, BLOCK_END, { 0xFF }, "Magyscar script end");
    expect_bytes(data, LOOP, { 0x37, 0x01 }, "Magyscar entrance wait");
    expect_bytes(data, AREA_BRANCH, { 0x04, 0xF7, 0xFF }, "Magyscar area branch");
    expect_bytes(data, WARP_SITE, { 0x53, 0x56, 0x00, 0x04, 0x39, 0x08, 0x00, 0x00 }, "Magyscar warp");
}

void PatchSoftlockEntrances::write_magyscar_line(BinaryFile& data)
{
    RoomStrings strings(MAP_145, data);
    if(!strings.string(MAGYSCAR_STRING).empty())
        throw RandomizerException("Magyscar warning string 16 is already used.");
    strings.string(MAGYSCAR_STRING) = MESSAGES[0];
    strings.apply_on_data(data);
}

// The cutscene skip left this body dead. op_6E and op_2F still run first.
// 0x80FE is a temporary flag, cleared on map load, and unused on this map.
// Dialog is not preceded by LoseControl: a Dialog that does not open is
// retried, and a lost player with no box could not leave the tile.
std::vector<uint8_t> PatchSoftlockEntrances::magyscar_stub(const ByteArray& warp)
{
    std::vector<uint8_t> stub;
    append_if_has_item(stub, ITEM_BOMB);
    append_if_true_goto(stub, OP_TRUE, OP_WARP);
    append_if_flag_on(stub, FLAG_MAGYSCAR_WARNED, OP_FLAG, LOOP);
    append_map_dialog(stub, MAGYSCAR_STRING);
    append_wait_and_release(stub);
    append_flag_on(stub, FLAG_MAGYSCAR_WARNED);
    append_goto(stub, OP_GOTO, LOOP);
    stub.insert(stub.end(), warp.begin(), warp.end());
    stub.push_back(0xFF);
    append_flag_off(stub, FLAG_MAGYSCAR_WARNED);
    append_goto(stub, OP_CLEAR_GOTO, LOOP);
    if(stub.size() != OP_CLEAR_END - STUB)
        throw RandomizerException("Magyscar warning stub changed size.");
    stub.insert(stub.end(), BLOCK_END - OP_CLEAR_END, 0x00);
    return stub;
}

void PatchSoftlockEntrances::retarget_magyscar_entries(BinaryFile& data)
{
    std::vector<uint8_t> area_false;
    append_outside_goto(area_false, AREA_BRANCH, OP_CLEAR);
    data.set_bytes(AREA_BRANCH, area_false);

    std::vector<uint8_t> warp_goto;
    append_goto(warp_goto, WARP_SITE, OP_HAS);
    warp_goto.insert(warp_goto.end(), 5, 0x01);
    data.set_bytes(WARP_SITE, warp_goto);
}

// The flail already stops the player in the cave. Bombs are what trap them
// inside map 86, and the warp is a ChangeMap in the entry-cave script.
void PatchSoftlockEntrances::guard_magyscar(BinaryFile& data)
{
    expect_magyscar_anchors(data);
    write_magyscar_line(data);
    data.set_bytes(STUB, magyscar_stub(data.get_bytes(WARP_SITE, WARP_SITE + 8)));
    retarget_magyscar_entries(data);
}

ByteArray PatchSoftlockEntrances::build_gate_table()
{
    ByteArray table;
    for(const Gate& gate : GATES)
    {
        if(gate.item_count == 0 || gate.item_count > 4 || gate.text_id >= MESSAGE_COUNT)
            throw RandomizerException("Softlock gate row is out of range.");
        table.add_word_le(gate.source_map);
        table.add_word_le(gate.dest_map);
        table.add_byte(gate.text_id);
        table.add_byte(gate.item_count);
        for(uint8_t item : gate.items)
            table.add_byte(item);
        table.add_word_le(0);
    }
    if(table.size() != GATE_COUNT * 12)
        throw RandomizerException("Softlock gate table changed size.");
    return table;
}

// Same format as a map string table: u16 offsets from the base, then 0xFFFF.
// Maps 3 and 16 have no free string slots, and the global chapter lines are
// already rewritten, so TryOpenDialog is pointed at this table for the call.
ByteArray PatchSoftlockEntrances::build_string_table()
{
    ByteArray table;
    const auto header = static_cast<uint16_t>((MESSAGE_COUNT + 1) * 2);
    uint16_t cursor = header;
    for(size_t index = 0; index < MESSAGE_COUNT; ++index)
    {
        table.add_word_le(cursor);
        cursor = static_cast<uint16_t>(cursor + std::strlen(MESSAGES[index]) + 1);
    }
    table.add_word_le(0xFFFF);
    if(table.size() != header)
        throw RandomizerException("Softlock warning string table header changed size.");
    for(const char* text : MESSAGES)
        table.add_bytes(reinterpret_cast<const uint8_t*>(text), std::strlen(text) + 1);
    while(table.size() % 4)
        table.add_byte(0);
    return table;
}

void PatchSoftlockEntrances::load_word(MipsCode& code, const MipsRegister& dest, uint32_t address)
{
    code.set_(dest, address);
    code.lw(dest, dest, 0);
}

void PatchSoftlockEntrances::emit_save_frame(MipsCode& code)
{
    code.addiu(reg_SP, 0xFFE0);
    code.sw(reg_A2, reg_SP, 0);
    code.sw(reg_A1, reg_SP, 4);
    code.sw(reg_A0, reg_SP, 8);
    code.sw(reg_S3, reg_SP, 12);
    code.sw(reg_S2, reg_SP, 16);
    code.sw(reg_S1, reg_SP, 20);
    code.sw(reg_S0, reg_SP, 24);
    code.sw(reg_RA, reg_SP, 28);
}

void PatchSoftlockEntrances::emit_restore(MipsCode& code)
{
    code.lw(reg_RA, reg_SP, 28);
    code.lw(reg_S0, reg_SP, 24);
    code.lw(reg_S1, reg_SP, 20);
    code.lw(reg_S2, reg_SP, 16);
    code.lw(reg_S3, reg_SP, 12);
    code.lw(reg_A0, reg_SP, 8);
    code.lw(reg_A1, reg_SP, 4);
    code.lw(reg_A2, reg_SP, 0);
    code.addiu(reg_SP, 32);
}

void PatchSoftlockEntrances::emit_allow_running_warp(MipsCode& code)
{
    load_word(code, reg_T0, ADDR_WARP_RUNNING);
    code.bne(reg_T0, reg_ZERO, "hook_allow");
}

void PatchSoftlockEntrances::emit_select_matching_gate(MipsCode& code, uint32_t gate_addr)
{
    code.set_(reg_S0, reg_A0);
    load_word(code, reg_S2, ADDR_CURRENT_MAP);
    code.set_(reg_S1, gate_addr);
    code.addiu(reg_T7, reg_ZERO, static_cast<uint16_t>(GATE_COUNT));

    code.label_("hook_gate_loop");
    code.beq(reg_T7, reg_ZERO, "hook_allow");
    code.lh(reg_T0, reg_S1, 0);
    code.bne(reg_T0, reg_S2, "hook_next_gate");
    code.lh(reg_T0, reg_S1, 2);
    code.lh(reg_T1, reg_S0, 4);
    code.bne(reg_T0, reg_T1, "hook_next_gate");
}

void PatchSoftlockEntrances::emit_require_exit_items(MipsCode& code)
{
    code.addiu(reg_S3, reg_ZERO, 0);
    code.label_("hook_item_loop");
    code.lb(reg_T2, reg_S1, 5);
    code.bge_(reg_S3, reg_T2, "hook_allow");
    code.addu(reg_T1, reg_S1, reg_S3);
    code.lb(reg_A0, reg_T1, 6);
    code.jal(FUNC_GET_QUANTITY);
    code.ble_(reg_V0, 0, "hook_missing");
    code.addiu(reg_S3, 1);
    code.bra_("hook_item_loop");
}

void PatchSoftlockEntrances::emit_advance_gate(MipsCode& code)
{
    code.label_("hook_next_gate");
    code.addiu(reg_S1, 12);
    code.addiu(reg_T7, 0xFFFF);
    code.bra_("hook_gate_loop");
}

// A second step on the same door only blocks. Opening the box again would
// hold the player on the tile. The checkportals splice clears that latch
// once they step off.
void PatchSoftlockEntrances::emit_hold_dismissed_warning(MipsCode& code, uint32_t latch_addr)
{
    code.label_("hook_missing");
    code.set_(reg_T0, latch_addr);
    code.lw(reg_T1, reg_T0, 0);
    code.bne(reg_T1, reg_S0, "hook_show");
    code.lw(reg_T1, reg_T0, 4);
    code.bne(reg_T1, reg_S2, "hook_show");
    code.bra_("hook_block");
}

// TryOpenDialog returns 0 when a box is already up. Restore the caller's
// string table either way, and latch only when the warning opened.
void PatchSoftlockEntrances::emit_show_warning(MipsCode& code, uint32_t latch_addr, uint32_t string_addr)
{
    code.label_("hook_show");
    load_word(code, reg_S3, ADDR_STRING_BASE);
    code.set_(reg_T1, string_addr);
    code.set_(reg_T0, ADDR_STRING_BASE);
    code.sw(reg_T1, reg_T0, 0);
    code.lb(reg_A0, reg_S1, 4);
    code.addiu(reg_A1, reg_ZERO, 0);
    code.jal(FUNC_TRY_OPEN_DIALOG);
    code.set_(reg_T0, ADDR_STRING_BASE);
    code.sw(reg_S3, reg_T0, 0);
    code.beq(reg_V0, reg_ZERO, "hook_block");
    code.set_(reg_T0, latch_addr);
    code.sw(reg_S0, reg_T0, 0);
    code.sw(reg_S2, reg_T0, 4);
}

// Replacing the prologue with j keeps the caller's ra.
void PatchSoftlockEntrances::emit_block_portal(MipsCode& code)
{
    code.label_("hook_block");
    emit_restore(code);
    code.jr(reg_RA);
}

// The jump replaced these two words. The third word of the prologue is still in place.
void PatchSoftlockEntrances::emit_resume_portal(MipsCode& code)
{
    code.label_("hook_allow");
    emit_restore(code);
    code.addiu(reg_SP, 0xFFD8);
    code.lui(reg_V0, 0x801F);
    code.j(PORTAL_RESUME);
}

void PatchSoftlockEntrances::emit_hook(MipsCode& code, uint32_t latch_addr, uint32_t gate_addr, uint32_t string_addr)
{
    emit_save_frame(code);
    emit_allow_running_warp(code);
    emit_select_matching_gate(code, gate_addr);
    emit_require_exit_items(code);
    emit_advance_gate(code);
    emit_hold_dismissed_warning(code, latch_addr);
    emit_show_warning(code, latch_addr, string_addr);
    emit_block_portal(code);
    emit_resume_portal(code);
}

void PatchSoftlockEntrances::emit_clear_if_outside_span(MipsCode& code, uint32_t player_axis, uint16_t low, uint16_t high)
{
    load_word(code, reg_T2, player_axis);
    code.lb(reg_T4, reg_T1, low);
    code.slt(reg_T5, reg_T2, reg_T4);
    code.bne(reg_T5, reg_ZERO, "tick_clear");
    code.lb(reg_T4, reg_T1, high);
    code.slt(reg_T5, reg_T4, reg_T2);
    code.bne(reg_T5, reg_ZERO, "tick_clear");
}

// Map id and the warp word are read before the portal pointer: a load can
// reuse the old portal record.
void PatchSoftlockEntrances::emit_release_latch(MipsCode& code, uint32_t latch_addr)
{
    code.set_(reg_T0, latch_addr);
    code.lw(reg_T1, reg_T0, 0);
    code.beq(reg_T1, reg_ZERO, "tick_resume");

    load_word(code, reg_T2, ADDR_WARP_RUNNING);
    code.bne(reg_T2, reg_ZERO, "tick_clear");

    load_word(code, reg_T2, ADDR_CURRENT_MAP);
    code.lw(reg_T3, reg_T0, 4);
    code.bne(reg_T2, reg_T3, "tick_clear");

    emit_clear_if_outside_span(code, ADDR_PLAYER_X, 0, 2);
    emit_clear_if_outside_span(code, ADDR_PLAYER_Y, 1, 3);

    code.bra_("tick_resume");
    code.label_("tick_clear");
    code.sw(reg_ZERO, reg_T0, 0);
    code.sw(reg_ZERO, reg_T0, 4);
}

void PatchSoftlockEntrances::emit_resume_portal_check(MipsCode& code)
{
    code.label_("tick_resume");
    code.lui(reg_V0, 0x801B);
    code.lw(reg_V0, reg_V0, 0xC6C8);
    code.j(CHECK_RESUME);
}

// Runs at checkportals entry, before that function saves registers.
void PatchSoftlockEntrances::emit_tick(MipsCode& code, uint32_t latch_addr)
{
    emit_release_latch(code, latch_addr);
    emit_resume_portal_check(code);
}

uint32_t PatchSoftlockEntrances::build_code(MipsCode& code, uint32_t latch_addr, uint32_t gate_addr, uint32_t string_addr)
{
    emit_hook(code, latch_addr, gate_addr, string_addr);
    const auto tick_offset = static_cast<uint32_t>(code.size());
    emit_tick(code, latch_addr);
    return tick_offset;
}

void PatchSoftlockEntrances::expect_portal_prologues(const PsxExeFile& exe)
{
    if(exe.get_long_le(PORTAL_USE) != PORTAL_USE_PROLOGUE || exe.get_long_le(PORTAL_USE + 4) != PORTAL_USE_LUI)
        throw RandomizerException("Portal use prologue does not match this executable.");
    if(exe.get_long_le(CHECK_PORTALS) != CHECK_LUI || exe.get_long_le(CHECK_PORTALS + 4) != CHECK_LOAD)
        throw RandomizerException("Portal check prologue does not match this executable.");
}

PatchSoftlockEntrances::PortalImage PatchSoftlockEntrances::measure_portal_image()
{
    PortalImage image;
    image.gates = build_gate_table();
    image.strings = build_string_table();
    if((image.strings.size() % 4) != 0)
        throw RandomizerException("Softlock warning strings are not word-aligned.");

    MipsCode probe;
    image.tick_offset = build_code(probe, 0x80000000, 0x80000020, 0x80000040);
    image.code_size = static_cast<uint32_t>(probe.size());
    const auto data_size = static_cast<uint32_t>(8 + image.gates.size() + image.strings.size());
    image.total = image.code_size + data_size;
    if((image.code_size % 4) != 0 || (image.total % 4) != 0
       || image.tick_offset == 0 || (image.tick_offset % 4) != 0)
        throw RandomizerException("Softlock entrance code is not word-aligned.");
    return image;
}

void PatchSoftlockEntrances::inject_portal_image(PsxExeFile& exe, const PatchSoftlockEntrances::PortalImage& image)
{
    const uint32_t injected = exe.next_inject_address(image.total);
    const uint32_t latch_addr = injected + image.code_size;
    const uint32_t gate_addr = latch_addr + 8;
    const uint32_t string_addr = gate_addr + static_cast<uint32_t>(image.gates.size());

    MipsCode code;
    const uint32_t tick_offset = build_code(code, latch_addr, gate_addr, string_addr);
    if(code.size() != image.code_size || tick_offset != image.tick_offset)
        throw RandomizerException("Softlock entrance code size changed between passes.");
    code.add_long_le(0);
    code.add_long_le(0);
    code.add_bytes(image.gates);
    code.add_bytes(image.strings);
    if(code.size() != image.total)
        throw RandomizerException("Softlock entrance blob changed size.");
    if(exe.inject_code(code) != injected)
        throw RandomizerException("Softlock entrance code was injected at an unexpected address.");

    exe.set_code(PORTAL_USE, MipsCode().j(injected));
    exe.set_code(CHECK_PORTALS, MipsCode().j(injected + tick_offset));
}

void PatchSoftlockEntrances::guard_portals(PsxExeFile& exe)
{
    expect_portal_prologues(exe);
    inject_portal_image(exe, measure_portal_image());
}
