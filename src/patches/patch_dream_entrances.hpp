#pragma once

#include "../constants/map_codes.hpp"
#include "game_patch.hpp"
#include "yes_no_warp_script.hpp"

#include <cstdint>

/**
 * Yes/No warp scripts for the three dream entrances that need no items.
 * The format is yes_no_script::make. Byte 1 is the map-string index with
 * bit 7 set. The ChangeMap payload uses transition 4 and sound 0x49, the
 * vanilla dream entry, rather than the megalith fade.
 */
namespace dream_signs
{
    constexpr uint32_t SCRIPT_BYTES = yes_no_script::BYTES;

    constexpr uint8_t DREAM_TRANSITION = 4;
    constexpr uint8_t DREAM_SOUND = 0x49;

    // Map string 5, 6, and 41. Bit 7 selects the map string table.
    constexpr auto WENDELL_SCRIPT = yes_no_script::make(0x85, MAP_44, 6, 58, 4, DREAM_TRANSITION, DREAM_SOUND);
    constexpr auto KLINE_SCRIPT = yes_no_script::make(0x86, MAP_123, 10, 54, 3, DREAM_TRANSITION, DREAM_SOUND);
    constexpr auto OLEN_SCRIPT = yes_no_script::make(0xA9, MAP_362, 10, 16, 2, DREAM_TRANSITION, DREAM_SOUND);

    constexpr const char* WENDELL_TEXT = R"(\B\HReleaser, do you wish to enter\N\HWendell's Dream?\999\Y)";
    constexpr const char* KLINE_TEXT = R"(\B\HReleaser, do you wish to enter\N\HKline's Nightmare?\999\Y)";
    constexpr const char* OLEN_TEXT = R"(\B\HReleaser, do you wish to enter\N\HOlen's Nightmare?\999\Y)";

    static_assert(WENDELL_SCRIPT.size() == SCRIPT_BYTES);
    static_assert(KLINE_SCRIPT.size() == SCRIPT_BYTES);
    static_assert(OLEN_SCRIPT.size() == SCRIPT_BYTES);
    static_assert(WENDELL_SCRIPT[14] == 0x04 && WENDELL_SCRIPT[15] == 0x0B);
    static_assert(KLINE_SCRIPT[17] == 0x53 && KLINE_SCRIPT[25] == 0xFF);
    static_assert(OLEN_SCRIPT[23] == DREAM_TRANSITION && OLEN_SCRIPT[24] == DREAM_SOUND);
    static_assert(WENDELL_SCRIPT[23] == DREAM_TRANSITION && KLINE_SCRIPT[23] == DREAM_TRANSITION);
}

/**
 * When Dream Sanity is on, a sign in front of Wendell's and Kline's houses
 * in Inoa, and the existing sign by Olen's house on Overworld C2, asks
 * whether to enter that dream. Yes uses the vanilla dream-entry warp. No
 * closes the box. Leaving a dream is still the vanilla completion warp.
 * With the option off, the maps stay as they were.
 */
class PatchDreamEntrances : public GamePatch
{
public:
    explicit PatchDreamEntrances(bool enabled) : _enabled(enabled) {}

    void alter_datas_file(BinaryFile& data, const GameData& game_data, const RandomizerWorld& world) override;

private:
    bool _enabled;
};
