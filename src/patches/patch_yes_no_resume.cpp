#include "patch_yes_no_resume.hpp"

#include "../tools/exception.hpp"
#include "../tools/mips_tools.hpp"
#include "yes_no_warp_script.hpp"

#include <cstdint>

namespace
{
    // The sign's interact script runs once, then the engine leaves it. Opcode
    // 0x44 opens Yes/No on the first call and reads the choice on a later
    // call, so the menu never completes. Map scripts are polled every frame.
    // This hook runs that same poll on a matching script only, while its
    // dialog is up. The idle global-script block is not empty, so a pointer
    // check alone would resume garbage during normal play.
    constexpr uint32_t RUN_MAP_SCRIPTS_CALL = 0xEC6C;
    constexpr uint32_t RUN_MAP_SCRIPTS_JAL = 0x0C00F416;
    constexpr uint32_t RUN_MAP_SCRIPTS = 0x8003D058;
    constexpr uint32_t RUN_SCRIPT = 0x80042BB8;
    constexpr uint32_t CONTROL_WORD = 0x801F0060;
    constexpr uint32_t DIALOG_STATE = 0x80106AFC;
    constexpr uint32_t GLOBAL_SCRIPT = 0x80153340;
    constexpr uint32_t PLAYER = 0x801AC6F8;
    constexpr uint32_t RAM_END = 0x80200000;
    constexpr uint32_t PLAYER_SCRIPT = 0x234;
    constexpr uint32_t PLAYER_ACTOR = 0x230;
    constexpr uint32_t PLAYER_SAVE = 0x220;
    constexpr int SAVE_WORDS = 0x20;
    constexpr int SCRIPT_WORDS = 0x0E;
    constexpr int SCRIPT_WINDOW = 64;

    void emit_word_copy(MipsCode& code, const char* loop, const char* done)
    {
        code.beq(reg_A2, reg_ZERO, done);
        code.label_(loop);
        code.lw(reg_T0, reg_A1, 0);
        code.addiu(reg_A1, reg_A1, 4);
        code.sw(reg_T0, reg_A0, 0);
        code.addiu(reg_A0, reg_A0, 4);
        code.addiu(reg_A2, reg_A2, static_cast<uint16_t>(-1));
        code.bne(reg_A2, reg_ZERO, loop);
        code.label_(done);
    }

    // s0 is the player. s1 is the global script block. The map-script poll
    // runs before either is used.
    void emit_prologue(MipsCode& code)
    {
        code.addiu(reg_SP, reg_SP, static_cast<uint16_t>(-0xA0));
        code.sw(reg_RA, reg_SP, 0x9C);
        code.sw(reg_S0, reg_SP, 0x98);
        code.sw(reg_S1, reg_SP, 0x94);
        code.jal(RUN_MAP_SCRIPTS);
        code.set_(reg_S0, PLAYER);
        code.set_(reg_S1, GLOBAL_SCRIPT);
    }

    // Dialog bit 0x4 stays set while the box is up. Control bit 0x10 is the
    // conversation lock this sign's control byte sets. Either one means a
    // dialog is in progress.
    void emit_dialog_gate(MipsCode& code)
    {
        code.set_(reg_V0, DIALOG_STATE);
        code.lw(reg_V0, reg_V0, 0);
        code.andi(reg_V0, reg_V0, 0x04);
        code.bne(reg_V0, reg_ZERO, "dialog_live");
        code.set_(reg_V0, CONTROL_WORD);
        code.lw(reg_V0, reg_V0, 0);
        code.andi(reg_V0, reg_V0, 0x10);
        code.beq(reg_V0, reg_ZERO, "resume_done");
        code.label_("dialog_live");
    }

    // t0 is the script base and t1 is the PC. Signed compare: every address
    // below 0x80000000 is greater than 0x80200000, and every address from
    // 0x80200000 up is not less.
    void emit_pointer_gate(MipsCode& code)
    {
        code.lw(reg_T0, reg_S1, 0, false);
        code.lw(reg_T1, reg_S1, 4);
        code.set_(reg_T2, RAM_END);
        code.slt(reg_T3, reg_T0, reg_T2);
        code.beq(reg_T3, reg_ZERO, "resume_done");
        code.slt(reg_T3, reg_T1, reg_T2);
        code.beq(reg_T3, reg_ZERO, "resume_done");
        code.addiu(reg_T2, reg_T0, SCRIPT_WINDOW);
        code.set_(reg_T3, RAM_END);
        code.slt(reg_V0, reg_T2, reg_T3);
        code.beq(reg_V0, reg_ZERO, "resume_done");
        code.slt(reg_V0, reg_T0, reg_T1);
        code.beq(reg_V0, reg_ZERO, "resume_done");
        code.slt(reg_V0, reg_T1, reg_T2);
        code.beq(reg_V0, reg_ZERO, "resume_done");
    }

    // An item check may sit in front of the Yes/No warp, so the 26-byte
    // script is not always at the base. t2 walks from the base up to the
    // PC. Byte 1 is the string index. Bytes 18-24 are the destination.
    // The PC has to fall inside those 26 bytes. A refusal placed after
    // the warp, and a script sitting on 0xFF, are left alone. Vanilla
    // conversations do not contain this warp, including map 198, which
    // uses the same page flag.
    void emit_script_match(MipsCode& code)
    {
        code.set_(reg_T2, reg_T0);
        code.label_("scan");
        code.slt(reg_V0, reg_T2, reg_T1);
        code.beq(reg_V0, reg_ZERO, "resume_done");

        code.lbu(reg_V0, reg_T2, 0, false);
        code.addiu(reg_V1, reg_ZERO, yes_no_script::SAMPLE_WARP[0]);
        code.bne(reg_V0, reg_V1, "scan_next");
        for(uint16_t index = 2; index < 18; ++index)
        {
            code.lbu(reg_V0, reg_T2, index, false);
            code.addiu(reg_V1, reg_ZERO, yes_no_script::SAMPLE_WARP[index]);
            code.bne(reg_V0, reg_V1, "scan_next");
        }

        code.addiu(reg_T3, reg_T2, yes_no_script::BYTES);
        code.slt(reg_V0, reg_T1, reg_T3);
        code.beq(reg_V0, reg_ZERO, "scan_next");
        code.lbu(reg_V0, reg_T1, 0, false);
        code.addiu(reg_V1, reg_ZERO, 0xFF);
        code.beq(reg_V0, reg_V1, "resume_done");
        code.bra_("resume_script");

        code.label_("scan_next");
        code.addiu(reg_T2, reg_T2, 1);
        code.bra_("scan");
        code.label_("resume_script");
    }

    // Mode 1 keeps a script whose base and PC are already set. The player's
    // own script window is restored afterward.
    void emit_resume_script(MipsCode& code)
    {
        code.addiu(reg_A0, reg_SP, 0x10);
        code.addiu(reg_A1, reg_S0, PLAYER_SAVE);
        code.addiu(reg_A2, reg_ZERO, SAVE_WORDS);
        emit_word_copy(code, "save_loop", "save_done");

        code.addiu(reg_A0, reg_S0, PLAYER_SCRIPT);
        code.addu(reg_A1, reg_S1, reg_ZERO);
        code.addiu(reg_A2, reg_ZERO, SCRIPT_WORDS);
        emit_word_copy(code, "install_loop", "install_done");
        code.sw(reg_S0, reg_S0, PLAYER_ACTOR);

        code.addu(reg_A0, reg_S0, reg_ZERO);
        code.addiu(reg_A1, reg_ZERO, 1);
        code.jal(RUN_SCRIPT);

        code.addu(reg_A0, reg_S1, reg_ZERO);
        code.addiu(reg_A1, reg_S0, PLAYER_SCRIPT);
        code.addiu(reg_A2, reg_ZERO, SCRIPT_WORDS);
        emit_word_copy(code, "writeback_loop", "writeback_done");

        code.addiu(reg_A0, reg_S0, PLAYER_SAVE);
        code.addiu(reg_A1, reg_SP, 0x10);
        code.addiu(reg_A2, reg_ZERO, SAVE_WORDS);
        emit_word_copy(code, "restore_loop", "restore_done");
    }

    void emit_epilogue(MipsCode& code)
    {
        code.label_("resume_done");
        code.lw(reg_RA, reg_SP, 0x9C);
        code.lw(reg_S0, reg_SP, 0x98);
        code.lw(reg_S1, reg_SP, 0x94, false);
        code.addiu(reg_SP, reg_SP, 0xA0);
        code.jr(reg_RA);
    }

    MipsCode build_resume_hook()
    {
        MipsCode code;
        emit_prologue(code);
        emit_dialog_gate(code);
        emit_pointer_gate(code);
        emit_script_match(code);
        emit_resume_script(code);
        emit_epilogue(code);
        return code;
    }
}

void PatchYesNoResume::alter_exe_file(PsxExeFile& exe, const GameData&, const RandomizerWorld&)
{
    if(exe.get_long_le(RUN_MAP_SCRIPTS_CALL) != RUN_MAP_SCRIPTS_JAL)
        throw RandomizerException("Yes/No resume hook did not find the map-script call.");

    const MipsCode hook = build_resume_hook();
    const uint32_t addr = exe.next_inject_address(static_cast<uint32_t>(hook.size()));
    if(exe.inject_code(hook) != addr)
        throw RandomizerException("Yes/No resume hook was injected at an unexpected address.");
    exe.set_code(RUN_MAP_SCRIPTS_CALL, MipsCode().jal(addr));
}
