#include <filesystem>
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

namespace
{

const std::vector<std::string> UNIQUE_SHELVES = {
    "Naomi's Shop: Item #1 unique",
    "Naomi's Shop: Item #2 unique",
    "Naomi's Shop: Item #3 unique",
    "Lurvy's Shop: Item #1 unique",
    "Lurvy's Shop: Item #2 unique",
    "Lurvy's Shop: Item #3 unique",
    "Lurvy's Shop: Item #4 unique",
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

// Dream chests load with the JSON and leave the world unless dreamSanity is on.
// These tests omit that key, so both the on and off cases drop them.
constexpr size_t DREAM_CHESTS = 41;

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
            { "shopSanity", shopsanity },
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
    expect(!options.shopsanity(), "Omitting shopSanity did not stay off");
    expect(options.starting_gold() == 0, "Omitting startingGold did not stay 0");
}

void test_option_on_and_off_roundtrip(const GameData& game_data, const RandomizerWorld& world)
{
    RandomizerOptions on = options_from(options_json(true), game_data, world);
    expect(on.shopsanity(), "shopSanity true was read as off");
    expect(on.starting_gold() == 9999, "startingGold 9999 was not kept");

    Json permalink_on = { { "permalink", on.permalink() } };
    RandomizerOptions from_on = options_from(permalink_on, game_data, world);
    expect(from_on.shopsanity(), "Permalink dropped shopSanity on");

    RandomizerOptions off = options_from(options_json(false), game_data, world);
    expect(!off.shopsanity(), "shopSanity false was read as on");

    Json permalink_off = { { "permalink", off.permalink() } };
    RandomizerOptions from_off = options_from(permalink_off, game_data, world);
    expect(!from_off.shopsanity(), "Permalink dropped shopSanity off");
}

void test_world_keeps_unique_shelves_when_on(const GameData& game_data)
{
    RandomizerWorld world(game_data);
    const size_t loaded = world.item_sources().size();
    expect(unique_count(world) == UNIQUE_SHELVES.size(),
           "JSON did not load seven Shop Sanity shelves");

    RandomizerOptions options = options_from(options_json(true), game_data, world);
    world.apply_options(options, game_data);
    expect(world.item_sources().size() == loaded - DREAM_CHESTS,
           "Shop Sanity on changed the source count by more than the dream chests");
    expect(unique_count(world) == UNIQUE_SHELVES.size(),
           "Shop Sanity on left the unique shelves unmarked");
    for(const std::string& name : UNIQUE_SHELVES)
        expect(has_source(world, name), "Shop Sanity on is missing " + name);
}

void test_world_drops_unique_shelves_when_off(const GameData& game_data)
{
    RandomizerWorld world(game_data);
    const size_t loaded = world.item_sources().size();
    RandomizerOptions options = options_from(options_json(false), game_data, world);
    world.apply_options(options, game_data);
    expect(world.item_sources().size() == loaded - DREAM_CHESTS - UNIQUE_SHELVES.size(),
           "Shop Sanity off did not drop the seven unique shelves");
    expect(unique_count(world) == 0, "Shop Sanity off left unique shelves in the world");
    for(const std::string& name : UNIQUE_SHELVES)
        expect(!has_source(world, name), "Shop Sanity off still has " + name);
    expect(has_source(world, "Naomi's Shop: Item #1 (Herbs)"),
           "Shop Sanity off dropped a restocking shelf");
    expect(has_source(world, "Naomi's Shop: Item #4 (Life Vessel)"),
           "Shop Sanity off dropped Naomi's one-time shelf");
    expect(has_source(world, "Lurvy's Shop: Item #5 (Leather Armor)"),
           "Shop Sanity off dropped Lurvy's unique Item #5");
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
    world.item_source("Naomi's Shop: Item #1 unique")->item(holy_sword);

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

    PatchShopSanity shops(true);
    shops.alter_datas_file(datas, game_data, world);

    ItemSource* naomi_1 = world.item_source("Naomi's Shop: Item #1 (Herbs)");
    ItemSource* naomi_2 = world.item_source("Naomi's Shop: Item #2 (Strength Tonic)");
    expect(datas.get_byte(naomi_1->addresses().front()) == 0x5B,
           "Naomi #1 restock give is not the Shop Sanity sentinel");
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
           "Shop Sanity unique sale does not call FlagOn");

    const uint32_t load = patched.get_long_le(0x18);
    const uint32_t expansion = EXE_LOAD - load;
    const uint32_t sprite_jal = patched.get_long_le(SPRITE_LBU + expansion);
    expect((sprite_jal >> 26) == 3, "Saved shop sprite load was not a jal");
    const uint32_t sprite_helper = 0x80000000u | ((sprite_jal & 0x03FFFFFFu) << 2);
    const uint32_t helper_file = sprite_helper - load + 0x800;
    expect(patched.get_long_le(helper_file) == 0x92050006,
           "Shop sprite helper does not unsigned-load the sprite id");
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
    }
    catch(const std::exception& error)
    {
        std::cerr << error.what() << "\n";
        return 1;
    }

    std::cout << "Shop Sanity option tests passed\n";
    return 0;
}
