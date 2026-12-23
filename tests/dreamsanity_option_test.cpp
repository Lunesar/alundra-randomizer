#include <cstdint>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

#include "../src/constants/flags.hpp"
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
constexpr uint32_t ELENE_LEFT_FLAG = 0xD67230;
constexpr uint32_t ELENE_RIGHT_FLAG = 0xD67244;
constexpr uint32_t ELENE_RIGHT_ITEM = 0xD67246;
constexpr uint16_t SHARED_ELENE = 0x0428;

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
            { "dreamSanity", dreamsanity },
            { "shopSanity", shopsanity }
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
    expect(!defaults.dreamsanity(), "Omitting dreamSanity did not stay off");
    expect(!defaults.shopsanity(), "Omitting shopSanity did not stay off");

    RandomizerOptions on = options_from(options_json(true, false), game_data, world);
    expect(on.dreamsanity(), "dreamSanity true was read as off");
    expect(!on.shopsanity(), "shopSanity was turned on with dreamSanity");

    Json permalink_on = { { "permalink", on.permalink() } };
    RandomizerOptions from_on = options_from(permalink_on, game_data, world);
    expect(from_on.dreamsanity(), "Permalink dropped dreamSanity on");
    expect(!from_on.shopsanity(), "Permalink turned shopSanity on");

    RandomizerOptions off = options_from(options_json(false, true), game_data, world);
    expect(!off.dreamsanity(), "dreamSanity false was read as on");
    expect(off.shopsanity(), "shopSanity true was read as off");

    Json permalink_off = { { "permalink", off.permalink() } };
    RandomizerOptions from_off = options_from(permalink_off, game_data, world);
    expect(!from_off.dreamsanity(), "Permalink dropped dreamSanity off");
    expect(from_off.shopsanity(), "Permalink dropped shopSanity on");
}

void test_world_filters_dream_chests(const GameData& game_data)
{
    RandomizerWorld loaded(game_data);
    expect(count_if(loaded, &ItemSource::dreamsanity) == 41, "JSON did not load 41 dream chests");
    expect(count_if(loaded, &ItemSource::shopsanity) == 7, "JSON did not load 7 Shop Sanity shelves");
    expect(loaded.item_source(OLEN_FALCON)->event_code() == FLAG_OLENS_NIGHTMARE_FALCON.event_code(),
           "Olen's falcon is not event code 0x0703");
    expect(loaded.item_source(WENDELL_HERBS)->id() == 314, "Wendell's first chest is not id 314");

    RandomizerWorld kept(game_data);
    RandomizerOptions on = options_from(options_json(true, false), game_data, kept);
    kept.apply_options(on, game_data);
    expect(count_if(kept, &ItemSource::dreamsanity) == 41, "Dream Sanity on removed dream chests");
    expect(count_if(kept, &ItemSource::shopsanity) == 0, "Dream Sanity on kept Shop Sanity shelves");
    expect(kept.item_source(OLEN_FALCON)->dreamsanity(), "Olen's falcon was dropped while Dream Sanity was on");

    RandomizerWorld dropped(game_data);
    const size_t before = dropped.item_sources().size();
    RandomizerOptions off = options_from(options_json(false, true), game_data, dropped);
    dropped.apply_options(off, game_data);
    expect(dropped.item_sources().size() == before - 41, "Dream Sanity off did not drop 41 chests");
    expect(count_if(dropped, &ItemSource::dreamsanity) == 0, "Dream Sanity off left a dream chest");
    expect(count_if(dropped, &ItemSource::shopsanity) == 7, "Dream Sanity off removed Shop Sanity shelves");
    bool olen_gone = false;
    try
    {
        (void)dropped.item_source(OLEN_FALCON);
    }
    catch(const std::out_of_range&)
    {
        olen_gone = true;
    }
    expect(olen_gone, "Olen's falcon was still a location with Dream Sanity off");
}

void test_source_indices_survive_dropped_option_sources(const GameData& game_data)
{
    // Dream chests sit before the unique shop shelves in item_source.json.
    // Dropping the 41 dream chests must not shift indices for the shop shelves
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

    // Naming a disabled shop shelf while Dream Sanity is on must also be ignored.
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

void test_patch_writes_the_two_collected_flags(const GameData& game_data, const RandomizerWorld& world)
{
    // Olen's record sits later in DATAS.BIN than Elene's. The buffer has to
    // cover the falcon item byte, not the smaller Elene offset.
    BinaryFile datas(std::vector<uint8_t>(OLEN_ITEM + 1, 0));
    datas.set_word_le(OLEN_FLAG, 0);
    datas.set_byte(OLEN_ITEM, 0x4F);
    datas.set_word_le(ELENE_LEFT_FLAG, SHARED_ELENE);
    datas.set_word_le(ELENE_RIGHT_FLAG, SHARED_ELENE);
    datas.set_byte(ELENE_RIGHT_ITEM, 0x24);

    PatchDreamChestFlags patch;
    patch.alter_datas_file(datas, game_data, world);

    expect(datas.get_word_le(OLEN_FLAG) == FLAG_OLENS_NIGHTMARE_FALCON.event_code(),
           "Olen's falcon flag was not written");
    expect(datas.get_word_le(OLEN_FLAG) == 0x0703, "Olen's falcon flag is not 0x0703");
    expect(datas.get_byte(OLEN_ITEM) == 0x4F, "Olen's falcon item byte was overwritten");
    expect(datas.get_word_le(ELENE_LEFT_FLAG) == SHARED_ELENE, "Elene's left herb lost 0x0428");
    expect(datas.get_word_le(ELENE_RIGHT_FLAG) == FLAG_ELENES_DREAM_FIRE_COLUMN_RIGHT.event_code(),
           "Elene's right herb flag was not written");
    expect(datas.get_word_le(ELENE_RIGHT_FLAG) == 0x0705, "Elene's right herb flag is not 0x0705");
    expect(datas.get_byte(ELENE_RIGHT_ITEM) == 0x24, "Elene's right herb item byte was overwritten");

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
        test_patch_writes_the_two_collected_flags(game_data, world);
        std::cout << "Dream Sanity option tests passed." << std::endl;
        return 0;
    }
    catch(const std::exception& error)
    {
        std::cerr << error.what() << std::endl;
        return 1;
    }
}
