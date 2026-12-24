#include <cstdint>
#include <cstring>
#include <filesystem>
#include <iostream>
#include <map>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "../src/constants/item_codes.hpp"
#include "../src/constants/map_codes.hpp"
#include "../src/game/game_data.hpp"
#include "../src/game/room_strings.hpp"
#include "../src/tools/json.hpp"
#include "../src/model/randomizer_world.hpp"
#include "../src/patches/patch_a3_behind_merman_warp.hpp"
#include "../src/patches/patch_yes_no_resume.hpp"
#include "../src/patches/patch_magyscar_pit.hpp"
#include "../src/patches/patch_remove_cutscenes.hpp"
#include "../src/patches/patch_softlock_entrances.hpp"
#include "../src/tools/psx_exe_file.hpp"

namespace
{
    constexpr uint32_t EXE_SIZE = 0xB0000;
    constexpr uint32_t HEADER_SIZE = 0x800;
    constexpr uint32_t LOAD_ADDRESS = 0x80020000;
    constexpr uint32_t PORTAL_USE_VA = 0x80031898;
    constexpr uint32_t PORTAL_RESUME = 0x800318A0;
    constexpr uint32_t CHECK_VA = 0x8002F534;
    constexpr uint32_t CHECK_RESUME = 0x8002F53C;
    constexpr uint32_t GET_QUANTITY = 0x8004FAC4;
    constexpr uint32_t TRY_DIALOG = 0x80042F74;
    constexpr uint32_t STRING_BASE = 0x801F4050;
    constexpr uint32_t CURRENT_MAP = 0x801F5358;
    constexpr uint32_t WARP_RUNNING = 0x801F11F0;
    constexpr uint32_t PLAYER_X = 0x801AC818;
    constexpr uint32_t PLAYER_Y = 0x801AC81C;
    constexpr uint32_t STATE_WORD = 0x801AC6C8;
    constexpr uint32_t STATE_WORD_UNSIGNED = 0x801BC6C8;
    constexpr uint32_t STATE_VALUE = 0xA6C8A6C8;
    constexpr uint32_t STATE_VALUE_UNSIGNED = 0xB6C8B6C8;
    constexpr uint32_t STRING_SENTINEL = 0x11110000;
    constexpr uint32_t RETURN_SENTINEL = 0xDEAD0000;
    constexpr uint32_t STACK = 0x80100000;
    constexpr uint32_t PORTAL = 0x80200000;
    constexpr uint32_t PORTAL_B = 0x80200100;
    constexpr int FIRE_TEXT = 4;
    constexpr const char* DATAS_PATH = "/home/lunesar/aicode/alundra-dump/DATA/DATAS.BIN";

    constexpr const char* MESSAGES[] = {
        "\\CIt's dangerous to go alone!\\NTake Bombs.",
        "\\CIt's dangerous to go alone!\\NTake Merman Boots and Bombs.",
        "\\CIt's dangerous to go alone!\\NTake the Sand Cape.",
        "\\CIt's dangerous to go alone!\\NTake Spring Beans.",
        "\\CIt's dangerous to go alone!\\NTake the Fire Wand.",
    };

    enum class Stop
    {
        Allow,
        Block,
        Resume
    };

    struct Scene
    {
        const char* name;
        bool tick;
        uint32_t map;
        uint32_t portal;
        uint16_t dest;
        uint8_t x1;
        uint8_t y1;
        uint8_t x2;
        uint8_t y2;
        int32_t player_x;
        int32_t player_y;
        std::vector<std::pair<uint8_t, int32_t>> owned;
        uint32_t warp;
        uint32_t latch_portal;
        uint32_t latch_map;
        int dialog_return;
        Stop expect_stop;
        int expect_text;
        std::vector<uint8_t> expect_items;
        uint32_t expect_latch_portal;
        uint32_t expect_latch_map;
    };

    void check(bool condition, const std::string& message)
    {
        if(!condition)
            throw std::runtime_error(message);
    }

    std::string hex(uint32_t value)
    {
        std::ostringstream out;
        out << std::hex << value;
        return out.str();
    }

    uint32_t jump_target(uint32_t word, uint32_t pc)
    {
        return (pc & 0xF0000000u) | ((word & 0x03FFFFFFu) << 2);
    }

    uint32_t file_offset(uint32_t va, uint32_t load)
    {
        return HEADER_SIZE + (va - load);
    }

    uint32_t word_at(const BinaryFile& exe, uint32_t va, uint32_t load)
    {
        return exe.get_long_le(file_offset(va, load));
    }

    void push_u16(std::vector<uint8_t>& bytes, uint16_t value)
    {
        bytes.push_back(static_cast<uint8_t>(value & 0xFF));
        bytes.push_back(static_cast<uint8_t>(value >> 8));
    }

    void push_gate(std::vector<uint8_t>& bytes, uint16_t source, uint16_t dest,
                   uint8_t text, uint8_t count, uint8_t first, uint8_t second)
    {
        push_u16(bytes, source);
        push_u16(bytes, dest);
        bytes.insert(bytes.end(), { text, count, first, second, 0, 0, 0, 0 });
    }

    uint32_t script_target(const BinaryFile& data, uint32_t opcode, uint32_t relative_at)
    {
        const auto relative = static_cast<int16_t>(data.get_word_le(opcode + relative_at));
        return static_cast<uint32_t>(static_cast<int32_t>(opcode) + relative);
    }

    struct Machine
    {
        const BinaryFile& exe;
        uint32_t load;
        uint32_t latch;
        const Scene& scene;
        uint32_t reg[32] {};
        std::map<uint32_t, uint8_t> overlay;
        std::vector<uint8_t> quantity_calls;
        int dialogs = 0;

        bool in_image(uint32_t address) const
        {
            if(address < load)
                return false;
            return file_offset(address, load) < exe.size();
        }

        uint8_t read_u8(uint32_t address) const
        {
            const auto found = overlay.find(address);
            if(found != overlay.end())
                return found->second;
            check(in_image(address), std::string(scene.name) + " read unmapped " + hex(address));
            return exe.get_byte(file_offset(address, load));
        }

        uint16_t read_u16(uint32_t address) const
        {
            check((address & 1u) == 0, std::string(scene.name) + " read an odd halfword");
            return static_cast<uint16_t>(read_u8(address) | (read_u8(address + 1) << 8));
        }

        uint32_t read_u32(uint32_t address) const
        {
            check((address & 3u) == 0, std::string(scene.name) + " read an unaligned word");
            uint32_t value = 0;
            for(uint32_t byte = 0; byte < 4; ++byte)
                value |= static_cast<uint32_t>(read_u8(address + byte)) << (8 * byte);
            return value;
        }

        void write_u8(uint32_t address, uint8_t value)
        {
            overlay[address] = value;
        }

        void write_u32(uint32_t address, uint32_t value)
        {
            check((address & 3u) == 0, std::string(scene.name) + " wrote an unaligned word");
            for(uint32_t byte = 0; byte < 4; ++byte)
                write_u8(address + byte, static_cast<uint8_t>(value >> (8 * byte)));
        }

        uint32_t fetch(uint32_t pc) const
        {
            return word_at(exe, pc, load);
        }

        int32_t quantity_of(uint8_t item) const
        {
            for(const auto& owned : scene.owned)
            {
                if(owned.first == item)
                    return owned.second;
            }
            return 0;
        }

        void trash_temporaries()
        {
            for(uint32_t index = 1; index <= 15; ++index)
                reg[index] = 0xBAD00000u + index;
            reg[24] = 0xBAD00018;
            reg[25] = 0xBAD00019;
            reg[0] = 0;
        }

        std::string read_text(uint32_t address) const
        {
            std::string text;
            for(int index = 0; index < 200; ++index)
            {
                const char byte = static_cast<char>(read_u8(address + static_cast<uint32_t>(index)));
                if(byte == 0)
                    return text;
                text.push_back(byte);
            }
            throw std::runtime_error(std::string(scene.name) + " dialog text was not terminated");
        }

        void answer_quantity(uint32_t argument)
        {
            quantity_calls.push_back(static_cast<uint8_t>(argument));
            reg[2] = static_cast<uint32_t>(quantity_of(static_cast<uint8_t>(argument)));
        }

        void answer_dialog(uint32_t argument, uint32_t control)
        {
            ++dialogs;
            check(control == 0, std::string(scene.name) + " opened dialog with player control");
            check(scene.expect_text >= 0, std::string(scene.name) + " opened a dialog");
            check(argument == static_cast<uint32_t>(scene.expect_text),
                  std::string(scene.name) + " opened text " + hex(argument));
            const uint32_t table = read_u32(STRING_BASE);
            check(table != STRING_SENTINEL, std::string(scene.name) + " used the map string table");
            const uint16_t offset = read_u16(table + argument * 2);
            const std::string text = read_text(table + offset);
            check(text == MESSAGES[scene.expect_text], std::string(scene.name) + " showed " + text);
            reg[2] = static_cast<uint32_t>(scene.dialog_return);
        }

        void stub(uint32_t target)
        {
            const uint32_t argument = reg[4];
            const uint32_t control = reg[5];
            trash_temporaries();
            if(target == GET_QUANTITY)
            {
                answer_quantity(argument);
                return;
            }
            if(target == TRY_DIALOG)
            {
                answer_dialog(argument, control);
                return;
            }
            throw std::runtime_error(std::string(scene.name) + " called " + hex(target));
        }

        bool execute_special(uint32_t instr)
        {
            const uint32_t op = instr >> 26;
            if(instr != 0 && op != 0)
                return false;
            if(instr == 0)
                return true;

            const uint32_t rs = (instr >> 21) & 31u;
            const uint32_t rt = (instr >> 16) & 31u;
            const uint32_t rd = (instr >> 11) & 31u;
            const uint32_t fn = instr & 63u;
            if(fn == 0x20 || fn == 0x21)
                reg[rd] = reg[rs] + reg[rt];
            else if(fn == 0x24)
                reg[rd] = reg[rs] & reg[rt];
            else if(fn == 0x2A)
                reg[rd] = static_cast<int32_t>(reg[rs]) < static_cast<int32_t>(reg[rt]) ? 1u : 0u;
            else
                return false;
            reg[0] = 0;
            return true;
        }

        bool execute_immediate(uint32_t instr)
        {
            const uint32_t op = instr >> 26;
            const uint32_t rs = (instr >> 21) & 31u;
            const uint32_t rt = (instr >> 16) & 31u;
            const int32_t simm = static_cast<int16_t>(instr & 0xFFFFu);
            if(op == 9)
                reg[rt] = reg[rs] + static_cast<uint32_t>(simm);
            else if(op == 15)
                reg[rt] = (instr & 0xFFFFu) << 16;
            else
                return false;
            reg[0] = 0;
            return true;
        }

        bool execute_memory(uint32_t instr)
        {
            const uint32_t op = instr >> 26;
            const uint32_t rs = (instr >> 21) & 31u;
            const uint32_t rt = (instr >> 16) & 31u;
            const int32_t simm = static_cast<int16_t>(instr & 0xFFFFu);
            const uint32_t address = reg[rs] + static_cast<uint32_t>(simm);
            if(op == 0x20)
            {
                const auto byte = static_cast<int8_t>(read_u8(address));
                reg[rt] = static_cast<uint32_t>(static_cast<int32_t>(byte));
            }
            else if(op == 0x21)
            {
                const auto half = static_cast<int16_t>(read_u16(address));
                reg[rt] = static_cast<uint32_t>(static_cast<int32_t>(half));
            }
            else if(op == 0x23)
                reg[rt] = read_u32(address);
            else if(op == 0x2B)
            {
                write_u32(address, reg[rt]);
                return true;
            }
            else
                return false;
            reg[0] = 0;
            return true;
        }

        void execute(uint32_t instr)
        {
            if(execute_special(instr) || execute_immediate(instr) || execute_memory(instr))
                return;
            throw std::runtime_error(std::string(scene.name) + " hit instruction " + hex(instr));
        }

        void plant_scene()
        {
            reg[4] = scene.portal;
            reg[5] = 54;
            reg[6] = 0xA2A2A2A2;
            reg[16] = 0x11111111;
            reg[17] = 0x22222222;
            reg[18] = 0x33333333;
            reg[19] = 0x44444444;
            reg[29] = STACK;
            reg[31] = RETURN_SENTINEL;
            write_u32(CURRENT_MAP, scene.map);
            write_u32(WARP_RUNNING, scene.warp);
            write_u32(STRING_BASE, STRING_SENTINEL);
            write_u32(STATE_WORD, STATE_VALUE);
            write_u32(STATE_WORD_UNSIGNED, STATE_VALUE_UNSIGNED);
            if(scene.tick)
            {
                write_u32(PLAYER_X, static_cast<uint32_t>(scene.player_x));
                write_u32(PLAYER_Y, static_cast<uint32_t>(scene.player_y));
            }
            if(scene.portal >= PORTAL)
            {
                write_u8(scene.portal + 0, scene.x1);
                write_u8(scene.portal + 1, scene.y1);
                write_u8(scene.portal + 2, scene.x2);
                write_u8(scene.portal + 3, scene.y2);
                write_u8(scene.portal + 4, static_cast<uint8_t>(scene.dest & 0xFF));
                write_u8(scene.portal + 5, static_cast<uint8_t>(scene.dest >> 8));
            }
            if(scene.latch_portal != 0 || scene.latch_map != 0)
            {
                write_u32(latch, scene.latch_portal);
                write_u32(latch + 4, scene.latch_map);
            }
        }

        bool control_transfer(uint32_t instr) const
        {
            const uint32_t op = instr >> 26;
            const uint32_t rt = (instr >> 16) & 31u;
            const uint32_t fn = instr & 63u;
            const bool jump = op == 2 || op == 3 || (op == 0 && fn == 8);
            const bool branch = op == 4 || op == 5 || (op == 1 && rt == 1);
            return jump || branch;
        }

        struct Control
        {
            bool finished = false;
            Stop stop = Stop::Block;
            uint32_t pc = 0;
        };

        Control take_control(uint32_t pc, uint32_t instr)
        {
            const uint32_t op = instr >> 26;
            const uint32_t rs = (instr >> 21) & 31u;
            const uint32_t rt = (instr >> 16) & 31u;
            check(fetch(pc + 4) == 0, std::string(scene.name) + " put work in a delay slot");

            Control landed;
            if(op == 3)
            {
                reg[31] = pc + 8;
                stub(jump_target(instr, pc));
                landed.pc = pc + 8;
                return landed;
            }
            if(op == 0)
            {
                landed.pc = reg[rs];
                return landed;
            }
            if(op == 2)
            {
                const uint32_t target = jump_target(instr, pc);
                if(target == PORTAL_RESUME)
                {
                    landed.finished = true;
                    landed.stop = Stop::Allow;
                    return landed;
                }
                if(target == CHECK_RESUME)
                {
                    landed.finished = true;
                    landed.stop = Stop::Resume;
                    return landed;
                }
                landed.pc = target;
                return landed;
            }

            const int32_t simm = static_cast<int16_t>(instr & 0xFFFFu);
            bool taken = false;
            if(op == 4)
                taken = reg[rs] == reg[rt];
            else if(op == 5)
                taken = reg[rs] != reg[rt];
            else
                taken = static_cast<int32_t>(reg[rs]) >= 0;
            landed.pc = taken
                ? static_cast<uint32_t>(static_cast<int32_t>(pc) + 4 + simm * 4)
                : pc + 8;
            return landed;
        }

        Stop run(uint32_t entry)
        {
            plant_scene();
            uint32_t pc = entry;
            for(int step = 0; step < 4000; ++step)
            {
                if(pc == RETURN_SENTINEL)
                    return Stop::Block;

                const uint32_t instr = fetch(pc);
                if(control_transfer(instr))
                {
                    const Control landed = take_control(pc, instr);
                    if(landed.finished)
                        return landed.stop;
                    pc = landed.pc;
                    continue;
                }

                execute(instr);
                pc += 4;
            }
            throw std::runtime_error(std::string(scene.name) + " did not finish");
        }
    };

    void expect_same(const std::vector<uint8_t>& got, const std::vector<uint8_t>& expect, const char* label)
    {
        check(got == expect, std::string(label) + " bytes differ");
    }

    void check_portal_splices(const BinaryFile& exe, uint32_t load, uint32_t& hook, uint32_t& tick)
    {
        check((word_at(exe, PORTAL_USE_VA, load) >> 26) == 2, "Portal use was not replaced with a jump");
        check(word_at(exe, PORTAL_USE_VA + 4, load) == 0, "Portal use jump has a delay instruction");
        check(word_at(exe, PORTAL_RESUME, load) == 0x8C4211F0, "Portal use body was overwritten");
        check((word_at(exe, CHECK_VA, load) >> 26) == 2, "Portal check was not replaced with a jump");
        check(word_at(exe, CHECK_VA + 4, load) == 0, "Portal check jump has a delay instruction");
        check(word_at(exe, CHECK_RESUME, load) == 0x27BDFFE0, "Portal check body was overwritten");

        hook = jump_target(word_at(exe, PORTAL_USE_VA, load), PORTAL_USE_VA);
        tick = jump_target(word_at(exe, CHECK_VA, load), CHECK_VA);
        check(hook != tick, "Portal use and the latch tick are the same code");
        check(word_at(exe, hook, load) == 0x27BDFFE0, "Portal hook does not open a 32-byte frame");
    }

    uint32_t find_lizard_gate(const BinaryFile& exe)
    {
        const std::vector<uint8_t> gate_pattern = {
            0x10, 0x00, 0x50, 0x00, 0x01, 0x02, 0x1B, 0x23, 0x00, 0x00, 0x00, 0x00
        };
        std::vector<uint32_t> hits;
        for(uint32_t index = 0; index + gate_pattern.size() <= exe.size(); ++index)
        {
            bool match = true;
            for(size_t byte = 0; byte < gate_pattern.size(); ++byte)
            {
                if(exe.get_byte(index + static_cast<uint32_t>(byte)) != gate_pattern[byte])
                {
                    match = false;
                    break;
                }
            }
            if(match)
                hits.push_back(index);
        }
        check(hits.size() == 1, "Lizard gate row was not found once");
        return hits[0];
    }

    uint32_t check_gate_rows(const BinaryFile& exe, uint32_t row)
    {
        std::vector<uint8_t> expect;
        push_gate(expect, MAP_OVERWORLD_D4, MAP_REPTILE_LAIR_80, 1, 2, ITEM_MERMAN_BOOTS, ITEM_BOMB);
        push_gate(expect, MAP_NAVAS_CABIN, 429, 1, 2, ITEM_MERMAN_BOOTS, ITEM_BOMB);
        push_gate(expect, MAP_NAVAS_CABIN, 430, 1, 2, ITEM_MERMAN_BOOTS, ITEM_BOMB);
        push_gate(expect, MAP_NAVAS_CABIN, 431, 1, 2, ITEM_MERMAN_BOOTS, ITEM_BOMB);
        push_gate(expect, MAP_OVERWORLD_E3, MAP_402, 2, 1, ITEM_SAND_CAPE, 0);
        push_gate(expect, MAP_OVERWORLD_A3, MAP_380, 3, 1, ITEM_SPRING_BEAN, 0);
        push_gate(expect, MAP_337, MAP_347, FIRE_TEXT, 1, ITEM_FIRE_WAND, 0);
        std::vector<uint8_t> got(expect.size());
        for(size_t index = 0; index < expect.size(); ++index)
            got[index] = exe.get_byte(row + static_cast<uint32_t>(index));
        expect_same(got, expect, "Gate table");
        return static_cast<uint32_t>(expect.size());
    }

    std::string read_warning(const BinaryFile& exe, uint32_t load, uint32_t address)
    {
        std::string text;
        for(uint32_t cursor = address; ; ++cursor)
        {
            const char byte = static_cast<char>(exe.get_byte(file_offset(cursor, load)));
            if(byte == 0)
                return text;
            text.push_back(byte);
        }
    }

    void check_warning_lines(const BinaryFile& exe, uint32_t load, uint32_t table)
    {
        const auto count = sizeof(MESSAGES) / sizeof(MESSAGES[0]);
        for(size_t index = 0; index < count; ++index)
        {
            const uint16_t offset = exe.get_word_le(file_offset(table, load) + static_cast<uint32_t>(index * 2));
            const std::string text = read_warning(exe, load, table + offset);
            check(text == MESSAGES[index], std::string("Warning ") + std::to_string(index) + " is " + text);
        }
        check(exe.get_word_le(file_offset(table, load) + static_cast<uint32_t>(count * 2)) == 0xFFFF,
              "Warning string table has no terminator");
    }

    void check_image(const BinaryFile& exe, uint32_t load, uint32_t& latch, uint32_t& hook, uint32_t& tick)
    {
        check_portal_splices(exe, load, hook, tick);
        const uint32_t row = find_lizard_gate(exe);
        const uint32_t gate_va = load + (row - HEADER_SIZE);
        latch = gate_va - 8;
        check(word_at(exe, latch, load) == 0 && word_at(exe, latch + 4, load) == 0,
              "Entrance latch does not start clear");
        const uint32_t rows = check_gate_rows(exe, row);
        check_warning_lines(exe, load, gate_va + rows);
    }

    void check_preserved_call(const Machine& machine, const Scene& scene)
    {
        check(machine.reg[16] == 0x11111111 && machine.reg[17] == 0x22222222
              && machine.reg[18] == 0x33333333 && machine.reg[19] == 0x44444444,
              std::string(scene.name) + " clobbered a saved register");
        check(machine.reg[4] == scene.portal, std::string(scene.name) + " lost the portal pointer");
        check(machine.reg[5] == 54, std::string(scene.name) + " lost the warp sound");
        check(machine.reg[6] == 0xA2A2A2A2, std::string(scene.name) + " lost the extra argument");
    }

    void check_exit_frame(const Machine& machine, const Scene& scene, Stop stop)
    {
        if(scene.tick || stop == Stop::Block)
            check(machine.reg[29] == STACK, std::string(scene.name) + " did not restore the stack");
        if(!scene.tick && stop == Stop::Allow)
        {
            check(machine.reg[29] == STACK - 40, std::string(scene.name) + " did not open the retail frame");
            check(machine.reg[2] == 0x801F0000, std::string(scene.name) + " did not replay the retail lui");
        }
        if(scene.tick)
            check(machine.reg[2] == STATE_VALUE, std::string(scene.name) + " reloaded the wrong player-state word");
    }

    void check_scene(const BinaryFile& exe, uint32_t load, uint32_t latch, uint32_t hook, uint32_t tick,
                     const Scene& scene)
    {
        Machine machine{ exe, load, latch, scene };
        const Stop stop = machine.run(scene.tick ? tick : hook);
        check(stop == scene.expect_stop, std::string(scene.name) + " took the wrong exit");
        check(machine.quantity_calls == scene.expect_items, std::string(scene.name) + " checked the wrong items");
        const int expected_dialogs = scene.expect_text < 0 ? 0 : 1;
        check(machine.dialogs == expected_dialogs, std::string(scene.name) + " showed the wrong number of warnings");
        check(machine.read_u32(STRING_BASE) == STRING_SENTINEL, std::string(scene.name) + " left the string table swapped");
        check(machine.read_u32(latch) == scene.expect_latch_portal, std::string(scene.name) + " latched the wrong door");
        check(machine.read_u32(latch + 4) == scene.expect_latch_map, std::string(scene.name) + " latched the wrong map");
        check_preserved_call(machine, scene);
        check_exit_frame(machine, scene, stop);
    }

    Scene door(const char* name, uint32_t map, uint16_t dest)
    {
        Scene scene {};
        scene.name = name;
        scene.map = map;
        scene.portal = PORTAL;
        scene.dest = dest;
        scene.dialog_return = 1;
        scene.expect_stop = Stop::Allow;
        scene.expect_text = -1;
        return scene;
    }

    Scene blocked_door(const char* name, uint32_t map, uint16_t dest, int text,
                       std::vector<std::pair<uint8_t, int32_t>> owned, std::vector<uint8_t> items)
    {
        Scene scene = door(name, map, dest);
        scene.owned = std::move(owned);
        scene.expect_stop = Stop::Block;
        scene.expect_text = text;
        scene.expect_items = std::move(items);
        scene.expect_latch_portal = PORTAL;
        scene.expect_latch_map = map;
        return scene;
    }

    Scene ready_door(const char* name, uint32_t map, uint16_t dest,
                     std::vector<std::pair<uint8_t, int32_t>> owned, std::vector<uint8_t> items)
    {
        Scene scene = door(name, map, dest);
        scene.owned = std::move(owned);
        scene.expect_items = std::move(items);
        return scene;
    }

    void add_lizard_scenes(std::vector<Scene>& scenes)
    {
        scenes.push_back(door("side cavern stays open", MAP_OVERWORLD_D4, MAP_REPTILE_LAIR_85));
        scenes.push_back(door("lair interior stays open", MAP_REPTILE_LAIR_81, MAP_REPTILE_LAIR_80));

        const Scene missing_boots = blocked_door(
            "lizard without boots", MAP_OVERWORLD_D4, MAP_REPTILE_LAIR_80, 1,
            { { ITEM_BOMB, 1 } }, { ITEM_MERMAN_BOOTS });
        scenes.push_back(missing_boots);
        scenes.push_back(blocked_door(
            "lizard without bombs", MAP_OVERWORLD_D4, MAP_REPTILE_LAIR_80, 1,
            { { ITEM_MERMAN_BOOTS, 1 } }, { ITEM_MERMAN_BOOTS, ITEM_BOMB }));

        const Scene lizard_ready = ready_door(
            "lizard with both", MAP_OVERWORLD_D4, MAP_REPTILE_LAIR_80,
            { { ITEM_MERMAN_BOOTS, 1 }, { ITEM_BOMB, 1 } }, { ITEM_MERMAN_BOOTS, ITEM_BOMB });
        scenes.push_back(lizard_ready);

        Scene latched = missing_boots;
        latched.name = "lizard warning stays dismissed";
        latched.latch_portal = PORTAL;
        latched.latch_map = MAP_OVERWORLD_D4;
        latched.expect_text = -1;
        scenes.push_back(latched);

        Scene latched_ready = lizard_ready;
        latched_ready.name = "owned items pass a latched door";
        latched_ready.latch_portal = PORTAL;
        latched_ready.latch_map = MAP_OVERWORLD_D4;
        latched_ready.expect_latch_portal = PORTAL;
        latched_ready.expect_latch_map = MAP_OVERWORLD_D4;
        scenes.push_back(latched_ready);

        Scene busy = missing_boots;
        busy.name = "busy dialog retries";
        busy.dialog_return = 0;
        busy.expect_latch_portal = 0;
        busy.expect_latch_map = 0;
        scenes.push_back(busy);

        Scene other_door = missing_boots;
        other_door.name = "a different door warns again";
        other_door.latch_portal = PORTAL_B;
        other_door.latch_map = MAP_OVERWORLD_D4;
        scenes.push_back(other_door);

        Scene warping = door("warp already running", MAP_OVERWORLD_D4, MAP_REPTILE_LAIR_80);
        warping.portal = 0;
        warping.warp = 1;
        scenes.push_back(warping);
    }

    void add_other_entrances(std::vector<Scene>& scenes)
    {
        scenes.push_back(blocked_door(
            "cape cave without the cape", MAP_OVERWORLD_E3, MAP_402, 2, {}, { ITEM_SAND_CAPE }));
        scenes.push_back(ready_door(
            "cape cave with the cape", MAP_OVERWORLD_E3, MAP_402,
            { { ITEM_SAND_CAPE, 1 } }, { ITEM_SAND_CAPE }));
        scenes.push_back(blocked_door(
            "mimics without beans", MAP_OVERWORLD_A3, MAP_380, 3, {}, { ITEM_SPRING_BEAN }));
        scenes.push_back(blocked_door(
            "keep without boots", MAP_NAVAS_CABIN, 431, 1,
            { { ITEM_BOMB, 1 } }, { ITEM_MERMAN_BOOTS }));
        scenes.push_back(ready_door(
            "keep with both", MAP_NAVAS_CABIN, 430,
            { { ITEM_MERMAN_BOOTS, 1 }, { ITEM_BOMB, 1 } }, { ITEM_MERMAN_BOOTS, ITEM_BOMB }));
        scenes.push_back(door("cavern portal into the lair stays open",
                              MAP_REPTILE_LAIR_85, MAP_REPTILE_LAIR_80));
        scenes.push_back(blocked_door(
            "boss hall without the wand", MAP_337, MAP_347, FIRE_TEXT, {}, { ITEM_FIRE_WAND }));
        scenes.push_back(ready_door(
            "boss hall with the wand", MAP_337, MAP_347,
            { { ITEM_FIRE_WAND, 1 } }, { ITEM_FIRE_WAND }));
        scenes.push_back(door("garden door into the hall stays open", MAP_434, MAP_337));
        scenes.push_back(door("hall door back to the garden stays open", MAP_337, MAP_434));
        scenes.push_back(door("boss room door back to the hall stays open", MAP_347, MAP_337));
        scenes.push_back(door("map 341 doors into the boss room stay open", MAP_341, MAP_347));
        scenes.push_back(door("map 343 door into the boss room stays open", MAP_343, MAP_347));
        scenes.push_back(door("map 348 door into the boss room stays open", MAP_348, MAP_347));
    }

    Scene tick_scene(const char* name, int32_t x, int32_t y, bool clear_latch)
    {
        Scene scene {};
        scene.name = name;
        scene.tick = true;
        scene.map = MAP_OVERWORLD_D4;
        scene.portal = PORTAL;
        scene.x1 = 35;
        scene.y1 = 20;
        scene.x2 = 36;
        scene.y2 = 20;
        scene.player_x = x;
        scene.player_y = y;
        scene.latch_portal = PORTAL;
        scene.latch_map = MAP_OVERWORLD_D4;
        scene.dialog_return = 1;
        scene.expect_stop = Stop::Resume;
        scene.expect_text = -1;
        scene.expect_latch_portal = clear_latch ? 0 : PORTAL;
        scene.expect_latch_map = clear_latch ? 0 : MAP_OVERWORLD_D4;
        return scene;
    }

    void add_latch_ticks(std::vector<Scene>& scenes)
    {
        scenes.push_back(tick_scene("still on the door", 35, 20, false));
        scenes.push_back(tick_scene("still on the far edge", 36, 20, false));
        scenes.push_back(tick_scene("stepped off the side", 37, 20, true));
        scenes.push_back(tick_scene("stepped off above", 35, 19, true));
        scenes.push_back(tick_scene("stepped off below", 35, 21, true));

        Scene tick_warp = tick_scene("warp clears the latch", 35, 20, true);
        tick_warp.portal = 1;
        tick_warp.warp = 1;
        tick_warp.latch_portal = 1;
        scenes.push_back(tick_warp);

        Scene tick_map = tick_scene("map change clears the latch", 35, 20, true);
        tick_map.portal = 1;
        tick_map.map = 17;
        tick_map.latch_portal = 1;
        scenes.push_back(tick_map);

        Scene tick_clear = tick_scene("no latch does nothing", 0, 0, true);
        tick_clear.portal = 0;
        tick_clear.latch_portal = 0;
        tick_clear.latch_map = 0;
        scenes.push_back(tick_clear);
    }

    void plant_retail_image(const std::filesystem::path& planted)
    {
        BinaryFile bytes(std::vector<uint8_t>(EXE_SIZE, 0));
        bytes.set_long_le(0x18, LOAD_ADDRESS);
        bytes.set_long_le(0x12098, 0x27BDFFD8);
        bytes.set_long_le(0x1209C, 0x3C02801F);
        bytes.set_long_le(0x120A0, 0x8C4211F0);
        bytes.set_long_le(0xFD34, 0x3C02801B);
        bytes.set_long_le(0xFD38, 0x8C42C6C8);
        bytes.set_long_le(0xFD3C, 0x27BDFFE0);
        bytes.save_as(planted);
    }

    void check_executable()
    {
        const auto dir = std::filesystem::temp_directory_path() / "alundra-softlock-entrance-test";
        std::filesystem::remove_all(dir);
        std::filesystem::create_directory(dir);
        const auto planted = dir / "softlock.exe";
        plant_retail_image(planted);

        const GameData game_data;
        RandomizerWorld world(game_data);
        PsxExeFile exe(planted);
        PatchSoftlockEntrances().alter_exe_file(exe, game_data, world);
        const auto saved = dir / "softlock.saved.exe";
        exe.save_as(saved);
        const uint32_t load = exe.get_long_le(0x18);

        uint32_t latch = 0;
        uint32_t hook = 0;
        uint32_t tick = 0;
        check_image(exe, load, latch, hook, tick);

        std::vector<Scene> scenes;
        add_lizard_scenes(scenes);
        add_other_entrances(scenes);
        add_latch_ticks(scenes);
        for(const Scene& scene : scenes)
            check_scene(exe, load, latch, hook, tick, scene);

        std::filesystem::remove_all(dir);
    }

    void expect_script_target(const BinaryFile& data, uint32_t opcode, uint32_t relative_at,
                              uint32_t target, const char* message)
    {
        check(script_target(data, opcode, relative_at) == target, message);
    }

    void check_magyscar_bytes(const BinaryFile& data)
    {
        check(data.get_byte(0x2122C20) == 0x02, "Magyscar cutscene entry skip was undone");
        check(data.get_byte(0x2122C38) == 0x02 && data.get_byte(0x2122C39) == 0x2F, "Magyscar cutscene skip was undone");
        check(data.get_byte(0x2122C67) == 0xFF, "Magyscar script end was overwritten");

        const uint8_t stub[] = {
            0x83, 0x23, 0x01,
            0x03, 0x13, 0x00,
            0x30, 0xFE, 0x80, 0x7C, 0x00,
            0x0D, 0x90, 0x00,
            0x39,
            0x11,
            0x05, 0xFE, 0x80,
            0x02, 0x6F, 0x00,
            0x53, 0x56, 0x00, 0x04, 0x39, 0x08, 0x00, 0x00,
            0xFF,
            0x06, 0xFE, 0x80,
            0x02, 0x60, 0x00,
            0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00
        };
        for(size_t index = 0; index < sizeof(stub); ++index)
            check(data.get_byte(0x2122C3B + static_cast<uint32_t>(index)) == stub[index], "Magyscar warning stub differs");
    }

    void check_magyscar_flow(const BinaryFile& data)
    {
        expect_script_target(data, 0x2122C3E, 1, 0x2122C51, "Bomb check does not reach the warp");
        check(data.get_byte(0x2122C51) == 0x53, "Bomb check lands on something other than ChangeMap");
        expect_script_target(data, 0x2122C41, 3, 0x2122CBD, "Repeat warning does not return to the wait");
        expect_script_target(data, 0x2122C4E, 1, 0x2122CBD, "Dialog path does not return to the wait");
        expect_script_target(data, 0x2122C5D, 1, 0x2122CBD, "Flag clear does not return to the wait");
        expect_script_target(data, 0x2122CC6, 1, 0x2122C5A, "Leaving the tile does not clear the warning");
        check(data.get_byte(0x2122C5A) == 0x06, "Area exit does not clear the flag");
        expect_script_target(data, 0x2122CD4, 1, 0x2122C3B, "Warp site does not enter the item check");
        check(data.get_byte(0x2122C3B) == 0x83, "Warp site does not land on the item check");
        check(data.get_byte(0x2122CC9) == 0x6E, "Magyscar entrance lost op_6E");
        check(data.get_byte(0x2122CCD) == 0x2F, "Magyscar entrance lost op_2F");
        expect_script_target(data, 0x2122CCA, 1, 0x2122CBD, "op_6E no longer returns to the wait");
        expect_script_target(data, 0x2122CD1, 1, 0x2122CBD, "op_2F no longer returns to the wait");
    }

    void check_magyscar_text(const BinaryFile& data, const std::string& fissure)
    {
        RoomStrings after(MAP_145, data);
        check(after.string(15) == fissure, "Magyscar fissure line changed");
        check(after.string(16) == MESSAGES[0], "Magyscar warning text differs");
    }

    void check_magyscar()
    {
        if(!std::filesystem::exists(DATAS_PATH))
        {
            std::cout << "DATAS.BIN missing; skipped the Magyscar script check" << std::endl;
            return;
        }

        const GameData game_data;
        RandomizerWorld world(game_data);
        BinaryFile data(DATAS_PATH);
        const std::string fissure = RoomStrings(MAP_145, data).string(15);
        PatchRemoveCutscenes().alter_datas_file(data, game_data, world);
        PatchSoftlockEntrances().alter_datas_file(data, game_data, world);

        check_magyscar_bytes(data);
        check_magyscar_flow(data);
        check_magyscar_text(data, fissure);
    }

    struct Collision
    {
        uint32_t grid;
        int width;
        int height;
    };

    Collision collision_of(const BinaryFile& data, uint16_t map)
    {
        const uint32_t room = data.get_long_le(0x28 + map * 4);
        const uint32_t block = room + data.get_long_le(room + 4);
        return {
            block + 4 + 256 * 6,
            data.get_byte(block),
            data.get_byte(block + 1)
        };
    }

    uint32_t tile_at(const Collision& map, int x, int y)
    {
        return map.grid + static_cast<uint32_t>(x + y * map.width) * 8u;
    }

    std::vector<uint8_t> copy_tiles(const BinaryFile& data, const Collision& map)
    {
        std::vector<uint8_t> tiles(static_cast<size_t>(map.width) * static_cast<size_t>(map.height) * 8u);
        for(size_t index = 0; index < tiles.size(); ++index)
            tiles[index] = data.get_byte(map.grid + static_cast<uint32_t>(index));
        return tiles;
    }

    // Map 90's pool becomes shallow. Map 88's chest water and Coastal Cave stay deep.
    void check_pit_water()
    {
        if(!std::filesystem::exists(DATAS_PATH))
        {
            std::cout << "DATAS.BIN missing; skipped the Magyscar pit check" << std::endl;
            return;
        }

        const GameData game_data;
        RandomizerWorld world(game_data);
        BinaryFile data(DATAS_PATH);
        const Collision pit = collision_of(data, MAP_MAGYSCAR_90);
        const Collision chest_water = collision_of(data, MAP_MAGYSCAR_88);
        const Collision coastal = collision_of(data, 70);
        const std::vector<uint8_t> pit_before = copy_tiles(data, pit);
        const std::vector<uint8_t> chest_before = copy_tiles(data, chest_water);
        const std::vector<uint8_t> coastal_before = copy_tiles(data, coastal);

        PatchMagyscarPit().alter_datas_file(data, game_data, world);

        check(copy_tiles(data, chest_water) == chest_before, "Magyscar chest-room water changed");
        check(copy_tiles(data, coastal) == coastal_before, "Coastal Cave water changed");

        int shallow = 0;
        int deep = 0;
        for(int y = 0; y < pit.height; ++y)
        {
            for(int x = 0; x < pit.width; ++x)
            {
                const size_t index = static_cast<size_t>(x + y * pit.width) * 8u;
                const uint32_t at = tile_at(pit, x, y);
                const bool was_deep = (pit_before[index + 1] & 0x0E) == 0x08;
                for(int byte = 0; byte < 8; ++byte)
                {
                    if(byte == 1 && was_deep)
                        continue;
                    check(data.get_byte(at + static_cast<uint32_t>(byte)) == pit_before[index + static_cast<size_t>(byte)],
                          "Magyscar pit changed a byte other than the water ground");
                }
                const uint8_t ground = data.get_byte(at + 1);
                if((ground & 0x0E) == 0x08)
                    ++deep;
                if(!was_deep)
                    continue;

                const bool inside = x >= 18 && x <= 26 && y >= 32 && y <= 41;
                check(inside, "A deep tile outside the pit was rewritten");
                const uint8_t expected = pit_before[index + 1] == 0x08 ? 0x02 : 0x12;
                check(pit_before[index + 1] == 0x08 || pit_before[index + 1] == 0x18,
                      "Pit deep water was not ground 8 or 24");
                check(ground == expected, "Pit water did not become the shallow ground byte");
                ++shallow;
            }
        }
        check(shallow == 73, "Pit did not convert 73 deep tiles");
        check(deep == 0, "Map 90 still has deep water");
        check(data.get_byte(tile_at(pit, 25, 38) + 1) == 16, "Arrival pier was rewritten");
        check(data.get_byte(tile_at(pit, 18, 35) + 1) == 144, "Exit pad was rewritten");
    }

    uint32_t read_le(const std::vector<uint8_t>& bytes, uint32_t address)
    {
        return static_cast<uint32_t>(bytes[address])
            | (static_cast<uint32_t>(bytes[address + 1]) << 8)
            | (static_cast<uint32_t>(bytes[address + 2]) << 16)
            | (static_cast<uint32_t>(bytes[address + 3]) << 24);
    }

    // The pocket escape adds one sign and a dialog that asks whether to
    // return to Inoa. The line ends with the retail "\999\Y" page flag. Yes
    // is a ChangeMap. No returns control in the yard. The answer is handled
    // in the same resumed pass as the menu, so there is no WaitDialog between
    // them. No tile, portal, or map-load script changes. The tilesheet stays
    // retail. Item bytes, map 4, and every unmoved pointer stay as they were.
    void check_a3_warp()
    {
        constexpr uint32_t ROOM = 0x15A800;
        constexpr uint32_t MAP_END = 0x19C000;
        constexpr uint32_t SI = 0x185F70;
        constexpr uint32_t ENTITY_END = 0x1867AC;
        constexpr uint32_t EVENTS = 0x1867D4;
        constexpr uint32_t SCRIPT = 0x18AA18;
        constexpr uint32_t SHEET = 0x18AA34;
        constexpr uint32_t STRINGS = ROOM + 0x40E9C + 48;
        constexpr uint32_t BODY_SHIFT = 20;
        constexpr uint32_t TAIL_SHIFT = 48;
        constexpr uint32_t PORTAL = 0x15ACCC;

        if(!std::filesystem::exists(DATAS_PATH))
        {
            std::cout << "DATAS.BIN missing; skipped the A3 escape warp check" << std::endl;
            return;
        }

        const GameData game_data;
        RandomizerWorld world(game_data);
        BinaryFile data(DATAS_PATH);
        const std::vector<uint8_t> before(data.begin(), data.end());
        const Json strings_before = RoomStrings(MAP_OVERWORLD_A3, data).to_json();
        const Collision map = collision_of(data, MAP_OVERWORLD_A3);
        const uint32_t old_floor = tile_at(map, 11, 41);
        const uint32_t retail_crystal = tile_at(map, 26, 49);
        uint32_t yard[5][5];
        for(int dy = -2; dy <= 2; ++dy)
            for(int dx = -2; dx <= 2; ++dx)
                yard[dy + 2][dx + 2] = tile_at(map, 18 + dx, 23 + dy);
        const int dock_x[] = { 24, 25, 24, 25 };
        const int dock_y[] = { 19, 19, 20, 20 };
        uint32_t dock_tiles[4];
        for(int piece = 0; piece < 4; ++piece)
            dock_tiles[piece] = tile_at(map, dock_x[piece], dock_y[piece]);
        constexpr uint32_t MEGALITH_SCRIPT = 0x1864A0;

        std::vector<uint32_t> sprite_offsets;
        std::vector<bool> moved(before.size(), false);
        auto allow = [&](uint32_t address, uint32_t size)
        {
            for(uint32_t index = 0; index < size; ++index)
                moved[address + index] = true;
        };
        allow(ROOM + 16, 12);
        allow(SI + 4, 8);
        allow(SI + 0x52E, 2);
        for(uint32_t index = 0; index < 257; ++index)
        {
            const uint32_t offset = read_le(before, SI + 0x30 + index * 4);
            if(offset == 0 || offset == 0xFFFFFFFFu)
                continue;
            sprite_offsets.push_back(offset);
            allow(SI + 0x30 + index * 4, 4);
        }

        PatchA3BehindMermanWarp().alter_datas_file(data, game_data, world);

        check(data.size() == before.size(), "A3 escape warp changed the file size");
        if(std::memcmp(data.buffer_pointer() + MAP_END, before.data() + MAP_END, data.size() - MAP_END) != 0)
        {
            for(uint32_t address = MAP_END; address < data.size(); ++address)
            {
                if(data.get_byte(address) != before[address])
                    check(false, "A3 escape warp changed a byte after map 3 at " + hex(address));
            }
            check(false, "A3 escape warp changed bytes after map 3");
        }
        for(uint32_t address = 0; address < ENTITY_END; ++address)
        {
            if(moved[address])
                continue;
            check(data.get_byte(address) == before[address],
                  "A3 escape warp changed an unexpected byte at " + hex(address));
        }

        static constexpr uint8_t SIGN[] = {
            0x00, 0x00, 0x33, 0x3B, 0x01, 0x40, 0xFE, 36, 36, 6,
            0x00, 0x00, 0x00, 0x00, 0x00, 0x81, 0x00, 0x00, 0x00, 0x00
        };
        static constexpr uint8_t SCRIPT_BYTES[] = {
            0x0D, 0x84, 0x01,
            0x50, 0x04,
            0x36, 0xE7, 0x83,
            0x06, 0xE7, 0x83,
            0x44,
            0x51,
            0x11,
            0x04, 0x0B, 0x00,
            0x53, 0xF1, 0x00, 20, 20, 10, 0x06, 0x4C,
            0xFF
        };
        static constexpr uint8_t SENTINEL[] = {
            0x00, 0x00, 0xFF, 0xFF, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00
        };
        for(size_t index = 0; index < sizeof(SIGN); ++index)
            check(data.get_byte(ENTITY_END + static_cast<uint32_t>(index)) == SIGN[index],
                  "The sign entity is wrong");
        for(size_t index = 0; index < 4; ++index)
            check(data.get_byte(ENTITY_END + 20 + static_cast<uint32_t>(index)) == 0,
                  "The entity list no longer ends");
        for(size_t index = 0; index < 12; ++index)
            check(data.get_byte(ENTITY_END + 24 + static_cast<uint32_t>(index)) == before[ENTITY_END + 4 + index],
                  "The retail megalith effect moved");
        for(size_t index = 0; index < 4; ++index)
            check(data.get_byte(ENTITY_END + 36 + static_cast<uint32_t>(index)) == 0,
                  "The effect list no longer ends");
        for(size_t index = 0; index < sizeof(SCRIPT_BYTES); ++index)
            check(data.get_byte(SCRIPT + static_cast<uint32_t>(index)) == SCRIPT_BYTES[index],
                  "The sign script is wrong");
        for(uint32_t address = SCRIPT + static_cast<uint32_t>(sizeof(SCRIPT_BYTES)); address < SHEET; ++address)
            check(data.get_byte(address) == 0, "The alignment pad after the sign script is not empty");
        check((0x30204 + TAIL_SHIFT) % 4 == 0, "Sprite sheet offset is not 4-byte aligned");
        check((0x38408 + TAIL_SHIFT) % 4 == 0, "Scroll offset is not 4-byte aligned");
        check((0x40E9C + TAIL_SHIFT) % 4 == 0, "String offset is not 4-byte aligned");
        for(size_t index = 0; index < sizeof(SENTINEL); ++index)
            check(data.get_byte(PORTAL + static_cast<uint32_t>(index)) == SENTINEL[index],
                  "A portal was written into the empty slot");

        check(sprite_offsets.size() == 3, "A3 escape warp saw an unexpected sprite table");
        for(uint32_t index = 0; index < 257; ++index)
        {
            const uint32_t offset = read_le(before, SI + 0x30 + index * 4);
            if(offset == 0 || offset == 0xFFFFFFFFu)
                continue;
            check(data.get_long_le(SI + 0x30 + index * 4) == offset + BODY_SHIFT,
                  "A sprite table entry did not follow the inserted records");
        }
        for(uint32_t offset : sprite_offsets)
        {
            for(uint32_t word = 0; word < 4; ++word)
            {
                const uint32_t at = SI + offset + BODY_SHIFT + word * 4;
                check(read_le(data, at) == read_le(before, SI + offset + word * 4) + BODY_SHIFT,
                      "A sprite pointer did not follow the inserted records");
                allow(at, 4);
            }
        }
        for(uint32_t address = EVENTS; address < SCRIPT; ++address)
        {
            if(moved[address])
                continue;
            check(data.get_byte(address) == before[address - BODY_SHIFT],
                  "A3 escape warp changed a shifted byte at " + hex(address));
        }
        for(uint32_t address = SHEET; address < STRINGS; ++address)
        {
            check(data.get_byte(address) == before[address - TAIL_SHIFT],
                  "A3 escape warp changed a tail byte at " + hex(address));
        }

        check(data.get_byte(MEGALITH_SCRIPT) == before[MEGALITH_SCRIPT],
              "The megalith map script changed");
        check(data.get_byte(old_floor) == before[old_floor], "The plain floor tile changed its walk byte");
        check(data.get_word_le(old_floor + 4) == 0x90AB, "The plain floor tile is no longer plain floor");
        for(int index = 0; index < 8; ++index)
            check(data.get_byte(retail_crystal + static_cast<uint32_t>(index))
                    == before[retail_crystal + static_cast<uint32_t>(index)],
                  "The retail megalith crystal was rewritten");
        for(int dy = -2; dy <= 2; ++dy)
        {
            for(int dx = -2; dx <= 2; ++dx)
            {
                const uint32_t tile = yard[dy + 2][dx + 2];
                for(int index = 0; index < 8; ++index)
                    check(data.get_byte(tile + static_cast<uint32_t>(index))
                            == before[tile + static_cast<uint32_t>(index)],
                          "A yard tile was rewritten");
            }
        }
        static constexpr uint16_t DOCK_IDS[] = { 0x90AC, 0x9131, 0x6048, 0x6049 };
        for(int piece = 0; piece < 4; ++piece)
        {
            check(data.get_byte(dock_tiles[piece]) == before[dock_tiles[piece]],
                  "The dock approach is no longer open");
            check(data.get_word_le(dock_tiles[piece] + 4) == DOCK_IDS[piece],
                  "The dock approach no longer uses its grass graphic");
        }
        check(data.get_long_le(SI + 4) == 0x854, "Effects no longer follow the new entity");
        check(data.get_long_le(SI + 8) == 0x864, "Map events no longer follow the new entity");
        check(data.get_word_le(SI + 0x52E) == 0x45AC, "The sign script was not linked");
        check(data.get_long_le(ROOM + 16) == 0x30204 + TAIL_SHIFT, "Sprite sheet offset was not moved");
        check(data.get_long_le(ROOM + 20) == 0x38408 + TAIL_SHIFT, "Scroll offset was not moved");
        check(data.get_long_le(ROOM + 24) == 0x40E9C + TAIL_SHIFT, "String offset was not moved");

        const Json strings_after = RoomStrings(MAP_OVERWORLD_A3, data).to_json();
        check(strings_after.size() == strings_before.size(), "Map 3 lost a string");
        for(size_t index = 0; index < strings_before.size(); ++index)
        {
            if(index == 4)
                check(strings_after[index] == "\\B\\HReleaser, do you wish to return to\\N\\HInoa?\\999\\Y",
                      "The sign does not ask about returning to Inoa");
            else
                check(strings_after[index] == strings_before[index], "An unrelated map 3 string changed");
        }

        static constexpr uint32_t ITEMS[] = {
            0x186642, 0x1866CE, 0x1866E2, 0x18670A, 0x186732, 0x186782, 0x186796, 0x1867AA
        };
        for(uint32_t address : ITEMS)
        {
            const uint16_t expected = static_cast<uint16_t>(before[address]
                | (static_cast<uint16_t>(before[address + 1]) << 8));
            check(data.get_word_le(address) == expected,
                  "An item source moved at " + hex(address));
        }
    }

    // The planted image in check_executable does not contain this jal. This
    // loads the retail executable in memory and checks the one replaced call.
    void check_a3_sign_resume()
    {
        constexpr const char* EXE_PATH = "/home/lunesar/aicode/alundra-dump/ALUN_CD.EXE";
        constexpr uint32_t CALL = 0xEC6C;
        constexpr uint32_t RETAIL_JAL = 0x0C00F416;
        if(!std::filesystem::exists(EXE_PATH))
        {
            std::cout << "ALUN_CD.EXE missing; skipped the A3 sign resume check" << std::endl;
            return;
        }

        const GameData game_data;
        RandomizerWorld world(game_data);
        PsxExeFile exe(EXE_PATH);
        check(exe.get_long_le(CALL) == RETAIL_JAL, "The map-script call is not the retail jal");
        PatchYesNoResume().alter_exe_file(exe, game_data, world);
        const uint32_t word = exe.get_long_le(CALL);
        check((word >> 26) == 3, "The map-script call was not replaced with a jal");
        const uint32_t target = 0x80000000u | ((word & 0x03FFFFFFu) << 2);
        check((target & 3u) == 0, "The sign resume hook is not word-aligned");
        check(target < LOAD_ADDRESS, "The sign resume hook was not injected below the retail code");
        check(target >= 0x80018000u, "The sign resume hook landed outside the inject area");
    }
}

int main()
{
    try
    {
        check_executable();
        check_magyscar();
        check_pit_water();
        check_a3_warp();
        check_a3_sign_resume();
    }
    catch(const std::exception& error)
    {
        std::cerr << error.what() << std::endl;
        return 1;
    }

    std::cout << "Softlock entrance tests passed" << std::endl;
    return 0;
}
