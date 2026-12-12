#pragma once

#include "game_patch.hpp"
#include "../constants/flags.hpp"
#include "../constants/item_codes.hpp"
#include "../constants/map_codes.hpp"
#include "../model/item_source.hpp"
#include "../model/randomizer_world.hpp"
#include "../tools/exception.hpp"
#include "../tools/mips_tools.hpp"
#include "../tools/psx_exe_file.hpp"
#include "../tools/textbox_formatter.hpp"

#include <cstdint>
#include <string>
#include <vector>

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
    explicit PatchShopSanity(bool enabled) : _enabled(enabled) {}

    void alter_datas_file(BinaryFile& data, const GameData&, const RandomizerWorld& world) override
    {
        if(!_enabled)
            return;
        _rows.clear();
        uint8_t sentinel = SENTINEL_BASE;
        for(const Shelf& shelf : all_shelves())
        {
            ItemSource* restock = world.item_source(std::string(shelf.restock_name));
            ItemSource* unique = world.item_source(std::string(shelf.unique_name));
            if(restock->addresses().empty())
            {
                throw RandomizerException(std::string("Shop Sanity missing restock give for ")
                                          + shelf.restock_name);
            }
            if(restock->sprite_addresses().empty())
            {
                throw RandomizerException(std::string("Shop Sanity missing restock sprite for ")
                                          + shelf.restock_name);
            }
            if(restock->price_addresses().empty())
            {
                throw RandomizerException(std::string("Shop Sanity missing restock price for ")
                                          + shelf.restock_name);
            }

            const uint32_t item_byte = restock->addresses().front();
            Row row;
            row.sentinel = sentinel++;
            row.restock_item = data.get_byte(item_byte);
            row.restock_sprite = data.get_byte(restock->sprite_addresses().front());
            row.restock_price = data.get_word_le(restock->price_addresses().front());
            row.flag = shelf.flag;
            row.map_id = shelf.map_id;
            row.entity = shelf.entity;
            row.offer_string = shelf.offer_string;
            row.restock_text = format_offer(shelf.offer, restock->contents_name(),
                                            std::to_string(row.restock_price));

            if(unique->is_remote())
            {
                row.unique_item = ITEM_REMOTE;
                if(unique->remote()->price.has_value())
                    row.unique_price = *unique->remote()->price;
                else
                    row.unique_price = row.restock_price;
            }
            else if(unique->item() != nullptr)
            {
                row.unique_item = unique->item()->id();
                row.unique_price = unique->item()->gold_value();
            }
            else
                throw RandomizerException(std::string("Shop Sanity unique has no item: ") + shelf.unique_name);

            row.unique_sprite = static_cast<uint8_t>(row.unique_item + 0x1E);
            unique->price_addresses(restock->price_addresses());
            data.set_byte(item_byte, row.sentinel);
            for(uint32_t addr : restock->sprite_addresses())
                data.set_byte(addr, row.unique_sprite);
            for(uint32_t addr : restock->price_addresses())
                data.set_word_le(addr, row.unique_price);
            _rows.push_back(std::move(row));
        }
    }

    void alter_exe_file(PsxExeFile& exe, const GameData&, const RandomizerWorld&) override
    {
        if(!_enabled || _rows.empty())
            return;

        expect_jal(exe, SHOP_RECEIVE_CALL, "Shop Sanity expected a jal at the shop receive call.");
        expect_words(exe, NINE_A_SLT, NINE_A_WORDS, 2, "Shop Sanity 9A gold check");
        expect_words(exe, NINE_NINE_SLT, NINE_NINE_WORDS, 2, "Shop Sanity 99 gold charge");
        expect_words(exe, SPRITE_LBU, SPRITE_WORDS, 1, "Shop Sanity entity sprite load");
        expect_words(exe, DIALOG_ADDU, DIALOG_WORDS, 2, "Shop Sanity clerk dialog lookup");

        const uint32_t site_word = exe.get_long_le(SHOP_RECEIVE_CALL);
        const uint32_t continue_va = 0x80000000u | ((site_word & 0x03FFFFFFu) << 2);

        std::vector<uint32_t> restock_text_va;
        restock_text_va.reserve(_rows.size());
        {
            MipsCode strings;
            for(const Row& row : _rows)
            {
                restock_text_va.push_back(0);
                append_cstring_aligned(strings, row.restock_text);
            }
            const uint32_t base = exe.inject_code(strings);
            uint32_t cursor = 0;
            for(size_t i = 0; i < _rows.size(); ++i)
            {
                restock_text_va[i] = base + cursor;
                cursor += aligned_cstring_size(_rows[i].restock_text);
            }
        }

        const uint32_t adjust = exe.inject_code(emit_adjust_price());
        const uint32_t flag_on_sale = exe.inject_code(emit_flag_on_sale());
        const uint32_t nine_a = exe.inject_code(emit_nine_a_wrap(adjust));
        const uint32_t nine_nine = exe.inject_code(emit_nine_nine_wrap(adjust, flag_on_sale));
        const uint32_t sprite = exe.inject_code(emit_sprite_helper());
        const uint32_t dialog = exe.inject_code(emit_dialog_helper(restock_text_va));
        const uint32_t receive = exe.inject_code(emit_receive_helper(continue_va));

        set_jal(exe, SHOP_RECEIVE_CALL, receive, false);
        set_jal_then_nop(exe, NINE_A_SLT, nine_a);
        set_jal_then_nop(exe, NINE_NINE_SLT, nine_nine);
        set_jal(exe, SPRITE_LBU, sprite, false);
        set_jal_then_nop(exe, DIALOG_ADDU, dialog);
    }

private:
    bool _enabled;

    static constexpr uint8_t SENTINEL_BASE = 0x5B;
    static constexpr uint32_t SHOP_RECEIVE_CALL = 0x2117C;
    static constexpr uint32_t NINE_A_SLT = 0x21E2C;
    static constexpr uint32_t NINE_NINE_SLT = 0x21DB8;
    static constexpr uint32_t SPRITE_LBU = 0x1B3B4;
    static constexpr uint32_t DIALOG_ADDU = 0x237D0;
    static constexpr uint32_t FLAG_ON = 0x80033240;
    static constexpr uint32_t EVENT_FLAGS = 0x801DD334;
    static constexpr uint32_t LOADED_MAP = 0x801F5358;
    static constexpr uint32_t TRY_OPEN_DIALOG = 0x80083F74;
    static constexpr uint32_t NINE_A_SUCCESS = 0x80041638;
    static constexpr uint32_t NINE_A_FAIL = 0x80041640;
    static constexpr uint32_t NINE_NINE_CHARGE = 0x800415C4;
    static constexpr uint32_t NINE_NINE_FAIL = 0x800415D8;
    static constexpr uint32_t NINE_A_WORDS[] = { 0x0044102A, 0x14400003 };
    static constexpr uint32_t NINE_NINE_WORDS[] = { 0x0044102A, 0x14400006 };
    static constexpr uint32_t SPRITE_WORDS[] = { 0x92050006 };
    static constexpr uint32_t DIALOG_WORDS[] = { 0x00708021, 0x0C020FDD };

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

    std::vector<Row> _rows;

    static std::vector<Shelf> all_shelves()
    {
        return {
            { "Naomi's Shop: Item #1 unique", "Naomi's Shop: Item #1 (Herbs)",
              FLAG_NAOMI_SHOP_1_UNIQUE.event_code(), MAP_258, 3, 0x81, Offer::Naomi1 },
            { "Naomi's Shop: Item #2 unique", "Naomi's Shop: Item #2 (Strength Tonic)",
              FLAG_NAOMI_SHOP_2_UNIQUE.event_code(), MAP_258, 4, 0x82, Offer::Naomi2 },
            { "Naomi's Shop: Item #3 unique", "Naomi's Shop: Item #3 (Magic Elixyr)",
              FLAG_NAOMI_SHOP_3_UNIQUE.event_code(), MAP_258, 5, 0x83, Offer::Naomi3 },
            { "Lurvy's Shop: Item #1 unique", "Lurvy's Shop: Item #1 (Herbs)",
              FLAG_LURVY_SHOP_1_UNIQUE.event_code(), MAP_398, 1, 0x87, Offer::Lurvy1 },
            { "Lurvy's Shop: Item #2 unique", "Lurvy's Shop: Item #2 (Strength Tonic)",
              FLAG_LURVY_SHOP_2_UNIQUE.event_code(), MAP_398, 2, 0x88, Offer::Lurvy2 },
            { "Lurvy's Shop: Item #3 unique", "Lurvy's Shop: Item #3 (Strength Elixyr)",
              FLAG_LURVY_SHOP_3_UNIQUE.event_code(), MAP_398, 3, 0xA2, Offer::Lurvy3 },
            { "Lurvy's Shop: Item #4 unique", "Lurvy's Shop: Item #4 (Magic Elixyr)",
              FLAG_LURVY_SHOP_4_UNIQUE.event_code(), MAP_398, 4, 0x89, Offer::Lurvy4 },
        };
    }

    static std::string format_offer(Offer offer, const std::string& name, const std::string& price)
    {
        switch(offer)
        {
            case Offer::Naomi1:
                return TextboxFormatter(
                    R"(\DIf you'd like to purchase )" + name + R"(, the cost will be )" +
                    price + R"( Gilder. Is that satisfactory? \0100\Y)").format();
            case Offer::Naomi2:
                return TextboxFormatter(
                    R"(\DAh, yes! )" + name +
                    R"(! The prime choice of adventurers such as yourself! It costs, )" +
                    price + R"( Gilder, ok? \0100\Y)").format();
            case Offer::Naomi3:
                return TextboxFormatter(
                    R"(\D)" + name + "! For just " + price +
                    R"( Gilder, it can be put to work to make all your dreams come true! Want it? \0100\Y)").format();
            case Offer::Lurvy1:
                return TextboxFormatter(
                    R"(\CThat there )" + name + R"('ll run you )" + price +
                    R"( Gilder. Okay? \0100\Y)").format();
            case Offer::Lurvy2:
                return TextboxFormatter(
                    R"(\C)" + name + R"('ll run ya )" + price +
                    R"( Gilder these days. Soun' like a deal?\0100\Y)").format();
            case Offer::Lurvy3:
                return TextboxFormatter(
                    R"(\C)" + name + R"( costs )" + price +
                    R"( Gilder 'round here.\0100\Y)").format();
            case Offer::Lurvy4:
                return TextboxFormatter(
                    R"(\C)" + name + R"( costs )" + price +
                    R"( Gilder. Ya still in the market for one?\0100\Y)").format();
        }
        throw RandomizerException("Shop Sanity missing clerk line.");
    }

    static uint32_t aligned_cstring_size(const std::string& text)
    {
        return (static_cast<uint32_t>(text.size()) + 4u) & ~3u;
    }

    static void append_cstring_aligned(MipsCode& code, const std::string& text)
    {
        code.insert(code.end(), text.begin(), text.end());
        code.add_byte(0);
        while(code.size() % 4)
            code.add_byte(0);
    }

    static void expect_words(const PsxExeFile& exe, uint32_t address, const uint32_t* words,
                             size_t count, const char* site)
    {
        for(size_t index = 0; index < count; ++index)
        {
            const uint32_t found = exe.get_long_le(address + static_cast<uint32_t>(index * 4));
            if(found != words[index])
            {
                throw RandomizerException(std::string(site) + " does not match this executable.");
            }
        }
    }

    static void expect_jal(const PsxExeFile& exe, uint32_t address, const char* message)
    {
        if((exe.get_long_le(address) >> 26) != 3)
            throw RandomizerException(message);
    }

    static void set_jal(PsxExeFile& exe, uint32_t address, uint32_t target, bool delay_nop)
    {
        MipsCode site;
        site.jal(target, delay_nop);
        exe.set_code(address, site);
    }

    static void set_jal_then_nop(PsxExeFile& exe, uint32_t address, uint32_t target)
    {
        set_jal(exe, address, target, true);
    }

    static void emit_if_bought(MipsCode& code, uint16_t flag, const std::string& bought)
    {
        code.set_(reg_AT, EVENT_FLAGS);
        code.lb(reg_T0, reg_AT, static_cast<uint16_t>(flag >> 3));
        code.andi(reg_T1, reg_T0, static_cast<uint16_t>(1u << (flag & 7)));
        code.bne(reg_T1, reg_ZERO, bought);
    }

    static void emit_load_map(MipsCode& code, const MipsRegister& dest)
    {
        code.set_(dest, LOADED_MAP);
        code.lw(dest, dest);
    }

    MipsCode emit_receive_helper(uint32_t continue_va) const
    {
        MipsCode code;
        for(size_t i = 0; i < _rows.size(); ++i)
        {
            const Row& row = _rows[i];
            const std::string next = "n" + std::to_string(i);
            const std::string bought = "b" + std::to_string(i);
            code.bne_(reg_A0, row.sentinel, next);
            emit_if_bought(code, row.flag, bought);
            // FlagOn waits until the 99 charge so ra still returns to opcode 0x82.
            code.addiu(reg_A0, reg_ZERO, row.unique_item);
            code.bra_("go");
            code.label_(bought);
            code.addiu(reg_A0, reg_ZERO, row.restock_item);
            code.bra_("go");
            code.label_(next);
        }
        code.label_("go");
        code.j(continue_va);
        return code;
    }

    MipsCode emit_adjust_price() const
    {
        MipsCode code;
        code.lw(reg_T0, reg_S0);
        code.lb(reg_T1, reg_T0);
        code.andi(reg_T1, reg_T1, 0xFF);
        code.bne_(reg_T1, 0x9A, "try99");
        code.lb(reg_T3, reg_T0, 20);
        code.andi(reg_T3, reg_T3, 0xFF);
        code.bne_(reg_T3, 0x82, "done");
        code.lb(reg_T3, reg_T0, 21);
        code.andi(reg_T3, reg_T3, 0xFF);
        code.bra_("found");
        code.label_("try99");
        code.bne_(reg_T1, 0x99, "done");
        code.lb(reg_T3, reg_T0, static_cast<uint16_t>(static_cast<int16_t>(-19)));
        code.andi(reg_T3, reg_T3, 0xFF);
        code.bne_(reg_T3, 0x82, "done");
        code.lb(reg_T3, reg_T0, static_cast<uint16_t>(static_cast<int16_t>(-18)));
        code.andi(reg_T3, reg_T3, 0xFF);
        code.label_("found");
        for(size_t i = 0; i < _rows.size(); ++i)
        {
            const Row& row = _rows[i];
            const std::string next = "p" + std::to_string(i);
            const std::string bought = "q" + std::to_string(i);
            code.bne_(reg_T3, row.sentinel, next);
            emit_if_bought(code, row.flag, bought);
            code.addiu(reg_A0, reg_ZERO, row.unique_price);
            code.bra_("done");
            code.label_(bought);
            code.addiu(reg_A0, reg_ZERO, row.restock_price);
            code.bra_("done");
            code.label_(next);
        }
        code.label_("done");
        code.jr(reg_RA);
        return code;
    }

    static MipsCode emit_nine_a_wrap(uint32_t adjust)
    {
        MipsCode code;
        code.addiu(reg_SP, static_cast<uint16_t>(-16));
        code.sw(reg_RA, reg_SP);
        code.sw(reg_V0, reg_SP, 4);
        code.jal(adjust);
        code.lw(reg_T2, reg_SP, 4);
        code.slt(reg_V0, reg_T2, reg_A0);
        code.lw(reg_RA, reg_SP);
        code.addiu(reg_SP, 16);
        code.bne(reg_V0, reg_ZERO, "fail");
        code.addiu(reg_V0, reg_ZERO, 1);
        code.j(NINE_A_SUCCESS);
        code.label_("fail");
        code.j(NINE_A_FAIL);
        return code;
    }

    MipsCode emit_flag_on_sale() const
    {
        MipsCode code;
        code.addiu(reg_SP, static_cast<uint16_t>(-8));
        code.sw(reg_RA, reg_SP);
        code.lw(reg_T0, reg_S0);
        code.lb(reg_T1, reg_T0);
        code.andi(reg_T1, reg_T1, 0xFF);
        code.bne_(reg_T1, 0x99, "ret");
        code.lb(reg_T3, reg_T0, static_cast<uint16_t>(static_cast<int16_t>(-19)));
        code.andi(reg_T3, reg_T3, 0xFF);
        code.bne_(reg_T3, 0x82, "ret");
        code.lb(reg_T3, reg_T0, static_cast<uint16_t>(static_cast<int16_t>(-18)));
        code.andi(reg_T3, reg_T3, 0xFF);
        for(size_t i = 0; i < _rows.size(); ++i)
        {
            const Row& row = _rows[i];
            const std::string next = "f" + std::to_string(i);
            const std::string bought = "g" + std::to_string(i);
            code.bne_(reg_T3, row.sentinel, next);
            emit_if_bought(code, row.flag, bought);
            code.addiu(reg_A0, reg_ZERO, row.flag);
            code.jal(FLAG_ON);
            code.bra_("ret");
            code.label_(bought);
            code.bra_("ret");
            code.label_(next);
        }
        code.label_("ret");
        code.lw(reg_RA, reg_SP);
        code.addiu(reg_SP, 8);
        code.jr(reg_RA);
        return code;
    }

    static MipsCode emit_nine_nine_wrap(uint32_t adjust, uint32_t flag_on_sale)
    {
        MipsCode code;
        code.addiu(reg_SP, static_cast<uint16_t>(-16));
        code.sw(reg_RA, reg_SP);
        code.sw(reg_V0, reg_SP, 4);
        code.jal(adjust);
        code.lw(reg_T2, reg_SP, 4);
        code.slt(reg_V0, reg_T2, reg_A0);
        code.bne(reg_V0, reg_ZERO, "fail");
        code.sw(reg_A0, reg_SP, 8);
        code.jal(flag_on_sale);
        code.lw(reg_A0, reg_SP, 8);
        code.lw(reg_RA, reg_SP);
        code.addiu(reg_SP, 16);
        code.j(NINE_NINE_CHARGE);
        code.label_("fail");
        code.lw(reg_RA, reg_SP);
        code.addiu(reg_SP, 16);
        code.j(NINE_NINE_FAIL);
        return code;
    }

    MipsCode emit_sprite_helper() const
    {
        MipsCode code;
        // Spawn keeps the DATAS record in s0 and the entity index in s5.
        // The retail instruction is lbu: block/vine/sign sprites are >= 0x80.
        code.lbu(reg_A1, reg_S0, 6);
        emit_load_map(code, reg_T2);
        for(size_t i = 0; i < _rows.size(); ++i)
        {
            const Row& row = _rows[i];
            const std::string next = "s" + std::to_string(i);
            const std::string bought = "t" + std::to_string(i);
            code.bne_(reg_T2, row.map_id, next);
            code.bne_(reg_S5, row.entity, next);
            emit_if_bought(code, row.flag, bought);
            code.bra_("done");
            code.label_(bought);
            code.addiu(reg_A1, reg_ZERO, row.restock_sprite);
            code.sb(reg_A1, reg_S0, 6);
            code.bra_("done");
            code.label_(next);
        }
        code.label_("done");
        code.jr(reg_RA);
        return code;
    }

    MipsCode emit_dialog_helper(const std::vector<uint32_t>& restock_text_va) const
    {
        MipsCode code;
        code.addiu(reg_SP, static_cast<uint16_t>(-8));
        code.sw(reg_RA, reg_SP);
        code.addu(reg_S0, reg_V1, reg_S0);
        emit_load_map(code, reg_T2);
        for(size_t i = 0; i < _rows.size(); ++i)
        {
            const Row& row = _rows[i];
            const std::string next = "d" + std::to_string(i);
            const std::string bought = "e" + std::to_string(i);
            code.bne_(reg_T2, row.map_id, next);
            code.bne_(reg_S1, row.offer_string, next);
            emit_if_bought(code, row.flag, bought);
            code.bra_("print");
            code.label_(bought);
            code.set_(reg_S0, restock_text_va[i]);
            code.bra_("print");
            code.label_(next);
        }
        code.label_("print");
        code.jal(TRY_OPEN_DIALOG, false);
        code.addu(reg_A1, reg_S0, reg_ZERO);
        code.lw(reg_RA, reg_SP);
        code.addiu(reg_SP, 8);
        code.jr(reg_RA);
        return code;
    }
};
