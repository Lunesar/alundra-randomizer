#pragma once

#include <array>
#include <cstdint>

/**
 * One 26-byte Yes/No warp. Byte 1 is the string index. Bytes 18-24 are the
 * ChangeMap destination. The other bytes are the shape the resume hook
 * matches, so a new sign does not register itself with that hook.
 */
namespace yes_no_script
{
    constexpr uint32_t BYTES = 26;

    constexpr std::array<uint8_t, BYTES> make(
        uint8_t text, uint16_t map, uint8_t x, uint8_t y, uint8_t z,
        uint8_t transition, uint8_t sound)
    {
        return {
            0x0D, text, 0x01,
            0x50, 0x04,
            0x36, 0xE7, 0x83,
            0x06, 0xE7, 0x83,
            0x44,
            0x51,
            0x11,
            0x04, 0x0B, 0x00,
            0x53,
            static_cast<uint8_t>(map & 0xFF),
            static_cast<uint8_t>(map >> 8),
            x, y, z, transition, sound,
            0xFF
        };
    }

    constexpr auto SHAPE = make(0, 0, 0, 0, 0, 0, 0);

    static_assert(SHAPE[0] == 0x0D);
    static_assert(SHAPE[2] == 0x01);
    static_assert(SHAPE[14] == 0x04 && SHAPE[15] == 0x0B && SHAPE[16] == 0x00);
    static_assert(SHAPE[17] == 0x53);
    static_assert(SHAPE[25] == 0xFF);
}
