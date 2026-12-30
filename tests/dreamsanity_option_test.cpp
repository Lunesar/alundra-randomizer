#include <algorithm>
#include <cstdint>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

#include "../src/constants/flags.hpp"
#include "../src/patches/yes_no_warp_script.hpp"
#include "../src/patches/patch_dreams.hpp"
#include "../src/model/world_path.hpp"
#include "../src/constants/item_codes.hpp"
#include "../src/game/game_data.hpp"
#include "../src/model/item_source.hpp"
#include "../src/model/randomizer_world.hpp"
#include "../src/patches/patch_dream_chest_flags.hpp"
#include "../src/randomizer_options.hpp"
#include "../src/tools/binary_file.hpp"
#include "../src/tools/json.hpp"

namespace
{

constexpr uint32_t OLEN_FLAG = 0x4F9F580;
constexpr uint32_t OLEN_ITEM = 0x4F9F582;

const std::string OLEN_FALCON =
    "Olen's Nightmare: Chest dropped after killing the 4 Murggs (timed) (Gilded Falcon)";
const std::string WENDELL_HERBS =
    "Wendell's Dream: Chest hidden behind stone column (Herbs)";
const std::string NAOMI_UNIQUE_1 = "Naomi's Shop: Item #1 unique";
const std::string LURVY_UNIQUE_4 = "Lurvy's Shop: Item #4 unique";

void expect(bool condition, const std::string& message)
{
    if(!condition)
        throw std::runtime_error(message);
}

Json options_json(bool dreamsanity, bool shopsanity)
{
    return {
        { "gameSettings", {
            { "dreamsanity", dreamsanity },
            { "shopsanity", shopsanity }
        }},
        { "randomizerSettings", {
            { "startingInventory", { "Dagger", "Cloth Armor", "Short Boots" } }
        }}
    };
}

RandomizerOptions options_from(const Json& json, const GameData& game_data, const RandomizerWorld& world)
{
    return RandomizerOptions(json, game_data, world);
}

size_t count_if(const RandomizerWorld& world, bool (ItemSource::*predicate)() const)
{
    size_t count = 0;
    for(const ItemSource* source : world.item_sources())
    {
        if((source->*predicate)())
            count += 1;
    }
    return count;
}

void test_option_defaults_off_and_roundtrips(const GameData& game_data, const RandomizerWorld& world)
{
    Json omitted = {
        { "randomizerSettings", {
            { "startingInventory", { "Dagger", "Cloth Armor", "Short Boots" } }
        }}
    };
    RandomizerOptions defaults = options_from(omitted, game_data, world);
    expect(!defaults.dreamsanity(), "Omitting dreamsanity did not stay off");
    expect(!defaults.shopsanity(), "Omitting shopsanity did not stay off");

    RandomizerOptions on = options_from(options_json(true, false), game_data, world);
    expect(on.dreamsanity(), "dreamsanity true was read as off");
    expect(!on.shopsanity(), "shopsanity was turned on with dreamsanity");

    Json permalink_on = { { "permalink", on.permalink() } };
    RandomizerOptions from_on = options_from(permalink_on, game_data, world);
    expect(from_on.dreamsanity(), "Permalink dropped dreamsanity on");
    expect(!from_on.shopsanity(), "Permalink turned shopsanity on");

    RandomizerOptions off = options_from(options_json(false, true), game_data, world);
    expect(!off.dreamsanity(), "dreamsanity false was read as on");
    expect(off.shopsanity(), "shopsanity true was read as off");

    Json permalink_off = { { "permalink", off.permalink() } };
    RandomizerOptions from_off = options_from(permalink_off, game_data, world);
    expect(!from_off.dreamsanity(), "Permalink dropped dreamsanity off");
    expect(from_off.shopsanity(), "Permalink dropped shopsanity on");
}

void test_world_filters_dream_chests(const GameData& game_data)
{
    RandomizerWorld loaded(game_data);
    expect(count_if(loaded, &ItemSource::dreamsanity) == 39, "JSON did not load 39 dream chests");
    expect(count_if(loaded, &ItemSource::shopsanity) == 7, "JSON did not load 7 Shopsanity shelves");
    expect(loaded.item_source(OLEN_FALCON)->event_code() == FLAG_OLENS_NIGHTMARE_FALCON.event_code(),
           "Olen's falcon is not event code 0x0703");
    expect(loaded.item_source(WENDELL_HERBS)->id() == 314, "Wendell's first chest is not id 314");

    RandomizerWorld kept(game_data);
    RandomizerOptions on = options_from(options_json(true, false), game_data, kept);
    kept.apply_options(on, game_data);
    expect(count_if(kept, &ItemSource::dreamsanity) == 39, "Dreamsanity on removed dream chests");
    expect(count_if(kept, &ItemSource::shopsanity) == 0, "Dreamsanity on kept Shopsanity shelves");
    expect(kept.item_source(OLEN_FALCON)->dreamsanity(), "Olen's falcon was dropped while Dreamsanity was on");

    RandomizerWorld dropped(game_data);
    const size_t before = dropped.item_sources().size();
    RandomizerOptions off = options_from(options_json(false, true), game_data, dropped);
    dropped.apply_options(off, game_data);
    expect(dropped.item_sources().size() == before - 39, "Dreamsanity off did not drop 39 chests");
    expect(count_if(dropped, &ItemSource::dreamsanity) == 0, "Dreamsanity off left a dream chest");
    expect(count_if(dropped, &ItemSource::shopsanity) == 7, "Dreamsanity off removed Shopsanity shelves");
    bool olen_gone = false;
    try
    {
        (void)dropped.item_source(OLEN_FALCON);
    }
    catch(const std::out_of_range&)
    {
        olen_gone = true;
    }
    expect(olen_gone, "Olen's falcon was still a location with Dreamsanity off");
}

void test_source_indices_survive_dropped_option_sources(const GameData& game_data)
{
    // Dream chests sit before the unique shop shelves in item_source.json.
    // Dropping the 39 dream chests must not shift indices for the shop shelves
    // in apply_options() or options.to_json().
    {
        RandomizerWorld world(game_data);
        Json json = options_json(false, true);
        json["randomizerSettings"]["fixedItemSources"] = { { NAOMI_UNIQUE_1, "Herbs" } };
        json["randomizerSettings"]["itemSourcesWithoutProgression"] = { LURVY_UNIQUE_4 };

        RandomizerOptions options = options_from(json, game_data, world);
        world.apply_options(options, game_data);

        ItemSource* naomi = world.item_source(NAOMI_UNIQUE_1);
        expect(naomi->item() != nullptr && naomi->item()->name() == "Herbs",
               "Fixed item did not land on Naomi's Shop: Item #1 unique");
        ItemSource* lurvy = world.item_source(LURVY_UNIQUE_4);
        expect(!lurvy->can_contain_progression(),
               "Lurvy's Shop: Item #4 unique was not marked without progression");

        Json serialized = options.to_json(game_data, world);
        expect(serialized["randomizerSettings"]["fixedItemSources"].at(NAOMI_UNIQUE_1) == "Herbs",
               "to_json lost fixed Naomi's Shop: Item #1 unique after filtering");
        expect(serialized["randomizerSettings"]["itemSourcesWithoutProgression"].size() == 1
               && serialized["randomizerSettings"]["itemSourcesWithoutProgression"][0] == LURVY_UNIQUE_4,
               "to_json lost non-progression Lurvy's Shop: Item #4 unique after filtering");
    }

    // Naming a disabled dream chest must be ignored without touching the shop
    // shelf that shifted into its vector slot.
    {
        RandomizerWorld world(game_data);
        Json json = options_json(false, true);
        json["randomizerSettings"]["fixedItemSources"] = { { WENDELL_HERBS, "Herbs" } };
        json["randomizerSettings"]["itemSourcesWithoutProgression"] = { OLEN_FALCON };

        RandomizerOptions options = options_from(json, game_data, world);
        world.apply_options(options, game_data);

        ItemSource* naomi = world.item_source(NAOMI_UNIQUE_1);
        expect(naomi->item() == nullptr,
               "Disabled dream fixedItemSources leaked onto Naomi's Shop: Item #1 unique");
        for(const ItemSource* source : world.item_sources())
        {
            if(source->shopsanity())
            {
                expect(source->can_contain_progression(),
                       "Disabled dream itemSourcesWithoutProgression leaked onto a shop shelf");
            }
        }

        Json serialized = options.to_json(game_data, world);
        expect(serialized["randomizerSettings"]["fixedItemSources"].empty(),
               "to_json emitted a dropped dream chest in fixedItemSources");
        expect(serialized["randomizerSettings"]["itemSourcesWithoutProgression"].empty(),
               "to_json emitted a dropped dream chest in itemSourcesWithoutProgression");
    }

    // Naming a disabled shop shelf while Dreamsanity is on must also be ignored.
    {
        RandomizerWorld world(game_data);
        Json json = options_json(true, false);
        json["randomizerSettings"]["fixedItemSources"] = { { NAOMI_UNIQUE_1, "Herbs" } };
        json["randomizerSettings"]["itemSourcesWithoutProgression"] = { LURVY_UNIQUE_4 };

        RandomizerOptions options = options_from(json, game_data, world);
        world.apply_options(options, game_data);

        ItemSource* wendell = world.item_source(WENDELL_HERBS);
        expect(wendell->item() == nullptr && wendell->can_contain_progression(),
               "Disabled shop options affected a dream chest");

        Json serialized = options.to_json(game_data, world);
        expect(serialized["randomizerSettings"]["fixedItemSources"].empty(),
               "to_json emitted a dropped shop shelf in fixedItemSources");
        expect(serialized["randomizerSettings"]["itemSourcesWithoutProgression"].empty(),
               "to_json emitted a dropped shop shelf in itemSourcesWithoutProgression");
    }
}

void test_patch_writes_olens_collected_flag(const GameData& game_data, const RandomizerWorld& world)
{
    BinaryFile datas(std::vector<uint8_t>(OLEN_ITEM + 1, 0));
    datas.set_word_le(OLEN_FLAG, 0);
    datas.set_byte(OLEN_ITEM, 0x4F);

    PatchDreamChestFlags patch;
    patch.alter_datas_file(datas, game_data, world);

    expect(datas.get_word_le(OLEN_FLAG) == FLAG_OLENS_NIGHTMARE_FALCON.event_code(),
           "Olen's falcon flag was not written");
    expect(datas.get_word_le(OLEN_FLAG) == 0x0703, "Olen's falcon flag is not 0x0703");
    expect(datas.get_byte(OLEN_ITEM) == 0x4F, "Olen's falcon item byte was overwritten");

    bool rejected = false;
    try
    {
        patch.alter_datas_file(datas, game_data, world);
    }
    catch(const RandomizerException&)
    {
        rejected = true;
    }
    expect(rejected, "A second pass accepted an already patched Olen flag");
}

void test_klines_dream_needs_any_one_ranged_weapon(const RandomizerWorld& world)
{
    // Playtesting: Kline's boss needs a ranged weapon. Bombs are the vanilla
    // choice, and the bow, the Fire Wand, and the Ice Wand also work.
    const WorldNode* inoa = world.node("inoa");
    const WorldNode* kline = world.node("klines_nightmare");
    std::vector<std::string> into;
    int back = 0;
    for(WorldPath* path : world.paths())
    {
        if(path->origin() == inoa && path->destination() == kline)
        {
            expect(!path->is_two_way(), "A path into Kline's Nightmare is two-way");
            expect(path->required_items().size() == 1, "A path into Kline's Nightmare does not require exactly one item");
            into.push_back(path->required_items().front()->name());
        }
        if(path->origin() == kline && path->destination() == inoa)
        {
            ++back;
            expect(path->required_items().empty(), "Leaving Kline's Nightmare requires an item");
        }
    }
    std::sort(into.begin(), into.end());
    expect(into == std::vector<std::string>{ "Bomb", "Fire Wand", "Hunter's Bow", "Ice Wand" },
           "Kline's Nightmare is not entered by exactly Bombs, the Hunter's Bow, the Fire Wand, or the Ice Wand");
    expect(back == 1, "Kline's Nightmare does not have exactly one way back to Inoa");

    // The sign in front of Kline's house checks the same four items, and any
    // one of them jumps to the Yes/No warp at byte 28.
    constexpr auto& script = dream_signs::KLINE_SCRIPT;
    const uint8_t expected_items[] = { ITEM_BOMB, ITEM_HUNTERS_BOW, ITEM_FIRE_WAND, ITEM_ICE_WAND };
    for(size_t index = 0; index < 4; ++index)
    {
        const size_t at = index * 6;
        expect(script[at] == 0x83 && script[at + 1] == expected_items[index] && script[at + 2] == 0x01,
               "Kline's sign does not check the expected item");
        const int32_t displacement = static_cast<int16_t>(script[at + 4] | (script[at + 5] << 8));
        expect(script[at + 3] == 0x03 && static_cast<int32_t>(at + 3) + displacement == 28,
               "A Kline sign item check does not jump to the Yes/No warp when the item is owned");
    }
    expect(script[24] == 0x0D && script[25] == (0x80 | dream_signs::KLINE_NEED_STRING)
           && script[26] == 0x00 && script[27] == 0xFF,
           "Kline's sign does not refuse between the checks and the warp");
    expect(script[28] == 0x0D && script[29] == 0x86 && script[53] == 0xFF,
           "Kline's Yes/No warp is not at byte 28");
    // The Yes/No resume hook only looks 64 bytes past the script base.
    expect(28 + 11 < 64, "Kline's Yes/No is outside the resume hook's window");
}

}

int main()
{
    try
    {
        GameData game_data;
        RandomizerWorld world(game_data);
        test_option_defaults_off_and_roundtrips(game_data, world);
        test_world_filters_dream_chests(game_data);
        test_source_indices_survive_dropped_option_sources(game_data);
        test_patch_writes_olens_collected_flag(game_data, world);
        test_klines_dream_needs_any_one_ranged_weapon(world);
        std::cout << "Dreamsanity option tests passed." << std::endl;
        return 0;
    }
    catch(const std::exception& error)
    {
        std::cerr << error.what() << std::endl;
        return 1;
    }
}
