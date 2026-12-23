#include "patch_dream_chest_flags.hpp"

#include "../constants/flags.hpp"
#include "../tools/exception.hpp"

#include <cstdint>

void PatchDreamChestFlags::alter_datas_file(BinaryFile& data, const GameData&, const RandomizerWorld&)
{
    give_olens_falcon_a_collected_flag(data);
    split_elenes_shared_herb_flag(data);
}

/**
 * Map 362 entity, record 0x4F9F570, stores collected flag 0. The open path
 * copies that halfword and calls FlagOn. FlagOn(0) returns immediately, so
 * the falcon is full on every visit. Item placement writes the contents byte
 * at 0x4F9F582 on its own.
 */
void PatchDreamChestFlags::give_olens_falcon_a_collected_flag(BinaryFile& data)
{
    constexpr uint32_t FLAG_ADDRESS = 0x4F9F580;

    if(data.get_word_le(FLAG_ADDRESS) != 0)
        throw RandomizerException("Olen's Nightmare falcon already has a collected flag.");

    data.set_word_le(FLAG_ADDRESS, FLAG_OLENS_NIGHTMARE_FALCON.event_code());
}

/**
 * Map 54, the two herbs on the column reached from Meia's head. Records
 * 0xD67220 (x=74) and 0xD67234 (x=76) both store 0x0428. Opening one sets
 * the bit the other chest checks, so the second chest is already empty.
 * The left chest keeps 0x0428. The right chest gets its own bit.
 */
void PatchDreamChestFlags::split_elenes_shared_herb_flag(BinaryFile& data)
{
    constexpr uint32_t LEFT_FLAG = 0xD67230;
    constexpr uint32_t RIGHT_FLAG = 0xD67244;
    constexpr uint16_t SHARED = 0x0428;

    if(data.get_word_le(LEFT_FLAG) != SHARED)
        throw RandomizerException("Elene's left Meia-head herb does not still use flag 0x0428.");
    if(data.get_word_le(RIGHT_FLAG) != SHARED)
        throw RandomizerException("Elene's right Meia-head herb does not still share flag 0x0428.");

    data.set_word_le(RIGHT_FLAG, FLAG_ELENES_DREAM_FIRE_COLUMN_RIGHT.event_code());
}
