#pragma once

#include <array>
#include <cstdint>

/**
 * One 26-byte Yes/No warp, and the item check that can sit in front of it.
 * Byte 1 of the warp is the string index. Bytes 18-24 are the ChangeMap
 * destination. Every other byte is the same on every sign. The resume hook
 * recognizes a sign by those bytes, so a new sign does not register itself.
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

    // The same warp with the string and the destination set to zero.
    // The hook compares the bytes that do not change.
    constexpr auto SAMPLE_WARP = make(0, 0, 0, 0, 0, 0, 0);

    static_assert(SAMPLE_WARP[0] == 0x0D);
    static_assert(SAMPLE_WARP[2] == 0x01);
    static_assert(SAMPLE_WARP[14] == 0x04 && SAMPLE_WARP[15] == 0x0B && SAMPLE_WARP[16] == 0x00);
    static_assert(SAMPLE_WARP[17] == 0x53);
    static_assert(SAMPLE_WARP[25] == 0xFF);

    // IfHasItem (0x83 item 0x01) then IfFalseGoto, once per item, then the
    // 26-byte warp, then one ctrl-0 refusal. 0x01 is "at least one", the
    // same check the softlock entrances use. A missing item jumps to the
    // refusal, so the refusal names every requirement. The warp's stalled
    // PC has to stay inside 64 bytes of this script's base.
    template<uint8_t... Items>
    constexpr auto make_gated(
        uint8_t yes_text, uint8_t no_text, uint16_t map, uint8_t x, uint8_t y, uint8_t z,
        uint8_t transition, uint8_t sound)
    {
        static_assert(sizeof...(Items) > 0);
        constexpr uint32_t count = sizeof...(Items);
        constexpr uint32_t gate = count * 6;
        static_assert(gate + 11 < 64);
        constexpr uint32_t total = gate + BYTES + 4;
        std::array<uint8_t, total> script{};
        constexpr uint8_t items[] = { Items... };
        for(uint32_t index = 0; index < count; ++index)
        {
            const uint32_t at = index * 6;
            const int32_t displacement = static_cast<int32_t>(gate + BYTES) - static_cast<int32_t>(at + 3);
            script[at] = 0x83;
            script[at + 1] = items[index];
            script[at + 2] = 0x01;
            script[at + 3] = 0x04;
            script[at + 4] = static_cast<uint8_t>(displacement & 0xFF);
            script[at + 5] = static_cast<uint8_t>(static_cast<uint32_t>(displacement) >> 8);
        }
        const auto yes = make(yes_text, map, x, y, z, transition, sound);
        for(uint32_t index = 0; index < BYTES; ++index)
            script[gate + index] = yes[index];
        script[gate + BYTES] = 0x0D;
        script[gate + BYTES + 1] = no_text;
        script[gate + BYTES + 2] = 0x00;
        script[gate + BYTES + 3] = 0xFF;
        return script;
    }

    // IfHasItem (0x83 item 0x01) then IfTrueGoto (0x03), once per item, so
    // any one of the items reaches the 26-byte Yes/No warp. When no check
    // jumps, the script falls into one ctrl-0 refusal, which sits between
    // the checks and the warp, and ends there. The warp's stalled PC has to
    // stay inside 64 bytes of this script's base.
    template<uint8_t... Items>
    constexpr auto make_gated_any(
        uint8_t yes_text, uint8_t no_text, uint16_t map, uint8_t x, uint8_t y, uint8_t z,
        uint8_t transition, uint8_t sound)
    {
        static_assert(sizeof...(Items) > 0);
        constexpr uint32_t count = sizeof...(Items);
        constexpr uint32_t refusal = count * 6;
        constexpr uint32_t gate = refusal + 4;
        static_assert(gate + 11 < 64);
        constexpr uint32_t total = gate + BYTES;
        std::array<uint8_t, total> script{};
        constexpr uint8_t items[] = { Items... };
        for(uint32_t index = 0; index < count; ++index)
        {
            const uint32_t at = index * 6;
            const int32_t displacement = static_cast<int32_t>(gate) - static_cast<int32_t>(at + 3);
            script[at] = 0x83;
            script[at + 1] = items[index];
            script[at + 2] = 0x01;
            script[at + 3] = 0x03;
            script[at + 4] = static_cast<uint8_t>(displacement & 0xFF);
            script[at + 5] = static_cast<uint8_t>(static_cast<uint32_t>(displacement) >> 8);
        }
        script[refusal] = 0x0D;
        script[refusal + 1] = no_text;
        script[refusal + 2] = 0x00;
        script[refusal + 3] = 0xFF;
        const auto yes = make(yes_text, map, x, y, z, transition, sound);
        for(uint32_t index = 0; index < BYTES; ++index)
            script[gate + index] = yes[index];
        return script;
    }

    // Any one of the items reaches the Yes/No warp. With none of them, the
    // last check falls through to the refusal.
    constexpr auto ANY_ITEM_EXAMPLE = make_gated_any<0x01, 0x02, 0x03, 0x04>(0x80, 0x81, 0, 0, 0, 0, 0, 0);
    static_assert(ANY_ITEM_EXAMPLE.size() == 54);
    static_assert(ANY_ITEM_EXAMPLE[0] == 0x83 && ANY_ITEM_EXAMPLE[1] == 0x01 && ANY_ITEM_EXAMPLE[2] == 0x01);
    static_assert(ANY_ITEM_EXAMPLE[3] == 0x03 && ANY_ITEM_EXAMPLE[4] == 0x19 && ANY_ITEM_EXAMPLE[5] == 0x00);
    static_assert(ANY_ITEM_EXAMPLE[6] == 0x83 && ANY_ITEM_EXAMPLE[7] == 0x02);
    static_assert(ANY_ITEM_EXAMPLE[9] == 0x03 && ANY_ITEM_EXAMPLE[10] == 0x13 && ANY_ITEM_EXAMPLE[11] == 0x00);
    static_assert(ANY_ITEM_EXAMPLE[12] == 0x83 && ANY_ITEM_EXAMPLE[13] == 0x03);
    static_assert(ANY_ITEM_EXAMPLE[15] == 0x03 && ANY_ITEM_EXAMPLE[16] == 0x0D && ANY_ITEM_EXAMPLE[17] == 0x00);
    static_assert(ANY_ITEM_EXAMPLE[18] == 0x83 && ANY_ITEM_EXAMPLE[19] == 0x04);
    static_assert(ANY_ITEM_EXAMPLE[21] == 0x03 && ANY_ITEM_EXAMPLE[22] == 0x07 && ANY_ITEM_EXAMPLE[23] == 0x00);
    static_assert(ANY_ITEM_EXAMPLE[24] == 0x0D && ANY_ITEM_EXAMPLE[25] == 0x81);
    static_assert(ANY_ITEM_EXAMPLE[26] == 0x00 && ANY_ITEM_EXAMPLE[27] == 0xFF);
    static_assert(ANY_ITEM_EXAMPLE[28] == 0x0D && ANY_ITEM_EXAMPLE[29] == 0x80);
    static_assert(ANY_ITEM_EXAMPLE[28 + 17] == 0x53 && ANY_ITEM_EXAMPLE[53] == 0xFF);

    // Several requirements share one refusal. Each failed check jumps to
    // that refusal, and the 26-byte Yes/No warp still follows the checks.
    constexpr auto THREE_ITEM_EXAMPLE = make_gated<0x01, 0x02, 0x03>(0x80, 0x81, 0, 0, 0, 0, 0, 0);
    static_assert(THREE_ITEM_EXAMPLE.size() == 48);
    static_assert(THREE_ITEM_EXAMPLE[0] == 0x83 && THREE_ITEM_EXAMPLE[1] == 0x01);
    static_assert(THREE_ITEM_EXAMPLE[3] == 0x04 && THREE_ITEM_EXAMPLE[4] == 0x29 && THREE_ITEM_EXAMPLE[5] == 0x00);
    static_assert(THREE_ITEM_EXAMPLE[6] == 0x83 && THREE_ITEM_EXAMPLE[7] == 0x02);
    static_assert(THREE_ITEM_EXAMPLE[9] == 0x04 && THREE_ITEM_EXAMPLE[10] == 0x23 && THREE_ITEM_EXAMPLE[11] == 0x00);
    static_assert(THREE_ITEM_EXAMPLE[12] == 0x83 && THREE_ITEM_EXAMPLE[13] == 0x03);
    static_assert(THREE_ITEM_EXAMPLE[15] == 0x04 && THREE_ITEM_EXAMPLE[16] == 0x1D && THREE_ITEM_EXAMPLE[17] == 0x00);
    static_assert(THREE_ITEM_EXAMPLE[18] == 0x0D && THREE_ITEM_EXAMPLE[19] == 0x80);
    static_assert(THREE_ITEM_EXAMPLE[44] == 0x0D && THREE_ITEM_EXAMPLE[45] == 0x81);
    static_assert(THREE_ITEM_EXAMPLE[46] == 0x00 && THREE_ITEM_EXAMPLE[47] == 0xFF);
}
