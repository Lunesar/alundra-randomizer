#pragma once

#include "../constants/item_codes.hpp"
#include "../constants/map_codes.hpp"
#include "game_patch.hpp"
#include "yes_no_warp_script.hpp"

#include <cstdint>

/**
 * Yes/No warp scripts for the dream entrances. Byte 1 of a warp is the
 * map-string index with bit 7 set. ChangeMap uses transition 4 and sound
 * 0x49, the vanilla dream entry. A gated sign is yes_no_script::make_gated
 * with that dream's items. The refusal is one ctrl-0 line.
 */
namespace dream_signs
{
    constexpr uint32_t SCRIPT_BYTES = yes_no_script::BYTES;

    constexpr uint8_t DREAM_TRANSITION = 4;
    constexpr uint8_t DREAM_SOUND = 0x49;

    // Map strings 5, 6, and 41. Bit 7 selects the map string table.
    constexpr auto WENDELL_SCRIPT = yes_no_script::make(0x85, MAP_44, 6, 58, 4, DREAM_TRANSITION, DREAM_SOUND);
    // Map string 17 is the refusal. The landing is the vanilla dream
    // ChangeMap: map 123 at (10, 54), z 3. Any one of Bombs, the Hunter's
    // Bow, the Fire Wand, and the Ice Wand opens it. A later bow tier
    // leaves the base tier in the bag, so the base id is the check. The
    // wands are not progressive.
    constexpr int KLINE_NEED_STRING = 17;
    constexpr auto KLINE_SCRIPT = yes_no_script::make_gated_any<ITEM_BOMB, ITEM_HUNTERS_BOW, ITEM_FIRE_WAND, ITEM_ICE_WAND>(
        0x86,
        static_cast<uint8_t>(0x80 | KLINE_NEED_STRING),
        MAP_123, 10, 54, 3, DREAM_TRANSITION, DREAM_SOUND);
    constexpr auto OLEN_SCRIPT = yes_no_script::make(0xA9, MAP_362, 10, 16, 2, DREAM_TRANSITION, DREAM_SOUND);

    // Map strings 7 and 8. The landing is the vanilla dream ChangeMap:
    // map 41 at (6, 58), z 8.
    constexpr int BONAIRE_STRING = 7;
    constexpr int BONAIRE_NEED_STRING = 8;
    constexpr auto BONAIRE_SCRIPT = yes_no_script::make_gated<ITEM_BOMB>(
        static_cast<uint8_t>(0x80 | BONAIRE_STRING),
        static_cast<uint8_t>(0x80 | BONAIRE_NEED_STRING),
        MAP_41, 6, 58, 8, DREAM_TRANSITION, DREAM_SOUND);

    constexpr const char* WENDELL_TEXT = R"(\B\HReleaser, do you wish to enter\N\HWendell's Dream?\999\Y)";
    constexpr const char* KLINE_TEXT = R"(\B\HReleaser, do you wish to enter\N\HKline's Nightmare?\999\Y)";
    constexpr const char* KLINE_NEED_TEXT =
        R"(\B\HReleaser, you are not yet ready,\N\Hthis challenge requires Bombs\N\Hor a ranged weapon.)";
    constexpr const char* OLEN_TEXT = R"(\B\HReleaser, do you wish to enter\N\HOlen's Nightmare?\999\Y)";
    constexpr const char* BONAIRE_TEXT = R"(\B\HReleaser, do you wish to enter\N\HBonaire's Dream?\999\Y)";
    constexpr const char* BONAIRE_NEED_TEXT = R"(\B\HReleaser, you are not yet ready,\N\Hthis challenge requires Bombs)";

    static_assert(WENDELL_SCRIPT.size() == SCRIPT_BYTES);
    static_assert(KLINE_SCRIPT.size() == 54);
    static_assert(KLINE_SCRIPT[0] == 0x83 && KLINE_SCRIPT[1] == ITEM_BOMB && KLINE_SCRIPT[2] == 0x01);
    static_assert(KLINE_SCRIPT[3] == 0x03 && KLINE_SCRIPT[4] == 0x19 && KLINE_SCRIPT[5] == 0x00);
    static_assert(KLINE_SCRIPT[6] == 0x83 && KLINE_SCRIPT[7] == ITEM_HUNTERS_BOW && KLINE_SCRIPT[8] == 0x01);
    static_assert(KLINE_SCRIPT[9] == 0x03 && KLINE_SCRIPT[10] == 0x13 && KLINE_SCRIPT[11] == 0x00);
    static_assert(KLINE_SCRIPT[12] == 0x83 && KLINE_SCRIPT[13] == ITEM_FIRE_WAND && KLINE_SCRIPT[14] == 0x01);
    static_assert(KLINE_SCRIPT[15] == 0x03 && KLINE_SCRIPT[16] == 0x0D && KLINE_SCRIPT[17] == 0x00);
    static_assert(KLINE_SCRIPT[18] == 0x83 && KLINE_SCRIPT[19] == ITEM_ICE_WAND && KLINE_SCRIPT[20] == 0x01);
    static_assert(KLINE_SCRIPT[21] == 0x03 && KLINE_SCRIPT[22] == 0x07 && KLINE_SCRIPT[23] == 0x00);
    static_assert(KLINE_SCRIPT[24] == 0x0D && KLINE_SCRIPT[25] == (0x80 | KLINE_NEED_STRING));
    static_assert(KLINE_SCRIPT[26] == 0x00 && KLINE_SCRIPT[27] == 0xFF);
    static_assert(KLINE_SCRIPT[28] == 0x0D && KLINE_SCRIPT[29] == 0x86 && KLINE_SCRIPT[30] == 0x01);
    static_assert(KLINE_SCRIPT[28 + 18] == 123 && KLINE_SCRIPT[28 + 19] == 0x00);
    static_assert(KLINE_SCRIPT[28 + 20] == 10 && KLINE_SCRIPT[28 + 21] == 54 && KLINE_SCRIPT[28 + 22] == 3);
    static_assert(KLINE_SCRIPT[28 + 23] == DREAM_TRANSITION && KLINE_SCRIPT[28 + 24] == DREAM_SOUND);
    static_assert(KLINE_SCRIPT[53] == 0xFF);
    static_assert(OLEN_SCRIPT.size() == SCRIPT_BYTES);
    static_assert(WENDELL_SCRIPT[14] == 0x04 && WENDELL_SCRIPT[15] == 0x0B);
    static_assert(OLEN_SCRIPT[23] == DREAM_TRANSITION && OLEN_SCRIPT[24] == DREAM_SOUND);
    static_assert(WENDELL_SCRIPT[23] == DREAM_TRANSITION);
    static_assert(BONAIRE_SCRIPT.size() == 36);
    static_assert(BONAIRE_SCRIPT[0] == 0x83 && BONAIRE_SCRIPT[1] == ITEM_BOMB && BONAIRE_SCRIPT[2] == 0x01);
    static_assert(BONAIRE_SCRIPT[3] == 0x04 && BONAIRE_SCRIPT[4] == 0x1D && BONAIRE_SCRIPT[5] == 0x00);
    static_assert(BONAIRE_SCRIPT[6] == 0x0D && BONAIRE_SCRIPT[7] == (0x80 | BONAIRE_STRING));
    static_assert(BONAIRE_SCRIPT[6 + 22] == 8);
    static_assert(BONAIRE_SCRIPT[6 + 23] == DREAM_TRANSITION && BONAIRE_SCRIPT[6 + 24] == DREAM_SOUND);
    static_assert(BONAIRE_SCRIPT[32] == 0x0D && BONAIRE_SCRIPT[33] == (0x80 | BONAIRE_NEED_STRING));
    static_assert(BONAIRE_SCRIPT[34] == 0x00 && BONAIRE_SCRIPT[35] == 0xFF);

    // Map strings 9 and 10. The landing is the vanilla dream ChangeMap:
    // map 440 at (36, 59), z 4.
    constexpr int MEIA_STRING = 9;
    constexpr int MEIA_NEED_STRING = 10;
    constexpr auto MEIA_SCRIPT = yes_no_script::make_gated<ITEM_MERMAN_BOOTS>(
        static_cast<uint8_t>(0x80 | MEIA_STRING),
        static_cast<uint8_t>(0x80 | MEIA_NEED_STRING),
        MAP_440, 36, 59, 4, DREAM_TRANSITION, DREAM_SOUND);
    constexpr const char* MEIA_TEXT = R"(\B\HReleaser, do you wish to enter\N\HMeia's Dream?\999\Y)";
    constexpr const char* MEIA_NEED_TEXT = R"(\B\HReleaser, you are not yet ready,\N\Hthis challenge requires\N\Hthe Merman Boots)";

    static_assert(MEIA_SCRIPT.size() == 36);
    static_assert(MEIA_SCRIPT[0] == 0x83 && MEIA_SCRIPT[1] == ITEM_MERMAN_BOOTS && MEIA_SCRIPT[2] == 0x01);
    static_assert(MEIA_SCRIPT[3] == 0x04 && MEIA_SCRIPT[4] == 0x1D && MEIA_SCRIPT[5] == 0x00);
    static_assert(MEIA_SCRIPT[6] == 0x0D && MEIA_SCRIPT[7] == (0x80 | MEIA_STRING));
    static_assert(MEIA_SCRIPT[6 + 18] == 0xB8 && MEIA_SCRIPT[6 + 19] == 0x01);
    static_assert(MEIA_SCRIPT[6 + 20] == 36 && MEIA_SCRIPT[6 + 21] == 59 && MEIA_SCRIPT[6 + 22] == 4);
    static_assert(MEIA_SCRIPT[6 + 23] == DREAM_TRANSITION && MEIA_SCRIPT[6 + 24] == DREAM_SOUND);
    static_assert(MEIA_SCRIPT[32] == 0x0D && MEIA_SCRIPT[33] == (0x80 | MEIA_NEED_STRING));
    static_assert(MEIA_SCRIPT[34] == 0x00 && MEIA_SCRIPT[35] == 0xFF);

    // Map strings 11 and 12. The landing is the vanilla dream ChangeMap:
    // map 100 at (5, 54), z 1. The checks are Bombs, the Iron Flail, and
    // the Hunter's Bow. A later flail or bow tier leaves the base tier in
    // the bag, so the base ids are the check.
    constexpr int GILES_STRING = 11;
    constexpr int GILES_NEED_STRING = 12;
    constexpr auto GILES_SCRIPT = yes_no_script::make_gated<ITEM_BOMB, ITEM_IRON_FLAIL, ITEM_HUNTERS_BOW>(
        static_cast<uint8_t>(0x80 | GILES_STRING),
        static_cast<uint8_t>(0x80 | GILES_NEED_STRING),
        MAP_100, 5, 54, 1, DREAM_TRANSITION, DREAM_SOUND);
    constexpr const char* GILES_TEXT = R"(\B\HReleaser, do you wish to enter\N\HGiles's Dream?\999\Y)";
    constexpr const char* GILES_NEED_TEXT =
        R"(\B\HReleaser, you are not yet ready,\N\Hthis challenge requires Bombs,\N\Hthe Flail, and the Bow.)";

    static_assert(GILES_SCRIPT.size() == 48);
    static_assert(GILES_SCRIPT[0] == 0x83 && GILES_SCRIPT[1] == ITEM_BOMB && GILES_SCRIPT[2] == 0x01);
    static_assert(GILES_SCRIPT[3] == 0x04 && GILES_SCRIPT[4] == 0x29 && GILES_SCRIPT[5] == 0x00);
    static_assert(GILES_SCRIPT[6] == 0x83 && GILES_SCRIPT[7] == ITEM_IRON_FLAIL);
    static_assert(GILES_SCRIPT[9] == 0x04 && GILES_SCRIPT[10] == 0x23 && GILES_SCRIPT[11] == 0x00);
    static_assert(GILES_SCRIPT[12] == 0x83 && GILES_SCRIPT[13] == ITEM_HUNTERS_BOW);
    static_assert(GILES_SCRIPT[15] == 0x04 && GILES_SCRIPT[16] == 0x1D && GILES_SCRIPT[17] == 0x00);
    static_assert(GILES_SCRIPT[18] == 0x0D && GILES_SCRIPT[19] == (0x80 | GILES_STRING));
    static_assert(GILES_SCRIPT[18 + 18] == 0x64 && GILES_SCRIPT[18 + 19] == 0x00);
    static_assert(GILES_SCRIPT[18 + 20] == 5 && GILES_SCRIPT[18 + 21] == 54 && GILES_SCRIPT[18 + 22] == 1);
    static_assert(GILES_SCRIPT[18 + 23] == DREAM_TRANSITION && GILES_SCRIPT[18 + 24] == DREAM_SOUND);
    static_assert(GILES_SCRIPT[44] == 0x0D && GILES_SCRIPT[45] == (0x80 | GILES_NEED_STRING));
    static_assert(GILES_SCRIPT[46] == 0x00 && GILES_SCRIPT[47] == 0xFF);

    // Map strings 13 and 14. The landing is the vanilla dream ChangeMap:
    // map 53 at (12, 19), z 3. The checks are the Iron Flail, the Merman
    // Boots, and the Sand Cape. A later flail or boots tier leaves the
    // base tier in the bag.
    constexpr int ELENE_STRING = 13;
    constexpr int ELENE_NEED_STRING = 14;
    constexpr auto ELENE_SCRIPT = yes_no_script::make_gated<ITEM_IRON_FLAIL, ITEM_MERMAN_BOOTS, ITEM_SAND_CAPE>(
        static_cast<uint8_t>(0x80 | ELENE_STRING),
        static_cast<uint8_t>(0x80 | ELENE_NEED_STRING),
        MAP_53, 12, 19, 3, DREAM_TRANSITION, DREAM_SOUND);
    constexpr const char* ELENE_TEXT = R"(\B\HReleaser, do you wish to enter\N\HElene's Dream?\999\Y)";
    constexpr const char* ELENE_NEED_TEXT =
        R"(\B\HReleaser, you are not yet ready,\N\Hthis challenge requires the Flail,\N\Hthe Merman Boots, and the Sand Cape.)";

    static_assert(ELENE_SCRIPT.size() == 48);
    static_assert(ELENE_SCRIPT[0] == 0x83 && ELENE_SCRIPT[1] == ITEM_IRON_FLAIL && ELENE_SCRIPT[2] == 0x01);
    static_assert(ELENE_SCRIPT[3] == 0x04 && ELENE_SCRIPT[4] == 0x29 && ELENE_SCRIPT[5] == 0x00);
    static_assert(ELENE_SCRIPT[6] == 0x83 && ELENE_SCRIPT[7] == ITEM_MERMAN_BOOTS);
    static_assert(ELENE_SCRIPT[9] == 0x04 && ELENE_SCRIPT[10] == 0x23 && ELENE_SCRIPT[11] == 0x00);
    static_assert(ELENE_SCRIPT[12] == 0x83 && ELENE_SCRIPT[13] == ITEM_SAND_CAPE);
    static_assert(ELENE_SCRIPT[15] == 0x04 && ELENE_SCRIPT[16] == 0x1D && ELENE_SCRIPT[17] == 0x00);
    static_assert(ELENE_SCRIPT[18] == 0x0D && ELENE_SCRIPT[19] == (0x80 | ELENE_STRING));
    static_assert(ELENE_SCRIPT[18 + 18] == 0x35 && ELENE_SCRIPT[18 + 19] == 0x00);
    static_assert(ELENE_SCRIPT[18 + 20] == 12 && ELENE_SCRIPT[18 + 21] == 19 && ELENE_SCRIPT[18 + 22] == 3);
    static_assert(ELENE_SCRIPT[18 + 23] == DREAM_TRANSITION && ELENE_SCRIPT[18 + 24] == DREAM_SOUND);
    static_assert(ELENE_SCRIPT[44] == 0x0D && ELENE_SCRIPT[45] == (0x80 | ELENE_NEED_STRING));
    static_assert(ELENE_SCRIPT[46] == 0x00 && ELENE_SCRIPT[47] == 0xFF);

    // Map strings 15 and 16. The landing is the vanilla dream ChangeMap:
    // map 109 at (12, 20), z 1. The check is the Fire Wand.
    constexpr int NESTUS_STRING = 15;
    constexpr int NESTUS_NEED_STRING = 16;
    constexpr auto NESTUS_SCRIPT = yes_no_script::make_gated<ITEM_FIRE_WAND>(
        static_cast<uint8_t>(0x80 | NESTUS_STRING),
        static_cast<uint8_t>(0x80 | NESTUS_NEED_STRING),
        MAP_109, 12, 20, 1, DREAM_TRANSITION, DREAM_SOUND);
    constexpr const char* NESTUS_TEXT = R"(\B\HReleaser, do you wish to enter\N\HNestus's Dream?\999\Y)";
    constexpr const char* NESTUS_NEED_TEXT =
        R"(\B\HReleaser, you are not yet ready,\N\Hthis challenge requires\N\Hthe Fire Wand)";

    static_assert(NESTUS_SCRIPT.size() == 36);
    static_assert(NESTUS_SCRIPT[0] == 0x83 && NESTUS_SCRIPT[1] == ITEM_FIRE_WAND && NESTUS_SCRIPT[2] == 0x01);
    static_assert(NESTUS_SCRIPT[3] == 0x04 && NESTUS_SCRIPT[4] == 0x1D && NESTUS_SCRIPT[5] == 0x00);
    static_assert(NESTUS_SCRIPT[6] == 0x0D && NESTUS_SCRIPT[7] == (0x80 | NESTUS_STRING));
    static_assert(NESTUS_SCRIPT[6 + 18] == 0x6D && NESTUS_SCRIPT[6 + 19] == 0x00);
    static_assert(NESTUS_SCRIPT[6 + 20] == 12 && NESTUS_SCRIPT[6 + 21] == 20 && NESTUS_SCRIPT[6 + 22] == 1);
    static_assert(NESTUS_SCRIPT[6 + 23] == DREAM_TRANSITION && NESTUS_SCRIPT[6 + 24] == DREAM_SOUND);
    static_assert(NESTUS_SCRIPT[32] == 0x0D && NESTUS_SCRIPT[33] == (0x80 | NESTUS_NEED_STRING));
    static_assert(NESTUS_SCRIPT[34] == 0x00 && NESTUS_SCRIPT[35] == 0xFF);
}

/**
 * When Dreamsanity is on, signs in front of Wendell's, Kline's,
 * Bonaire's, Myra's, Giles's, and Elene's houses in Inoa, plus a second
 * sign by Wendell's for Nestus, and the existing sign by Olen's house
 * on Overworld C2, ask whether to enter that dream. Bonaire also
 * requires Bombs. Meia also requires the Merman Boots. Giles also
 * requires Bombs, the Iron Flail, and the Hunter's Bow. Elene also
 * requires the Iron Flail, the Merman Boots, and the Sand Cape. Nestus
 * also requires the Fire Wand. Yes uses the vanilla dream-entry warp.
 * No closes the box. Kline also requires any one of Bombs, the Hunter's
 * Bow, the Fire Wand, and the Ice Wand.
 * Olen's nightmare warps back to the path by his sign when the timer
 * ends. The other seven dreams warp to Inoa, on the tile the A3 sign
 * uses, once the dream is cleared. Kline, Bonaire, Giles, and Nestus
 * record a spare boss bit and a later visit warps out at the boss
 * without the fight. Meia and Elene do not: Meia has no boss, and
 * Elene's clear is the talk after the four eyes. None of the exits
 * set a flag the town reads, and none warp to the vanilla house.
 * With the option off, the maps stay as they were.
 *
 * With meiaPuzzlesPresolved also on, Meia's six puzzles start solved and
 * their doors start open. Spy the Guy is still played.
 */
class PatchDreams : public GamePatch
{
public:
    explicit PatchDreams(bool enabled, bool meia_puzzles_presolved = false)
        : _enabled(enabled), _meia_puzzles_presolved(meia_puzzles_presolved) {}

    void alter_game_data(GameData& game_data) override;
    void alter_datas_file(BinaryFile& data, const GameData& game_data, const RandomizerWorld& world) override;

private:
    bool _enabled;
    bool _meia_puzzles_presolved;
};
