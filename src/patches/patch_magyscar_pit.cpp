#include "patch_magyscar_pit.hpp"

#include "../constants/map_codes.hpp"
#include "../tools/exception.hpp"

#include <cstdint>

namespace
{
    constexpr uint32_t MAP_TABLE = 0x28;
    constexpr int PIT_X0 = 18;
    constexpr int PIT_X1 = 26;
    constexpr int PIT_Y0 = 32;
    constexpr int PIT_Y1 = 41;
    constexpr int EXPECTED_DEEP_TILES = 73;
    constexpr uint8_t DEEP = 0x08;
    constexpr uint8_t DEEP_MARKED = 0x18;
    constexpr uint8_t SHALLOW = 0x02;
    constexpr uint8_t SHALLOW_MARKED = 0x12;
}

void PatchMagyscarPit::alter_datas_file(BinaryFile& data, const GameData&, const RandomizerWorld&)
{
    shallow_pit(data);
}

PatchMagyscarPit::Collision PatchMagyscarPit::collision(const BinaryFile& data)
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

uint32_t PatchMagyscarPit::ground_at(const Collision& map, int x, int y)
{
    return map.grid + static_cast<uint32_t>(x + y * map.width) * 8u + 1u;
}

bool PatchMagyscarPit::inside_pit(int x, int y)
{
    return x >= PIT_X0 && x <= PIT_X1 && y >= PIT_Y0 && y <= PIT_Y1;
}

void PatchMagyscarPit::shallow_pit(BinaryFile& data)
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
