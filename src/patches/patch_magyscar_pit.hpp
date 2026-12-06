#pragma once

#include "game_patch.hpp"
#include "../constants/map_codes.hpp"
#include "../tools/exception.hpp"

/**
 * The Magyscar pool on map 90 is optional and has no chest.
 * Falling in from the lowering platforms, or taking the pad after the elevator
 * room, leaves you in that pool. The exit pad sits on the upper platform, and
 * the ladder is the only climb up to it. Deep water refuses a step without
 * Merman Boots, so either arrival is a softlock.
 *
 * Deep water is ground bits 1–3 equal to 0x08. The boots check blocks a tile
 * when (ground & 0x0E) == 0x08. Shallow water in Coastal Cave is those same
 * bits equal to 0x02, and bit 0x10 is left as it was. This rewrite touches
 * only the 73 deep tiles in this pool. The watery chest room on map 88 stays
 * deep, and so does every other map.
 */
class PatchMagyscarPit : public GamePatch
{
public:
    void alter_datas_file(BinaryFile& data, const GameData&, const RandomizerWorld&) override
    {
        shallow_pit(data);
    }

private:
    struct Collision
    {
        uint32_t grid;
        int width;
        int height;
    };

    static constexpr uint32_t MAP_TABLE = 0x28;
    static constexpr int PIT_X0 = 18;
    static constexpr int PIT_X1 = 26;
    static constexpr int PIT_Y0 = 32;
    static constexpr int PIT_Y1 = 41;
    static constexpr int EXPECTED_DEEP_TILES = 73;
    static constexpr uint8_t DEEP = 0x08;
    static constexpr uint8_t DEEP_MARKED = 0x18;
    static constexpr uint8_t SHALLOW = 0x02;
    static constexpr uint8_t SHALLOW_MARKED = 0x12;

    static Collision collision(const BinaryFile& data)
    {
        const uint32_t room = data.get_long_le(MAP_TABLE + MAP_MAGYSCAR_90 * 4);
        const uint32_t block = room + data.get_long_le(room + 4);
        Collision map;
        map.width = data.get_byte(block);
        map.height = data.get_byte(block + 1);
        // Four size bytes, then 256 map-copy records of 6 bytes, then the tile grid.
        map.grid = block + 4 + 256 * 6;
        return map;
    }

    static uint32_t ground_at(const Collision& map, int x, int y)
    {
        return map.grid + static_cast<uint32_t>(x + y * map.width) * 8u + 1u;
    }

    static bool inside_pit(int x, int y)
    {
        return x >= PIT_X0 && x <= PIT_X1 && y >= PIT_Y0 && y <= PIT_Y1;
    }

    static void shallow_pit(BinaryFile& data)
    {
        const Collision map = collision(data);
        if(map.width != 52 || map.height != 60)
            throw RandomizerException("Magyscar pit map is not the retail size.");

        int found = 0;
        for(int y = 0; y < map.height; ++y)
        {
            for(int x = 0; x < map.width; ++x)
            {
                const uint8_t ground = data.get_byte(ground_at(map, x, y));
                if((ground & 0x0E) != DEEP)
                    continue;
                if(!inside_pit(x, y))
                    throw RandomizerException("Magyscar map 90 has deep water outside the pit.");
                if(ground != DEEP && ground != DEEP_MARKED)
                    throw RandomizerException("Magyscar pit has an unexpected deep-water ground byte.");
                ++found;
            }
        }
        if(found != EXPECTED_DEEP_TILES)
            throw RandomizerException("Magyscar pit did not contain the retail deep-water tiles.");

        for(int y = PIT_Y0; y <= PIT_Y1; ++y)
        {
            for(int x = PIT_X0; x <= PIT_X1; ++x)
            {
                const uint32_t at = ground_at(map, x, y);
                const uint8_t ground = data.get_byte(at);
                if(ground == DEEP)
                    data.set_byte(at, SHALLOW);
                else if(ground == DEEP_MARKED)
                    data.set_byte(at, SHALLOW_MARKED);
            }
        }
    }
};
