#include <cstdint>
#include <cstring>
#include <filesystem>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

#include "../src/constants/flags.hpp"
#include "../src/constants/map_codes.hpp"
#include "../src/game/game_data.hpp"
#include "../src/game/room_strings.hpp"
#include "../src/model/randomizer_world.hpp"
#include "../src/patches/patch_yes_no_resume.hpp"
#include "../src/patches/patch_dreams.hpp"
#include "../src/patches/patch_remove_useless_cephas.hpp"
#include "../src/tools/exception.hpp"
#include "../src/tools/json.hpp"
#include "../src/tools/psx_exe_file.hpp"

namespace
{
    constexpr const char* DATAS_PATH = "/home/lunesar/aicode/alundra-dump/DATA/DATAS.BIN";
    constexpr const char* EXE_PATH = "/home/lunesar/aicode/alundra-dump/ALUN_CD.EXE";

    constexpr uint32_t INOA = 0x3689000;
    constexpr uint32_t INOA_END = 0x36D1800;
    constexpr uint32_t INOA_SI = 0x36AD2B8;
    constexpr uint32_t F_INSERT = 0x36AD8AC;
    constexpr uint32_t ENTITY_END = 0x36ADCF4;
    constexpr uint32_t SHEET = 0x36B39C0;
    constexpr uint32_t STRINGS = INOA + 0x47A98;
    constexpr uint32_t F_SHIFT = 16;
    constexpr uint32_t MID_SHIFT = 156;
    constexpr uint32_t TAIL_SHIFT = 440;
    constexpr uint32_t SCRIPT = SHEET + MID_SHIFT;
    constexpr uint32_t CODES = INOA_SI + 0x5C4;

    constexpr uint32_t C2 = 0x339000;
    constexpr uint32_t C2_END = 0x390800;
    constexpr uint32_t C2_SI = 0x364228;
    constexpr uint32_t C2_INSERT = 0x366D40;
    constexpr uint32_t C2_SHEET = C2 + 0x3EC3C;
    constexpr uint32_t C2_STRINGS = C2 + 0x550D0;
    constexpr uint32_t C2_SHIFT = 28;
    constexpr uint32_t OLEN_ENTITY = 0x366D28;
    constexpr uint32_t OLEN_OLD_SCRIPT = 0x366414;
    constexpr uint32_t OLEN_SLOT = 0x364A8C;
    constexpr uint32_t OLEN_TIMER = 0x4F9F215;
    constexpr uint32_t OLEN_EXIT = 0x4F9F21F;
    constexpr uint32_t OLEN_EXIT_BYTES = 31;
    // Offsets into the event code of map 363, the engine room.
    constexpr uint32_t ZANE_SPAWN = 0x044;
    constexpr uint32_t ZANE_TALK = 0x0BD;
    constexpr uint32_t ZANE_HINT = 0x14F;
    constexpr uint32_t OLEN_GATE = 0x1B8;
    constexpr uint32_t OLEN_GATE_OPEN = 0x1CD;
    constexpr uint32_t OLEN_ENGINE = 0x200;
    constexpr uint32_t OLEN_ENGINE_ON = 0x208;
    constexpr uint32_t WENDELL_GATE = 0xB00324;
    constexpr uint32_t WENDELL_GATE_BYTES = 11;
    constexpr uint32_t WENDELL_FIGHT = 0xB0032F;
    constexpr uint32_t WENDELL_EXIT = 0xB003CB;
    constexpr uint32_t WENDELL_EXIT_BYTES = 84;
    constexpr uint32_t WENDELL_END = WENDELL_EXIT + WENDELL_EXIT_BYTES;
    constexpr uint32_t WENDELL_ACTOR = 0xB0075C;
    constexpr uint32_t WENDELL_AFTER_SCENE = 0xB007A4;
    constexpr uint32_t WENDELL_SCENE = 0xB00130;
    constexpr uint32_t BONAIRE_GATE = 0xB91164;
    constexpr uint32_t BONAIRE_GATE_BYTES = 5;
    constexpr uint32_t BONAIRE_FANFARE = 0xB911C8;
    constexpr uint32_t BONAIRE_AFTER_FANFARE = 0xB911CC;
    constexpr uint32_t BONAIRE_EXIT = 0xB911D7;
    constexpr uint32_t BONAIRE_EXIT_BYTES = 15;
    constexpr uint32_t BONAIRE_CAVE_SCENE = 0xA8C2BD;
    constexpr uint32_t BONAIRE_BRIDGE_SCENE = 0xA4B7BB;
    constexpr uint32_t GILES_SPAWN = 0x1994630;
    constexpr uint32_t GILES_SPAWN_BYTES = 15;
    constexpr uint32_t GILES_EXIT = 0x199464C;
    constexpr uint32_t GILES_EXIT_BYTES = 15;
    constexpr uint32_t GILES_BOSS_GATE = 0x61B2544;
    constexpr uint32_t GILES_BOSS_LOAD = 0x61B2547;
    constexpr uint32_t GILES_BOSS_EXIT = 0x61B2595;
    constexpr uint32_t GILES_BOSS_EXIT_BYTES = 23;
    constexpr uint32_t GILES_BOSS_CAVE = 13;
    constexpr uint32_t NESTUS_GATE = 0x1A0014C;
    constexpr uint32_t NESTUS_GATE_BYTES = 3;
    constexpr uint32_t NESTUS_MUSIC = 0x1A0014F;
    constexpr uint32_t NESTUS_EXIT = 0x1A00163;
    constexpr uint32_t NESTUS_EXIT_BYTES = 56;
    constexpr uint32_t KLINE_LOSE = 0x1CA9803;
    constexpr uint32_t KLINE_GATE = 0x1CA9804;
    constexpr uint32_t KLINE_GATE_BYTES = 8;
    constexpr uint32_t KLINE_MUSIC = 0x1CA980C;
    constexpr uint32_t KLINE_EXIT = 0x1CA985D;
    constexpr uint32_t KLINE_EXIT_BYTES = 18;
    constexpr uint32_t ELENE_TAILS[] = { 0x5E169A5, 0x5E5FF25, 0x5EA9A69, 0x5EF303B };
    constexpr uint32_t ELENE_TAIL_BYTES = 15;
    constexpr uint32_t MEIA_HUB_PORTALS = 0x5F57C48;
    constexpr uint32_t MEIA_EXIT = 0x5F57CA8;
    constexpr uint32_t MEIA_PORTAL_BYTES = 12;
    constexpr uint32_t MEIA_EXIT_DOOR = 0x5F7DD70;
    constexpr uint32_t MEIA_OPENING = 0x5F7DE9C;
    constexpr uint32_t MEIA_OPENING_SPAWN = 0x5F7DEA6;
    constexpr uint32_t MEIA_CLEARED = 0x5F7E503;
    // In file order: puzzles 4, 1, 3, 2, 5, 6.
    constexpr uint32_t MEIA_FLASHBACKS[] = { 0x5FB99B5, 0x5FB99E1, 0x5FB9A0F, 0x5FB9A3D, 0x5FF7425, 0x5FF7459 };
    constexpr uint32_t MEIA_FLASHBACK_BYTES = 18;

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

    uint32_t read_le(const std::vector<uint8_t>& bytes, uint32_t address)
    {
        return static_cast<uint32_t>(bytes[address])
            | (static_cast<uint32_t>(bytes[address + 1]) << 8)
            | (static_cast<uint32_t>(bytes[address + 2]) << 16)
            | (static_cast<uint32_t>(bytes[address + 3]) << 24);
    }

    uint16_t read_le16(const std::vector<uint8_t>& bytes, uint32_t address)
    {
        return static_cast<uint16_t>(bytes[address]
            | (static_cast<uint16_t>(bytes[address + 1]) << 8));
    }

    struct EditedSpan
    {
        uint32_t begin;
        uint32_t end;
    };

    void check_outside_the_two_maps(const BinaryFile& data, const std::vector<uint8_t>& before)
    {
        check(data.size() == before.size(), "Dreams changed the file size");
        auto same = [&](uint32_t begin, uint32_t end, const char* label)
        {
            if(begin == end)
                return;
            if(std::memcmp(data.buffer_pointer() + begin, before.data() + begin, end - begin) != 0)
            {
                for(uint32_t address = begin; address < end; ++address)
                {
                    if(data.get_byte(address) != before[address])
                        check(false, std::string(label) + " changed at " + hex(address));
                }
            }
        };
        // In-place dream exits, in file order. The bytes between two spans
        // stay vanilla, which is what keeps each boss fight intact.
        const EditedSpan edited[] = {
            { WENDELL_GATE, WENDELL_GATE + WENDELL_GATE_BYTES },
            { WENDELL_EXIT, WENDELL_EXIT + WENDELL_EXIT_BYTES },
            { WENDELL_ACTOR, WENDELL_ACTOR + 3 },
            { BONAIRE_GATE, BONAIRE_GATE + BONAIRE_GATE_BYTES },
            { BONAIRE_AFTER_FANFARE, BONAIRE_AFTER_FANFARE + 3 },
            { BONAIRE_EXIT, BONAIRE_EXIT + BONAIRE_EXIT_BYTES },
            { GILES_SPAWN, GILES_SPAWN + GILES_SPAWN_BYTES },
            { GILES_EXIT, GILES_EXIT + GILES_EXIT_BYTES },
            { NESTUS_GATE, NESTUS_GATE + NESTUS_GATE_BYTES },
            { NESTUS_EXIT, NESTUS_EXIT + NESTUS_EXIT_BYTES },
            { KLINE_GATE, KLINE_GATE + KLINE_GATE_BYTES },
            { KLINE_EXIT, KLINE_EXIT + KLINE_EXIT_BYTES },
            { OLEN_EXIT, OLEN_EXIT + OLEN_EXIT_BYTES },
            { ELENE_TAILS[0], ELENE_TAILS[0] + ELENE_TAIL_BYTES },
            { ELENE_TAILS[1], ELENE_TAILS[1] + ELENE_TAIL_BYTES },
            { ELENE_TAILS[2], ELENE_TAILS[2] + ELENE_TAIL_BYTES },
            { ELENE_TAILS[3], ELENE_TAILS[3] + ELENE_TAIL_BYTES },
            { MEIA_EXIT, MEIA_EXIT + 2 * MEIA_PORTAL_BYTES },
            { MEIA_OPENING_SPAWN, MEIA_OPENING_SPAWN + 2 },
            { MEIA_FLASHBACKS[0] + 6, MEIA_FLASHBACKS[0] + MEIA_FLASHBACK_BYTES },
            { MEIA_FLASHBACKS[1] + 6, MEIA_FLASHBACKS[1] + MEIA_FLASHBACK_BYTES },
            { MEIA_FLASHBACKS[2] + 6, MEIA_FLASHBACKS[2] + MEIA_FLASHBACK_BYTES },
            { MEIA_FLASHBACKS[3] + 6, MEIA_FLASHBACKS[3] + MEIA_FLASHBACK_BYTES },
            { MEIA_FLASHBACKS[4] + 6, MEIA_FLASHBACKS[4] + MEIA_FLASHBACK_BYTES },
            { MEIA_FLASHBACKS[5] + 6, MEIA_FLASHBACKS[5] + MEIA_FLASHBACK_BYTES },
            { GILES_BOSS_GATE, GILES_BOSS_GATE + 3 },
            { GILES_BOSS_EXIT, GILES_BOSS_EXIT + GILES_BOSS_EXIT_BYTES },
        };
        for(size_t index = 1; index < sizeof(edited) / sizeof(edited[0]); ++index)
            check(edited[index - 1].end <= edited[index].begin, "Dream exit windows are out of order");

        same(0, C2, "Bytes before Overworld C2");
        uint32_t cursor = C2_END;
        for(const EditedSpan& span : edited)
        {
            if(span.begin >= INOA)
                break;
            same(cursor, span.begin, "Bytes between dream exits");
            cursor = span.end;
        }
        same(cursor, INOA, "Bytes between the last early dream exit and Inoa");

        cursor = INOA_END;
        for(const EditedSpan& span : edited)
        {
            if(span.end <= INOA_END)
                continue;
            same(cursor, span.begin, "Bytes between dream exits");
            cursor = span.end;
        }
        same(cursor, static_cast<uint32_t>(data.size()), "Bytes after the last dream exit");
    }

    std::vector<uint32_t> sprite_offsets(const std::vector<uint8_t>& before, uint32_t si)
    {
        std::vector<uint32_t> offsets;
        for(uint32_t index = 0; index < 257; ++index)
        {
            const uint32_t offset = read_le(before, si + 0x30 + index * 4);
            if(offset != 0 && offset != 0xFFFFFFFFu)
                offsets.push_back(offset);
        }
        return offsets;
    }

    void check_aligned_headers(const BinaryFile& data)
    {
        check(data.get_long_le(INOA + 16) == 0x2A9C0 + TAIL_SHIFT, "Inoa sheet offset was not moved");
        check(data.get_long_le(INOA + 20) == 0x3F004 + TAIL_SHIFT, "Inoa scroll offset was not moved");
        check(data.get_long_le(INOA + 24) == 0x47A98 + TAIL_SHIFT, "Inoa string offset was not moved");
        check(data.get_long_le(INOA + 16) % 4 == 0, "Inoa sheet offset is not 4-byte aligned");
        check(data.get_long_le(INOA + 20) % 4 == 0, "Inoa scroll offset is not 4-byte aligned");
        check(data.get_long_le(INOA + 24) % 4 == 0, "Inoa string offset is not 4-byte aligned");

        check(data.get_long_le(C2 + 16) == 0x3EC3C + C2_SHIFT, "C2 sheet offset was not moved");
        check(data.get_long_le(C2 + 20) == 0x54FA0 + C2_SHIFT, "C2 scroll offset was not moved");
        check(data.get_long_le(C2 + 24) == 0x550D0 + C2_SHIFT, "C2 string offset was not moved");
        check(data.get_long_le(C2 + 16) % 4 == 0, "C2 sheet offset is not 4-byte aligned");
        check(data.get_long_le(C2 + 20) % 4 == 0, "C2 scroll offset is not 4-byte aligned");
        check(data.get_long_le(C2 + 24) % 4 == 0, "C2 string offset is not 4-byte aligned");
    }

    void check_signs_and_scripts(const BinaryFile& data)
    {
        static constexpr uint8_t WENDELL[] = {
            0x00, 0x00, 0x33, 0x3B, 0x01, 0x40, 0xFE, 8, 66, 20,
            0x00, 0x00, 0x00, 0x00, 0x00, 0x86, 0x00, 0x00, 0x00, 0x00
        };
        static constexpr uint8_t KLINE[] = {
            0x00, 0x00, 0x33, 0x3B, 0x01, 0x40, 0xFE, 90, 104, 2,
            0x00, 0x00, 0x00, 0x00, 0x00, 0x87, 0x00, 0x00, 0x00, 0x00
        };
        static constexpr uint8_t BONAIRE[] = {
            0x00, 0x00, 0x33, 0x3B, 0x01, 0x40, 0xFE, 32, 104, 2,
            0x00, 0x00, 0x00, 0x00, 0x00, 0x88, 0x00, 0x00, 0x00, 0x00
        };
        static constexpr uint8_t MEIA[] = {
            0x00, 0x00, 0x33, 0x3B, 0x01, 0x40, 0xFE, 54, 108, 2,
            0x00, 0x00, 0x00, 0x00, 0x00, 0x89, 0x00, 0x00, 0x00, 0x00
        };
        static constexpr uint8_t GILES[] = {
            0x00, 0x00, 0x33, 0x3B, 0x01, 0x40, 0xFE, 26, 66, 20,
            0x00, 0x00, 0x00, 0x00, 0x00, 0x8A, 0x00, 0x00, 0x00, 0x00
        };
        static constexpr uint8_t ELENE[] = {
            0x00, 0x00, 0x33, 0x3B, 0x01, 0x40, 0xFE, 92, 72, 6,
            0x00, 0x00, 0x00, 0x00, 0x00, 0x8B, 0x00, 0x00, 0x00, 0x00
        };
        static constexpr uint8_t NESTUS[] = {
            0x00, 0x00, 0x33, 0x3B, 0x01, 0x40, 0xFE, 6, 66, 20,
            0x00, 0x00, 0x00, 0x00, 0x00, 0x8C, 0x00, 0x00, 0x00, 0x00
        };
        for(size_t index = 0; index < sizeof(WENDELL); ++index)
            check(data.get_byte(ENTITY_END + F_SHIFT + static_cast<uint32_t>(index)) == WENDELL[index],
                  "Wendell's sign entity is wrong");
        for(size_t index = 0; index < sizeof(KLINE); ++index)
            check(data.get_byte(ENTITY_END + F_SHIFT + 20 + static_cast<uint32_t>(index)) == KLINE[index],
                  "Kline's sign entity is wrong");
        for(size_t index = 0; index < sizeof(BONAIRE); ++index)
            check(data.get_byte(ENTITY_END + F_SHIFT + 40 + static_cast<uint32_t>(index)) == BONAIRE[index],
                  "Bonaire's sign entity is wrong");
        for(size_t index = 0; index < sizeof(MEIA); ++index)
            check(data.get_byte(ENTITY_END + F_SHIFT + 60 + static_cast<uint32_t>(index)) == MEIA[index],
                  "Meia's sign entity is wrong");
        for(size_t index = 0; index < sizeof(GILES); ++index)
            check(data.get_byte(ENTITY_END + F_SHIFT + 80 + static_cast<uint32_t>(index)) == GILES[index],
                  "Giles's sign entity is wrong");
        for(size_t index = 0; index < sizeof(ELENE); ++index)
            check(data.get_byte(ENTITY_END + F_SHIFT + 100 + static_cast<uint32_t>(index)) == ELENE[index],
                  "Elene's sign entity is wrong");
        for(size_t index = 0; index < sizeof(NESTUS); ++index)
            check(data.get_byte(ENTITY_END + F_SHIFT + 120 + static_cast<uint32_t>(index)) == NESTUS[index],
                  "Nestus's sign entity is wrong");
        check(data.get_byte(ENTITY_END + MID_SHIFT + 2) == 0
              && data.get_byte(ENTITY_END + MID_SHIFT + 3) == 0,
              "The Inoa entity list no longer ends");

        for(size_t index = 0; index < dream_signs::SCRIPT_BYTES; ++index)
        {
            check(data.get_byte(SCRIPT + static_cast<uint32_t>(index)) == dream_signs::WENDELL_SCRIPT[index],
                  "Wendell's script is wrong");
        }
        const uint32_t kline_script = SCRIPT + dream_signs::SCRIPT_BYTES;
        for(size_t index = 0; index < dream_signs::KLINE_SCRIPT.size(); ++index)
            check(data.get_byte(kline_script + static_cast<uint32_t>(index)) == dream_signs::KLINE_SCRIPT[index],
                  "Kline's script is wrong");
        const uint32_t bonaire_script = kline_script + static_cast<uint32_t>(dream_signs::KLINE_SCRIPT.size());
        for(size_t index = 0; index < dream_signs::BONAIRE_SCRIPT.size(); ++index)
            check(data.get_byte(bonaire_script + static_cast<uint32_t>(index))
                    == dream_signs::BONAIRE_SCRIPT[index],
                  "Bonaire's script is wrong");
        const uint32_t meia_script = bonaire_script + static_cast<uint32_t>(dream_signs::BONAIRE_SCRIPT.size());
        for(size_t index = 0; index < dream_signs::MEIA_SCRIPT.size(); ++index)
            check(data.get_byte(meia_script + static_cast<uint32_t>(index)) == dream_signs::MEIA_SCRIPT[index],
                  "Meia's script is wrong");
        const uint32_t giles_script = meia_script + static_cast<uint32_t>(dream_signs::MEIA_SCRIPT.size());
        for(size_t index = 0; index < dream_signs::GILES_SCRIPT.size(); ++index)
            check(data.get_byte(giles_script + static_cast<uint32_t>(index)) == dream_signs::GILES_SCRIPT[index],
                  "Giles's script is wrong");
        const uint32_t elene_script = giles_script + static_cast<uint32_t>(dream_signs::GILES_SCRIPT.size());
        for(size_t index = 0; index < dream_signs::ELENE_SCRIPT.size(); ++index)
            check(data.get_byte(elene_script + static_cast<uint32_t>(index)) == dream_signs::ELENE_SCRIPT[index],
                  "Elene's script is wrong");
        const uint32_t nestus_script = elene_script + static_cast<uint32_t>(dream_signs::ELENE_SCRIPT.size());
        for(size_t index = 0; index < dream_signs::NESTUS_SCRIPT.size(); ++index)
            check(data.get_byte(nestus_script + static_cast<uint32_t>(index)) == dream_signs::NESTUS_SCRIPT[index],
                  "Nestus's script is wrong");
        check(nestus_script + dream_signs::NESTUS_SCRIPT.size() == SHEET + TAIL_SHIFT,
              "Nestus's script does not end on the aligned sheet");
        check(data.get_word_le(F_INSERT) == static_cast<uint16_t>(SCRIPT - CODES),
              "Wendell's script was not linked");
        check(data.get_word_le(F_INSERT + 2)
                == static_cast<uint16_t>(SCRIPT + dream_signs::SCRIPT_BYTES - CODES),
              "Kline's script was not linked");
        check(data.get_word_le(F_INSERT + 4)
                == static_cast<uint16_t>(bonaire_script - CODES),
              "Bonaire's script was not linked");
        check(data.get_word_le(F_INSERT + 6)
                == static_cast<uint16_t>(meia_script - CODES),
              "Meia's script was not linked");
        check(data.get_word_le(F_INSERT + 8)
                == static_cast<uint16_t>(giles_script - CODES),
              "Giles's script was not linked");
        check(data.get_word_le(F_INSERT + 10)
                == static_cast<uint16_t>(elene_script - CODES),
              "Elene's script was not linked");
        check(data.get_word_le(F_INSERT + 12)
                == static_cast<uint16_t>(nestus_script - CODES),
              "Nestus's script was not linked");
        check(data.get_byte(F_INSERT + 14) == 0 && data.get_byte(F_INSERT + 15) == 0,
              "The interact-slot alignment pad is not empty");
        check(data.get_byte(SCRIPT + 23) == 4 && data.get_byte(SCRIPT + 24) == 0x49,
              "Wendell's warp is not the dream entry");
        check(data.get_byte(bonaire_script + 6 + 23) == 4
              && data.get_byte(bonaire_script + 6 + 24) == 0x49,
              "Bonaire's warp is not the dream entry");
        check(data.get_byte(meia_script + 6 + 23) == 4 && data.get_byte(meia_script + 6 + 24) == 0x49,
              "Meia's warp is not the dream entry");
        check(data.get_byte(giles_script + 18 + 23) == 4 && data.get_byte(giles_script + 18 + 24) == 0x49,
              "Giles's warp is not the dream entry");
        check(data.get_byte(elene_script + 18 + 23) == 4 && data.get_byte(elene_script + 18 + 24) == 0x49,
              "Elene's warp is not the dream entry");
        check(data.get_byte(nestus_script + 6 + 23) == 4 && data.get_byte(nestus_script + 6 + 24) == 0x49,
              "Nestus's warp is not the dream entry");
        check(data.get_byte(SCRIPT + 14) != 0x39, "A WaitDialog was inserted into the dream script");

        static constexpr uint8_t OLEN_SIGN[] = {
            0x00, 0x00, 0x33, 0x3B, 0x01, 0x40, 0xFE, 0x0D, 0x32, 0x02,
            0x00, 0x00, 0x00, 0x00, 0x00, 0x96, 0x00, 0x00, 0x00, 0x00
        };
        for(size_t index = 0; index < sizeof(OLEN_SIGN); ++index)
            check(data.get_byte(OLEN_ENTITY + static_cast<uint32_t>(index)) == OLEN_SIGN[index],
                  "Olen's sign entity moved");
        static constexpr uint8_t OLD_SCRIPT[] = { 0x0D, 0x46, 0x00, 0xFF };
        for(size_t index = 0; index < sizeof(OLD_SCRIPT); ++index)
            check(data.get_byte(OLEN_OLD_SCRIPT + static_cast<uint32_t>(index)) == OLD_SCRIPT[index],
                  "The vanilla Olen script was removed");
        for(size_t index = 0; index < dream_signs::SCRIPT_BYTES; ++index)
            check(data.get_byte(C2_INSERT + static_cast<uint32_t>(index)) == dream_signs::OLEN_SCRIPT[index],
                  "Olen's script is wrong");
        check(data.get_byte(C2_INSERT + 26) == 0 && data.get_byte(C2_INSERT + 27) == 0,
              "The alignment pad after Olen's script is not empty");
        check(data.get_word_le(OLEN_SLOT) == 0x23D0, "Olen's script was not linked");
        check(data.get_byte(C2_INSERT + 23) == 4 && data.get_byte(C2_INSERT + 24) == 0x49,
              "Olen's warp is not the dream entry");
    }

    void check_olen_exit(const BinaryFile& data)
    {
        static constexpr uint8_t TIMER[] = {
            0x37, 0x78, 0x37, 0x78, 0x37, 0x78, 0x37, 0x78, 0x37, 0x78
        };
        for(size_t index = 0; index < sizeof(TIMER); ++index)
            check(data.get_byte(OLEN_TIMER + static_cast<uint32_t>(index)) == TIMER[index],
                  "Olen's nightmare timer was removed");

        static constexpr uint8_t LEAVE[] = {
            0x11,
            0x53, 0x0A, 0x00, 0x08, 0x19, 0x00, 0x04, 0x49,
            0xFF,
            0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01,
            0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01
        };
        static_assert(sizeof(LEAVE) == OLEN_EXIT_BYTES);
        for(size_t index = 0; index < sizeof(LEAVE); ++index)
            check(data.get_byte(OLEN_EXIT + static_cast<uint32_t>(index)) == LEAVE[index],
                  "Olen's timeout does not leave to the path by his house");
        check(data.get_word_le(OLEN_EXIT + 2) == MAP_OVERWORLD_C2,
              "Olen's timeout warp is not Overworld C2");
        check(data.get_byte(OLEN_EXIT + 4) == 8 && data.get_byte(OLEN_EXIT + 5) == 25
              && data.get_byte(OLEN_EXIT + 6) == 0,
              "Olen's timeout does not land at (8, 25)");
        check(data.get_byte(OLEN_EXIT) == 0x11, "Olen's timeout leaves Alundra frozen");
        for(uint32_t address = OLEN_EXIT; address < OLEN_EXIT + OLEN_EXIT_BYTES; ++address)
        {
            check(data.get_byte(address) != 0x38, "Olen's timeout still swaps the town map");
            if(data.get_byte(address) == 0x05 || data.get_byte(address) == 0x06)
                check(data.get_word_le(address + 1) != 0x00CC
                      && data.get_word_le(address + 1) != 0x00CD,
                      "Olen's timeout still writes a town flag");
        }
    }

    int32_t script_rel(const BinaryFile& data, uint32_t address)
    {
        return static_cast<int16_t>(data.get_word_le(address));
    }

    // C[17] is Wendell. Its first three bytes, the wait for 0x80B4, become
    // a jump to his spot after the slimes scene. B[2], the scene itself,
    // is left alone: it ends on its first test once 0x0661 is on.
    void check_wendell_actor(const BinaryFile& data)
    {
        check(data.get_byte(WENDELL_ACTOR) == 0x02, "Wendell does not jump to his spot after the slimes scene");
        const int32_t target = static_cast<int32_t>(WENDELL_ACTOR) + script_rel(data, WENDELL_ACTOR + 1);
        check(target == static_cast<int32_t>(WENDELL_AFTER_SCENE), "Wendell's jump does not land on his spot after the slimes scene");
        const uint8_t post_scene[] = { 0x36, 0x61, 0x06, 0x64, 0x80, 0xA8, 0x00, 0xE0, 0x00, 0x80, 0x00 };
        check(std::memcmp(data.buffer_pointer() + WENDELL_AFTER_SCENE, post_scene, sizeof(post_scene)) == 0,
              "Wendell's spot after the slimes scene changed");
        const uint8_t scene[] = { 0x30, 0x61, 0x06, 0x50, 0x00 };
        check(std::memcmp(data.buffer_pointer() + WENDELL_SCENE, scene, sizeof(scene)) == 0,
              "The Wendell slimes scene script changed");
    }

    bool has_starting_flag(const GameData& game_data, const Flag& flag)
    {
        for(const Flag& starting : game_data.starting_flags())
            if(starting.offset() == flag.offset() && starting.bit() == flag.bit())
                return true;
        return false;
    }

    // 0x0661 is a starting flag only with Dreamsanity on, and it shares a
    // byte with the Wendell boss bit, which stays clear.
    void check_wendell_starting_flag()
    {
        const Flag scene = FLAG_WENDELLS_DREAM_SLIMES_SCENE_SEEN;
        check(scene.event_code() == 0x0661, "The Wendell slimes scene flag is not 0x0661");
        check(scene.offset() == FLAG_WENDELLS_DREAM_BOSS.offset(), "The Wendell slimes scene flag is not on the boss flag's byte");

        GameData on;
        check(!has_starting_flag(on, scene), "The Wendell slimes scene flag is a starting flag before the dream patch");
        PatchDreams(true).alter_game_data(on);
        check(has_starting_flag(on, scene), "Dreamsanity on did not set the Wendell slimes scene flag at new game");
        check(!has_starting_flag(on, FLAG_WENDELLS_DREAM_BOSS), "Dreamsanity on marked the Wendell boss as beaten at new game");

        GameData off;
        const size_t before = off.starting_flags().size();
        PatchDreams(false).alter_game_data(off);
        check(!has_starting_flag(off, scene), "Dreamsanity off set the Wendell slimes scene flag at new game");
        check(off.starting_flags().size() == before, "Dreamsanity off changed the starting flags");
    }

    // 0x02A9 and 0x02AA skip two Bonaire scenes. They are starting flags
    // only with dreamsanity on. The neighbours on that byte, the opening
    // scene (0x02A8) and the first key chest (0x02AB), stay clear.
    void check_bonaire_starting_flags()
    {
        const Flag cave = FLAG_BONAIRES_DREAM_CAVE_SCENE_SEEN;
        const Flag bridge = FLAG_BONAIRES_DREAM_BRIDGE_SCENE_SEEN;
        check(cave.event_code() == 0x02A9, "The Bonaire cave scene flag is not 0x02A9");
        check(bridge.event_code() == 0x02AA, "The Bonaire bridge scene flag is not 0x02AA");

        GameData on;
        check(!has_starting_flag(on, cave) && !has_starting_flag(on, bridge),
              "A Bonaire scene flag is a starting flag before the dream patch");
        PatchDreams(true).alter_game_data(on);
        check(has_starting_flag(on, cave), "dreamsanity on did not set the Bonaire cave scene flag at new game");
        check(has_starting_flag(on, bridge), "dreamsanity on did not set the Bonaire bridge scene flag at new game");
        for(const Flag& starting : on.starting_flags())
        {
            check(starting.event_code() != 0x02A8, "dreamsanity on set the Bonaire opening scene flag at new game");
            check(starting.event_code() != 0x02AB, "dreamsanity on marked the Bonaire key chest as opened at new game");
        }
        check(!has_starting_flag(on, FLAG_BONAIRES_DREAM_BOSS), "dreamsanity on marked the Bonaire boss as beaten at new game");

        GameData off;
        PatchDreams(false).alter_game_data(off);
        check(!has_starting_flag(off, cave) && !has_starting_flag(off, bridge),
              "dreamsanity off set a Bonaire scene flag at new game");
    }

    // 0x00F8 skips the scene where Zane starts the engine in Olen's
    // Nightmare. It is a starting flag only with dreamsanity on.
    void check_olen_starting_flag()
    {
        const Flag engine = FLAG_OLENS_NIGHTMARE_ENGINE_STARTED;
        check(engine.event_code() == 0x00F8, "The Olen engine flag is not 0x00F8");

        GameData on;
        check(!has_starting_flag(on, engine), "The Olen engine flag is a starting flag before the dream patch");
        PatchDreams(true).alter_game_data(on);
        check(has_starting_flag(on, engine), "dreamsanity on did not set the Olen engine flag at new game");
        check(!has_starting_flag(on, FLAG_OLENS_NIGHTMARE_FALCON), "dreamsanity on marked the Olen chest as opened at new game");
        for(const Flag& starting : on.starting_flags())
            check(starting.event_code() != 0x00CD, "dreamsanity on set Olen's death flag at new game");

        GameData off;
        PatchDreams(false).alter_game_data(off);
        check(!has_starting_flag(off, engine), "dreamsanity off set the Olen engine flag at new game");
    }

    // Map 363 keeps its vanilla tests of 0x00F8, which read the starting
    // flag. The map is found through the map table.
    void check_olen_engine_room(const BinaryFile& data)
    {
        const uint32_t map = data.get_long_le(0x28 + MAP_363 * 4);
        const uint32_t end = data.get_long_le(0x28 + (MAP_363 + 1) * 4);
        check(map != 0 && map < end && end <= data.size(), "Map 363 is missing from the map table");
        const uint32_t sprites = map + data.get_long_le(map + 0x0C);
        const uint32_t codes = sprites + data.get_long_le(sprites + 0x18);
        check(codes > map && codes + OLEN_ENGINE_ON + 3 <= end, "Map 363 has no event code");

        const auto target = [&](uint32_t at) {
            return static_cast<uint32_t>(static_cast<int32_t>(at) + script_rel(data, codes + at + 3));
        };
        const auto tests = [&](uint32_t at, uint8_t opcode) {
            return data.get_byte(codes + at) == opcode
                && data.get_word_le(codes + at + 1) == FLAG_OLENS_NIGHTMARE_ENGINE_STARTED.event_code();
        };

        const uint8_t spawn[] = { 0x64, 0x80, 0x14, 0x04, 0xE8, 0x00, 0x20, 0x00, 0xFF };
        check(tests(ZANE_SPAWN, 0x31) && target(ZANE_SPAWN) == ZANE_SPAWN + 13
              && std::memcmp(data.buffer_pointer() + codes + ZANE_SPAWN + 5, spawn, sizeof(spawn)) == 0,
              "Zane is not moved to the levers once 0x00F8 is on");

        const uint8_t hint[] = { 0x0D, 0x83, 0x01, 0x39, 0x11 };
        check(tests(ZANE_TALK, 0x30) && target(ZANE_TALK) == ZANE_HINT
              && std::memcmp(data.buffer_pointer() + codes + ZANE_HINT, hint, sizeof(hint)) == 0,
              "Talking to Zane does not skip the engine scene once 0x00F8 is on");

        check(tests(OLEN_GATE, 0x30) && target(OLEN_GATE) == OLEN_GATE_OPEN
              && data.get_byte(codes + OLEN_GATE_OPEN + 1) == 0xFF,
              "The engine room gate is not left open once 0x00F8 is on");

        const uint8_t running[] = { 0x1A, 0x04, 0xFF };
        check(tests(OLEN_ENGINE, 0x30) && target(OLEN_ENGINE) == OLEN_ENGINE_ON
              && std::memcmp(data.buffer_pointer() + codes + OLEN_ENGINE_ON, running, sizeof(running)) == 0,
              "The engine does not run once 0x00F8 is on");
    }

    void check_wendell_exit(const BinaryFile& data)
    {
        const uint16_t beaten = FLAG_WENDELLS_DREAM_BOSS.event_code();
        check(beaten == 0x0667, "Wendell's boss flag is not the spare bit");
        check(data.get_byte(WENDELL_FIGHT) == 0x10, "Wendell's boss fight was overwritten");
        check(data.get_byte(WENDELL_END) == 0xFF, "Wendell's boss script lost its End");

        check(data.get_byte(WENDELL_GATE) == 0x02, "Wendell's boss entry is not a jump to the area check");
        const uint32_t check_at = static_cast<uint32_t>(static_cast<int32_t>(WENDELL_GATE)
                                                        + script_rel(data, WENDELL_GATE + 1));
        check(check_at == WENDELL_EXIT + 13, "Wendell's area check is not parked after the warp");
        for(uint32_t index = 3; index < WENDELL_GATE_BYTES; ++index)
            check(data.get_byte(WENDELL_GATE + index) == 0x01,
                  "Wendell's boss entry did not keep its size");

        static constexpr uint8_t AREA[] = {
            0x00, 0x3B, 0x0A, 0x0A, 0x13, 0x14, 0x08, 0x12, 0x04, 0xF8, 0xFF
        };
        for(size_t index = 0; index < sizeof(AREA); ++index)
            check(data.get_byte(check_at + static_cast<uint32_t>(index)) == AREA[index],
                  "Wendell's boss tile check changed");
        const uint32_t wait = check_at + 8;
        check(wait + script_rel(data, wait + 1) == check_at,
              "Wendell's area check does not keep waiting");

        const uint32_t flagged = check_at + sizeof(AREA);
        check(data.get_byte(flagged) == 0x30, "A repeat Wendell visit does not test the boss flag");
        check(data.get_word_le(flagged + 1) == beaten, "A repeat Wendell visit tests the wrong flag");
        check(static_cast<uint32_t>(static_cast<int32_t>(flagged) + script_rel(data, flagged + 3)) == WENDELL_EXIT,
              "A beaten Wendell boss does not leave immediately");

        const uint32_t resume = flagged + 5;
        check(data.get_byte(resume) == 0x02, "Wendell's first visit does not return to the fight");
        check(static_cast<uint32_t>(static_cast<int32_t>(resume) + script_rel(data, resume + 1)) == WENDELL_FIGHT,
              "Wendell's first visit does not start the fight");
        for(uint32_t address = resume + 3; address < WENDELL_END; ++address)
            check(data.get_byte(address) == 0x01, "Wendell's ending cutscene was not fully replaced");

        check(data.get_byte(WENDELL_EXIT) == 0x05, "Wendell's exit does not record the beaten boss");
        check(data.get_word_le(WENDELL_EXIT + 1) == beaten, "Wendell's exit writes the wrong flag");
        check(data.get_byte(WENDELL_EXIT + 3) == 0x11, "Wendell's exit leaves Alundra frozen");
        check(data.get_byte(WENDELL_EXIT + 4) == 0x53, "Wendell's exit does not warp");
        check(data.get_word_le(WENDELL_EXIT + 5) == MAP_INOA_RANDOMIZER,
              "Wendell's exit warp is not Inoa");
        check(data.get_byte(WENDELL_EXIT + 7) == 20 && data.get_byte(WENDELL_EXIT + 8) == 20
              && data.get_byte(WENDELL_EXIT + 9) == 10,
              "Wendell's exit does not land at (20, 20)");
        check(data.get_byte(WENDELL_EXIT + 10) == dream_signs::DREAM_TRANSITION
              && data.get_byte(WENDELL_EXIT + 11) == dream_signs::DREAM_SOUND,
              "Wendell's exit is not the dream animation");
        check(data.get_byte(WENDELL_EXIT + 12) == 0xFF, "Wendell's exit does not end the script");

        for(uint32_t address = WENDELL_EXIT; address + 2 < WENDELL_END; ++address)
        {
            check(data.get_byte(address) != 0x38, "Wendell's exit still swaps the town map");
            check(data.get_byte(address) != 0x0D, "Wendell's ending dialog is still in the script");
            if(data.get_byte(address) == 0x05 || data.get_byte(address) == 0x06
               || data.get_byte(address) == 0x30 || data.get_byte(address) == 0x31)
                check(data.get_word_le(address + 1) != 0x0663,
                      "Wendell's exit still writes the well's story flag");
            if(data.get_byte(address) == 0x53)
                check(data.get_word_le(address + 1) != 179,
                      "Wendell's exit still warps to his house");
        }
    }

    void check_inoa_warp(const BinaryFile& data, uint32_t at, const char* name)
    {
        check(data.get_byte(at) == 0x53, std::string(name) + " does not warp");
        check(data.get_word_le(at + 1) == MAP_INOA_RANDOMIZER, std::string(name) + " warp is not Inoa");
        check(data.get_byte(at + 3) == 20 && data.get_byte(at + 4) == 20 && data.get_byte(at + 5) == 10,
              std::string(name) + " does not land at (20, 20)");
        check(data.get_byte(at + 6) == dream_signs::DREAM_TRANSITION
              && data.get_byte(at + 7) == dream_signs::DREAM_SOUND,
              std::string(name) + " is not the dream animation");
    }

    void check_no_story(const BinaryFile& data, uint32_t begin, uint32_t end,
                        const uint16_t* flags, size_t flag_count,
                        const uint16_t* maps, size_t map_count,
                        const char* name)
    {
        for(uint32_t address = begin; address + 2 < end; ++address)
        {
            const uint8_t op = data.get_byte(address);
            check(op != 0x38, std::string(name) + " still swaps a map");
            check(op != 0x0D, std::string(name) + " still shows an ending dialog");
            if(op == 0x05 || op == 0x06 || op == 0x30 || op == 0x31)
            {
                const uint16_t flag = data.get_word_le(address + 1);
                for(size_t index = 0; index < flag_count; ++index)
                    check(flag != flags[index], std::string(name) + " still uses a story flag");
            }
            if(op == 0x53)
            {
                const uint16_t map = data.get_word_le(address + 1);
                for(size_t index = 0; index < map_count; ++index)
                    check(map != maps[index], std::string(name) + " still warps to the vanilla exit");
            }
        }
    }

    void check_bonaire_exit(const BinaryFile& data)
    {
        const uint16_t beaten = FLAG_BONAIRES_DREAM_BOSS.event_code();
        check(beaten == 0x066B, "Bonaire's boss flag is not the spare bit");
        check(data.get_byte(BONAIRE_GATE) == 0x30, "Bonaire's return visit does not test the boss flag");
        check(data.get_word_le(BONAIRE_GATE + 1) == beaten, "Bonaire's return visit tests the wrong flag");
        check(static_cast<uint32_t>(static_cast<int32_t>(BONAIRE_GATE) + script_rel(data, BONAIRE_GATE + 3))
              == BONAIRE_EXIT,
              "A beaten Bonaire boss does not leave");
        const uint8_t fanfare[] = { 0x78, 0x23, 0x00, 0x00 };
        check(std::memcmp(data.buffer_pointer() + BONAIRE_FANFARE, fanfare, sizeof(fanfare)) == 0,
              "Bonaire's victory fanfare call changed");
        check(data.get_byte(BONAIRE_AFTER_FANFARE) == 0x02, "Bonaire's closing scene is not skipped after the fanfare");
        check(static_cast<uint32_t>(static_cast<int32_t>(BONAIRE_AFTER_FANFARE) + script_rel(data, BONAIRE_AFTER_FANFARE + 1))
              == BONAIRE_EXIT,
              "Bonaire's fanfare does not lead to the exit");
        check(data.get_byte(BONAIRE_EXIT) == 0x05, "Bonaire's exit does not record the beaten boss");
        check(data.get_word_le(BONAIRE_EXIT + 1) == beaten, "Bonaire's exit writes the wrong flag");
        check(data.get_byte(BONAIRE_EXIT + 3) == 0x11, "Bonaire's exit leaves Alundra frozen");
        check(data.get_byte(BONAIRE_EXIT + 4) == 0x00, "Bonaire's exit warps during the map setup pass");
        check_inoa_warp(data, BONAIRE_EXIT + 5, "Bonaire's exit");
        check(data.get_byte(BONAIRE_EXIT + 13) == 0xFF, "Bonaire's exit does not end the script");
        check(data.get_byte(BONAIRE_EXIT + BONAIRE_EXIT_BYTES) == 0xFF, "Bonaire's boss script lost its End");
        const uint16_t flags[] = { 0x012B };
        const uint16_t maps[] = { 196 };
        check_no_story(data, BONAIRE_GATE, BONAIRE_GATE + BONAIRE_GATE_BYTES, flags, 1, maps, 1, "Bonaire's flag test");
        check_no_story(data, BONAIRE_EXIT, BONAIRE_EXIT + BONAIRE_EXIT_BYTES, flags, 1, maps, 1, "Bonaire's exit");

        // Both skipped scenes keep their vanilla tests, which read the
        // starting flags.
        const uint8_t cave[] = { 0x35, 0xA9, 0x02 };
        check(std::memcmp(data.buffer_pointer() + BONAIRE_CAVE_SCENE, cave, sizeof(cave)) == 0,
              "The Bonaire cave scene does not wait on 0x02A9");
        const uint8_t bridge[] = { 0x30, 0xAA, 0x02, 0xE2, 0x00 };
        check(std::memcmp(data.buffer_pointer() + BONAIRE_BRIDGE_SCENE, bridge, sizeof(bridge)) == 0,
              "The Bonaire bridge scene does not test 0x02AA");
    }

    void check_giles_exit(const BinaryFile& data)
    {
        const uint16_t beaten = FLAG_GILES_DREAM_BOSS.event_code();
        check(beaten == 0x066C, "Giles's boss flag is not the spare bit");
        check(data.get_byte(GILES_SPAWN) == 0x30, "Giles's return visit does not test the boss flag");
        check(data.get_word_le(GILES_SPAWN + 1) == beaten, "Giles's return visit tests the wrong flag");
        const uint32_t destroy = static_cast<uint32_t>(static_cast<int32_t>(GILES_SPAWN)
                                                       + script_rel(data, GILES_SPAWN + 3));
        check(destroy == GILES_SPAWN + 12, "A beaten Giles boss is not removed");
        check(data.get_byte(destroy) == 0x2E && data.get_byte(destroy + 1) == 0x00,
              "A beaten Giles boss does not destroy entity 0");
        check(data.get_byte(GILES_SPAWN + 14) == 0xFF, "Giles's spawn script does not end after the destroy");
        check(data.get_byte(GILES_SPAWN + 5) == 0x2D && data.get_byte(GILES_SPAWN + 7) == 0x37
              && data.get_byte(GILES_SPAWN + 8) == 0xF0,
              "Giles's first visit does not keep the boss pulse");
        const uint32_t loop = GILES_SPAWN + 9;
        check(data.get_byte(loop) == 0x02, "Giles's boss pulse does not repeat");
        check(static_cast<uint32_t>(static_cast<int32_t>(loop) + script_rel(data, loop + 1)) == GILES_SPAWN,
              "Giles's boss pulse does not return to the flag test");

        check(data.get_byte(GILES_EXIT) == 0x05, "Giles's exit does not record the beaten boss");
        check(data.get_word_le(GILES_EXIT + 1) == beaten, "Giles's exit writes the wrong flag");
        check(data.get_byte(GILES_EXIT + 3) == 0x11, "Giles's exit leaves Alundra frozen");
        check_inoa_warp(data, GILES_EXIT + 4, "Giles's exit");
        check(data.get_byte(GILES_EXIT + 12) == 0xFF, "Giles's exit does not end the script");
        check(data.get_byte(GILES_EXIT + GILES_EXIT_BYTES) == 0xFF, "Giles's exit script lost its End");
        const uint16_t flags[] = { 0x011C };
        const uint16_t maps[] = { 240 };
        check_no_story(data, GILES_SPAWN, GILES_SPAWN + GILES_SPAWN_BYTES, flags, 1, maps, 1, "Giles's spawn");
        check_no_story(data, GILES_EXIT, GILES_EXIT + GILES_EXIT_BYTES, flags, 1, maps, 1, "Giles's exit");

        check(data.get_byte(GILES_BOSS_LOAD) == 0xA6, "The Soul Leech music load was overwritten");
        check(data.get_byte(GILES_BOSS_GATE) == 0x78, "The Soul Leech entry is not a call to the flag test");
        check(GILES_BOSS_GATE + 3 == GILES_BOSS_LOAD, "The Soul Leech fight does not resume at its music");
        check(static_cast<uint32_t>(static_cast<int32_t>(GILES_BOSS_GATE) + script_rel(data, GILES_BOSS_GATE + 1))
              == GILES_BOSS_EXIT + GILES_BOSS_CAVE,
              "The Soul Leech entry does not reach the flag test");
        check(data.get_byte(GILES_BOSS_EXIT) == 0x05, "The Soul Leech clear does not record the beaten boss");
        check(data.get_word_le(GILES_BOSS_EXIT + 1) == beaten, "The Soul Leech clear writes the wrong flag");
        // The map loader drops a ChangeMap made in its setup pass, so a
        // later visit must yield a frame before it warps.
        check(data.get_byte(GILES_BOSS_EXIT + 3) == 0x00, "The Soul Leech clear does not wait a frame before warping");
        check_inoa_warp(data, GILES_BOSS_EXIT + 4, "The Soul Leech clear");
        check(data.get_byte(GILES_BOSS_EXIT + 12) == 0xFF, "The Soul Leech clear does not end the script");
        const uint32_t cave = GILES_BOSS_EXIT + GILES_BOSS_CAVE;
        check(data.get_byte(cave) == 0x30, "A beaten Soul Leech does not test the boss flag");
        check(data.get_word_le(cave + 1) == beaten, "A beaten Soul Leech tests the wrong flag");
        check(static_cast<uint32_t>(static_cast<int32_t>(cave) + script_rel(data, cave + 3)) == GILES_BOSS_EXIT,
              "A beaten Soul Leech does not leave");
        check(data.get_byte(cave + 5) == 0x36 && data.get_word_le(cave + 6) == 0x800B,
              "The Soul Leech talk wait was not kept");
        check(data.get_byte(cave + 8) == 0x7D, "The Soul Leech fight does not resume");
        check(cave + 10 == GILES_BOSS_EXIT + GILES_BOSS_EXIT_BYTES
              && data.get_byte(cave + 9) == 0xFF, "The Soul Leech flag test did not keep its size");
        check(data.get_byte(GILES_BOSS_EXIT + GILES_BOSS_EXIT_BYTES) == 0x00
              && data.get_byte(GILES_BOSS_EXIT + GILES_BOSS_EXIT_BYTES + 1) == 0x2C,
              "The script after the Soul Leech was overwritten");
        check_no_story(data, GILES_BOSS_GATE, GILES_BOSS_GATE + 3, flags, 1, maps, 1, "The Soul Leech entry");
        check_no_story(data, GILES_BOSS_EXIT, GILES_BOSS_EXIT + GILES_BOSS_EXIT_BYTES, flags, 1, maps, 1,
                       "The Soul Leech clear");
    }

    void check_nestus_exit(const BinaryFile& data)
    {
        const uint16_t beaten = FLAG_NESTUS_DREAM_BOSS.event_code();
        check(beaten == 0x066D, "Nestus's boss flag is not the spare bit");
        check(data.get_byte(NESTUS_MUSIC) == 0xA7, "Nestus's boss music was overwritten");
        check(data.get_byte(NESTUS_EXIT + NESTUS_EXIT_BYTES) == 0xFF, "Nestus's boss script lost its End");
        check(data.get_byte(NESTUS_GATE) == 0x02, "Nestus's boss entry is not a jump to the flag test");
        const uint32_t cave = static_cast<uint32_t>(static_cast<int32_t>(NESTUS_GATE)
                                                    + script_rel(data, NESTUS_GATE + 1));
        check(cave == NESTUS_EXIT + 13, "Nestus's flag test is not parked after the warp");
        check(data.get_byte(cave) == 0x30, "A repeat Nestus visit does not test the boss flag");
        check(data.get_word_le(cave + 1) == beaten, "A repeat Nestus visit tests the wrong flag");
        check(static_cast<uint32_t>(static_cast<int32_t>(cave) + script_rel(data, cave + 3)) == NESTUS_EXIT,
              "A beaten Nestus boss does not leave immediately");
        check(data.get_byte(cave + 5) == 0xA6 && data.get_byte(cave + 6) == 0x00 && data.get_byte(cave + 7) == 0x00,
              "Nestus's first visit does not reload the boss track");
        const uint32_t resume = cave + 8;
        check(data.get_byte(resume) == 0x02, "Nestus's first visit does not return to the fight");
        check(static_cast<uint32_t>(static_cast<int32_t>(resume) + script_rel(data, resume + 1)) == NESTUS_MUSIC,
              "Nestus's first visit does not resume at the music");
        for(uint32_t address = resume + 3; address < NESTUS_EXIT + NESTUS_EXIT_BYTES; ++address)
            check(data.get_byte(address) == 0x01, "Nestus's ending cutscene was not fully replaced");

        check(data.get_byte(NESTUS_EXIT) == 0x05, "Nestus's exit does not record the beaten boss");
        check(data.get_word_le(NESTUS_EXIT + 1) == beaten, "Nestus's exit writes the wrong flag");
        check(data.get_byte(NESTUS_EXIT + 3) == 0x11, "Nestus's exit leaves Alundra frozen");
        check_inoa_warp(data, NESTUS_EXIT + 4, "Nestus's exit");
        check(data.get_byte(NESTUS_EXIT + 12) == 0xFF, "Nestus's exit does not end the script");
        const uint16_t flags[] = { 0x0231 };
        const uint16_t maps[] = { 147 };
        check_no_story(data, NESTUS_GATE, NESTUS_GATE + NESTUS_GATE_BYTES, flags, 1, maps, 1, "Nestus's entry");
        check_no_story(data, NESTUS_EXIT, NESTUS_EXIT + NESTUS_EXIT_BYTES, flags, 1, maps, 1, "Nestus's exit");
    }

    void check_kline_exit(const BinaryFile& data)
    {
        const uint16_t beaten = FLAG_KLINES_DREAM_BOSS.event_code();
        check(beaten == 0x066A, "Kline's boss flag is not the spare bit");
        check(data.get_byte(KLINE_LOSE) == 0x10, "Kline's boss fight no longer takes control");
        check(data.get_byte(KLINE_MUSIC) == 0xA7 && data.get_byte(KLINE_MUSIC + 1) == 0x05,
              "Kline's boss music was overwritten");
        check(data.get_byte(KLINE_EXIT + KLINE_EXIT_BYTES) == 0xFF, "Kline's boss script lost its End");
        check(data.get_byte(KLINE_GATE) == 0x30, "A repeat Kline visit does not test the boss flag");
        check(data.get_word_le(KLINE_GATE + 1) == beaten, "A repeat Kline visit tests the wrong flag");
        check(static_cast<uint32_t>(static_cast<int32_t>(KLINE_GATE) + script_rel(data, KLINE_GATE + 3)) == KLINE_EXIT,
              "A beaten Kline boss does not leave");
        const uint32_t replay = KLINE_GATE + 5;
        check(data.get_byte(replay) == 0x78, "Kline's first visit does not call the boss track");
        check(replay + 3 == KLINE_MUSIC, "Kline's first visit does not resume at PlayMusic");
        const uint32_t spare = static_cast<uint32_t>(static_cast<int32_t>(replay) + script_rel(data, replay + 1));
        check(spare == KLINE_EXIT + 13, "Kline's boss track is not parked after the warp");
        check(data.get_byte(spare) == 0x1A && data.get_byte(spare + 1) == 0x00,
              "Kline's intro does not stop Alundra");
        check(data.get_byte(spare + 2) == 0xA6 && data.get_byte(spare + 3) == 0x01,
              "Kline's first visit does not load the boss track");
        check(data.get_byte(spare + 4) == 0x7D, "Kline's first visit does not return to the music");

        check(data.get_byte(KLINE_EXIT) == 0x05, "Kline's exit does not record the beaten boss");
        check(data.get_word_le(KLINE_EXIT + 1) == beaten, "Kline's exit writes the wrong flag");
        check(data.get_byte(KLINE_EXIT + 3) == 0x11, "Kline's exit leaves Alundra frozen");
        check_inoa_warp(data, KLINE_EXIT + 4, "Kline's exit");
        check(data.get_byte(KLINE_EXIT + 12) == 0xFF, "Kline's exit does not end the script");
        const uint16_t flags[] = { 0x00FF, 0x0100, 0x0101 };
        const uint16_t maps[] = { 229 };
        check_no_story(data, KLINE_GATE, KLINE_GATE + KLINE_GATE_BYTES, flags, 3, maps, 1, "Kline's intro");
        check_no_story(data, KLINE_EXIT, KLINE_EXIT + KLINE_EXIT_BYTES, flags, 3, maps, 1, "Kline's exit");
    }

    void check_meia_exit(const BinaryFile& data)
    {
        check(data.get_long_le(0x28 + MAP_440 * 4) == 0x5F57800
              && data.get_long_le(0x28 + MAP_441 * 4) == 0x5F93000
              && data.get_long_le(0x28 + MAP_442 * 4) == 0x5FD0800,
              "Meia's Dream maps are not where the edits expect them");

        for(uint32_t index = 0; index < 2; ++index)
        {
            const uint32_t at = MEIA_EXIT + index * MEIA_PORTAL_BYTES;
            check(data.get_byte(at) == 25 + index && data.get_byte(at + 1) == 9
                  && data.get_byte(at + 2) == 25 + index && data.get_byte(at + 3) == 9,
                  "Meia's exit portal moved");
            check(data.get_word_le(at + 4) == MAP_INOA_RANDOMIZER, "Meia's exit portal does not lead to Inoa");
            check(data.get_byte(at + 6) == 20 && data.get_byte(at + 7) == 20 && data.get_byte(at + 8) == 10,
                  "Meia's exit portal does not land at (20, 20)");
            check(data.get_byte(at + 9) == 0x00 && data.get_word_le(at + 10) == 0x504A,
                  "Meia's exit portal lost the dream animation");
        }
        check(data.get_byte(MEIA_EXIT + 2 * MEIA_PORTAL_BYTES + 2) == 0xFF, "Meia's hub has more portals than expected");
        for(uint32_t at = MEIA_HUB_PORTALS; at < MEIA_EXIT; at += MEIA_PORTAL_BYTES)
        {
            const uint16_t map = data.get_word_le(at + 4);
            check(map == MAP_441 || map == MAP_442 || map == MAP_468, "Meia's hub has another way out");
        }

        // Winning Spy the Guy still records 0x020A, and B[7] still leaves
        // the exit door open on a later visit.
        const uint8_t cleared[] = { 0x05, 0x0A, 0x02, 0x05, 0xE4, 0x01, 0x19 };
        check(std::memcmp(data.buffer_pointer() + MEIA_CLEARED, cleared, sizeof(cleared)) == 0,
              "Winning Spy the Guy does not record 0x020A");
        const uint8_t door[] = { 0x30, 0x0A, 0x02, 0x3B, 0x00 };
        check(std::memcmp(data.buffer_pointer() + MEIA_EXIT_DOOR, door, sizeof(door)) == 0
              && data.get_byte(MEIA_EXIT_DOOR + 0x3B) == 0xFF,
              "Meia's exit door does not stay open once 0x020A is on");
    }

    void check_meia_scenes(const BinaryFile& data)
    {
        struct Expected
        {
            uint16_t flag;
            uint16_t map;
            uint8_t x;
            uint8_t y;
            uint8_t z;
        };
        const Expected expected[] = {
            { 0x020E, MAP_441, 39, 45, 6 },
            { 0x020B, MAP_441, 11, 12, 4 },
            { 0x020D, MAP_441, 12, 46, 7 },
            { 0x020C, MAP_441, 40, 11, 3 },
            { 0x020F, MAP_442, 11, 12, 4 },
            { 0x0210, MAP_442, 11, 46, 5 },
        };
        const uint16_t flags[] = { FLAG_HUD_ALLOWED.event_code() };
        const uint16_t maps[] = { 308, 309, 310 };
        for(size_t index = 0; index < 6; ++index)
        {
            const uint32_t at = MEIA_FLASHBACKS[index];
            const Expected& want = expected[index];
            const std::string name = "Meia's flashback for flag " + hex(want.flag);

            // The puzzle gate and the wait are untouched.
            const uint32_t gate = at - 0x19;
            check(data.get_byte(gate) == 0x30 && data.get_word_le(gate + 1) == want.flag
                  && gate + static_cast<uint32_t>(script_rel(data, gate + 3)) == at + MEIA_FLASHBACK_BYTES,
                  name + " lost its solved test");
            check(data.get_byte(at - 0x14) == 0x00 && data.get_byte(at - 0x13) == 0x3B
                  && data.get_byte(at - 0x05) == 0x2C,
                  name + " lost its wait for the solved puzzle");
            check(data.get_byte(at) == 0x10 && data.get_byte(at + 3) == 0x05 && data.get_word_le(at + 4) == want.flag,
                  name + " does not record the solved puzzle");

            const uint32_t reload = at + 6;
            check(data.get_byte(reload) == 0x11, name + " leaves Alundra frozen");
            check(data.get_byte(reload + 1) == 0x53 && data.get_word_le(reload + 2) == want.map,
                  name + " does not reload its own room");
            check(data.get_byte(reload + 4) == want.x && data.get_byte(reload + 5) == want.y
                  && data.get_byte(reload + 6) == want.z,
                  name + " does not land where the flashback returned");
            check(data.get_byte(reload + 7) == 0x00 && data.get_byte(reload + 8) == 0x00,
                  name + " changed the return transition");
            check(data.get_byte(reload + 9) == 0xFF && data.get_byte(at + MEIA_FLASHBACK_BYTES) == 0xFF,
                  name + " does not end the script");
            check_no_story(data, reload, at + MEIA_FLASHBACK_BYTES, flags, 1, maps, 3, name.c_str());
        }

        check(data.get_byte(MEIA_OPENING) == 0x3B, "Meia's arrival test on the hub changed");
        check(data.get_byte(MEIA_OPENING_SPAWN) == 0x00 && data.get_byte(MEIA_OPENING_SPAWN + 1) == 0x00,
              "Meia's opening scene still plays on the hub");
        const uint8_t place[] = { 0x64, 0x81, 0x6C, 0x03, 0x98, 0x03, 0x10, 0x00, 0x5B, 0x81, 0x00, 0x10, 0xFF };
        check(std::memcmp(data.buffer_pointer() + MEIA_OPENING_SPAWN + 2, place, sizeof(place)) == 0,
              "Alundra is not placed on Meia's hub");
    }

    void check_elene_exit(const BinaryFile& data)
    {
        const uint16_t flags[] = { 0x0048, 0x006E, 0x006F, 0x0070, 0x0071 };
        const uint16_t maps[] = { 270 };
        for(uint32_t tail : ELENE_TAILS)
        {
            check(data.get_byte(tail) == 0x11, "An Elene arena leaves Alundra frozen");
            check_inoa_warp(data, tail + 1, "An Elene arena");
            check(data.get_byte(tail + 9) == 0xFF, "An Elene arena does not end the script");
            check(data.get_byte(tail + ELENE_TAIL_BYTES) == 0xFF, "An Elene arena script lost its End");
            for(uint32_t address = tail + 10; address < tail + ELENE_TAIL_BYTES; ++address)
                check(data.get_byte(address) == 0x01, "An Elene arena house warp was not fully replaced");
            check_no_story(data, tail, tail + ELENE_TAIL_BYTES, flags, 5, maps, 1, "An Elene arena");
        }
    }

    void check_shifted_bytes(const BinaryFile& data, const std::vector<uint8_t>& before)
    {
        std::vector<bool> allowed(before.size(), false);
        auto allow = [&](uint32_t address, uint32_t size)
        {
            for(uint32_t index = 0; index < size; ++index)
                allowed[address + index] = true;
        };

        allow(INOA + 16, 12);
        allow(INOA_SI, 12);
        allow(INOA_SI + 0x434, 8);
        allow(F_INSERT, F_SHIFT);
        for(uint32_t index = 0; index < 257; ++index)
        {
            const uint32_t slot = INOA_SI + 0x30 + index * 4;
            const uint32_t offset = read_le(before, slot);
            if(offset == 0 || offset == 0xFFFFFFFFu)
                continue;
            allow(slot, 4);
            for(uint32_t word = 0; word < 4; ++word)
                allow(INOA_SI + offset + MID_SHIFT + word * 4, 4);
        }
        constexpr uint32_t TABLE_RANGES[][2] = {
            {0x5C4, 0x5C8}, {0x5C8, 0x5D8}, {0x5D8, 0x5E4},
            {0x5E4, 0x5E6}, {0x5E6, 0x5E8}, {0x5E8, 0x5F4},
        };
        for(const auto& range : TABLE_RANGES)
        {
            for(uint32_t at = range[0]; at < range[1]; at += 2)
            {
                const uint16_t offset = read_le16(before, INOA_SI + at);
                if(offset >= 0x30 && offset < 0x310)
                {
                    allow(INOA_SI + at, 2);
                    check(data.get_word_le(INOA_SI + at) == static_cast<uint16_t>(offset + F_SHIFT),
                          "An Inoa script offset did not move with the interact insert");
                }
            }
        }

        for(uint32_t address = INOA; address < F_INSERT; ++address)
        {
            if(allowed[address])
                continue;
            check(data.get_byte(address) == before[address],
                  "Inoa changed an unexpected byte at " + hex(address));
        }
        for(uint32_t address = F_INSERT + F_SHIFT; address < ENTITY_END + F_SHIFT; ++address)
        {
            check(data.get_byte(address) == before[address - F_SHIFT],
                  "Inoa code or entity bytes did not slide with the interact insert at " + hex(address));
        }
        for(uint32_t address = ENTITY_END + MID_SHIFT; address < SCRIPT; ++address)
        {
            if(allowed[address])
                continue;
            check(data.get_byte(address) == before[address - MID_SHIFT],
                  "Inoa sprite info did not slide with the entity insert at " + hex(address));
        }
        for(uint32_t address = SHEET + TAIL_SHIFT; address < STRINGS + TAIL_SHIFT; ++address)
        {
            check(data.get_byte(address) == before[address - TAIL_SHIFT],
                  "Inoa sheet or scroll did not slide with the tail insert at " + hex(address));
        }

        const auto inoa_sprites = sprite_offsets(before, INOA_SI);
        check(inoa_sprites.size() == 9, "Inoa sprite count changed");
        for(uint32_t index = 0; index < 257; ++index)
        {
            const uint32_t slot = INOA_SI + 0x30 + index * 4;
            const uint32_t offset = read_le(before, slot);
            if(offset == 0 || offset == 0xFFFFFFFFu)
            {
                check(data.get_long_le(slot) == offset, "An empty Inoa sprite slot changed");
                continue;
            }
            check(data.get_long_le(slot) == offset + MID_SHIFT,
                  "An Inoa sprite table entry did not follow the insert");
        }
        for(uint32_t offset : inoa_sprites)
        {
            for(uint32_t word = 0; word < 4; ++word)
            {
                const uint32_t at = INOA_SI + offset + MID_SHIFT + word * 4;
                check(data.get_long_le(at) == read_le(before, INOA_SI + offset + word * 4) + MID_SHIFT,
                      "An Inoa sprite pointer did not follow the insert");
            }
        }
        check(data.get_long_le(INOA_SI + 0x434) == 0xAC8 + MID_SHIFT,
              "The first Inoa effect animation did not follow the insert");
        check(data.get_long_le(INOA_SI + 0x438) == 0xB1C + MID_SHIFT,
              "The second Inoa effect animation did not follow the insert");
        check(data.get_long_le(INOA_SI + 0x434) % 4 == 0
              && data.get_long_le(INOA_SI + 0x438) % 4 == 0,
              "An Inoa effect animation is not 4-byte aligned");
        check(data.get_long_le(INOA_SI + 0x43C) == 0,
              "The Inoa effect animation table lost its terminator");

        allow(C2 + 16, 12);
        allow(C2_SI + 4, 8);
        allow(C2_SI + 0x434, 12);
        allow(OLEN_SLOT, 2);
        for(uint32_t index = 0; index < 257; ++index)
        {
            const uint32_t slot = C2_SI + 0x30 + index * 4;
            const uint32_t offset = read_le(before, slot);
            if(offset == 0 || offset == 0xFFFFFFFFu)
                continue;
            allow(slot, 4);
            for(uint32_t word = 0; word < 4; ++word)
                allow(C2_SI + offset + C2_SHIFT + word * 4, 4);
        }
        for(uint32_t address = C2; address < C2_INSERT; ++address)
        {
            if(allowed[address])
                continue;
            check(data.get_byte(address) == before[address],
                  "Overworld C2 changed an unexpected byte at " + hex(address));
        }
        for(uint32_t address = C2_INSERT + C2_SHIFT; address < C2_STRINGS + C2_SHIFT; ++address)
        {
            if(allowed[address])
                continue;
            check(data.get_byte(address) == before[address - C2_SHIFT],
                  "Overworld C2 did not slide by 28 at " + hex(address));
        }
        const auto c2_sprites = sprite_offsets(before, C2_SI);
        check(c2_sprites.size() == 22, "Overworld C2 sprite count changed");
        for(uint32_t index = 0; index < 257; ++index)
        {
            const uint32_t slot = C2_SI + 0x30 + index * 4;
            const uint32_t offset = read_le(before, slot);
            if(offset == 0 || offset == 0xFFFFFFFFu)
            {
                check(data.get_long_le(slot) == offset, "An empty C2 sprite slot changed");
                continue;
            }
            check(data.get_long_le(slot) == offset + C2_SHIFT,
                  "A C2 sprite table entry did not follow the insert");
        }
        for(uint32_t offset : c2_sprites)
        {
            for(uint32_t word = 0; word < 4; ++word)
            {
                const uint32_t at = C2_SI + offset + C2_SHIFT + word * 4;
                check(data.get_long_le(at) == read_le(before, C2_SI + offset + word * 4) + C2_SHIFT,
                      "A C2 sprite pointer did not follow the insert");
            }
        }
        check(data.get_long_le(C2_SI + 0x434) == 0x2C18 + C2_SHIFT,
              "The first C2 effect animation did not follow the insert");
        check(data.get_long_le(C2_SI + 0x438) == 0x2F9C + C2_SHIFT,
              "The second C2 effect animation did not follow the insert");
        check(data.get_long_le(C2_SI + 0x43C) == 0x2FE4 + C2_SHIFT,
              "The third C2 effect animation did not follow the insert");
        check(data.get_long_le(C2_SI + 0x440) == 0,
              "The C2 effect animation table lost its terminator");
    }

    void check_strings(const BinaryFile& data, const Json& inoa_before, const Json& c2_before)
    {
        const Json inoa = RoomStrings(MAP_INOA_RANDOMIZER, data).to_json();
        const Json c2 = RoomStrings(MAP_OVERWORLD_C2, data).to_json();
        check(inoa.size() == inoa_before.size(), "Inoa lost a string");
        check(c2.size() == c2_before.size(), "Overworld C2 lost a string");
        for(size_t index = 0; index < inoa_before.size(); ++index)
        {
            if(index == 5)
                check(inoa[index] == dream_signs::WENDELL_TEXT, "Wendell's sign text is wrong");
            else if(index == 6)
                check(inoa[index] == dream_signs::KLINE_TEXT, "Kline's sign text is wrong");
            else if(index == 17)
                check(inoa[index] == dream_signs::KLINE_NEED_TEXT, "Kline's refusal text is wrong");
            else if(index == 7)
                check(inoa[index] == dream_signs::BONAIRE_TEXT, "Bonaire's sign text is wrong");
            else if(index == 8)
                check(inoa[index] == dream_signs::BONAIRE_NEED_TEXT, "Bonaire's refusal text is wrong");
            else if(index == 9)
                check(inoa[index] == dream_signs::MEIA_TEXT, "Meia's sign text is wrong");
            else if(index == 10)
                check(inoa[index] == dream_signs::MEIA_NEED_TEXT, "Meia's refusal text is wrong");
            else if(index == 11)
                check(inoa[index] == dream_signs::GILES_TEXT, "Giles's sign text is wrong");
            else if(index == 12)
                check(inoa[index] == dream_signs::GILES_NEED_TEXT, "Giles's refusal text is wrong");
            else if(index == 13)
                check(inoa[index] == dream_signs::ELENE_TEXT, "Elene's sign text is wrong");
            else if(index == 14)
                check(inoa[index] == dream_signs::ELENE_NEED_TEXT, "Elene's refusal text is wrong");
            else if(index == 15)
                check(inoa[index] == dream_signs::NESTUS_TEXT, "Nestus's sign text is wrong");
            else if(index == 16)
                check(inoa[index] == dream_signs::NESTUS_NEED_TEXT, "Nestus's refusal text is wrong");
            else
                check(inoa[index] == inoa_before[index], "An unrelated Inoa string changed");
        }
        for(size_t index = 0; index < c2_before.size(); ++index)
        {
            if(index == 41)
                check(c2[index] == dream_signs::OLEN_TEXT, "Olen's sign text is wrong");
            else
                check(c2[index] == c2_before[index], "An unrelated Overworld C2 string changed");
        }
    }

    void check_dream_entrances()
    {
        if(!std::filesystem::exists(DATAS_PATH))
        {
            std::cout << "DATAS.BIN missing; skipped the dream check" << std::endl;
            return;
        }

        const GameData game_data;
        RandomizerWorld world(game_data);
        BinaryFile data(DATAS_PATH);
        const std::vector<uint8_t> before(data.begin(), data.end());
        const Json inoa_before = RoomStrings(MAP_INOA_RANDOMIZER, data).to_json();
        const Json c2_before = RoomStrings(MAP_OVERWORLD_C2, data).to_json();

        PatchDreams(true).alter_datas_file(data, game_data, world);

        check_outside_the_two_maps(data, before);
        check_aligned_headers(data);
        check_signs_and_scripts(data);
        check_olen_exit(data);
        check_olen_engine_room(data);
        check_wendell_exit(data);
        check_wendell_actor(data);
        check_bonaire_exit(data);
        check_giles_exit(data);
        check_nestus_exit(data);
        check_kline_exit(data);
        check_meia_exit(data);
        check_meia_scenes(data);
        check_elene_exit(data);
        check_shifted_bytes(data, before);
        check_strings(data, inoa_before, c2_before);

        bool rejected = false;
        try
        {
            PatchDreams(true).alter_datas_file(data, game_data, world);
        }
        catch(const RandomizerException&)
        {
            rejected = true;
        }
        check(rejected, "A second apply did not reject the already patched file");
    }

    void check_option_off_changes_nothing()
    {
        if(!std::filesystem::exists(DATAS_PATH))
            return;

        const GameData game_data;
        RandomizerWorld world(game_data);
        BinaryFile data(DATAS_PATH);
        const std::vector<uint8_t> before(data.begin(), data.end());
        PatchDreams(false).alter_datas_file(data, game_data, world);
        check(std::memcmp(data.buffer_pointer(), before.data(), before.size()) == 0,
              "Dreamsanity off changed DATAS.BIN");
        const uint8_t wait[] = { 0x36, 0xB4, 0x80 };
        check(std::memcmp(data.buffer_pointer() + WENDELL_ACTOR, wait, sizeof(wait)) == 0,
              "Dreamsanity off changed Wendell's scene wait");
    }

    void check_after_cephas()
    {
        if(!std::filesystem::exists(DATAS_PATH))
            return;

        const GameData game_data;
        RandomizerWorld world(game_data);
        BinaryFile data(DATAS_PATH);
        const std::vector<uint8_t> sign(data.buffer_pointer() + OLEN_ENTITY,
                                        data.buffer_pointer() + OLEN_ENTITY + 20);
        PatchRemoveUselessCephas().alter_datas_file(data, game_data, world);
        PatchDreams(true).alter_datas_file(data, game_data, world);

        check(data.size() == std::filesystem::file_size(DATAS_PATH), "Cephas plus dreams changed the file size");
        check_aligned_headers(data);
        check(RoomStrings(MAP_OVERWORLD_C2, data).string(41) == dream_signs::OLEN_TEXT,
              "Olen's sign text is missing after Cephas");
        check(data.get_word_le(OLEN_SLOT) == 0x23D0, "Olen's script was not linked after Cephas");
        check(std::memcmp(data.buffer_pointer() + OLEN_ENTITY, sign.data(), sign.size()) == 0,
              "Olen's sign entity moved after Cephas");
        check_olen_exit(data);
        check_olen_engine_room(data);
        check_wendell_exit(data);
        check_wendell_actor(data);
        check_bonaire_exit(data);
        check_giles_exit(data);
        check_nestus_exit(data);
        check_kline_exit(data);
        check_meia_exit(data);
        check_meia_scenes(data);
        check_elene_exit(data);
    }

    // The actor edit refuses a file whose C[17] bytes are not the vanilla
    // wait, and leaves the rest of the dream patch's checks in place.
    void check_wendell_actor_guard()
    {
        if(!std::filesystem::exists(DATAS_PATH))
            return;

        const GameData game_data;
        RandomizerWorld world(game_data);
        BinaryFile data(DATAS_PATH);
        data.set_byte(WENDELL_ACTOR, 0x35);
        bool rejected = false;
        try
        {
            PatchDreams(true).alter_datas_file(data, game_data, world);
        }
        catch(const RandomizerException& error)
        {
            rejected = std::string(error.what()).find("Wendell's wait at the start of his scene") != std::string::npos;
        }
        check(rejected, "A changed Wendell scene wait was not rejected");
    }

    void check_resume_hook_still_installs()
    {
        if(!std::filesystem::exists(EXE_PATH))
        {
            std::cout << "ALUN_CD.EXE missing; skipped the dream resume hook check" << std::endl;
            return;
        }

        const GameData game_data;
        RandomizerWorld world(game_data);
        PsxExeFile exe(EXE_PATH);
        check(exe.get_long_le(0xEC6C) == 0x0C00F416, "The map-script call is not the vanilla jal");
        PatchYesNoResume().alter_exe_file(exe, game_data, world);
        const uint32_t word = exe.get_long_le(0xEC6C);
        check((word >> 26) == 3, "The map-script call was not replaced with a jal");
        const uint32_t target = 0x80000000u | ((word & 0x03FFFFFFu) << 2);
        check((target & 3u) == 0, "The sign resume hook is not word-aligned");
        check(target < 0x80020000u, "The sign resume hook was not injected below the vanilla code");
        check(target >= 0x80018000u, "The sign resume hook landed outside the inject area");
    }
}

int main()
{
    try
    {
        check_wendell_starting_flag();
        check_bonaire_starting_flags();
        check_olen_starting_flag();
        check_dream_entrances();
        check_wendell_actor_guard();
        check_option_off_changes_nothing();
        check_after_cephas();
        check_resume_hook_still_installs();
    }
    catch(const std::exception& error)
    {
        std::cerr << error.what() << std::endl;
        return 1;
    }

    std::cout << "Dream tests passed" << std::endl;
    return 0;
}
