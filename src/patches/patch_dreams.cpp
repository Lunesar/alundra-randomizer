#include "patch_dreams.hpp"

#include "../constants/flags.hpp"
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
 *
 * Olen's nightmare still ends on its own timer. The bytes after that wait
 * swap Inoa and warp to the Mayor's house. With Dreamsanity on, the timer
 * warps back to the path beside his sign and does not set those flags.
 *
 * Wendell's dream still fights its boss the first time. The ending
 * cutscene and the warp to his house are replaced by a warp to Inoa.
 * The vanilla completion flag is not set, because the Inoa well reads it.
 * Kline, Bonaire, Giles, Meia, Elene, and Nestus do the same in place:
 * the clear warps to Inoa, and no town flag is written.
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
    constexpr int KLINE_NEED_STRING = dream_signs::KLINE_NEED_STRING;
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
    static_assert(INOA_SCRIPT_BYTES == 284);
    static_assert(MID_SHIFT == 156);
    static_assert(TAIL_SHIFT == 440);
    static_assert(INOA_SCRIPT == 0x36B3A5C);
    static_assert(WENDELL_OFFSET == 0x61E0);
    static_assert(KLINE_OFFSET == 0x61FA);
    static_assert(BONAIRE_OFFSET == 0x6230);
    static_assert(MEIA_OFFSET == 0x6254);
    static_assert(GILES_OFFSET == 0x6278);
    static_assert(ELENE_OFFSET == 0x62A8);
    static_assert(NESTUS_OFFSET == 0x62D8);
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
        if(strings.string(WENDELL_STRING) != "" || strings.string(KLINE_STRING) != "" || strings.string(KLINE_NEED_STRING) != ""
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
        strings.string(KLINE_NEED_STRING) = dream_signs::KLINE_NEED_TEXT;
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

    void put_rel(uint8_t* at, int32_t relative)
    {
        if(relative < -32768 || relative > 32767)
            throw RandomizerException("A dream exit branch does not fit in a script offset.");
        const auto encoded = static_cast<uint16_t>(relative);
        at[0] = static_cast<uint8_t>(encoded & 0xFF);
        at[1] = static_cast<uint8_t>(encoded >> 8);
    }

    void write_flag(uint8_t* at, uint8_t opcode, uint16_t flag)
    {
        at[0] = opcode;
        at[1] = static_cast<uint8_t>(flag & 0xFF);
        at[2] = static_cast<uint8_t>((flag >> 8) & 0xFF);
    }

    // ChangeMap to Inoa at (20, 20), z 10. Transition 4 and sound 0x49
    // are the dream animation. Eight bytes.
    void write_inoa_warp(uint8_t* at)
    {
        at[0] = 0x53;
        at[1] = static_cast<uint8_t>(MAP_INOA_RANDOMIZER & 0xFF);
        at[2] = static_cast<uint8_t>((MAP_INOA_RANDOMIZER >> 8) & 0xFF);
        at[3] = 20;
        at[4] = 20;
        at[5] = 10;
        at[6] = dream_signs::DREAM_TRANSITION;
        at[7] = dream_signs::DREAM_SOUND;
    }

    // Map 362 script B[2] waits for the Murgg ambush, then waits 5 * 120
    // frames. That wait is the timer. The next 31 bytes take control, show
    // text 130, SetMapVariant Inoa 162 to 364, FlagOff 0x00CC, FlagOn
    // 0x00CD, and ChangeMap to map 366, the Mayor's house where Olen dies.
    // Flag 0x00CD is what sends Jess to make the Bomb. None of that runs.
    //
    // The replacement stays the same length, so map 362 does not slide and
    // the falcon chest at 0x4F9F570 stays where it is. Tile (8, 25) on
    // Overworld C2 is the open path one tile east of the sign: walk 0,
    // height 0, wall -1. The door portal is (5, 25), so landing there would
    // walk back into the house. z is 0 because that path's height is 0.
    // Transition 4 and sound 0x49 are the dream animation. PlayerGainControl
    // runs first because this tail is what used to freeze Alundra for the
    // cutscene, and the Mayor's house was what gave control back.
    void leave_olens_nightmare(BinaryFile& data)
    {
        constexpr uint32_t TIMER = 0x4F9F215;
        constexpr uint32_t EXIT = 0x4F9F21F;
        constexpr uint8_t TIMER_BYTES[] = {
            0x37, 0x78, 0x37, 0x78, 0x37, 0x78, 0x37, 0x78, 0x37, 0x78
        };
        constexpr uint8_t DEATH[] = {
            0x10,
            0x0D, 0x82, 0x00,
            0x39,
            0x1A, 0x00,
            0x37, 0x3C,
            0x00,
            0x38, 0xA2, 0x00, 0x6C, 0x01,
            0x00,
            0x06, 0xCC, 0x00,
            0x05, 0xCD, 0x00,
            0x00,
            0x53, 0x6E, 0x01, 0x07, 0x14, 0x01, 0x04, 0x49
        };
        static_assert(sizeof(DEATH) == 31);
        static_assert(MAP_OVERWORLD_C2 == 10);

        expect_bytes(data, TIMER, TIMER_BYTES, sizeof(TIMER_BYTES), "Olen's nightmare timer");
        expect_bytes(data, EXIT, DEATH, sizeof(DEATH), "the vanilla Olen death cutscene");

        uint8_t leave[sizeof(DEATH)] = {
            0x11,
            0x53,
            static_cast<uint8_t>(MAP_OVERWORLD_C2 & 0xFF),
            static_cast<uint8_t>((MAP_OVERWORLD_C2 >> 8) & 0xFF),
            8, 25, 0,
            dream_signs::DREAM_TRANSITION,
            dream_signs::DREAM_SOUND,
            0xFF,
        };
        for(size_t index = 10; index < sizeof(leave); ++index)
            leave[index] = 0x01;
        data.set_bytes(EXIT, leave, sizeof(leave));
    }

    // Map 44 script B[5] waits until Alundra stands on the boss tile
    // (x=10, y=19 to 20), plays the intro, and fights until the boss
    // entities are gone. The next 84 bytes are the ending: dialog 134,
    // FlagOn 0x0663, and ChangeMap to map 179, his house. Map 44 has no
    // SetMapVariant. The house warp is what would play the post-dream
    // cutscene. Flag 0x0663 is what the Inoa well (map 475) reads to pick
    // a story line, so it is not set. Flag 0x0667 is spare.
    //
    // The replacement stays the same length, so map 44 does not slide and
    // the chests stay where they are. After the boss is gone, Alundra
    // gains control and ChangeMaps to Inoa at (20, 20), z 10, the tile
    // the A3 sign lands on. Transition 4 and sound 0x49 are the dream
    // animation. The End at 0xB0041F stays, and B[6] on the next byte is
    // left alone.
    //
    // The 11-byte area wait at the start of B[5] becomes a jump to a copy
    // of that wait, placed after the new warp's End. Nothing else branches
    // into those 11 bytes. If 0x0667 is already on, the copy warps out
    // instead of starting the fight. The fight bytes between the two edits
    // stay as they are, so the first visit still plays the battle. The
    // levers only work once 0x0661 is on, and B[3] skips the eight-slime
    // ambush once 0x0662 is on, so both stay in their later-visit state
    // on a return trip.
    void leave_wendells_dream(BinaryFile& data)
    {
        constexpr uint32_t GATE = 0xB00324;
        constexpr uint32_t FIGHT = 0xB0032F;
        constexpr uint32_t EXIT = 0xB003CB;
        constexpr uint32_t EXIT_BYTES = 0xB0041F - EXIT;
        const uint16_t BEATEN = FLAG_WENDELLS_DREAM_BOSS.event_code();
        constexpr uint32_t LEAVE_BYTES = 13;
        constexpr uint32_t CHECK_AT = LEAVE_BYTES;
        constexpr uint32_t FLAG_AT = 24;
        constexpr uint32_t GOTO_AT = 29;
        constexpr uint8_t AREA[] = {
            0x00,
            0x3B, 0x0A, 0x0A, 0x13, 0x14, 0x08, 0x12,
            0x04, 0xF8, 0xFF
        };
        constexpr uint8_t ENDING[] = {
            0x37, 0x14,
            0x00,
            0x78, 0x55, 0x00, 0x00,
            0x69, 0xA8, 0x00, 0x00, 0x01, 0x80, 0x00,
            0x37, 0x28,
            0x5A, 0x10, 0x60,
            0x00,
            0x37, 0x28,
            0x5C, 0x10, 0x85, 0x01,
            0x39,
            0x37, 0x14,
            0x86, 0x10, 0x78, 0x00,
            0xBD, 0xD0, 0x01,
            0x37, 0x64,
            0x2E, 0x10,
            0x00,
            0x37, 0x28,
            0x67, 0x81,
            0x37, 0x3C,
            0x00, 0x00,
            0x09, 0x18,
            0x37, 0x3C,
            0x09, 0x08,
            0x37, 0x3C,
            0x09, 0x18,
            0x37, 0x3C,
            0x09, 0x00,
            0x37, 0x3C,
            0x00,
            0x0D, 0x86, 0x01,
            0x39,
            0x00,
            0x05, 0x63, 0x06,
            0x53, 0xB3, 0x00, 0x11, 0x07, 0x01, 0x04, 0x49,
            0x00, 0x00
        };
        static_assert(sizeof(AREA) == 11);
        static_assert(FIGHT == GATE + sizeof(AREA));
        static_assert(sizeof(ENDING) == EXIT_BYTES);
        static_assert(EXIT_BYTES == 84);
        static_assert(CHECK_AT + sizeof(AREA) == FLAG_AT);
        static_assert(FLAG_AT + 5 == GOTO_AT);
        static_assert(GOTO_AT + 3 <= EXIT_BYTES);
        static_assert(MAP_INOA_RANDOMIZER == 241);
        static_assert(MAP_INOA_RANDOMIZER == 0x00F1);

        constexpr uint8_t FIGHT_HEAD[] = { 0x10 };
        constexpr uint8_t SCRIPT_END[] = { 0xFF };
        expect_bytes(data, GATE, AREA, sizeof(AREA), "Wendell's boss area check");
        expect_bytes(data, FIGHT, FIGHT_HEAD, sizeof(FIGHT_HEAD), "Wendell's boss fight");
        expect_bytes(data, EXIT, ENDING, sizeof(ENDING), "the vanilla Wendell ending cutscene");
        expect_bytes(data, EXIT + EXIT_BYTES, SCRIPT_END, sizeof(SCRIPT_END), "the end of Wendell's boss script");

        auto put_rel = [](uint8_t* at, int32_t relative)
        {
            if(relative < -32768 || relative > 32767)
                throw RandomizerException("Wendell's dream branch does not fit in a script offset.");
            const auto encoded = static_cast<uint16_t>(relative);
            at[0] = static_cast<uint8_t>(encoded & 0xFF);
            at[1] = static_cast<uint8_t>(encoded >> 8);
        };

        uint8_t leave[EXIT_BYTES];
        for(size_t index = 0; index < sizeof(leave); ++index)
            leave[index] = 0x01;
        leave[0] = 0x05;
        leave[1] = static_cast<uint8_t>(BEATEN & 0xFF);
        leave[2] = static_cast<uint8_t>((BEATEN >> 8) & 0xFF);
        leave[3] = 0x11;
        leave[4] = 0x53;
        leave[5] = static_cast<uint8_t>(MAP_INOA_RANDOMIZER & 0xFF);
        leave[6] = static_cast<uint8_t>((MAP_INOA_RANDOMIZER >> 8) & 0xFF);
        leave[7] = 20;
        leave[8] = 20;
        leave[9] = 10;
        leave[10] = dream_signs::DREAM_TRANSITION;
        leave[11] = dream_signs::DREAM_SOUND;
        leave[12] = 0xFF;
        for(size_t index = 0; index < sizeof(AREA); ++index)
            leave[CHECK_AT + index] = AREA[index];
        leave[FLAG_AT] = 0x30;
        leave[FLAG_AT + 1] = leave[1];
        leave[FLAG_AT + 2] = leave[2];
        put_rel(leave + FLAG_AT + 3, -static_cast<int32_t>(FLAG_AT));
        leave[GOTO_AT] = 0x02;
        put_rel(leave + GOTO_AT + 1,
                static_cast<int32_t>(FIGHT) - static_cast<int32_t>(EXIT + GOTO_AT));

        uint8_t gate[sizeof(AREA)];
        gate[0] = 0x02;
        put_rel(gate + 1, static_cast<int32_t>(EXIT + CHECK_AT) - static_cast<int32_t>(GATE));
        for(size_t index = 3; index < sizeof(gate); ++index)
            gate[index] = 0x01;

        data.set_bytes(GATE, gate, sizeof(gate));
        data.set_bytes(EXIT, leave, sizeof(leave));
    }

    // Map 44 script C[17] is Wendell. Unlike the five slimes, it has no
    // early exit: it starts by waiting for 0x80B4, a cue one of the slimes
    // only sets during the scene that sets 0x0661. Once that scene is
    // skipped, he would wait there at (168, 216) instead of standing at
    // (168, 224), where a finished scene leaves him. The boss appears next
    // to him. The first three bytes become a jump to 0xB007A4, where he
    // waits for 0x0661 and then takes that spot, so he is there on every
    // load. A script offset is relative to its own opcode, so the jump is
    // 0xB007A4 - 0xB0075C = 0x48. The edit keeps its length, so map 44
    // does not slide.
    void place_wendell_after_slimes_scene(BinaryFile& data)
    {
        constexpr uint32_t WENDELL = 0xB0075C;
        constexpr uint32_t AFTER_SCENE = 0xB007A4;
        constexpr uint8_t WAIT[] = { 0x36, 0xB4, 0x80 };
        constexpr uint8_t POST_SCENE[] = { 0x36, 0x61, 0x06 };
        static_assert(AFTER_SCENE - WENDELL == 0x48);

        expect_bytes(data, WENDELL, WAIT, sizeof(WAIT), "Wendell's wait at the start of his scene");
        expect_bytes(data, AFTER_SCENE, POST_SCENE, sizeof(POST_SCENE), "Wendell's spot after his scene");

        uint8_t jump[sizeof(WAIT)] = { 0x02, 0x00, 0x00 };
        put_rel(jump + 1, static_cast<int32_t>(AFTER_SCENE) - static_cast<int32_t>(WENDELL));
        data.set_bytes(WENDELL, jump, sizeof(jump));
    }

    // Map 47 script B[1] runs on the boss rectangle (0, 0)–(19, 34).
    // While 0x012B is on, the opening test jumps to End and the visit
    // never warps, so a return trip would be stuck in the room. The
    // clear sets 0x012B and ChangeMaps to map 196, his house. The house
    // reads 0x012B. Flag 0x066B is spare. The opening test now reads
    // 0x066B and jumps to the warp. The first visit still fights. A
    // later visit warps on entering that rectangle. Maps 41 and 42 are
    // not touched, and map 47 does not slide.
    //
    // When the boss is gone, the call at 0xB911C8 plays the victory
    // fanfare at 0xB911EB and returns control. FlagOn 0x83F7 then lets
    // the player talk to Bonaire, and B[1] waits until the closing scene
    // has removed entity 3. That FlagOn becomes a jump to the exit, so
    // the warp follows the fanfare. The skipped scene only sets
    // temporary flags.
    //
    // A Break sits before ChangeMap. The portal from map 41 lands at
    // (10, 27), inside the rectangle, so a later visit reaches this tail
    // during the map loader's setup pass. The loader clears any ChangeMap
    // request made in that pass, which left the player in an empty room.
    // The Break moves the warp to the next frame, as on map 449.
    void leave_bonaires_dream(BinaryFile& data)
    {
        constexpr uint32_t GATE = 0xB91164;
        constexpr uint32_t FANFARE = 0xB911C8;
        constexpr uint32_t AFTER_FANFARE = 0xB911CC;
        constexpr uint32_t EXIT = 0xB911D7;
        constexpr uint32_t EXIT_BYTES = 15;
        const uint16_t BEATEN = FLAG_BONAIRES_DREAM_BOSS.event_code();
        constexpr uint8_t GATE_BYTES[] = { 0x30, 0x2B, 0x01, 0x82, 0x00 };
        constexpr uint8_t ENDING[] = {
            0x05, 0x2B, 0x01,
            0x37, 0x78,
            0x53, 0xC4, 0x00, 0x06, 0x29, 0x01, 0x04, 0x49,
            0x00, 0x00
        };
        constexpr uint8_t FANFARE_BYTES[] = {
            0x78, 0x23, 0x00,
            0x00,
            0x05, 0xF7, 0x83,
            0x00, 0x00,
            0x2C, 0x03,
            0x04, 0xFD, 0xFF,
            0x00
        };
        static_assert(sizeof(GATE_BYTES) == 5);
        static_assert(sizeof(ENDING) == EXIT_BYTES);
        static_assert(FANFARE + 4 == AFTER_FANFARE);
        static_assert(FANFARE + sizeof(FANFARE_BYTES) == EXIT);
        constexpr uint8_t SCRIPT_END[] = { 0xFF };
        expect_bytes(data, GATE, GATE_BYTES, sizeof(GATE_BYTES), "Bonaire's boss flag test");
        expect_bytes(data, FANFARE, FANFARE_BYTES, sizeof(FANFARE_BYTES), "Bonaire's scene after the fanfare");
        expect_bytes(data, EXIT, ENDING, sizeof(ENDING), "the vanilla Bonaire house warp");
        expect_bytes(data, EXIT + EXIT_BYTES, SCRIPT_END, sizeof(SCRIPT_END), "the end of Bonaire's boss script");

        uint8_t gate[sizeof(GATE_BYTES)];
        write_flag(gate, 0x30, BEATEN);
        put_rel(gate + 3, static_cast<int32_t>(EXIT) - static_cast<int32_t>(GATE));

        uint8_t skip[3] = { 0x02, 0x00, 0x00 };
        put_rel(skip + 1, static_cast<int32_t>(EXIT) - static_cast<int32_t>(AFTER_FANFARE));

        uint8_t leave[EXIT_BYTES];
        for(size_t index = 0; index < sizeof(leave); ++index)
            leave[index] = 0x01;
        write_flag(leave, 0x05, BEATEN);
        leave[3] = 0x11;
        leave[4] = 0x00;
        write_inoa_warp(leave + 5);
        leave[13] = 0xFF;

        data.set_bytes(GATE, gate, sizeof(gate));
        data.set_bytes(AFTER_FANFARE, skip, sizeof(skip));
        data.set_bytes(EXIT, leave, sizeof(leave));
    }

    // Giles has two vanilla leaves, and both go to map 240, his house.
    // The house reads 0x011C. Both replacements record spare flag 0x066C
    // and warp to Inoa. The house flag stays clear.
    //
    // On map 107, B[2] is the south tile. Stepping on it is a clear on
    // its own, even while entity 0 is still alive. B[1] is 14 bytes. The
    // flag test fits once the opening double pulse is a single Activate,
    // using the spare byte after its End. The 240-frame pulse stays, so
    // the fight still restarts entity 0 on that timer. When 0x066C is
    // already on, B[1] destroys entity 0. The south tile then warps to
    // Inoa.
    //
    // Map 449 is the Soul Leech, reached from a portal on map 106. B[1]
    // covers the whole room. It waits for 0x800B, which the talk sets,
    // then fights. The death tail used to ChangeMap to map 240 at (5, 44).
    // It now records 0x066C and warps to Inoa. The opening wait becomes a
    // call to a copy parked after that warp's End, so a later visit leaves
    // before the fight. LoadBgm at 0x61B2547 and B[2] at 0x61B25AC stay.
    // The instruction before the death loop already returned control, and
    // this tail leaves that as it is.
    //
    // A Break sits between FlagOn and ChangeMap. The map loader runs every
    // map script once while it sets the map up, then clears any ChangeMap
    // request made during that pass. B[1] covers the whole room, so a
    // later visit reaches this tail in that pass. Without the Break the
    // warp is dropped and B[1] ends. Talking to Giles then takes control
    // away, and nothing is left to give it back. The Break moves the warp
    // to the next frame, where the game acts on it.
    //
    // The 23 bytes had no room for that Break. Opcode 0x78 is a call: it
    // remembers the address after itself and jumps. Opcode 0x7D returns
    // there in one byte instead of a three-byte Goto. The call sits right
    // before LoadBgm, so the return lands on it. The remembered address
    // belongs to B[1] and lasts across the talk wait. Vanilla B[1] used
    // the same pair to call B[3], which waits for hundreds of frames.
    void leave_giles_dream(BinaryFile& data)
    {
        constexpr uint32_t SPAWN = 0x1994630;
        constexpr uint32_t SPAWN_BYTES = 15;
        constexpr uint32_t EXIT = 0x199464C;
        constexpr uint32_t EXIT_BYTES = 15;
        const uint16_t BEATEN = FLAG_GILES_DREAM_BOSS.event_code();
        constexpr uint32_t DESTROY_AT = 12;
        constexpr uint32_t LOOP_AT = 9;
        constexpr uint8_t SPAWNING[] = {
            0x37, 0x0A,
            0x2D, 0x00,
            0x37, 0x1E,
            0x2D, 0x00,
            0x37, 0xF0,
            0x02, 0xF6, 0xFF,
            0xFF,
            0x00
        };
        constexpr uint8_t ENDING[] = {
            0x05, 0x1C, 0x01,
            0x10,
            0x1A, 0x00,
            0x53, 0xF0, 0x00, 0x05, 0x2C, 0x01, 0x00, 0x00,
            0x00
        };
        static_assert(sizeof(SPAWNING) == SPAWN_BYTES);
        static_assert(sizeof(ENDING) == EXIT_BYTES);
        static_assert(DESTROY_AT == 12);
        static_assert(LOOP_AT + 3 == DESTROY_AT);
        constexpr uint8_t SCRIPT_END[] = { 0xFF };
        expect_bytes(data, SPAWN, SPAWNING, sizeof(SPAWNING), "Giles's boss spawn loop");
        expect_bytes(data, EXIT, ENDING, sizeof(ENDING), "the vanilla Giles house warp");
        expect_bytes(data, EXIT + EXIT_BYTES, SCRIPT_END, sizeof(SCRIPT_END), "the end of Giles's exit script");

        uint8_t spawn[SPAWN_BYTES];
        write_flag(spawn, 0x30, BEATEN);
        put_rel(spawn + 3, static_cast<int32_t>(DESTROY_AT));
        spawn[5] = 0x2D;
        spawn[6] = 0x00;
        spawn[7] = 0x37;
        spawn[8] = 0xF0;
        spawn[9] = 0x02;
        put_rel(spawn + 10, -static_cast<int32_t>(LOOP_AT));
        spawn[12] = 0x2E;
        spawn[13] = 0x00;
        spawn[14] = 0xFF;

        uint8_t leave[EXIT_BYTES];
        for(size_t index = 0; index < sizeof(leave); ++index)
            leave[index] = 0x01;
        write_flag(leave, 0x05, BEATEN);
        leave[3] = 0x11;
        write_inoa_warp(leave + 4);
        leave[12] = 0xFF;

        data.set_bytes(SPAWN, spawn, sizeof(spawn));
        data.set_bytes(EXIT, leave, sizeof(leave));

        constexpr uint32_t BOSS_GATE = 0x61B2544;
        constexpr uint32_t BOSS_LOAD = 0x61B2547;
        constexpr uint32_t BOSS_EXIT = 0x61B2595;
        constexpr uint32_t BOSS_EXIT_BYTES = 23;
        constexpr uint32_t BOSS_CAVE = 13;
        constexpr uint8_t BOSS_WAIT[] = { 0x36, 0x0B, 0x80 };
        constexpr uint8_t BOSS_ENDING[] = {
            0x00,
            0x78, 0x3D, 0x00, 0x05,
            0x1C, 0x01,
            0x10,
            0x1A, 0x00,
            0x53, 0xF0, 0x00, 0x05, 0x2C, 0x01, 0x04, 0x49,
            0x00,
            0xFF,
            0x00, 0x00, 0x00
        };
        static_assert(sizeof(BOSS_WAIT) == 3);
        static_assert(sizeof(BOSS_ENDING) == BOSS_EXIT_BYTES);
        static_assert(BOSS_LOAD == BOSS_GATE + sizeof(BOSS_WAIT));
        static_assert(BOSS_CAVE + 5 + 3 + 1 + 1 == BOSS_EXIT_BYTES);
        constexpr uint8_t BOSS_NEXT[] = { 0x00, 0x2C, 0x00 };
        expect_bytes(data, BOSS_GATE, BOSS_WAIT, sizeof(BOSS_WAIT), "the Soul Leech's talk wait");
        expect_bytes(data, BOSS_EXIT, BOSS_ENDING, sizeof(BOSS_ENDING), "the vanilla Giles house warp");
        expect_bytes(data, BOSS_EXIT + BOSS_EXIT_BYTES, BOSS_NEXT, sizeof(BOSS_NEXT), "the script after the Soul Leech");

        uint8_t boss_gate[sizeof(BOSS_WAIT)];
        boss_gate[0] = 0x78;
        put_rel(boss_gate + 1, static_cast<int32_t>(BOSS_EXIT + BOSS_CAVE) - static_cast<int32_t>(BOSS_GATE));

        uint8_t boss[BOSS_EXIT_BYTES] = {};
        write_flag(boss, 0x05, BEATEN);
        boss[3] = 0x00;
        write_inoa_warp(boss + 4);
        boss[12] = 0xFF;
        write_flag(boss + BOSS_CAVE, 0x30, BEATEN);
        put_rel(boss + BOSS_CAVE + 3, -static_cast<int32_t>(BOSS_CAVE));
        boss[BOSS_CAVE + 5] = 0x36;
        boss[BOSS_CAVE + 6] = 0x0B;
        boss[BOSS_CAVE + 7] = 0x80;
        boss[BOSS_CAVE + 8] = 0x7D;
        boss[BOSS_CAVE + 9] = 0xFF;

        data.set_bytes(BOSS_GATE, boss_gate, sizeof(boss_gate));
        data.set_bytes(BOSS_EXIT, boss, sizeof(boss));
    }

    // Map 109 script B[1] starts when Alundra enters the south rectangle
    // (27, 34)–(49, 59). After fn 0 is gone, a cutscene waits on a tile,
    // sets 0x0231, and ChangeMaps to map 147, the Great Tree. Map 147
    // reads 0x0231. Flag 0x066D is spare.
    //
    // The opening LoadBgm and Break become a jump into that cutscene.
    // The hole warps to Inoa if 0x066D is on, and otherwise replays those
    // two instructions and returns to PlayMusic. The fight between them
    // stays as it is. A later visit warps on entering the south
    // rectangle. North of it stays reachable. The End at 0x1A0019B stays,
    // and map 109 does not slide.
    void leave_nestus_dream(BinaryFile& data)
    {
        constexpr uint32_t GATE = 0x1A0014C;
        constexpr uint32_t MUSIC = 0x1A0014F;
        constexpr uint32_t EXIT = 0x1A00163;
        constexpr uint32_t EXIT_BYTES = 0x1A0019B - EXIT;
        constexpr uint32_t CAVE_AT = 13;
        const uint16_t BEATEN = FLAG_NESTUS_DREAM_BOSS.event_code();
        constexpr uint8_t GATE_BYTES[] = { 0xA6, 0x00, 0x00 };
        constexpr uint8_t MUSIC_BYTES[] = { 0xA7, 0x05, 0x01 };
        constexpr uint8_t CUTSCENE[] = {
            0x00,
            0x78, 0x0B, 0x02, 0x00,
            0x37, 0x3C,
            0x00,
            0x90, 0x00,
            0x94, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0xFF,
            0x37, 0x3B,
            0xBD, 0xAC, 0x00,
            0x37, 0x64,
            0x94, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
            0x3B, 0x25, 0x27, 0x2B, 0x2D, 0x01, 0x01,
            0x04, 0xF8, 0xFF,
            0x05, 0x31, 0x02,
            0x53, 0x93, 0x00, 0x19, 0x2C, 0x02, 0x04, 0x49,
            0x00
        };
        static_assert(sizeof(GATE_BYTES) == 3);
        static_assert(sizeof(CUTSCENE) == EXIT_BYTES);
        static_assert(EXIT_BYTES == 56);
        static_assert(CAVE_AT == 13);
        static_assert(MUSIC == GATE + sizeof(GATE_BYTES));
        constexpr uint8_t SCRIPT_END[] = { 0xFF };
        expect_bytes(data, GATE, GATE_BYTES, sizeof(GATE_BYTES), "Nestus's boss music load");
        expect_bytes(data, MUSIC, MUSIC_BYTES, sizeof(MUSIC_BYTES), "Nestus's boss music");
        expect_bytes(data, EXIT, CUTSCENE, sizeof(CUTSCENE), "the vanilla Nestus ending cutscene");
        expect_bytes(data, EXIT + EXIT_BYTES, SCRIPT_END, sizeof(SCRIPT_END), "the end of Nestus's boss script");

        uint8_t leave[EXIT_BYTES];
        for(size_t index = 0; index < sizeof(leave); ++index)
            leave[index] = 0x01;
        write_flag(leave, 0x05, BEATEN);
        leave[3] = 0x11;
        write_inoa_warp(leave + 4);
        leave[12] = 0xFF;
        write_flag(leave + CAVE_AT, 0x30, BEATEN);
        put_rel(leave + CAVE_AT + 3, -static_cast<int32_t>(CAVE_AT));
        leave[CAVE_AT + 5] = 0xA6;
        leave[CAVE_AT + 6] = 0x00;
        leave[CAVE_AT + 7] = 0x00;
        leave[CAVE_AT + 8] = 0x02;
        put_rel(leave + CAVE_AT + 9,
                static_cast<int32_t>(MUSIC) - static_cast<int32_t>(EXIT + CAVE_AT + 8));

        uint8_t gate[sizeof(GATE_BYTES)];
        gate[0] = 0x02;
        put_rel(gate + 1, static_cast<int32_t>(EXIT + CAVE_AT) - static_cast<int32_t>(GATE));

        data.set_bytes(GATE, gate, sizeof(gate));
        data.set_bytes(EXIT, leave, sizeof(leave));
    }

    // Map 123 script B[1] waits on the boss tile, plays the intro, and
    // fights until fn 6 is gone. The next 18 bytes are the ending:
    // dialog 129 and ChangeMap to map 229, his house. The house sets
    // 0x00FF, 0x0100, and 0x0101. None of that runs. Flag 0x066A is spare.
    //
    // The ending cannot also hold a copy of the area check. The flag
    // test replaces the opening turn and the 130-frame pause, the bytes
    // between LoseControl and PlayMusic. The first visit still loses
    // control, stops Alundra and loads the boss track from the spare
    // after the warp's End, and plays it. The spawn and the fight after
    // PlayMusic stay as they are. A later visit that reaches the same
    // tile warps out. Map 123 does not slide, and B[2] on the far side
    // of the old End is left alone.
    //
    // LoseControl only takes the pad away. Alundra keeps the animation
    // he had, so without a stop he walks on into Kline. Kline's Walk of
    // 48 pixels at 0x1CA9839 waits until he has covered that distance,
    // and a blocked Kline hangs the scene. The spare therefore starts
    // with SetAnim 0, the stop half of the vanilla turn. B[1] still acts
    // on Alundra here, as the vanilla ending's own SetAnim 0 did. The
    // turn north is dropped for space.
    //
    // The spare has five bytes. Opcode 0x78 is a call: it remembers the
    // address after itself and jumps. Opcode 0x7D returns there in one
    // byte instead of a three-byte Goto, which leaves room for the stop.
    // The call sits right before PlayMusic, so the return lands on it.
    // Nothing between the call and the return waits or calls again.
    void leave_klines_nightmare(BinaryFile& data)
    {
        constexpr uint32_t LOSE = 0x1CA9803;
        constexpr uint32_t GATE = 0x1CA9804;
        constexpr uint32_t GATE_BYTES = 8;
        constexpr uint32_t MUSIC = 0x1CA980C;
        constexpr uint32_t EXIT = 0x1CA985D;
        constexpr uint32_t EXIT_BYTES = 18;
        constexpr uint32_t LEAVE_BYTES = 13;
        const uint16_t BEATEN = FLAG_KLINES_DREAM_BOSS.event_code();
        constexpr uint8_t LOSE_BYTE[] = { 0x10 };
        constexpr uint8_t INTRO[] = {
            0x5B, 0x81, 0x00, 0x10,
            0xA6, 0x01,
            0x37, 0x82
        };
        constexpr uint8_t PLAY[] = { 0xA7, 0x05, 0x00 };
        constexpr uint8_t ENDING[] = {
            0x37, 0x28,
            0x10,
            0x1A, 0x00,
            0x0D, 0x81, 0x01,
            0x39,
            0x53, 0xE5, 0x00, 0x06, 0x29, 0x01, 0x04, 0x49,
            0x00
        };
        static_assert(sizeof(INTRO) == GATE_BYTES);
        static_assert(sizeof(ENDING) == EXIT_BYTES);
        static_assert(MUSIC == GATE + GATE_BYTES);
        static_assert(LEAVE_BYTES + 5 == EXIT_BYTES);
        static_assert(GATE + 8 == MUSIC);
        constexpr uint8_t SCRIPT_END[] = { 0xFF };
        expect_bytes(data, LOSE, LOSE_BYTE, sizeof(LOSE_BYTE), "Kline's boss control lock");
        expect_bytes(data, GATE, INTRO, sizeof(INTRO), "Kline's boss intro");
        expect_bytes(data, MUSIC, PLAY, sizeof(PLAY), "Kline's boss music");
        expect_bytes(data, EXIT, ENDING, sizeof(ENDING), "the vanilla Kline house warp");
        expect_bytes(data, EXIT + EXIT_BYTES, SCRIPT_END, sizeof(SCRIPT_END), "the end of Kline's boss script");

        uint8_t gate[GATE_BYTES];
        write_flag(gate, 0x30, BEATEN);
        put_rel(gate + 3, static_cast<int32_t>(EXIT) - static_cast<int32_t>(GATE));
        gate[5] = 0x78;
        put_rel(gate + 6, static_cast<int32_t>(EXIT + LEAVE_BYTES) - static_cast<int32_t>(GATE + 5));

        uint8_t leave[EXIT_BYTES];
        write_flag(leave, 0x05, BEATEN);
        leave[3] = 0x11;
        write_inoa_warp(leave + 4);
        leave[12] = 0xFF;
        leave[13] = 0x1A;
        leave[14] = 0x00;
        leave[15] = 0xA6;
        leave[16] = 0x01;
        leave[17] = 0x7D;

        data.set_bytes(GATE, gate, sizeof(gate));
        data.set_bytes(EXIT, leave, sizeof(leave));
    }

    // The way out of Meia's Dream is the middle north door on the hub,
    // map 440. Its two portals, (25, 9) and (26, 9), lead to map 387,
    // Myra's bedroom, at (34, 9). That bedroom reads 0x01E4 and plays the
    // water mill scene, and walking out of it lands on map 248, another
    // story version of Inoa.
    //
    // Both portals now lead straight to Inoa at (20, 20), z 10, so the
    // bedroom never loads. A portal record is x1, y1, x2, y2, the map,
    // x, y, z, a spare byte, and the flags. The flags stay 0x504A: that
    // is already transition 4 and sound 0x49, the dream animation.
    //
    // Winning Spy the Guy (C[25]) sets 0x020A. B[7] keeps the door shut
    // until then and leaves it open on every later load. 0x020A is the
    // only record that the dream is cleared, and it stays vanilla. There
    // is no boss and no spare beaten bit. C[25] also sets 0x01E4,
    // FLAG_UNDERGROUND_WATERWAY_OPENED, which every new game already has
    // on, so that is left alone too.
    //
    // Map 442 script B[6] looks like another exit, but it sits in an
    // unused room that no hub door leads to. It is left as it is.
    void leave_meias_dream(BinaryFile& data)
    {
        constexpr uint32_t EXIT = 0x5F57CA8;
        constexpr uint32_t PORTAL_BYTES = 12;
        constexpr uint8_t BEDROOM[] = {
            25, 9, 25, 9, 0x83, 0x01, 34, 9, 0, 0x00, 0x4A, 0x50,
            26, 9, 26, 9, 0x83, 0x01, 34, 9, 0, 0x00, 0x4A, 0x50
        };
        constexpr uint8_t LEAVE[] = {
            25, 9, 25, 9, MAP_INOA_RANDOMIZER & 0xFF, MAP_INOA_RANDOMIZER >> 8, 20, 20, 10, 0x00, 0x4A, 0x50,
            26, 9, 26, 9, MAP_INOA_RANDOMIZER & 0xFF, MAP_INOA_RANDOMIZER >> 8, 20, 20, 10, 0x00, 0x4A, 0x50
        };
        static_assert(sizeof(BEDROOM) == 2 * PORTAL_BYTES && sizeof(LEAVE) == sizeof(BEDROOM));
        static_assert(((0x4A & 0x70) >> 4) == dream_signs::DREAM_TRANSITION);
        expect_bytes(data, EXIT, BEDROOM, sizeof(BEDROOM), "the vanilla Meia exit portals");

        data.set_bytes(EXIT, LEAVE, sizeof(LEAVE));
    }

    // Each of the six puzzle rooms in Meia's Dream ends on a platform.
    // Its script ends at once if the puzzle's flag is on. Otherwise a
    // Break comes first, then it waits until Alundra stands on the
    // platform and the statue is gone. The tail takes control, sets the
    // flag (0x020B to 0x0210), clears 0x067E (FLAG_HUD_ALLOWED), and
    // ChangeMaps to a flashback on maps 308-310. The flashback only
    // animates and talks, then returns control, sets 0x067E again, and
    // warps back to the same room.
    //
    // The wait and the FlagOn stay, so the puzzle still has to be solved
    // and still counts. The 12 bytes after the FlagOn now return control
    // and use the flashback's own return warp. 0x067E is never cleared.
    // The room is reloaded rather than left running, because some
    // platforms are gone by the end of the puzzle and the reload brings
    // them back. The Break ahead of the wait keeps this warp out of the
    // map loader's setup pass.
    void skip_meia_flashbacks(BinaryFile& data)
    {
        struct Flashback
        {
            uint32_t tail;
            uint16_t flag;
            uint16_t scene_map;
            uint8_t scene_x;
            uint8_t scene_y;
            uint16_t room_map;
            uint8_t x;
            uint8_t y;
            uint8_t z;
            const char* label;
        };
        constexpr Flashback FLASHBACKS[] = {
            { 0x5FB99E1, 0x020B, 309, 10, 20, MAP_441, 11, 12, 4, "the vanilla Meia flashback 1 warp" },
            { 0x5FB9A3D, 0x020C, 309, 15, 50, MAP_441, 40, 11, 3, "the vanilla Meia flashback 2 warp" },
            { 0x5FB9A0F, 0x020D, 309, 38, 47, MAP_441, 12, 46, 7, "the vanilla Meia flashback 3 warp" },
            { 0x5FB99B5, 0x020E, 309, 40, 15, MAP_441, 39, 45, 6, "the vanilla Meia flashback 4 warp" },
            { 0x5FF7425, 0x020F, 308, 15, 21, MAP_442, 11, 12, 4, "the vanilla Meia flashback 5 warp" },
            { 0x5FF7459, 0x0210, 310, 7, 57, MAP_442, 11, 46, 5, "the vanilla Meia flashback 6 warp" },
        };
        constexpr uint32_t KEPT_BYTES = 6;
        constexpr uint32_t TAIL_BYTES = 19;
        constexpr uint32_t WAIT_BYTES = 0x14;

        for(const Flashback& flashback : FLASHBACKS)
        {
            uint8_t ending[TAIL_BYTES] = {
                0x10,
                0x1A, 0x00,
                0x05, 0x00, 0x00,
                0x06, 0x7E, 0x06,
                0x53, static_cast<uint8_t>(flashback.scene_map & 0xFF), static_cast<uint8_t>(flashback.scene_map >> 8),
                flashback.scene_x, flashback.scene_y, 0x01, 0x00, 0x00,
                0x00,
                0xFF
            };
            write_flag(ending + 3, 0x05, flashback.flag);
            expect_bytes(data, flashback.tail, ending, sizeof(ending), flashback.label);
            constexpr uint8_t WAIT[] = { 0x00, 0x3B };
            expect_bytes(data, flashback.tail - WAIT_BYTES, WAIT, sizeof(WAIT), "the wait before a Meia flashback");

            const uint8_t reload[TAIL_BYTES - KEPT_BYTES - 1] = {
                0x11,
                0x53, static_cast<uint8_t>(flashback.room_map & 0xFF), static_cast<uint8_t>(flashback.room_map >> 8),
                flashback.x, flashback.y, flashback.z, 0x00, 0x00,
                0xFF,
                0x00, 0x00
            };
            data.set_bytes(flashback.tail + KEPT_BYTES, reload, sizeof(reload));
        }
    }

    // Map 440 script B[10] runs when Alundra arrives at (36, 59), where
    // the sign lands him. It activates entity 0x12, whose C[6] plays the
    // opening scene, and moves Alundra to (36, 57). Nothing records that
    // the scene was seen, so it plays on every entry. C[6] only walks,
    // talks, and removes itself. Two Breaks replace the Activate. The
    // move stays. The six scenes where Meia opens a door are not touched.
    void skip_meia_opening_scene(BinaryFile& data)
    {
        constexpr uint32_t ARRIVAL = 0x5F7DE9C;
        constexpr uint32_t SPAWN = 0x5F7DEA6;
        constexpr uint8_t OPENING[] = {
            0x3B, 0x24, 0x24, 0x3B, 0x3B, 0x04, 0x04,
            0x04, 0x11, 0x00,
            0x2D, 0x12,
            0x64, 0x81, 0x6C, 0x03, 0x98, 0x03, 0x10, 0x00,
            0x5B, 0x81, 0x00, 0x10,
            0xFF
        };
        static_assert(ARRIVAL + 10 == SPAWN);
        expect_bytes(data, ARRIVAL, OPENING, sizeof(OPENING), "Meia's opening scene on the hub");

        constexpr uint8_t SKIP[] = { 0x00, 0x00 };
        data.set_bytes(SPAWN, SKIP, sizeof(SKIP));
    }

    // Each Hidden Eye arena, maps 435–438, ends its talk by setting
    // 0x0048 and one element flag, then ChangeMap to map 270, Gustav's
    // house. 0x0048 is read on that house. The element flags are read
    // on maps 280 and 287. None of those are set. The talk stays, and
    // then Alundra warps to Inoa. There is no beaten flag, so a later
    // visit can fight the eyes again. These four tails are the only
    // ChangeMap to map 270.
    void leave_elenes_dream(BinaryFile& data)
    {
        struct Arena
        {
            uint32_t tail;
            uint16_t element;
            const char* label;
        };
        // Crystal colors, from the wing that portals into each arena.
        // Purple is map 50, gold is map 51, blue is map 52, and dark
        // yellow is the remaining wing, map 49.
        constexpr Arena ARENAS[] = {
            { 0x5E169A5, 0x006F, "the vanilla Elene dark yellow crystal warp" },
            { 0x5E5FF25, 0x0071, "the vanilla Elene purple crystal warp" },
            { 0x5EA9A69, 0x0070, "the vanilla Elene gold crystal warp" },
            { 0x5EF303B, 0x006E, "the vanilla Elene blue crystal warp" },
        };
        constexpr uint32_t TAIL_BYTES = 15;
        constexpr uint8_t SCRIPT_END[] = { 0xFF };

        for(const Arena& arena : ARENAS)
        {
            uint8_t ending[TAIL_BYTES] = {
                0x05, 0x48, 0x00,
                0x05, static_cast<uint8_t>(arena.element & 0xFF), static_cast<uint8_t>(arena.element >> 8),
                0x53, 0x0E, 0x01, 0x29, 0x32, 0x02, 0x04, 0x49,
                0x00
            };
            expect_bytes(data, arena.tail, ending, sizeof(ending), arena.label);
            expect_bytes(data, arena.tail + TAIL_BYTES, SCRIPT_END, sizeof(SCRIPT_END), "the end of an Elene arena script");

            uint8_t leave[TAIL_BYTES];
            for(size_t index = 0; index < sizeof(leave); ++index)
                leave[index] = 0x01;
            leave[0] = 0x11;
            write_inoa_warp(leave + 1);
            leave[9] = 0xFF;
            data.set_bytes(arena.tail, leave, sizeof(leave));
        }
    }
}

// With Dreamsanity on, 0x0661 is on from new game. Map 44 script B[2]
// then ends on its first test, so the scene where Wendell calls for help
// never plays, and the levers work on the first visit.
//
// 0x02A9 and 0x02AA do the same in Bonaire's Dream. Map 42 script B[1]
// stays parked on its wait, and map 41 script B[2] goes straight to
// spawning the enemies and the rolling ball on the bridge.
//
// 0x00F8 does the same in Olen's Nightmare. Map 363 loads with the gate
// open, the engine running, and Zane standing by the levers, so the
// scene where he starts the engine never plays.
//
// meiaPuzzlesPresolved also starts Meia's Dream with the six puzzles
// solved and the six hub doors open. 0x020A stays clear, so Spy the Guy
// still has to be won before the exit opens.
void PatchDreams::alter_game_data(GameData& game_data)
{
    if(!_enabled)
        return;

    game_data.add_starting_flag(FLAG_WENDELLS_DREAM_SLIMES_SCENE_SEEN);
    game_data.add_starting_flag(FLAG_BONAIRES_DREAM_CAVE_SCENE_SEEN);
    game_data.add_starting_flag(FLAG_BONAIRES_DREAM_BRIDGE_SCENE_SEEN);
    game_data.add_starting_flag(FLAG_OLENS_NIGHTMARE_ENGINE_STARTED);

    if(!_meia_puzzles_presolved)
        return;

    for(const Flag& flag : {
        FLAG_MEIAS_DREAM_PUZZLE_1_SOLVED,
        FLAG_MEIAS_DREAM_PUZZLE_2_SOLVED,
        FLAG_MEIAS_DREAM_PUZZLE_3_SOLVED,
        FLAG_MEIAS_DREAM_PUZZLE_4_SOLVED,
        FLAG_MEIAS_DREAM_PUZZLE_5_SOLVED,
        FLAG_MEIAS_DREAM_PUZZLE_6_SOLVED,
        FLAG_MEIAS_DREAM_DOOR_1_OPEN,
        FLAG_MEIAS_DREAM_DOOR_2_OPEN,
        FLAG_MEIAS_DREAM_DOOR_3_OPEN,
        FLAG_MEIAS_DREAM_DOOR_4_OPEN,
        FLAG_MEIAS_DREAM_DOOR_5_OPEN,
        FLAG_MEIAS_DREAM_DOOR_6_OPEN })
        game_data.add_starting_flag(flag);
}

void PatchDreams::alter_datas_file(BinaryFile& data, const GameData&, const RandomizerWorld&)
{
    if(!_enabled)
        return;

    place_inoa_signs(data);
    place_olen_script(data);
    leave_olens_nightmare(data);
    leave_wendells_dream(data);
    place_wendell_after_slimes_scene(data);
    leave_bonaires_dream(data);
    leave_giles_dream(data);
    leave_nestus_dream(data);
    leave_klines_nightmare(data);
    leave_meias_dream(data);
    skip_meia_flashbacks(data);
    skip_meia_opening_scene(data);
    leave_elenes_dream(data);
}
