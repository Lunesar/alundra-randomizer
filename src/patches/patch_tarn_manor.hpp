#pragma once

#include <cstdint>
#include <initializer_list>
#include <vector>

#include "game_patch.hpp"

/**
 * Tarn's Manor table, the Book of Elna on the retail disc.
 *
 * Map 117 entity 20 is a ground sprite. B[1] shows it with ActivateEntity.
 * A placed item keeps the "{name} obtained!" popup. That popup is the entity's
 * own AI (sprite byte +0x14 selects it). On overlap it gives sprite-30 and
 * FlagOns the word at entity+640. Vanilla leaves the collected halfword 0, so
 * the ground-item tick stores -1 there and the check never sticks. The Book
 * of Elna sentence is a different path: touch sets 0x83E8, opcode 0x82 gives
 * the item, and the dialog is "Received the Book of Elna." A book-like sprite
 * still takes that path. An item sprite usually does not, which is why the
 * sentence never appears and the sprite comes back.
 *
 * The collected halfword is 0x03B9. The tick hides an entity whose flag is
 * set in the record but still clear in memory, so the tick keeps this one
 * visible and stores 0x03B9 at entity+640. The popup's existing FlagOn then
 * sets the check. The scene also sets it when the dialog path runs. 0x006C
 * stays the story gate and is not this check. Once the check is on, a later
 * visit ends the map event. The door back into the room is the follow-up
 * trigger, and that trigger takes control until temp flag 0x8006. Re-entering
 * already standing there never sets 0x8006, so the visit must not start it.
 * The book scene still reaches the trigger on the same visit, after control
 * is given back.
 *
 * The cave in this file is the empty space the new script is written into.
 * Map 117's D table has 24 fixed slots. Slots 1 and 23 hold scripts, and the
 * entities that use a D script point at those two. Slots 2 through 22 are
 * zero in vanilla and no entity selects them, so that space is empty. B[1]
 * cannot grow in place, because its jumps are halfword offsets, so the new
 * script is written into those 42 bytes and the original script branches
 * there and back.
 */
class PatchTarnManor : public GamePatch
{
public:
    void alter_datas_file(BinaryFile& data, const GameData&, const RandomizerWorld&) override;
    void alter_exe_file(PsxExeFile& exe, const GameData&, const RandomizerWorld&) override;

private:
    static void expect_bytes(const BinaryFile& data, uint32_t address,
                             std::initializer_list<uint8_t> expected, const char* label);
    static int32_t distance(uint32_t target, uint32_t origin);
    static void append_u16(std::vector<uint8_t>& bytes, int32_t value);
    static void append_branch(std::vector<uint8_t>& bytes, uint8_t opcode, int32_t relative);
    static void append_goto(std::vector<uint8_t>& bytes, int32_t relative);
    static void append_if_flag_on(std::vector<uint8_t>& bytes, uint16_t flag, int32_t relative);
    static void append_flag_on(std::vector<uint8_t>& bytes, uint16_t flag);
    static std::vector<uint8_t> branch_bytes(uint8_t opcode, int32_t relative, uint32_t pad);
};
