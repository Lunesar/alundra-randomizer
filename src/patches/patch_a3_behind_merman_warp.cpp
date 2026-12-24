#include "patch_a3_behind_merman_warp.hpp"

#include "../constants/map_codes.hpp"
#include "../game/room_strings.hpp"
#include "../tools/exception.hpp"
#include "yes_no_warp_script.hpp"

#include <cstdint>
#include <cstring>
#include <string>

/**
 * Dropping from the left A3 ruins ledge into the grass pocket by the top
 * dock leaves the river as the only exit out, and the river requires Merman
 * Boots. A sign on that grass asks whether to return to Inoa. Yes warps
 * to Inoa at (20,20), z=10. No closes the dialog.
 *
 * The sign is a new entity. The 12-byte effect after the last vanilla entity
 * is copied forward with it. That insert, and the dialog script, fit in map
 * 3's zero tail, so the file does not grow and map 4 stays put. The script
 * sits in front of the sprite sheet: an event-code offset is a signed 16-bit
 * displacement from the code base, and the zero tail is past that range.
 * Sheet, scroll, and string offsets move with the insert and stay 4-byte
 * aligned. Item addresses sit before the entity and do not move. Sprite-table
 * entries, and the four pointers inside each moved sprite record, gain the
 * same shift as the bytes they point at.
 */
namespace
{
    constexpr uint32_t MAP_TABLE = 0x28;
    constexpr uint32_t ROOM = 0x15A800;
    constexpr uint32_t MAP_END = 0x19C000;
    constexpr uint32_t SI_OFF = 0x2B770;
    constexpr uint32_t SHEET_OFF = 0x30204;
    constexpr uint32_t SCROLL_OFF = 0x38408;
    constexpr uint32_t STRINGS_OFF = 0x40E9C;
    constexpr uint32_t SI = ROOM + SI_OFF;
    constexpr uint32_t ENTITY_END_REL = 0x83C;
    constexpr uint32_t ENTITY_END = SI + ENTITY_END_REL;
    constexpr uint32_t EVENTS_REL = 0x850;
    constexpr uint32_t EVENTS_ABS = SI + EVENTS_REL;
    constexpr uint32_t SHEET_ABS = ROOM + SHEET_OFF;
    constexpr uint32_t CODES_ABS = SI + 0x4FC;
    constexpr uint32_t ENTITY_BYTES = 20;
    constexpr uint32_t EFFECT_BYTES = 12;
    constexpr uint32_t BODY_SHIFT = ENTITY_BYTES;
    constexpr uint32_t SCRIPT_BYTES = yes_no_script::BYTES;
    // Vanilla sheet, scroll, and string offsets are 4-byte aligned. The string
    // table is read as halfwords, so an odd base faults while the map loads.
    constexpr uint32_t TAIL_SHIFT = (BODY_SHIFT + SCRIPT_BYTES + 3u) & ~3u;
    constexpr uint32_t SCRIPT_ABS = SHEET_ABS + BODY_SHIFT;
    constexpr uint16_t SCRIPT_OFFSET = static_cast<uint16_t>(SCRIPT_ABS - CODES_ABS);
    constexpr uint32_t SPRITE_INFO_END = SHEET_OFF - SI_OFF;
    constexpr uint32_t SPRITE_TABLE = 0x30;
    constexpr uint32_t SPRITE_TABLE_COUNT = 257;
    constexpr int SIGN_X = 18;
    constexpr int SIGN_Y = 18;
    constexpr int SIGN_Z = 6;
    constexpr int SIGN_STRING = 4;
    constexpr int DEST_X = 20;
    constexpr int DEST_Y = 20;
    constexpr uint8_t DEST_Z = 10;
    // ChangeMap's transition byte is the portal field (flags & 0x70) >> 4.
    // Transition 6 is the megalith fade. The sound byte is the id behavior 9
    // looks up, 0x4C, not the portal's low nibble.
    constexpr uint8_t WARP_TRANSITION = 6;
    constexpr uint8_t WARP_SOUND = 0x4C;
    constexpr int EXPECTED_SPRITES = 3;

    static_assert(SI == 0x185F70);
    static_assert(ENTITY_END == 0x1867AC);
    static_assert(EVENTS_ABS == 0x1867C0);
    static_assert(SHEET_ABS == 0x18AA04);
    static_assert(CODES_ABS == 0x18646C);
    static_assert(SCRIPT_ABS == 0x18AA18);
    static_assert(SCRIPT_OFFSET == 0x45AC);
    static_assert(SPRITE_INFO_END == 0x4A94);
    static_assert(BODY_SHIFT == 20);
    static_assert(SCRIPT_BYTES == 26);
    static_assert(TAIL_SHIFT == 48);
    static_assert((SHEET_OFF + TAIL_SHIFT) % 4 == 0);
    static_assert((SCROLL_OFF + TAIL_SHIFT) % 4 == 0);
    static_assert((STRINGS_OFF + TAIL_SHIFT) % 4 == 0);
    static_assert(MAP_INOA_RANDOMIZER == 0x00F1);
    static_assert(SIGN_Z == 6);
    static_assert(SIGN_X * 2 == 36);
    static_assert(SIGN_Y * 2 == 36);
    static_assert(SCRIPT_OFFSET < 0x8000);

    // IfFalse at byte 14 jumps to End when the answer is No. Relative is
    // End minus that opcode. 0x83E7 is the flag "\999\Y" sets. Control byte 1
    // is the conversation lock the vanilla yes/no scripts use. There is no
    // WaitDialog between the answer and ChangeMap. That call has to finish
    // the warp before the dialog closer clears the lock.
    constexpr auto SIGN_SCRIPT = yes_no_script::make(
        static_cast<uint8_t>(0x80 | SIGN_STRING),
        MAP_INOA_RANDOMIZER,
        static_cast<uint8_t>(DEST_X),
        static_cast<uint8_t>(DEST_Y),
        DEST_Z,
        WARP_TRANSITION,
        WARP_SOUND);
    static_assert(SIGN_SCRIPT.size() == SCRIPT_BYTES);
    static_assert(SIGN_SCRIPT[14] == 0x04);
    static_assert(SIGN_SCRIPT[15] == SCRIPT_BYTES - 1 - 14);
    static_assert(SIGN_SCRIPT[16] == 0x00);
    static_assert(SIGN_SCRIPT[17] == 0x53);
    static_assert(SIGN_SCRIPT[SCRIPT_BYTES - 1] == 0xFF);

    void expect_bytes(const BinaryFile& data, uint32_t address,
                      const uint8_t* expected, size_t size, const char* label)
    {
        for(size_t index = 0; index < size; ++index)
        {
            if(data.get_byte(address + static_cast<uint32_t>(index)) != expected[index])
                throw RandomizerException(std::string("A3 escape warp did not find ") + label + ".");
        }
    }

    void expect_long(const BinaryFile& data, uint32_t address, uint32_t expected, const char* label)
    {
        if(data.get_long_le(address) != expected)
            throw RandomizerException(std::string("A3 escape warp did not find ") + label + ".");
    }

    uint32_t tile_grid(const BinaryFile& data)
    {
        const uint32_t block = ROOM + data.get_long_le(ROOM + 4);
        const int width = data.get_byte(block);
        const int height = data.get_byte(block + 1);
        if(width != 52 || height != 60)
            throw RandomizerException("A3 escape warp found a map that is not the vanilla size.");
        return block + 4 + 256 * 6;
    }

    uint32_t tile_address(const BinaryFile& data, int x, int y)
    {
        return tile_grid(data) + static_cast<uint32_t>(x + y * 52) * 8u;
    }

    uint32_t portal_address(const BinaryFile& data)
    {
        const uint32_t info = ROOM + data.get_long_le(ROOM);
        // 16-byte header, 32 palettes of 32 bytes, 16 unused bytes, 6 anim entries of 2.
        const uint32_t portals = info + 16 + 32 * 32 + 16 + 6 * 2;
        const uint32_t portal = portals + 11 * 12;
        if(portal != 0x15ACCC)
            throw RandomizerException("A3 escape warp found the portal table at an unexpected offset.");
        return portal;
    }

    void slide_tail(BinaryFile& data)
    {
        constexpr uint8_t ZEROS[TAIL_SHIFT] = {};
        expect_bytes(data, MAP_END - TAIL_SHIFT, ZEROS, TAIL_SHIFT, "the zero tail of map 3");
        expect_bytes(data, ENTITY_END, ZEROS, 4, "the unused bytes after the last entity");

        // The sheet moves farther than the sprite info, leaving the dialog
        // between them. Move the sheet first so the later move still reads
        // the original sprite info.
        std::memmove(data.buffer_pointer() + SHEET_ABS + TAIL_SHIFT,
                     data.buffer_pointer() + SHEET_ABS,
                     MAP_END - SHEET_ABS - TAIL_SHIFT);
        std::memmove(data.buffer_pointer() + EVENTS_ABS + BODY_SHIFT,
                     data.buffer_pointer() + EVENTS_ABS,
                     SHEET_ABS - EVENTS_ABS);
    }

    void retarget_moved_pointers(BinaryFile& data)
    {
        data.set_long_le(SI + 4, 0x840 + ENTITY_BYTES);
        data.set_long_le(SI + 8, EVENTS_REL + BODY_SHIFT);
        data.set_long_le(ROOM + 16, SHEET_OFF + TAIL_SHIFT);
        data.set_long_le(ROOM + 20, SCROLL_OFF + TAIL_SHIFT);
        data.set_long_le(ROOM + 24, STRINGS_OFF + TAIL_SHIFT);

        int moved = 0;
        for(uint32_t index = 0; index < SPRITE_TABLE_COUNT; ++index)
        {
            const uint32_t slot = SI + SPRITE_TABLE + index * 4;
            const uint32_t offset = data.get_long_le(slot);
            if(offset == 0 || offset == 0xFFFFFFFFu)
                continue;
            if(offset < ENTITY_END_REL || offset >= SPRITE_INFO_END)
                throw RandomizerException("A3 escape warp found a sprite record outside the moved bytes.");

            const uint32_t record = SI + offset + BODY_SHIFT;
            uint32_t previous = offset + 0x20;
            for(int word = 0; word < 4; ++word)
            {
                const uint32_t pointer = data.get_long_le(record + static_cast<uint32_t>(word) * 4u);
                if(word == 0 && pointer != offset + 0x20)
                    throw RandomizerException("A3 escape warp found a sprite record whose header is not in place.");
                if(pointer < previous || pointer >= SPRITE_INFO_END)
                    throw RandomizerException("A3 escape warp found a sprite pointer outside the sprite info.");
                previous = pointer;
                data.set_long_le(record + static_cast<uint32_t>(word) * 4u, pointer + BODY_SHIFT);
            }
            data.set_long_le(slot, offset + BODY_SHIFT);
            ++moved;
        }
        if(moved != EXPECTED_SPRITES)
            throw RandomizerException("A3 escape warp did not find the vanilla sprite records.");
    }

    void write_sign(BinaryFile& data)
    {
        const uint8_t sign[] = {
            0x00, 0x00, 0x33, 0x3B,
            0x01, 0x40, 0xFE,
            static_cast<uint8_t>(SIGN_X * 2),
            static_cast<uint8_t>(SIGN_Y * 2),
            static_cast<uint8_t>(SIGN_Z),
            0x00, 0x00, 0x00, 0x00, 0x00,
            0x81,
            0x00, 0x00, 0x00, 0x00
        };
        static_assert(sizeof(sign) == ENTITY_BYTES);
        data.set_bytes(ENTITY_END, sign, sizeof(sign));

        // F[1]. Index 0 means "no interact", so the sign uses slot 1 with the
        // high bit set, the same way the vanilla overworld signs do.
        data.set_word_le(SI + 0x52C + 2, SCRIPT_OFFSET);
        data.set_bytes(SCRIPT_ABS, SIGN_SCRIPT.data(), SIGN_SCRIPT.size());
        for(uint32_t at = SCRIPT_ABS + SCRIPT_BYTES; at < SHEET_ABS + TAIL_SHIFT; ++at)
            data.set_byte(at, 0);

        RoomStrings strings(MAP_OVERWORLD_A3, data);
        if(strings.string(SIGN_STRING) != "#Disuse")
            throw RandomizerException("A3 escape warp did not find the unused sign string.");
        // \H starts each line, the same way the grave signs do. \999\Y is the
        // page-done flag the script waits on before it draws Yes and No.
        strings.string(SIGN_STRING) = R"(\B\HReleaser, do you wish to return to\N\HInoa?\999\Y)";
        strings.apply_on_data(data);
    }

    void expect_vanilla_map(const BinaryFile& data)
    {
        if(data.get_long_le(MAP_TABLE + MAP_OVERWORLD_A3 * 4) != ROOM
           || data.get_long_le(MAP_TABLE + (MAP_OVERWORLD_A3 + 1) * 4) != MAP_END)
            throw RandomizerException("A3 escape warp did not find vanilla map 3.");

        expect_long(data, ROOM + 0, 0x1C, "the info offset");
        expect_long(data, ROOM + 4, 0x748, "the map block offset");
        expect_long(data, ROOM + 8, 0x84E8, "the tilesheet offset");
        expect_long(data, ROOM + 12, SI_OFF, "the sprite info offset");
        expect_long(data, ROOM + 16, SHEET_OFF, "the sprite sheet offset");
        expect_long(data, ROOM + 20, SCROLL_OFF, "the scroll offset");
        expect_long(data, ROOM + 24, STRINGS_OFF, "the string offset");
        expect_long(data, SI + 0, 0x6AC, "the entity pointer");
        expect_long(data, SI + 4, 0x840, "the effect pointer");
        expect_long(data, SI + 8, EVENTS_REL, "the map events pointer");
        expect_long(data, SI + 0x0C, SPRITE_TABLE, "the sprite table pointer");
        expect_long(data, SI + 0x10, 0x434, "the sprite effect pointer");
        expect_long(data, SI + 0x434, 0, "an empty sprite effect table");
        expect_long(data, SI + 0x52C, 0, "an empty interact-script table");

        constexpr uint8_t EFFECT_0[] = {
            0x00, 0x00, 0x33, 0x3B, 0x00, 0x17, 0x34, 0x61, 0x0A, 0x00, 0x00, 0x00
        };
        expect_bytes(data, ENTITY_END + 4, EFFECT_0, sizeof(EFFECT_0), "the existing megalith effect");

        const uint32_t sign_tile = tile_address(data, SIGN_X, SIGN_Y);
        if(data.get_byte(sign_tile) != 0 || data.get_byte(sign_tile + 3) != SIGN_Z / 2)
            throw RandomizerException("A3 escape warp did not find open grass for the sign.");

        constexpr uint8_t SENTINEL[] = {
            0x00, 0x00, 0xFF, 0xFF, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00
        };
        const uint32_t portal = portal_address(data);
        expect_bytes(data, portal, SENTINEL, sizeof(SENTINEL), "the first empty portal");
        expect_bytes(data, portal + 12, SENTINEL, sizeof(SENTINEL), "the portal terminator");
    }

    // The new entity takes the bytes the effect occupied. Write that effect
    // back behind the sign, with the same empty records around it.
    void write_effect(BinaryFile& data, const uint8_t* effect)
    {
        constexpr uint8_t PAD[4] = {};
        data.set_bytes(ENTITY_END + ENTITY_BYTES, PAD, sizeof(PAD));
        data.set_bytes(ENTITY_END + ENTITY_BYTES + 4, effect, EFFECT_BYTES);
        data.set_bytes(ENTITY_END + ENTITY_BYTES + 4 + EFFECT_BYTES, PAD, sizeof(PAD));
    }

    void place_sign(BinaryFile& data)
    {
        expect_vanilla_map(data);

        uint8_t old_effect[EFFECT_BYTES];
        std::memcpy(old_effect, data.buffer_pointer() + ENTITY_END + 4, sizeof(old_effect));

        slide_tail(data);
        write_effect(data, old_effect);
        retarget_moved_pointers(data);
        write_sign(data);
    }
}

void PatchA3BehindMermanWarp::alter_datas_file(BinaryFile& data, const GameData&, const RandomizerWorld&)
{
    place_sign(data);
}
