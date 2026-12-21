#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "game_patch.hpp"
#include "../tools/mips_tools.hpp"

/**
 * Shop Sanity: a one-time unique purchase in front of each restocking shelf
 * at Naomi's (Items #1-#3) and Lurvy's (Items #1-#4). After that sale the
 * existing restocking item takes the shelf.
 *
 * Map scripts are not resized. Growing shop maps froze load on a black screen.
 * Each restocking 0x82 argument becomes a sentinel. The shop-receive jal
 * swaps in the unique or restocking item. FlagOn runs on the 99 gold charge
 * after a successful unique give. Sprite, gold, and clerk text follow the
 * same flag: unique until that bit is set, restock after.
 */
class PatchShopSanity : public GamePatch
{
public:
    explicit PatchShopSanity(bool enabled);

    void alter_datas_file(BinaryFile& data, const GameData& game_data, const RandomizerWorld& world) override;
    void alter_exe_file(PsxExeFile& exe, const GameData& game_data, const RandomizerWorld& world) override;

private:
    enum class Offer
    {
        Naomi1, Naomi2, Naomi3, Lurvy1, Lurvy2, Lurvy3, Lurvy4
    };

    struct Shelf
    {
        const char* unique_name;
        const char* restock_name;
        uint16_t flag;
        uint16_t map_id;
        uint8_t entity;
        uint8_t offer_string;
        Offer offer;
    };

    struct Row
    {
        uint8_t sentinel = 0;
        uint8_t unique_item = 0;
        uint8_t restock_item = 0;
        uint8_t unique_sprite = 0;
        uint8_t restock_sprite = 0;
        uint8_t entity = 0;
        uint8_t offer_string = 0;
        uint16_t flag = 0;
        uint16_t map_id = 0;
        uint16_t unique_price = 0;
        uint16_t restock_price = 0;
        std::string restock_text;
    };

    bool _enabled;
    std::vector<Row> _rows;

    static std::vector<Shelf> all_shelves();
    static std::string format_offer(Offer offer, const std::string& name, const std::string& price);
    static uint32_t aligned_cstring_size(const std::string& text);
    static void append_cstring_aligned(MipsCode& code, const std::string& text);
    static void expect_words(const PsxExeFile& exe, uint32_t address, const uint32_t* words,
                             size_t count, const char* site);
    static void expect_jal(const PsxExeFile& exe, uint32_t address, const char* message);
    static void set_jal(PsxExeFile& exe, uint32_t address, uint32_t target, bool delay_nop);
    static void set_jal_then_nop(PsxExeFile& exe, uint32_t address, uint32_t target);
    static void emit_if_bought(MipsCode& code, uint16_t flag, const std::string& bought);
    static void emit_load_map(MipsCode& code, const MipsRegister& dest);
    MipsCode emit_receive_helper(uint32_t continue_va) const;
    MipsCode emit_adjust_price() const;
    static MipsCode emit_nine_a_wrap(uint32_t adjust);
    MipsCode emit_flag_on_sale() const;
    static MipsCode emit_nine_nine_wrap(uint32_t adjust, uint32_t flag_on_sale);
    MipsCode emit_sprite_helper() const;
    MipsCode emit_dialog_helper(const std::vector<uint32_t>& restock_text_va) const;
};
