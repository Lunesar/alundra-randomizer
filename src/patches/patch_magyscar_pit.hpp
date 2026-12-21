#pragma once

#include <cstdint>

#include "game_patch.hpp"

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
    void alter_datas_file(BinaryFile& data, const GameData& game_data, const RandomizerWorld& world) override;

private:
    struct Collision
    {
        uint32_t grid;
        int width;
        int height;
    };

    static Collision collision(const BinaryFile& data);
    static uint32_t ground_at(const Collision& map, int x, int y);
    static bool inside_pit(int x, int y);
    static void shallow_pit(BinaryFile& data);
};
