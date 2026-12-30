#include <filesystem>
#include <fstream>
#include <sstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

#include "../src/game/game_data.hpp"
#include "../src/model/item_source.hpp"
#include "../src/model/randomizer_world.hpp"
#include "../src/patches/patch_shopsanity.hpp"
#include "../src/randomizer_options.hpp"
#include "../src/tools/binary_file.hpp"
#include "../src/tools/json.hpp"
#include "../src/tools/psx_exe_file.hpp"
#include "../src/world_shuffler.hpp"
#include "../src/game/item.hpp"

namespace
{

const std::vector<std::string> UNIQUE_SHELVES = {
    "Naomi's Shop: Item #1 One-time",
    "Naomi's Shop: Item #2 One-time",
    "Naomi's Shop: Item #3 One-time",
    "Lurvy's Shop: Item #1 One-time",
    "Lurvy's Shop: Item #2 One-time",
    "Lurvy's Shop: Item #3 One-time",
    "Lurvy's Shop: Item #4 One-time",
};

const std::vector<std::string> RESTOCK_SHELVES = {
    "Naomi's Shop: Item #1 (Herbs)",
    "Naomi's Shop: Item #2 (Strength Tonic)",
    "Naomi's Shop: Item #3 (Magic Elixyr)",
    "Lurvy's Shop: Item #1 (Herbs)",
    "Lurvy's Shop: Item #2 (Strength Tonic)",
    "Lurvy's Shop: Item #3 (Strength Elixyr)",
    "Lurvy's Shop: Item #4 (Magic Elixyr)",
};

// Dream chests load with the JSON and leave the world unless dreamsanity is on.
// These tests omit that key, so both the on and off cases drop them.
constexpr size_t DREAM_CHESTS = 39;

constexpr uint32_t EXE_LOAD = 0x80020000;
constexpr uint32_t EXE_SIZE = 0xB0000;
constexpr uint32_t SHOP_RECEIVE_CALL = 0x2117C;
constexpr uint32_t SHOP_RECEIVE_JAL = 0x0C00D205;
constexpr uint32_t SHOP_RECEIVE_DELAY = 0x00E08021;
constexpr uint32_t NINE_A_SLT = 0x21E2C;
constexpr uint32_t NINE_NINE_SLT = 0x21DB8;
constexpr uint32_t SPRITE_LBU = 0x1B3B4;
constexpr uint32_t DIALOG_ADDU = 0x237D0;
constexpr uint32_t FLAG_ON_JAL = 0x0C00CC90;

void expect(bool condition, const std::string& message)
{
    if(!condition)
        throw std::runtime_error(message);
}

Json options_json(bool shopsanity)
{
    return {
        { "gameSettings", {
            { "shopsanity", shopsanity },
            { "startingGold", 9999 }
        }},
        { "randomizerSettings", {
            { "startingInventory", { "Dagger", "Cloth Armor", "Short Boots", "Iron Flail" } }
        }}
    };
}

RandomizerOptions options_from(const Json& json, const GameData& game_data, const RandomizerWorld& world)
{
    return RandomizerOptions(json, game_data, world);
}

size_t unique_count(const RandomizerWorld& world)
{
    size_t count = 0;
    for(const ItemSource* source : world.item_sources())
    {
        if(source->shopsanity())
            count += 1;
    }
    return count;
}

bool has_source(const RandomizerWorld& world, const std::string& name)
{
    try
    {
        (void)world.item_source(name);
        return true;
    }
    catch(const std::out_of_range&)
    {
        return false;
    }
}

void test_option_defaults_off(const GameData& game_data, const RandomizerWorld& world)
{
    Json json = {
        { "randomizerSettings", {
            { "startingInventory", { "Dagger", "Cloth Armor", "Short Boots", "Iron Flail" } }
        }}
    };
    RandomizerOptions options = options_from(json, game_data, world);
    expect(!options.shopsanity(), "Omitting shopsanity did not stay off");
    expect(options.starting_gold() == 0, "Omitting startingGold did not stay 0");
}

void test_option_on_and_off_roundtrip(const GameData& game_data, const RandomizerWorld& world)
{
    RandomizerOptions on = options_from(options_json(true), game_data, world);
    expect(on.shopsanity(), "shopsanity true was read as off");
    expect(on.starting_gold() == 9999, "startingGold 9999 was not kept");

    Json permalink_on = { { "permalink", on.permalink() } };
    RandomizerOptions from_on = options_from(permalink_on, game_data, world);
    expect(from_on.shopsanity(), "Permalink dropped shopsanity on");

    RandomizerOptions off = options_from(options_json(false), game_data, world);
    expect(!off.shopsanity(), "shopsanity false was read as on");

    Json permalink_off = { { "permalink", off.permalink() } };
    RandomizerOptions from_off = options_from(permalink_off, game_data, world);
    expect(!from_off.shopsanity(), "Permalink dropped shopsanity off");
}

void test_world_keeps_unique_shelves_when_on(const GameData& game_data)
{
    RandomizerWorld world(game_data);
    const size_t loaded = world.item_sources().size();
    expect(unique_count(world) == UNIQUE_SHELVES.size(),
           "JSON did not load seven Shopsanity shelves");

    RandomizerOptions options = options_from(options_json(true), game_data, world);
    world.apply_options(options, game_data);
    expect(world.item_sources().size() == loaded - DREAM_CHESTS,
           "Shopsanity on changed the source count by more than the dream chests");
    expect(unique_count(world) == UNIQUE_SHELVES.size(),
           "Shopsanity on left the unique shelves unmarked");
    for(const std::string& name : UNIQUE_SHELVES)
        expect(has_source(world, name), "Shopsanity on is missing " + name);
}

void test_world_drops_unique_shelves_when_off(const GameData& game_data)
{
    RandomizerWorld world(game_data);
    const size_t loaded = world.item_sources().size();
    RandomizerOptions options = options_from(options_json(false), game_data, world);
    world.apply_options(options, game_data);
    expect(world.item_sources().size() == loaded - DREAM_CHESTS - UNIQUE_SHELVES.size(),
           "Shopsanity off did not drop the seven unique shelves");
    expect(unique_count(world) == 0, "Shopsanity off left unique shelves in the world");
    for(const std::string& name : UNIQUE_SHELVES)
        expect(!has_source(world, name), "Shopsanity off still has " + name);
    expect(has_source(world, "Naomi's Shop: Item #1 (Herbs)"),
           "Shopsanity off dropped a restocking shelf");
    expect(has_source(world, "Naomi's Shop: Item #4 (Life Vessel)"),
           "Shopsanity off dropped Naomi's one-time shelf");
    expect(has_source(world, "Lurvy's Shop: Item #5 (Leather Armor)"),
           "Shopsanity off dropped Lurvy's unique Item #5");
}

bool file_has_word(const BinaryFile& exe, uint32_t word)
{
    const uint32_t last = static_cast<uint32_t>(exe.size());
    for(uint32_t offset = 0; offset + 4 <= last; offset += 4)
    {
        if(exe.get_long_le(offset) == word)
            return true;
    }
    return false;
}

void test_patch_writes_unique_sprite_price_and_flag_on(const GameData& game_data)
{
    RandomizerWorld world(game_data);
    RandomizerOptions options = options_from(options_json(true), game_data, world);
    world.apply_options(options, game_data);

    const Item* herbs = game_data.item("Herbs");
    const Item* holy_sword = game_data.item("Holy Sword");
    for(const std::string& name : RESTOCK_SHELVES)
        world.item_source(name)->item(herbs);
    for(const std::string& name : UNIQUE_SHELVES)
        world.item_source(name)->item(herbs);
    world.item_source("Naomi's Shop: Item #1 One-time")->item(holy_sword);

    uint32_t datas_bytes = 0x56C0100;
    BinaryFile datas(std::vector<uint8_t>(datas_bytes, 0));
    for(const std::string& name : RESTOCK_SHELVES)
    {
        ItemSource* restock = world.item_source(name);
        datas.set_byte(restock->addresses().front(), herbs->id());
        datas.set_byte(restock->sprite_addresses().front(), static_cast<uint8_t>(herbs->id() + 0x1E));
        for(uint32_t addr : restock->price_addresses())
            datas.set_word_le(addr, herbs->gold_value());
    }

    BinaryFile exe_bytes(std::vector<uint8_t>(EXE_SIZE, 0));
    exe_bytes.set_long_le(0x18, EXE_LOAD);
    exe_bytes.set_long_le(SHOP_RECEIVE_CALL, SHOP_RECEIVE_JAL);
    exe_bytes.set_long_le(SHOP_RECEIVE_CALL + 4, SHOP_RECEIVE_DELAY);
    exe_bytes.set_long_le(NINE_A_SLT, 0x0044102A);
    exe_bytes.set_long_le(NINE_A_SLT + 4, 0x14400003);
    exe_bytes.set_long_le(NINE_NINE_SLT, 0x0044102A);
    exe_bytes.set_long_le(NINE_NINE_SLT + 4, 0x14400006);
    exe_bytes.set_long_le(SPRITE_LBU, 0x92050006);
    exe_bytes.set_long_le(DIALOG_ADDU, 0x00708021);
    exe_bytes.set_long_le(DIALOG_ADDU + 4, 0x0C020FDD);
    const auto exe_path = std::filesystem::temp_directory_path() / "shopsanity_patch_test.exe";
    exe_bytes.save_as(exe_path);

    PatchShopsanity shops(true);
    shops.alter_datas_file(datas, game_data, world);

    ItemSource* naomi_1 = world.item_source("Naomi's Shop: Item #1 (Herbs)");
    ItemSource* naomi_2 = world.item_source("Naomi's Shop: Item #2 (Strength Tonic)");
    expect(datas.get_byte(naomi_1->addresses().front()) == 0x5B,
           "Naomi #1 restock give is not the Shopsanity sentinel");
    expect(datas.get_byte(naomi_1->sprite_addresses().front()) == holy_sword->id() + 0x1E,
           "Naomi #1 still shows the restock sprite");
    expect(datas.get_word_le(naomi_1->price_addresses().front()) == holy_sword->gold_value(),
           "Naomi #1 still charges the restock price");
    expect(datas.get_byte(naomi_2->sprite_addresses().front()) == herbs->id() + 0x1E,
           "Naomi #2 unique sprite is not the unique item");
    expect(datas.get_word_le(naomi_2->price_addresses().front()) == herbs->gold_value(),
           "Naomi #2 unique price is not the unique item");

    PsxExeFile exe(exe_path);
    exe.inject_stack_cushion();
    shops.alter_exe_file(exe, game_data, world);

    const uint32_t receive_jal = exe.get_long_le(SHOP_RECEIVE_CALL);
    expect((receive_jal >> 26) == 3, "Shop receive was not hooked");
    expect((exe.get_long_le(NINE_A_SLT) >> 26) == 3, "9A gold check was not hooked");
    expect((exe.get_long_le(NINE_NINE_SLT) >> 26) == 3, "99 gold charge was not hooked");
    expect((exe.get_long_le(SPRITE_LBU) >> 26) == 3, "Shop sprite load was not hooked");
    expect((exe.get_long_le(DIALOG_ADDU) >> 26) == 3, "Shop clerk dialog was not hooked");

    const auto patched_path = std::filesystem::temp_directory_path() / "shopsanity_patch_test_patched.exe";
    exe.save_as(patched_path);
    BinaryFile patched(patched_path);
    expect(file_has_word(patched, FLAG_ON_JAL),
           "Shopsanity unique sale does not call FlagOn");

    const uint32_t load = patched.get_long_le(0x18);
    const uint32_t expansion = EXE_LOAD - load;
    const uint32_t sprite_jal = patched.get_long_le(SPRITE_LBU + expansion);
    expect((sprite_jal >> 26) == 3, "Saved shop sprite load was not a jal");
    const uint32_t sprite_helper = 0x80000000u | ((sprite_jal & 0x03FFFFFFu) << 2);
    const uint32_t helper_file = sprite_helper - load + 0x800;
    expect(patched.get_long_le(helper_file) == 0x92050006,
           "Shop sprite helper does not unsigned-load the sprite id");
}

Json default_preset()
{
    const std::filesystem::path path =
        std::filesystem::path(__FILE__).parent_path().parent_path() / "release_package" / "presets" / "default.json";
    std::ifstream input(path);
    expect(input.good(), "Could not open " + path.string());
    std::stringstream buffer;
    buffer << input.rdbuf();
    return Json::parse(buffer.str(), nullptr, true, true);
}

// Shopsanity unique shelves charge gilder, but their price addresses are empty
// until the disc is patched. Like every other shelf that charges gilder, they
// must not receive an item with no gold value, such as a gilder pickup or Nothing.
void test_unique_shelves_never_hold_items_without_gold_value(const GameData& game_data)
{
    for(const bool dreamsanity : { false, true })
    for(const bool extra_items : { false, true })
    {
        size_t nothing_on_regular_sources = 0;
        for(uint32_t seed = 1; seed <= 50; ++seed)
        {
            Json preset = default_preset();
            preset["gameSettings"]["shopsanity"] = true;
            preset["gameSettings"]["dreamsanity"] = dreamsanity;
            preset["seed"] = seed;
            if(extra_items)
                preset["randomizerSettings"]["itemsDistribution"]["Herbs"] =
                    preset["randomizerSettings"]["itemsDistribution"]["Herbs"].get<int>() + 7;

            RandomizerWorld world(game_data);
            RandomizerOptions options(preset, game_data, world);
            world.apply_options(options, game_data);
            expect(unique_count(world) == UNIQUE_SHELVES.size(), "Shopsanity on did not keep the 7 unique shelves");

            std::ostringstream captured;
            std::streambuf* previous = std::cout.rdbuf(captured.rdbuf());
            try
            {
                WorldShuffler shuffler(world, game_data, options);
                shuffler.randomize_items();
            }
            catch(...)
            {
                std::cout.rdbuf(previous);
                throw;
            }
            std::cout.rdbuf(previous);

            const std::string label = std::string(extra_items ? "default + 7 Herbs" : "default")
                + (dreamsanity ? ", dreamsanity" : "")
                + ", seed " + std::to_string(seed);
            expect(captured.str().find("could not be filled") == std::string::npos,
                   "A source could not be filled (" + label + "): " + captured.str());
            expect(captured.str().find("remaining in the item pool") == std::string::npos,
                   "An item was left in the pool (" + label + "): " + captured.str());
            for(const std::string& name : UNIQUE_SHELVES)
            {
                const ItemSource* shelf = world.item_source(name);
                expect(shelf->item() != nullptr, name + " was left unfilled (" + label + ")");
                expect(shelf->item()->gold_value() != 0,
                       name + " holds " + shelf->item()->name() + ", which has no gold value (" + label + ")");
            }
            for(const ItemSource* source : world.item_sources())
                if(!source->shopsanity() && source->item() != nullptr && source->item()->name() == "Nothing")
                    nothing_on_regular_sources += 1;
        }
        if(!extra_items)
            expect(nothing_on_regular_sources > 0,
                   "default.json with shopsanity left no Nothing on regular sources, so the shortfall was not exercised");
    }
}
}

int main()
{
    try
    {
        GameData game_data;
        RandomizerWorld world(game_data);
        test_option_defaults_off(game_data, world);
        test_option_on_and_off_roundtrip(game_data, world);
        test_world_keeps_unique_shelves_when_on(game_data);
        test_world_drops_unique_shelves_when_off(game_data);
        test_patch_writes_unique_sprite_price_and_flag_on(game_data);
        test_unique_shelves_never_hold_items_without_gold_value(game_data);
    }
    catch(const std::exception& error)
    {
        std::cerr << error.what() << "\n";
        return 1;
    }

    std::cout << "Shopsanity option tests passed\n";
    return 0;
}
