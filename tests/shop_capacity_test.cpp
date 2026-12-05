#include <cstdint>
#include <filesystem>
#include <iostream>
#include <map>
#include <stdexcept>
#include <string>
#include <vector>

#include "../src/constants/item_codes.hpp"
#include "../src/game/game_data.hpp"
#include "../src/model/randomizer_world.hpp"
#include "../src/patches/patch_progressive_items.hpp"
#include "../src/tools/psx_exe_file.hpp"

namespace
{
    constexpr uint32_t EXE_SIZE = 0xB0000;
    constexpr uint32_t HEADER_SIZE = 0x800;
    constexpr uint32_t LOAD_ADDRESS = 0x80020000;

    constexpr uint32_t GREW_ENTRY = 0x14DDC;
    constexpr uint32_t GREW_COMPARE = 0x14DFC;
    constexpr uint32_t RESOLVER_SITE = 0x303F4;
    constexpr uint32_t GREW_VA = 0x800345DC;
    constexpr uint32_t RESOLVER_VA = 0x8004FBF4;
    constexpr uint32_t GET_QUANTITY = 0x8004FAC4;
    constexpr uint32_t TRY_INCREASE = 0x8004FBE4;
    constexpr uint32_t RETAIL_COMPARE = 0x0202102A; // slt v0, s0, v0
    constexpr uint32_t RETURN_SENTINEL = 0xDEAD0000;
    constexpr uint32_t STACK = 0x80100000;

    constexpr uint32_t RETAIL_GREW[] = {
        0x27BDFFE8, 0xAFB00010, 0xAFBF0014, 0x0C013EB1,
        0x00808021, 0x02002021, 0x0C013EF9, 0x00408021,
        0x0202102A, 0x8FBF0014, 0x8FB00010, 0x27BD0018,
        0x03E00008, 0x00000000
    };

    struct Call
    {
        const char* kind;
        uint32_t item;
    };

    struct Scene
    {
        const char* name;
        uint32_t item;
        uint32_t resolved;
        uint32_t old_quantity;
        uint32_t added_quantity;
        uint32_t expect;
    };

    void check(bool condition, const std::string& message)
    {
        if(!condition)
            throw std::runtime_error(message);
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

    struct Machine
    {
        const BinaryFile& exe;
        uint32_t load;
        uint32_t resolver;
        const Scene& scene;
        uint32_t reg[32] {};
        std::map<uint32_t, uint32_t> memory;
        std::vector<Call> calls;

        uint32_t fetch(uint32_t pc) const
        {
            return word_at(exe, pc, load);
        }

        void store(uint32_t address, uint32_t value)
        {
            check((address & 3u) == 0, std::string(scene.name) + " stored an unaligned word");
            memory[address] = value;
        }

        uint32_t load_word(uint32_t address) const
        {
            check((address & 3u) == 0, std::string(scene.name) + " loaded an unaligned word");
            const auto found = memory.find(address);
            check(found != memory.end(), std::string(scene.name) + " loaded a word that was not stored");
            return found->second;
        }

        void stub(uint32_t target)
        {
            if(target == resolver)
            {
                calls.push_back({ "resolve", reg[4] });
                check(reg[4] == scene.item, std::string(scene.name) + " resolved a different id");
                reg[4] = scene.resolved;
                reg[5] = scene.resolved;
                return;
            }
            if(target == GET_QUANTITY)
            {
                calls.push_back({ "quantity", reg[4] });
                check(reg[4] == scene.resolved, std::string(scene.name) + " read the original stack");
                reg[2] = scene.old_quantity;
                return;
            }
            if(target == TRY_INCREASE)
            {
                calls.push_back({ "increase", reg[4] });
                check(reg[4] == scene.item, std::string(scene.name) + " incremented the resolved id");
                reg[2] = scene.added_quantity;
                return;
            }
            throw std::runtime_error(std::string(scene.name) + " called an unknown address");
        }

        void execute(uint32_t instr, uint32_t pc)
        {
            const uint32_t op = instr >> 26;
            const uint32_t rs = (instr >> 21) & 31u;
            const uint32_t rt = (instr >> 16) & 31u;
            const uint32_t rd = (instr >> 11) & 31u;
            const uint32_t fn = instr & 63u;
            const int32_t simm = static_cast<int16_t>(instr & 0xFFFFu);

            if(instr == 0)
                return;
            if(op == 0 && fn == 0x21)
            {
                reg[rd] = reg[rs] + reg[rt];
                return;
            }
            if(op == 0 && fn == 0x2A)
            {
                const int32_t left = static_cast<int32_t>(reg[rs]);
                const int32_t right = static_cast<int32_t>(reg[rt]);
                reg[rd] = left < right ? 1u : 0u;
                return;
            }
            if(op == 9)
            {
                reg[rt] = reg[rs] + static_cast<uint32_t>(simm);
                return;
            }
            if(op == 0x2B)
            {
                store(reg[rs] + static_cast<uint32_t>(simm), reg[rt]);
                return;
            }
            if(op == 0x23)
            {
                reg[rt] = load_word(reg[rs] + static_cast<uint32_t>(simm));
                return;
            }
            throw std::runtime_error(std::string(scene.name) + " hit an unexpected instruction at "
                                      + std::to_string(pc));
        }

        uint32_t run()
        {
            reg[4] = scene.item;
            reg[16] = 0x11111111;
            reg[17] = 0x22222222;
            reg[18] = 0x33333333;
            reg[29] = STACK;
            reg[31] = RETURN_SENTINEL;
            uint32_t pc = GREW_VA;

            for(int step = 0; step < 80; ++step)
            {
                if(pc == RETURN_SENTINEL)
                {
                    check(calls.size() == 3, std::string(scene.name) + " did not resolve, read, and increase");
                    check(std::string(calls[0].kind) == "resolve", std::string(scene.name) + " did not resolve first");
                    check(std::string(calls[1].kind) == "quantity", std::string(scene.name) + " did not read the resolved stack");
                    check(std::string(calls[2].kind) == "increase", std::string(scene.name) + " did not increase the original id");
                    check(reg[16] == 0x11111111 && reg[17] == 0x22222222 && reg[18] == 0x33333333,
                          std::string(scene.name) + " clobbered a saved register");
                    check(reg[29] == STACK, std::string(scene.name) + " did not restore the stack");
                    return reg[2];
                }

                const uint32_t instr = fetch(pc);
                const uint32_t op = instr >> 26;
                const uint32_t fn = instr & 63u;
                if(op == 2 || op == 3 || (op == 0 && fn == 8))
                {
                    const uint32_t delay = fetch(pc + 4);
                    check(delay == 0, std::string(scene.name) + " put work in a branch delay");
                    if(op == 0)
                    {
                        pc = reg[(instr >> 21) & 31u];
                        continue;
                    }
                    const uint32_t target = jump_target(instr, pc);
                    if(op == 3)
                    {
                        reg[31] = pc + 8;
                        stub(target);
                    }
                    pc = (op == 3) ? pc + 8 : target;
                    continue;
                }

                execute(instr, pc);
                pc += 4;
            }

            throw std::runtime_error(std::string(scene.name) + " did not return");
        }
    };
}

int main()
{
    try
    {
        const auto dir = std::filesystem::temp_directory_path() / "alundra-shop-capacity-test";
        std::filesystem::remove_all(dir);
        std::filesystem::create_directory(dir);
        const auto planted = dir / "grew.exe";

        BinaryFile bytes(std::vector<uint8_t>(EXE_SIZE, 0));
        bytes.set_long_le(0x18, LOAD_ADDRESS);
        for(size_t index = 0; index < sizeof(RETAIL_GREW) / sizeof(RETAIL_GREW[0]); ++index)
            bytes.set_long_le(GREW_ENTRY + static_cast<uint32_t>(index * 4), RETAIL_GREW[index]);
        bytes.save_as(planted);

        const GameData game_data;
        RandomizerWorld world(game_data);
        PsxExeFile exe(planted);
        PatchProgressiveItems(true).alter_exe_file(exe, game_data, world);

        check(exe.get_long_le(GREW_COMPARE) == RETAIL_COMPARE, "Retail growth compare was overwritten");
        check((exe.get_long_le(GREW_ENTRY) >> 26) == 2, "Growth helper entry was not replaced");
        check(exe.get_long_le(GREW_ENTRY + 4) == 0, "Growth helper jump has a delay slot instruction");
        const uint32_t resolver = jump_target(exe.get_long_le(RESOLVER_SITE), RESOLVER_VA);
        const uint32_t grew = jump_target(exe.get_long_le(GREW_ENTRY), GREW_VA);
        check(grew != GREW_VA + 8, "Growth helper falls into the retail body");

        const auto saved_path = dir / "grew.saved.exe";
        exe.save_as(saved_path);
        const uint32_t load = exe.get_long_le(0x18);
        check(jump_target(word_at(exe, RESOLVER_VA, load), RESOLVER_VA) == resolver,
              "TryIncrease no longer calls the progressive resolver");
        check(jump_target(word_at(exe, GREW_VA, load), GREW_VA) == grew,
              "Saved growth helper jumps somewhere else");
        check(word_at(exe, grew, load) == 0x27BDFFE0, "Growth helper does not open a stack frame");

        const Scene scenes[] = {
            { "full herbs", ITEM_HERBS, ITEM_HERBS, 9, 9, 0 },
            { "room for herbs", ITEM_HERBS, ITEM_HERBS, 8, 9, 1 },
            { "leather upgrades", ITEM_LEATHER_ARMOR, 0x14, 0, 1, 1 },
            { "next armor already owned", ITEM_LEATHER_ARMOR, 0x14, 1, 1, 0 },
            { "empty remote stack", ITEM_REMOTE, ITEM_REMOTE, 0, 0, 0 },
        };
        for(const Scene& scene : scenes)
        {
            Machine machine{ exe, load, resolver, scene };
            const uint32_t result = machine.run();
            check(result == scene.expect, std::string(scene.name) + " returned the wrong growth flag");
        }

        std::filesystem::remove_all(dir);
    }
    catch(const std::exception& error)
    {
        std::cerr << error.what() << std::endl;
        return 1;
    }

    std::cout << "Shop capacity tests passed" << std::endl;
    return 0;
}
