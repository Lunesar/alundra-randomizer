#include "patch_dream_entrances.hpp"

#include "../constants/map_codes.hpp"
#include "../game/room_strings.hpp"
#include "../tools/exception.hpp"

#include <cstdint>
#include <cstring>
#include <string>

/**
 * Seven new signs go on Inoa (map 241). Each is a 20-byte entity on a
 * walk tile. Wendell and Kline are to the left of their doors. Bonaire
 * is to the right of portal (15, 52). Meia is to the right of portal
 * (26, 54), Myra's house, the next door east of Bonaire. Giles is to
 * the right of portal (12, 33), the next door east of Wendell. Elene is
 * one tile south of the flower planter, at (46, 36), in front of portal
 * (47, 35). That door is the middle house on the east side, north of
 * Kline. The planter at (46, 35) is a step higher than the path. Nestus
 * shares Wendell's house, so his sign is one tile left of Wendell's, at
 * (3, 33).
 *
 * Map 241's interact table has exactly six slots and the code starts on
 * the next byte. The new slots are rounded up to a multiple of 4 so the
 * code, the entities, and the effect animations stay 4-byte aligned.
 * The entities are inserted at the end of the entity list. The scripts
 * sit in front of the sprite sheet, because an event-code offset is a
 * signed 16-bit displacement from the code base and the zero tail is
 * past that range.
 *
 * Olen's sign already exists on Overworld C2 (map 10), beside the door at
 * tile (5, 25). The entity stays where it is. Its interact script is
 * replaced by a new script inserted at the effect list, which is inside the
 * signed range. The vanilla 4-byte script is left in place, orphaned.
 *
 * Sheet, scroll, and string offsets move with each insert and stay 4-byte
 * aligned. The interact insert is padded to a multiple of 4 as well, because
 * the effect animations move with it and are read as words. Neither map holds
 * an item source. The shifts fit in each map's
 * zero tail, so the file size does not change.
 *
 * The signs use sprite 0xFE and direction 0x40, the same pair as Olen's
 * sign and the A3 sign. Direction bit 0x80 selects the map's own sprite
 * table, and map 241 has no sign in that table. With the bit clear, spawn
 * reads the global table, where 0xFE is the wooden sign. Sprite 0x21 on
 * this map is a creature that walks off its tile.
 */
namespace
{
    constexpr uint32_t MAP_TABLE = 0x28;

    constexpr uint32_t INOA = 0x3689000;
    constexpr uint32_t INOA_END = 0x36D1800;
    constexpr uint32_t INOA_SI_OFF = 0x242B8;
    constexpr uint32_t INOA_SHEET_OFF = 0x2A9C0;
    constexpr uint32_t INOA_SCROLL_OFF = 0x3F004;
    constexpr uint32_t INOA_STRINGS_OFF = 0x47A98;
    constexpr uint32_t INOA_SI = INOA + INOA_SI_OFF;
    constexpr uint32_t INOA_CODES = INOA_SI + 0x5C4;
    constexpr uint32_t F_INSERT = INOA_SI + 0x5F4;
    constexpr uint32_t INOA_ENTITY_END = INOA_SI + 0xA3C;
    constexpr uint32_t INOA_SHEET = INOA + INOA_SHEET_OFF;
    constexpr uint32_t INOA_SPRITE_END = INOA_SHEET_OFF - INOA_SI_OFF;
    constexpr uint32_t ENTITY_BYTES = 20;
    // One interact slot and one entity per sign. The next sign increments
    // INOA_SIGNS and adds its script to INOA_SCRIPT_BYTES. The slot bytes
    // are rounded up to a multiple of 4. A 2-mod-4 slide faults the
    // effect-animation load.
    constexpr uint32_t INOA_SIGNS = 7;
    constexpr uint32_t F_SHIFT = (INOA_SIGNS * 2u + 3u) & ~3u;
    constexpr uint32_t ENTITY_SHIFT = ENTITY_BYTES * INOA_SIGNS;
    constexpr uint32_t INOA_SCRIPT_BYTES = static_cast<uint32_t>(
        dream_signs::WENDELL_SCRIPT.size()
        + dream_signs::KLINE_SCRIPT.size()
        + dream_signs::BONAIRE_SCRIPT.size()
        + dream_signs::MEIA_SCRIPT.size()
        + dream_signs::GILES_SCRIPT.size()
        + dream_signs::ELENE_SCRIPT.size()
        + dream_signs::NESTUS_SCRIPT.size());
    constexpr uint32_t MID_SHIFT = F_SHIFT + ENTITY_SHIFT;
    constexpr uint32_t TAIL_SHIFT = (MID_SHIFT + INOA_SCRIPT_BYTES + 3u) & ~3u;
    static_assert(F_SHIFT % 4 == 0);
    static_assert(MID_SHIFT % 4 == 0);
    static_assert(TAIL_SHIFT % 4 == 0);
    constexpr uint32_t INOA_SCRIPT = INOA_SHEET + MID_SHIFT;
    constexpr uint16_t WENDELL_OFFSET = static_cast<uint16_t>(INOA_SCRIPT - INOA_CODES);
    constexpr uint16_t KLINE_OFFSET = static_cast<uint16_t>(WENDELL_OFFSET + dream_signs::WENDELL_SCRIPT.size());
    constexpr uint16_t BONAIRE_OFFSET = static_cast<uint16_t>(KLINE_OFFSET + dream_signs::KLINE_SCRIPT.size());
    constexpr uint16_t MEIA_OFFSET = static_cast<uint16_t>(BONAIRE_OFFSET + dream_signs::BONAIRE_SCRIPT.size());
    constexpr uint16_t GILES_OFFSET = static_cast<uint16_t>(MEIA_OFFSET + dream_signs::MEIA_SCRIPT.size());
    constexpr uint16_t ELENE_OFFSET = static_cast<uint16_t>(GILES_OFFSET + dream_signs::GILES_SCRIPT.size());
    constexpr uint16_t NESTUS_OFFSET = static_cast<uint16_t>(ELENE_OFFSET + dream_signs::ELENE_SCRIPT.size());
    constexpr uint32_t SPRITE_SLOTS = 257;
    constexpr int INOA_SPRITES = 9;
    constexpr int WENDELL_STRING = 5;
    constexpr int KLINE_STRING = 6;
    constexpr int BONAIRE_STRING = dream_signs::BONAIRE_STRING;
    constexpr int BONAIRE_NEED_STRING = dream_signs::BONAIRE_NEED_STRING;
    constexpr int MEIA_STRING = dream_signs::MEIA_STRING;
    constexpr int MEIA_NEED_STRING = dream_signs::MEIA_NEED_STRING;
    constexpr int GILES_STRING = dream_signs::GILES_STRING;
    constexpr int GILES_NEED_STRING = dream_signs::GILES_NEED_STRING;
    constexpr int ELENE_STRING = dream_signs::ELENE_STRING;
    constexpr int ELENE_NEED_STRING = dream_signs::ELENE_NEED_STRING;
    constexpr int NESTUS_STRING = dream_signs::NESTUS_STRING;
    constexpr int NESTUS_NEED_STRING = dream_signs::NESTUS_NEED_STRING;

    constexpr uint32_t C2 = 0x339000;
    constexpr uint32_t C2_END = 0x390800;
    constexpr uint32_t C2_SI_OFF = 0x2B228;
    constexpr uint32_t C2_SHEET_OFF = 0x3EC3C;
    constexpr uint32_t C2_SCROLL_OFF = 0x54FA0;
    constexpr uint32_t C2_STRINGS_OFF = 0x550D0;
    constexpr uint32_t C2_SI = C2 + C2_SI_OFF;
    constexpr uint32_t C2_CODES = C2_SI + 0x748;
    constexpr uint32_t C2_INSERT = C2_SI + 0x2B18;
    constexpr uint32_t C2_SPRITE_END = C2_SHEET_OFF - C2_SI_OFF;
    constexpr uint32_t C2_SHIFT = (dream_signs::SCRIPT_BYTES + 3u) & ~3u;
    constexpr uint16_t OLEN_OFFSET = static_cast<uint16_t>(C2_INSERT - C2_CODES);
    constexpr uint32_t OLEN_ENTITY = 0x366D28;
    constexpr uint32_t OLEN_SCRIPT_SLOT = 0x364A8C;
    constexpr int C2_SPRITES = 22;
    constexpr int OLEN_STRING = 41;

    static_assert(INOA_SI == 0x36AD2B8);
    static_assert(INOA_CODES == 0x36AD87C);
    static_assert(F_INSERT == 0x36AD8AC);
    static_assert(INOA_ENTITY_END == 0x36ADCF4);
    static_assert(INOA_SHEET == 0x36B39C0);
    static_assert(F_SHIFT == 16);
    static_assert(ENTITY_SHIFT == 140);
    static_assert(INOA_SCRIPT_BYTES == 256);
    static_assert(MID_SHIFT == 156);
    static_assert(TAIL_SHIFT == 412);
    static_assert(INOA_SCRIPT == 0x36B3A5C);
    static_assert(WENDELL_OFFSET == 0x61E0);
    static_assert(KLINE_OFFSET == 0x61FA);
    static_assert(BONAIRE_OFFSET == 0x6214);
    static_assert(MEIA_OFFSET == 0x6238);
    static_assert(GILES_OFFSET == 0x625C);
    static_assert(ELENE_OFFSET == 0x628C);
    static_assert(NESTUS_OFFSET == 0x62BC);
    static_assert(NESTUS_OFFSET < 0x8000);
    static_assert((INOA_SHEET_OFF + TAIL_SHIFT) % 4 == 0);
    static_assert((INOA_SCROLL_OFF + TAIL_SHIFT) % 4 == 0);
    static_assert((INOA_STRINGS_OFF + TAIL_SHIFT) % 4 == 0);
    static_assert(INOA_SCRIPT + INOA_SCRIPT_BYTES == INOA_SHEET + TAIL_SHIFT);

    static_assert(C2_SI == 0x364228);
    static_assert(C2_CODES == 0x364970);
    static_assert(C2_INSERT == 0x366D40);
    static_assert(C2_SHIFT == 28);
    static_assert(OLEN_OFFSET == 0x23D0);
    static_assert(OLEN_OFFSET < 0x8000);
    static_assert((C2_SHEET_OFF + C2_SHIFT) % 4 == 0);
    static_assert((C2_SCROLL_OFF + C2_SHIFT) % 4 == 0);
    static_assert((C2_STRINGS_OFF + C2_SHIFT) % 4 == 0);
    static_assert(C2_END <= INOA);

    void expect_bytes(const BinaryFile& data, uint32_t address,
                      const uint8_t* expected, size_t size, const char* label)
    {
        for(size_t index = 0; index < size; ++index)
        {
            if(data.get_byte(address + static_cast<uint32_t>(index)) != expected[index])
                throw RandomizerException(std::string("Dream entrance did not find ") + label + ".");
        }
    }

    void expect_long(const BinaryFile& data, uint32_t address, uint32_t expected, const char* label)
    {
        if(data.get_long_le(address) != expected)
            throw RandomizerException(std::string("Dream entrance did not find ") + label + ".");
    }

    void expect_word(const BinaryFile& data, uint32_t address, uint16_t expected, const char* label)
    {
        if(data.get_word_le(address) != expected)
            throw RandomizerException(std::string("Dream entrance did not find ") + label + ".");
    }

    uint32_t tile_address(const BinaryFile& data, uint32_t room, int x, int y)
    {
        const uint32_t block = room + data.get_long_le(room + 4);
        if(data.get_byte(block) != 52 || data.get_byte(block + 1) != 60)
            throw RandomizerException("Dream entrance found a map that is not the vanilla size.");
        return block + 4 + 256 * 6 + static_cast<uint32_t>(x + y * 52) * 8u;
    }

    void expect_open_tile(const BinaryFile& data, uint32_t room, int x, int y, uint8_t height)
    {
        const uint32_t tile = tile_address(data, room, x, y);
        if(data.get_byte(tile) != 0 || data.get_byte(tile + 3) != height)
            throw RandomizerException("Dream entrance did not find an open tile for a sign.");
    }

    void expect_tile_free(const BinaryFile& data, uint32_t entity, uint8_t x, uint8_t y)
    {
        uint32_t at = entity;
        for(int index = 0; index < 128; ++index)
        {
            if(data.get_byte(at + 2) == 0 && data.get_byte(at + 3) == 0)
                return;
            if(data.get_byte(at + 7) == x && data.get_byte(at + 8) == y)
                throw RandomizerException("Dream entrance found a sign tile that is already occupied.");
            at += ENTITY_BYTES;
        }
        throw RandomizerException("Dream entrance did not find the end of an entity list.");
    }

    void slide(BinaryFile& data, uint32_t source, uint32_t shift, uint32_t size)
    {
        std::memmove(data.buffer_pointer() + source + shift,
                     data.buffer_pointer() + source,
                     size);
    }

    void shift_script_offsets(BinaryFile& data)
    {
        // Tables A-F sit before the insert. A script offset is a displacement
        // from the code base. Every vanilla script in Inoa starts at or after
        // that insert and ends before the entity list, so each one moves by
        // the interact insert. A zero slot is unused.
        constexpr uint32_t RANGES[][2] = {
            {0x5C4, 0x5C8},
            {0x5C8, 0x5D8},
            {0x5D8, 0x5E4},
            {0x5E4, 0x5E6},
            {0x5E6, 0x5E8},
            {0x5E8, 0x5F4},
        };
        constexpr uint16_t CODE_END = 0x310;
        for(const auto& range : RANGES)
        {
            for(uint32_t at = range[0]; at < range[1]; at += 2)
            {
                const uint16_t offset = data.get_word_le(INOA_SI + at);
                if(offset == 0)
                    continue;
                if(offset < 0x30 || offset >= CODE_END)
                    throw RandomizerException("Dream entrance found an Inoa script outside the moved code.");
                data.set_word_le(INOA_SI + at, static_cast<uint16_t>(offset + F_SHIFT));
            }
        }
    }

    void retarget_sprites(BinaryFile& data, uint32_t si, uint32_t shift,
                          uint32_t moved_begin, uint32_t moved_end, int expected, const char* label)
    {
        int moved = 0;
        for(uint32_t index = 0; index < SPRITE_SLOTS; ++index)
        {
            const uint32_t slot = si + 0x30 + index * 4;
            const uint32_t offset = data.get_long_le(slot);
            if(offset == 0 || offset == 0xFFFFFFFFu)
                continue;
            if(offset < moved_begin || offset >= moved_end)
                throw RandomizerException(std::string("Dream entrance found a sprite record outside ") + label + ".");

            const uint32_t record = si + offset + shift;
            uint32_t previous = offset + 0x20;
            for(int word = 0; word < 4; ++word)
            {
                const uint32_t pointer = data.get_long_le(record + static_cast<uint32_t>(word) * 4u);
                if(word == 0 && pointer != offset + 0x20)
                    throw RandomizerException(std::string("Dream entrance found a sprite record whose header is not in place on ") + label + ".");
                if(pointer < previous || pointer >= moved_end)
                    throw RandomizerException(std::string("Dream entrance found a sprite pointer outside ") + label + ".");
                previous = pointer;
                data.set_long_le(record + static_cast<uint32_t>(word) * 4u, pointer + shift);
            }
            data.set_long_le(slot, offset + shift);
            ++moved;
        }
        if(moved != expected)
            throw RandomizerException(std::string("Dream entrance did not find the vanilla sprite records on ") + label + ".");
    }

    // The 257 sprite slots end at SI+0x434. SI+0x10 points at the words
    // that follow: effect-animation offsets, terminated by zero. They name
    // bytes this patch slides, and the sprite retarget does not see them.
    // The loader adds each offset to the sprite-info base. A stale offset
    // selects the bytes just before the animation, the effect interpreter
    // reads an illegal opcode, and it calls the BIOS. The load never returns.
    void shift_effect_anims(BinaryFile& data, uint32_t si,
                            uint32_t moved_begin, uint32_t mid_shift,
                            uint32_t sheet_begin, uint32_t tail_shift,
                            int expected, const char* label)
    {
        const uint32_t table = data.get_long_le(si + 0x10);
        if(table == 0 || table >= moved_begin)
            throw RandomizerException(std::string("Dream entrance did not find the effect animation table on ") + label + ".");

        int count = 0;
        for(uint32_t cursor = si + table; ; cursor += 4)
        {
            const uint32_t offset = data.get_long_le(cursor);
            if(offset == 0)
                break;
            if(offset < moved_begin)
                throw RandomizerException(std::string("Dream entrance found an effect animation before the insert on ") + label + ".");
            const uint32_t shift = offset >= sheet_begin ? tail_shift : mid_shift;
            data.set_long_le(cursor, offset + shift);
            ++count;
            if(count > expected)
                throw RandomizerException(std::string("Dream entrance found too many effect animations on ") + label + ".");
        }
        if(count != expected)
            throw RandomizerException(std::string("Dream entrance did not find the vanilla effect animations on ") + label + ".");
    }

    void write_sign(BinaryFile& data, uint32_t address, uint8_t x, uint8_t y, uint8_t z, uint8_t script_index)
    {
        const uint8_t sign[] = {
            0x00, 0x00, 0x33, 0x3B,
            0x01, 0x40, 0xFE,
            x, y, z,
            0x00, 0x00, 0x00, 0x00, 0x00,
            script_index,
            0x00, 0x00, 0x00, 0x00
        };
        static_assert(sizeof(sign) == ENTITY_BYTES);
        data.set_bytes(address, sign, sizeof(sign));
    }

    void expect_inoa(const BinaryFile& data)
    {
        if(data.get_long_le(MAP_TABLE + MAP_INOA_RANDOMIZER * 4) != INOA
           || data.get_long_le(MAP_TABLE + (MAP_INOA_RANDOMIZER + 1) * 4) != INOA_END)
            throw RandomizerException("Dream entrance did not find vanilla Inoa.");

        expect_long(data, INOA + 16, INOA_SHEET_OFF, "the Inoa sprite sheet offset");
        expect_long(data, INOA + 20, INOA_SCROLL_OFF, "the Inoa scroll offset");
        expect_long(data, INOA + 24, INOA_STRINGS_OFF, "the Inoa string offset");
        expect_long(data, INOA_SI + 0, 0x8D4, "the Inoa entity pointer");
        expect_long(data, INOA_SI + 4, 0xA40, "the Inoa effect pointer");
        expect_long(data, INOA_SI + 8, 0xA8C, "the Inoa map-event pointer");
        expect_long(data, INOA_SI + 0x10, 0x434, "the Inoa effect-animation pointer");
        expect_long(data, INOA_SI + 0x434, 0xAC8, "the first Inoa effect animation");
        expect_long(data, INOA_SI + 0x438, 0xB1C, "the second Inoa effect animation");
        expect_long(data, INOA_SI + 0x43C, 0, "the end of the Inoa effect animations");
        expect_word(data, INOA_SI + 0x5E8, 0, "an empty first Inoa interact slot");
        expect_word(data, F_INSERT - 2, 0x0308, "the last vanilla Inoa interact script");

        constexpr uint8_t ZEROS[TAIL_SHIFT] = {};
        expect_bytes(data, INOA_END - TAIL_SHIFT, ZEROS, TAIL_SHIFT, "the zero tail of Inoa");

        expect_open_tile(data, INOA, 4, 33, 0x0A);
        expect_open_tile(data, INOA, 45, 52, 0x01);
        expect_open_tile(data, INOA, 16, 52, 0x01);
        expect_open_tile(data, INOA, 27, 54, 0x01);
        expect_open_tile(data, INOA, 13, 33, 0x0A);
        expect_open_tile(data, INOA, 46, 36, 0x03);
        expect_open_tile(data, INOA, 3, 33, 0x0A);
        expect_tile_free(data, INOA_SI + 0x8D4, 8, 66);
        expect_tile_free(data, INOA_SI + 0x8D4, 90, 104);
        expect_tile_free(data, INOA_SI + 0x8D4, 32, 104);
        expect_tile_free(data, INOA_SI + 0x8D4, 54, 108);
        expect_tile_free(data, INOA_SI + 0x8D4, 26, 66);
        expect_tile_free(data, INOA_SI + 0x8D4, 92, 72);
        expect_tile_free(data, INOA_SI + 0x8D4, 6, 66);

        RoomStrings strings(MAP_INOA_RANDOMIZER, data);
        if(strings.string(WENDELL_STRING) != "" || strings.string(KLINE_STRING) != ""
           || strings.string(BONAIRE_STRING) != "" || strings.string(BONAIRE_NEED_STRING) != ""
           || strings.string(MEIA_STRING) != "" || strings.string(MEIA_NEED_STRING) != ""
           || strings.string(GILES_STRING) != "" || strings.string(GILES_NEED_STRING) != ""
           || strings.string(ELENE_STRING) != "" || strings.string(ELENE_NEED_STRING) != ""
           || strings.string(NESTUS_STRING) != "" || strings.string(NESTUS_NEED_STRING) != "")
            throw RandomizerException("Dream entrance did not find empty Inoa sign strings.");
    }

    void place_inoa_signs(BinaryFile& data)
    {
        expect_inoa(data);

        // The sheet moves farther than the bytes in front of it. Move it
        // first so the later moves still read the original bytes.
        slide(data, INOA_SHEET, TAIL_SHIFT, INOA_END - INOA_SHEET - TAIL_SHIFT);
        slide(data, INOA_ENTITY_END, MID_SHIFT, INOA_SHEET - INOA_ENTITY_END);
        slide(data, F_INSERT, F_SHIFT, INOA_ENTITY_END - F_INSERT);

        shift_script_offsets(data);
        data.set_word_le(F_INSERT, WENDELL_OFFSET);
        data.set_word_le(F_INSERT + 2, KLINE_OFFSET);
        data.set_word_le(F_INSERT + 4, BONAIRE_OFFSET);
        data.set_word_le(F_INSERT + 6, MEIA_OFFSET);
        data.set_word_le(F_INSERT + 8, GILES_OFFSET);
        data.set_word_le(F_INSERT + 10, ELENE_OFFSET);
        data.set_word_le(F_INSERT + 12, NESTUS_OFFSET);
        for(uint32_t at = F_INSERT + INOA_SIGNS * 2; at < F_INSERT + F_SHIFT; ++at)
            data.set_byte(at, 0);

        write_sign(data, INOA_ENTITY_END + F_SHIFT, 8, 66, 20, 0x86);
        write_sign(data, INOA_ENTITY_END + F_SHIFT + ENTITY_BYTES, 90, 104, 2, 0x87);
        write_sign(data, INOA_ENTITY_END + F_SHIFT + ENTITY_BYTES * 2, 32, 104, 2, 0x88);
        write_sign(data, INOA_ENTITY_END + F_SHIFT + ENTITY_BYTES * 3, 54, 108, 2, 0x89);
        write_sign(data, INOA_ENTITY_END + F_SHIFT + ENTITY_BYTES * 4, 26, 66, 20, 0x8A);
        write_sign(data, INOA_ENTITY_END + F_SHIFT + ENTITY_BYTES * 5, 92, 72, 6, 0x8B);
        write_sign(data, INOA_ENTITY_END + F_SHIFT + ENTITY_BYTES * 6, 6, 66, 20, 0x8C);
        data.set_bytes(INOA_SCRIPT, dream_signs::WENDELL_SCRIPT.data(), dream_signs::WENDELL_SCRIPT.size());
        data.set_bytes(INOA_SCRIPT + dream_signs::WENDELL_SCRIPT.size(),
                       dream_signs::KLINE_SCRIPT.data(), dream_signs::KLINE_SCRIPT.size());
        data.set_bytes(INOA_SCRIPT + dream_signs::WENDELL_SCRIPT.size() + dream_signs::KLINE_SCRIPT.size(),
                       dream_signs::BONAIRE_SCRIPT.data(), dream_signs::BONAIRE_SCRIPT.size());
        data.set_bytes(INOA_SCRIPT + dream_signs::WENDELL_SCRIPT.size() + dream_signs::KLINE_SCRIPT.size()
                           + dream_signs::BONAIRE_SCRIPT.size(),
                       dream_signs::MEIA_SCRIPT.data(), dream_signs::MEIA_SCRIPT.size());
        data.set_bytes(INOA_SCRIPT + dream_signs::WENDELL_SCRIPT.size() + dream_signs::KLINE_SCRIPT.size()
                           + dream_signs::BONAIRE_SCRIPT.size() + dream_signs::MEIA_SCRIPT.size(),
                       dream_signs::GILES_SCRIPT.data(), dream_signs::GILES_SCRIPT.size());
        data.set_bytes(INOA_SCRIPT + dream_signs::WENDELL_SCRIPT.size() + dream_signs::KLINE_SCRIPT.size()
                           + dream_signs::BONAIRE_SCRIPT.size() + dream_signs::MEIA_SCRIPT.size()
                           + dream_signs::GILES_SCRIPT.size(),
                       dream_signs::ELENE_SCRIPT.data(), dream_signs::ELENE_SCRIPT.size());
        data.set_bytes(INOA_SCRIPT + dream_signs::WENDELL_SCRIPT.size() + dream_signs::KLINE_SCRIPT.size()
                           + dream_signs::BONAIRE_SCRIPT.size() + dream_signs::MEIA_SCRIPT.size()
                           + dream_signs::GILES_SCRIPT.size() + dream_signs::ELENE_SCRIPT.size(),
                       dream_signs::NESTUS_SCRIPT.data(), dream_signs::NESTUS_SCRIPT.size());
        for(uint32_t at = INOA_SCRIPT + INOA_SCRIPT_BYTES; at < INOA_SHEET + TAIL_SHIFT; ++at)
            data.set_byte(at, 0);

        data.set_long_le(INOA_SI + 0, 0x8D4 + F_SHIFT);
        data.set_long_le(INOA_SI + 4, 0xA40 + MID_SHIFT);
        data.set_long_le(INOA_SI + 8, 0xA8C + MID_SHIFT);
        data.set_long_le(INOA + 16, INOA_SHEET_OFF + TAIL_SHIFT);
        data.set_long_le(INOA + 20, INOA_SCROLL_OFF + TAIL_SHIFT);
        data.set_long_le(INOA + 24, INOA_STRINGS_OFF + TAIL_SHIFT);
        retarget_sprites(data, INOA_SI, MID_SHIFT, 0xA3C, INOA_SPRITE_END, INOA_SPRITES, "Inoa");
        shift_effect_anims(data, INOA_SI, INOA_ENTITY_END - INOA_SI, MID_SHIFT,
                           INOA_SPRITE_END, TAIL_SHIFT, 2, "Inoa");

        RoomStrings strings(MAP_INOA_RANDOMIZER, data);
        strings.string(WENDELL_STRING) = dream_signs::WENDELL_TEXT;
        strings.string(KLINE_STRING) = dream_signs::KLINE_TEXT;
        strings.string(BONAIRE_STRING) = dream_signs::BONAIRE_TEXT;
        strings.string(BONAIRE_NEED_STRING) = dream_signs::BONAIRE_NEED_TEXT;
        strings.string(MEIA_STRING) = dream_signs::MEIA_TEXT;
        strings.string(MEIA_NEED_STRING) = dream_signs::MEIA_NEED_TEXT;
        strings.string(GILES_STRING) = dream_signs::GILES_TEXT;
        strings.string(GILES_NEED_STRING) = dream_signs::GILES_NEED_TEXT;
        strings.string(ELENE_STRING) = dream_signs::ELENE_TEXT;
        strings.string(ELENE_NEED_STRING) = dream_signs::ELENE_NEED_TEXT;
        strings.string(NESTUS_STRING) = dream_signs::NESTUS_TEXT;
        strings.string(NESTUS_NEED_STRING) = dream_signs::NESTUS_NEED_TEXT;
        strings.apply_on_data(data);
    }

    void expect_olen(const BinaryFile& data)
    {
        if(data.get_long_le(MAP_TABLE + MAP_OVERWORLD_C2 * 4) != C2
           || data.get_long_le(MAP_TABLE + (MAP_OVERWORLD_C2 + 1) * 4) != C2_END)
            throw RandomizerException("Dream entrance did not find vanilla Overworld C2.");

        expect_long(data, C2 + 16, C2_SHEET_OFF, "the C2 sprite sheet offset");
        expect_long(data, C2 + 20, C2_SCROLL_OFF, "the C2 scroll offset");
        expect_long(data, C2 + 24, C2_STRINGS_OFF, "the C2 string offset");
        expect_long(data, C2_SI + 4, 0x2B18, "the C2 effect pointer");
        expect_long(data, C2_SI + 8, 0x2B64, "the C2 map-event pointer");
        expect_long(data, C2_SI + 0x10, 0x434, "the C2 effect-animation pointer");
        expect_long(data, C2_SI + 0x434, 0x2C18, "the first C2 effect animation");
        expect_long(data, C2_SI + 0x438, 0x2F9C, "the second C2 effect animation");
        expect_long(data, C2_SI + 0x43C, 0x2FE4, "the third C2 effect animation");
        expect_long(data, C2_SI + 0x440, 0, "the end of the C2 effect animations");
        expect_word(data, OLEN_SCRIPT_SLOT, 0x1AA4, "the vanilla Olen sign script");

        constexpr uint8_t OLD_SCRIPT[] = { 0x0D, 0x46, 0x00, 0xFF };
        expect_bytes(data, C2_CODES + 0x1AA4, OLD_SCRIPT, sizeof(OLD_SCRIPT), "the vanilla Olen sign script bytes");

        constexpr uint8_t SIGN[] = {
            0x00, 0x00, 0x33, 0x3B, 0x01, 0x40, 0xFE, 0x0D, 0x32, 0x02,
            0x00, 0x00, 0x00, 0x00, 0x00, 0x96, 0x00, 0x00, 0x00, 0x00
        };
        expect_bytes(data, OLEN_ENTITY, SIGN, sizeof(SIGN), "the Olen sign");

        constexpr uint8_t ZEROS[C2_SHIFT] = {};
        expect_bytes(data, C2_END - C2_SHIFT, ZEROS, C2_SHIFT, "the zero tail of Overworld C2");

        RoomStrings strings(MAP_OVERWORLD_C2, data);
        if(strings.string(OLEN_STRING) != "")
            throw RandomizerException("Dream entrance did not find an empty C2 sign string.");
    }

    void retarget_olen(BinaryFile& data)
    {
        data.set_word_le(OLEN_SCRIPT_SLOT, OLEN_OFFSET);
        data.set_long_le(C2_SI + 4, 0x2B18 + C2_SHIFT);
        data.set_long_le(C2_SI + 8, 0x2B64 + C2_SHIFT);
        data.set_long_le(C2 + 16, C2_SHEET_OFF + C2_SHIFT);
        data.set_long_le(C2 + 20, C2_SCROLL_OFF + C2_SHIFT);
        data.set_long_le(C2 + 24, C2_STRINGS_OFF + C2_SHIFT);
        retarget_sprites(data, C2_SI, C2_SHIFT, 0x2B18, C2_SPRITE_END, C2_SPRITES, "Overworld C2");
        shift_effect_anims(data, C2_SI, C2_INSERT - C2_SI, C2_SHIFT,
                           C2_SPRITE_END, C2_SHIFT, 3, "Overworld C2");

        RoomStrings strings(MAP_OVERWORLD_C2, data);
        strings.string(OLEN_STRING) = dream_signs::OLEN_TEXT;
        strings.apply_on_data(data);
    }

    void place_olen_script(BinaryFile& data)
    {
        expect_olen(data);

        slide(data, C2_INSERT, C2_SHIFT, C2_END - C2_INSERT - C2_SHIFT);
        data.set_bytes(C2_INSERT, dream_signs::OLEN_SCRIPT.data(), dream_signs::SCRIPT_BYTES);
        data.set_byte(C2_INSERT + dream_signs::SCRIPT_BYTES, 0);
        data.set_byte(C2_INSERT + dream_signs::SCRIPT_BYTES + 1, 0);
        retarget_olen(data);
    }
}

void PatchDreamEntrances::alter_datas_file(BinaryFile& data, const GameData&, const RandomizerWorld&)
{
    if(!_enabled)
        return;

    place_inoa_signs(data);
    place_olen_script(data);
}
