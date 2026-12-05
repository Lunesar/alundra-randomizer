#include "patch_apply_item_sources.hpp"

#include <cstdint>
#include <iostream>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "../constants/flags.hpp"
#include "../constants/item_codes.hpp"
#include "../game/item.hpp"
#include "../model/item_source.hpp"
#include "../tools/exception.hpp"
#include "../tools/mips_tools.hpp"

namespace
{
    // Item-info-2 name pointer table. Word 0 of each 8-byte row is the name.
    constexpr uint32_t ITEM_INFO_2_FILE = 0xA85E4;
    constexpr uint32_t ITEM_INFO_2_VA = 0x800C7DE4;

    // Quantity / slot / tier table. Max quantity is the signed halfword at +6.
    constexpr uint32_t ITEM_QTY_FILE = 0x9C650;

    // DATAS.BIN sprite-record offset table. Slot 0x78 is empty in the retail disc.
    // A remote check keeps sprite index 0x78. Writing Book of Elna's own index
    // would make the pickup the book, and two slots must not share one record:
    // the loader adds the bank base to that record's four pointers once per slot.
    constexpr uint32_t SPRITE_TABLE = 0x830;
    constexpr uint32_t SPRITE_BANK_BASE = 0x800;
    constexpr uint8_t REMOTE_SPRITE = ITEM_REMOTE + 0x1E;
    constexpr uint8_t BOOK_OF_ELNA_SPRITE = ITEM_BOOK_OF_ELNA + 0x1E;
    // Tail of the sprite bank DATAS[0x800, 0x38800). USA 1.1 leaves these bytes zero.
    constexpr uint32_t REMOTE_SPRITE_HEADER = 0x387A0;
    constexpr uint32_t SPRITE_HEADER_SIZE = 0x20;

    // Chest popup name loads. Each sequence is replaced as a whole.
    constexpr uint32_t NAME_SITE_A = 0x5F21C; // 8007EA1C, must leave s0 = item_id * 8
    constexpr uint32_t NAME_SITE_B = 0x5F2E0; // 8007EAE0, s0 is the dialog buffer
    constexpr uint32_t NAME_SITE_C = 0x5F5BC; // 8007EDBC, inventory-full line

    constexpr uint32_t SITE_A_WORDS[] = { 0x001380C0, 0x3C01800C, 0x00300821, 0x8C257DE4 };
    constexpr uint32_t SITE_B_WORDS[] = { 0x001310C0, 0x3C01800C, 0x00220821, 0x8C257DE4 };
    constexpr uint32_t SITE_C_WORDS[] = { 0x3C01800C, 0x00220821, 0x8C257DE4 };

    // Shop opcode 0x82 loads the item id and calls this. The call adds one
    // of that item, and the opcode stores failure when the quantity did not
    // grow. Max quantity 0 therefore looks like a full bag. A remote item is
    // not an inventory stack: report success and leave the count alone. The
    // shop script then takes the gilder and clears the counter.
    // Any other id still goes to GiveItem. A full healing stack has to come
    // back as failure, or the clerk takes the gilder and the stack stays put.
    constexpr uint32_t SHOP_RECEIVE_CALL = 0x2117C; // 8004097C
    constexpr uint32_t SHOP_RECEIVE_WORDS[] = { 0x0C00D205, 0x00E08021 }; // jal 80034814; addu s0, a3, zero
    constexpr uint32_t CAN_RECEIVE = 0x80034814;

    // Chest-open spawn stores the parent chest at entity+0x280. That pointer
    // is in kseg0, so it is negative, and the collected flag is parent+0x40.
    // Tarn's Manor table stores its flag in the same word. A non-negative
    // word is the flag itself. Zero matches no row and is a miss. FlagOn
    // itself is left alone.
    constexpr uint16_t PICKUP_PARENT_OFFSET = 0x280;
    constexpr uint16_t CHEST_FLAG_OFFSET = 0x40;
    constexpr uint16_t TARNS_MANOR_TABLE_SOURCE = 129;

    constexpr const char* GENERIC_REMOTE_NAME = "AP Item";

    void expect_words(const PsxExeFile& exe, uint32_t address, const uint32_t* words, size_t count, const char* site)
    {
        for(size_t index = 0; index < count; ++index)
        {
            const uint32_t found = exe.get_long_le(address + static_cast<uint32_t>(index * 4));
            if(found != words[index])
            {
                throw RandomizerException(std::string("Remote item name hook at ") + site
                                          + " does not match this executable.");
            }
        }
    }

    // Entity contents byte -> collected flag. The game's maybegetcontents
    // function reads the flag from record+0x10 and the item id from
    // record+0x12, which is the address stored on an item source. Script
    // bytes (shops, Merrick, NPC gifts) are not in an entity table, so
    // they have no flag and use the generic name in the chest popup.
    // Their own dialog carries the specific name.
    std::map<uint32_t, uint16_t> read_chest_flags(const BinaryFile& data)
    {
        std::map<uint32_t, uint16_t> flags;
        constexpr uint32_t MAP_TABLE = 0x28;
        constexpr int MAP_COUNT = 512;
        if(data.size() < MAP_TABLE + MAP_COUNT * 4)
            return flags;

        for(int map_id = 0; map_id < MAP_COUNT; ++map_id)
        {
            const uint32_t map_offset = data.get_long_le(MAP_TABLE + static_cast<uint32_t>(map_id * 4));
            if(map_offset == 0 || map_offset > data.size() || data.size() - map_offset < 28)
                continue;

            const int32_t sprites = static_cast<int32_t>(data.get_long_le(map_offset + 12));
            if(sprites < 0 || sprites > 0x200000)
                continue;

            const uint32_t sprite_info = map_offset + static_cast<uint32_t>(sprites);
            if(sprite_info > data.size() || data.size() - sprite_info < 48)
                continue;

            const int32_t entities_relative = static_cast<int32_t>(data.get_long_le(sprite_info));
            const int64_t entities_absolute = static_cast<int64_t>(sprite_info) + entities_relative;
            if(entities_absolute < 0 || static_cast<uint64_t>(entities_absolute) >= data.size())
                continue;

            uint32_t cursor = static_cast<uint32_t>(entities_absolute);
            for(int index = 0; index < 128; ++index)
            {
                if(cursor > data.size() || data.size() - cursor < 20)
                    break;
                if(data.get_byte(cursor + 2) == 0 && data.get_byte(cursor + 3) == 0)
                    break;

                flags.emplace(cursor + 18, data.get_word_le(cursor + 16));
                cursor += 20;
            }
        }

        return flags;
    }

    // The game clears a flag whose low 15 bits are >= 0x800 before storing it
    // on the chest. Those cannot key the side table. Flag 0 is also what a
    // scripted spawn stores, so it cannot name one chest.
    bool flag_is_lookup_key(uint16_t flag)
    {
        return flag != 0 && (flag & 0x7FFF) < 0x800;
    }

    void append_cstring(MipsCode& code, const std::string& text)
    {
        code.insert(code.end(), text.begin(), text.end());
        code.add_byte(0);
    }

    uint32_t emit_pc_relative(MipsCode& code, const MipsRegister& dest)
    {
        // MIPS bgezal $zero, 1 links ra to the addiu below and falls through.
        code.add_long_le(0x04110001);
        code.nop();
        const uint32_t addiu_offset = static_cast<uint32_t>(code.size());
        uint32_t opcode = 0x24000000;
        opcode |= reg_RA.code() << 21;
        opcode |= dest.code() << 16;
        code.add_long_le(opcode);
        return addiu_offset;
    }

    void patch_addiu_delta(MipsCode& code, uint32_t instruction_offset, uint32_t target_offset)
    {
        const int32_t delta = static_cast<int32_t>(target_offset) - static_cast<int32_t>(instruction_offset);
        if(delta < -32768 || delta > 32767)
            throw RandomizerException("Remote item names do not fit next to the pickup lookup.");
        code.set_word_le(instruction_offset, static_cast<uint16_t>(delta));
    }

    struct TableRow
    {
        uint16_t flag = 0;
        std::string text;
    };

    // Same fields the lookup needs from a remote note. The note type itself is
    // private to the patch, so the helper takes this copy.
    struct RemoteFlags
    {
        std::string text;
        std::vector<uint16_t> flags;
        uint32_t merrick_offset = 0;
    };

    std::vector<TableRow> lookup_rows(const std::vector<RemoteFlags>& notes)
    {
        std::map<uint16_t, std::string> chosen;
        std::set<uint16_t> ambiguous;
        for(const auto& note : notes)
        {
            for(uint16_t flag : note.flags)
            {
                if(!flag_is_lookup_key(flag))
                    continue;

                const auto found = chosen.find(flag);
                if(found == chosen.end())
                    chosen.emplace(flag, note.text);
                else if(found->second != note.text)
                    ambiguous.insert(flag);
            }
        }

        for(uint16_t flag : ambiguous)
            chosen.erase(flag);

        std::vector<TableRow> rows;
        rows.reserve(chosen.size());
        for(const auto& [flag, text] : chosen)
            rows.push_back(TableRow{ flag, text });
        return rows;
    }

    // s3 is the item id (sprite index - 0x1E). s1 is the pickup entity.
    // Returns the name pointer in v0. Does not write s0-s7: site A needs
    // s0 == s3 * 8 afterwards for the fanfare byte, and sites B and C own s0.
    //
    // A single generic item would fit in one table row, but the chest flag is
    // on the parent chest, so each chest can name its own remote item.
    // "AP Item" is the miss path: shops, scripted gifts, flag 0, and two
    // remotes that share one flag. Those checks still get a specific line
    // from the shop and NPC text patches. Merrick's menu reads a private
    // 8-byte info row instead of this table.
    //
    // entity+0x280 is a kseg0 parent for a chest child and the flag word for
    // Tarn's table. Only a negative value is dereferenced.
    MipsCode build_lookup(uint32_t& table_addiu, uint32_t& generic_addiu)
    {
        MipsCode code;
        code.set_(reg_T8, reg_RA);

        code.addiu(reg_T0, reg_ZERO, ITEM_REMOTE);
        code.bne(reg_S3, reg_T0, "local");

        code.lw(reg_T1, reg_S1, PICKUP_PARENT_OFFSET);
        code.bgez(reg_T1, "direct");
        code.lw(reg_T1, reg_T1, CHEST_FLAG_OFFSET);
        code.label_("direct");
        table_addiu = emit_pc_relative(code, reg_T0);
        code.lw(reg_T2, reg_T0, 0);
        code.addiu(reg_T0, reg_T0, 4);

        code.label_("loop");
        code.beq(reg_T2, reg_ZERO, "miss");
        code.lw(reg_T3, reg_T0, 0);
        code.beq(reg_T3, reg_T1, "hit");
        code.addiu(reg_T0, reg_T0, 8);
        code.addiu(reg_T2, reg_T2, static_cast<uint16_t>(-1));
        code.bra_("loop");

        code.label_("hit");
        code.lw(reg_V0, reg_T0, 4);
        code.jr(reg_T8);

        code.label_("miss");
        generic_addiu = emit_pc_relative(code, reg_V0);
        code.jr(reg_T8);

        code.label_("local");
        code.add_long_le(0x001340C0); // sll t0, s3, 3
        code.lui(reg_AT, 0x800C);
        code.addu(reg_AT, reg_AT, reg_T0);
        code.lw(reg_V0, reg_AT, 0x7DE4);
        code.jr(reg_T8);
        return code;
    }

    // The sprite-bank loader adds its RAM base to a record once for every slot
    // that names it. Sharing Book of Elna's record would add that base again,
    // and the frame pointer would leave the bank. This header is a private
    // copy. Its four pointers still name the book's animation and frames,
    // which that loader does not relocate.
    void install_remote_sprite(BinaryFile& data)
    {
        const uint32_t book_offset = data.get_long_le(
            SPRITE_TABLE + static_cast<uint32_t>(BOOK_OF_ELNA_SPRITE) * 4);
        const uint32_t book_file = SPRITE_BANK_BASE + book_offset;
        const bool book_in_range = book_offset != 0 && book_offset != 0xFFFFFFFFu
            && book_file > book_offset
            && book_file + SPRITE_HEADER_SIZE > book_file
            && book_file + SPRITE_HEADER_SIZE <= data.size()
            && REMOTE_SPRITE_HEADER + SPRITE_HEADER_SIZE <= data.size();
        if(!book_in_range)
            throw RandomizerException("Book of Elna sprite record is outside the sprite bank.");

        for(uint32_t index = 0; index < SPRITE_HEADER_SIZE; ++index)
        {
            if(data.get_byte(REMOTE_SPRITE_HEADER + index) != 0)
                throw RandomizerException("Remote item sprite header would overwrite sprite-bank data.");
        }

        const ByteArray header = data.get_bytes(book_file, book_file + SPRITE_HEADER_SIZE);
        data.set_bytes(REMOTE_SPRITE_HEADER, header);
        data.set_long_le(SPRITE_TABLE + static_cast<uint32_t>(REMOTE_SPRITE) * 4,
                         REMOTE_SPRITE_HEADER - SPRITE_BANK_BASE);
    }

    void install_remote_shop_receive(PsxExeFile& exe)
    {
        expect_words(exe, SHOP_RECEIVE_CALL, SHOP_RECEIVE_WORDS, 2, "shop receive");

        MipsCode code;
        code.addiu(reg_T0, reg_ZERO, ITEM_REMOTE);
        code.beq(reg_A0, reg_T0, "remote");
        code.j(CAN_RECEIVE);
        code.label_("remote");
        code.addiu(reg_V0, reg_ZERO, 1);
        code.jr(reg_RA);

        const uint32_t injected = exe.inject_code(code);
        MipsCode site;
        site.jal(injected, false);
        exe.set_code(SHOP_RECEIVE_CALL, site);
    }

    struct MerrickRecord
    {
        uint32_t file_offset = 0;
        uint32_t blob_offset = 0;
        std::string text;
    };

    // Lookup code, then "AP Item", the unique names, the flag table, and the
    // Merrick rows. Pointers inside it are still zero until the base is known.
    struct LookupImage
    {
        MipsCode code;
        uint32_t table_addiu = 0;
        uint32_t generic_addiu = 0;
        uint32_t generic_offset = 0;
        std::map<std::string, uint32_t> text_offsets;
        std::vector<TableRow> rows;
        std::vector<uint32_t> pointer_offsets;
        std::vector<MerrickRecord> merrick_records;
    };

    void append_unique_names(LookupImage& image, const std::vector<RemoteFlags>& notes)
    {
        image.generic_offset = static_cast<uint32_t>(image.code.size());
        append_cstring(image.code, GENERIC_REMOTE_NAME);
        for(const RemoteFlags& note : notes)
        {
            if(image.text_offsets.contains(note.text))
                continue;
            image.text_offsets.emplace(note.text, static_cast<uint32_t>(image.code.size()));
            append_cstring(image.code, note.text);
        }
        while(image.code.size() % 4 != 0)
            image.code.add_byte(0);
    }

    void append_flag_table(LookupImage& image, const std::vector<RemoteFlags>& notes)
    {
        const uint32_t table_offset = static_cast<uint32_t>(image.code.size());
        image.rows = lookup_rows(notes);
        image.code.add_long_le(static_cast<uint32_t>(image.rows.size()));
        image.pointer_offsets.reserve(image.rows.size());
        for(const TableRow& row : image.rows)
        {
            image.code.add_long_le(row.flag);
            image.pointer_offsets.push_back(static_cast<uint32_t>(image.code.size()));
            image.code.add_long_le(0);
        }
        patch_addiu_delta(image.code, image.table_addiu, table_offset);
    }

    void append_merrick_rows(LookupImage& image, const std::vector<RemoteFlags>& notes)
    {
        for(const RemoteFlags& note : notes)
        {
            if(note.merrick_offset == 0)
                continue;
            MerrickRecord record;
            record.file_offset = note.merrick_offset;
            record.blob_offset = static_cast<uint32_t>(image.code.size());
            record.text = note.text;
            image.code.add_long_le(0);
            image.code.add_long_le(0);
            image.merrick_records.push_back(std::move(record));
        }
    }

    LookupImage build_lookup_image(const std::vector<RemoteFlags>& notes)
    {
        LookupImage image;
        image.code = build_lookup(image.table_addiu, image.generic_addiu);
        append_unique_names(image, notes);
        patch_addiu_delta(image.code, image.generic_addiu, image.generic_offset);
        append_flag_table(image, notes);
        append_merrick_rows(image, notes);
        return image;
    }

    // The top of the blob is the first byte below whatever was reserved already.
    // Chest text stores down to 0x8001E160, so the names have to end at or below
    // TEXT_STACK_FLOOR. inject_stack_cushion() reserves that gap.
    void require_lookup_below_chest_stack(uint32_t base, uint32_t size)
    {
        const uint32_t blob_end = base + size;
        if(blob_end > PsxExeFile::TEXT_STACK_FLOOR)
            throw RandomizerException("Remote item names sit in the chest-text stack.");
    }

    void write_name_pointers(LookupImage& image, uint32_t base)
    {
        for(size_t index = 0; index < image.rows.size(); ++index)
        {
            const uint32_t name_va = base + image.text_offsets.at(image.rows[index].text);
            image.code.set_long_le(image.pointer_offsets[index], name_va);
        }
        for(MerrickRecord& record : image.merrick_records)
        {
            image.code.set_long_le(record.blob_offset, base + image.text_offsets.at(record.text));
            image.code.set_byte(record.blob_offset + 5, 0x34);
        }
    }

    void install_generic_remote_info(PsxExeFile& exe, uint32_t generic_va)
    {
        const uint32_t info_address = ITEM_INFO_2_FILE + ITEM_REMOTE * 8;
        exe.set_long_le(info_address, generic_va);
        exe.set_byte(info_address + 5, 0x34);
        exe.set_word_le(ITEM_QTY_FILE + ITEM_REMOTE * 10 + 6, 0);
    }

    void install_merrick_name_rows(PsxExeFile& exe, const std::vector<MerrickRecord>& records, uint32_t base)
    {
        for(const MerrickRecord& record : records)
            exe.set_long_le(record.file_offset, base + record.blob_offset);
    }

    // Site A restores s0 = s3 * 8 in the delay slot. The fanfare byte reads it.
    void install_lookup_call_sites(PsxExeFile& exe, uint32_t injected)
    {
        MipsCode site_a;
        site_a.jal(injected, false);
        site_a.add_long_le(0x001380C0);
        site_a.addu(reg_A1, reg_V0, reg_ZERO);
        site_a.nop();
        exe.set_code(NAME_SITE_A, site_a);

        MipsCode site_b;
        site_b.jal(injected, false);
        site_b.nop();
        site_b.addu(reg_A1, reg_V0, reg_ZERO);
        site_b.nop();
        exe.set_code(NAME_SITE_B, site_b);

        MipsCode site_c;
        site_c.jal(injected, false);
        site_c.nop();
        site_c.addu(reg_A1, reg_V0, reg_ZERO);
        exe.set_code(NAME_SITE_C, site_c);
    }
}

void PatchApplyItemSources::install_remote_lookup(PsxExeFile& exe, const std::vector<RemoteNote>& notes)
{
    expect_words(exe, NAME_SITE_A, SITE_A_WORDS, 4, "chest line");
    expect_words(exe, NAME_SITE_B, SITE_B_WORDS, 4, "obtained line");
    expect_words(exe, NAME_SITE_C, SITE_C_WORDS, 3, "inventory-full line");

    std::vector<RemoteFlags> flags;
    flags.reserve(notes.size());
    for(const RemoteNote& note : notes)
        flags.push_back(RemoteFlags{ note.text, note.flags, note.merrick_offset });

    LookupImage image = build_lookup_image(flags);
    const uint32_t base = exe.next_inject_address(static_cast<uint32_t>(image.code.size()));
    require_lookup_below_chest_stack(base, static_cast<uint32_t>(image.code.size()));
    write_name_pointers(image, base);

    const uint32_t injected = exe.inject_code(image.code);
    if(injected != base)
        throw RandomizerException("Remote item lookup was injected at an unexpected address.");

    install_generic_remote_info(exe, base + image.generic_offset);
    install_merrick_name_rows(exe, image.merrick_records, base);
    install_lookup_call_sites(exe, injected);
}

void PatchApplyItemSources::alter_datas_file(BinaryFile& data, const GameData&, const RandomizerWorld& world)
{
    _remotes.clear();

    bool any_remote = false;
    for(ItemSource* source : world.item_sources())
    {
        if(source->is_remote())
            any_remote = true;
    }

    const std::map<uint32_t, uint16_t> chest_flags = any_remote ? read_chest_flags(data)
                                                                : std::map<uint32_t, uint16_t>{};

    for(ItemSource* source : world.item_sources())
    {
        const bool remote = source->is_remote();
        const uint8_t item_id = remote ? ITEM_REMOTE
                                       : (source->item() ? source->item()->id() : ITEM_NONE);

        for(uint32_t addr : source->addresses())
        {
#ifdef DEBUG
            if(source->vanilla_item() && data.get_byte(addr) != source->vanilla_item()->id())
                std::cerr << "ItemSource '" << source->name() << "' doesn't contain the expected vanilla item" << std::endl;
#endif
            data.set_byte(addr, item_id);
        }

        const uint8_t item_sprite_id = item_id + 0x1E;
        for(uint32_t addr : source->sprite_addresses())
        {
#ifdef DEBUG
            if(source->vanilla_item() && data.get_byte(addr) != source->vanilla_item()->id() + 0x1E
               && source->vanilla_item()->id() != ITEM_BOOK_OF_ELNA)
                std::cerr << "ItemSource '" << source->name() << "' doesn't contain the expected vanilla item" << std::endl;
#endif
            if(item_id == ITEM_NONE)
            {
                for(uint32_t sub_addr = addr + 4; sub_addr <= addr + 13; ++sub_addr)
                    data.set_byte(sub_addr, 0x00);
            }

            data.set_byte(addr, item_sprite_id);
        }

        // Shop price words are what the shelf charges. The shop text patch
        // reads them later. An Alundra item writes its gold value. A remote
        // item writes the placement file's price when the object has one,
        // and otherwise leaves the disc's word.
        if(!source->price_addresses().empty())
        {
            std::optional<uint16_t> price;
            if(remote)
            {
                price = source->remote()->price;
            }
            else if(source->item() == nullptr)
            {
                throw RandomizerException("Item source '" + source->name()
                                          + "' has a shop price and no item.");
            }
            else
            {
                price = source->item()->gold_value();
            }

            if(price.has_value())
            {
                for(uint32_t addr : source->price_addresses())
                    data.set_word_le(addr, *price);
            }
        }

        if(!remote)
            continue;

        RemoteNote note;
        note.text = source->contents_name();
        note.merrick_offset = source->merrick_item_address();
        for(uint32_t addr : source->addresses())
        {
            const auto found = chest_flags.find(addr);
            if(found != chest_flags.end())
                note.flags.push_back(found->second);
        }
        // The table give is a script byte, so the chest scan never sees it.
        // The ground tick leaves 0x03B9 at entity+0x280 and the lookup above
        // searches that word.
        if(source->id() == TARNS_MANOR_TABLE_SOURCE)
            note.flags.push_back(FLAG_TARNS_MANOR_TABLE.event_code());
        _remotes.push_back(std::move(note));
    }

    if(any_remote)
        install_remote_sprite(data);

    // Map 117 entity 20, Tarn's Manor table. Direction bit 0x80 adds 256 to the
    // sprite index, so the vanilla value would draw a placed item as the wrong sprite.
    data.set_byte(0x1BA5D05, 0x00);

    // Change the "repeating" slot at Merrick's shop visually into a open chest
    data.set_byte(0x1EBF9CE, 0x1E);
}

void PatchApplyItemSources::alter_exe_file(PsxExeFile& exe, const GameData&, const RandomizerWorld& world)
{
    for(ItemSource* source : world.item_sources())
    {
        const uint32_t merrick_item_address = source->merrick_item_address();
        if(merrick_item_address == 0 || source->is_remote())
            continue;

        const uint8_t item_id = source->item() ? source->item()->id() : ITEM_NONE;
        exe.set_long_le(merrick_item_address, ITEM_INFO_2_VA + 8 * item_id);
    }

    // GiveItem sends 0x5A past its 0x45..0x56 jump table into TryIncrease.
    // Max quantity 0 means that call adds nothing. The three name hooks
    // replace the pointer load; FlagOn still runs with the chest flag.
    // The shop receive opcode is separate: it refuses the sale unless the
    // quantity grows, so a remote sale needs its own success return.
    if(!_remotes.empty())
    {
        install_remote_lookup(exe, _remotes);
        install_remote_shop_receive(exe);
    }
}
