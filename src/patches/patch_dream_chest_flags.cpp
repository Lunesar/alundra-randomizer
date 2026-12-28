#include "patch_dream_chest_flags.hpp"

#include "../constants/flags.hpp"
#include "../tools/exception.hpp"

#include <cstdint>

void PatchDreamChestFlags::alter_datas_file(BinaryFile& data, const GameData&, const RandomizerWorld&)
{
    give_olens_falcon_a_collected_flag(data);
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
