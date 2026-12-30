#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

#include "../src/constants/flags.hpp"
#include "../src/game/game_data.hpp"
#include "../src/game/item.hpp"
#include "../src/model/item_source.hpp"
#include "../src/model/randomizer_world.hpp"
#include "../src/patches/patch_dreams.hpp"
#include "../src/randomizer_options.hpp"
#include "../src/tools/base64.hpp"
#include "../src/tools/json.hpp"
#include "../src/world_shuffler.hpp"

namespace
{

// The six solved puzzles, then the six open hub doors.
const std::set<uint16_t> PRESOLVED = {
    0x020B, 0x020C, 0x020D, 0x020E, 0x020F, 0x0210,
    0x01F4, 0x01F5, 0x01F7, 0x01F9, 0x01FC, 0x0209
};
constexpr uint16_t SPY_THE_GUY_WON = 0x020A;

void expect(bool condition, const std::string& message)
{
    if(!condition)
        throw std::runtime_error(message);
}

Json options_json(bool dreamsanity, bool presolved)
{
    return {
        { "seed", 123456 },
        { "gameSettings", {
            { "dreamsanity", dreamsanity },
            { "meiaPuzzlesPresolved", presolved }
        }},
        { "randomizerSettings", {
            { "startingInventory", { "Dagger", "Cloth Armor", "Short Boots" } }
        }}
    };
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

std::vector<uint8_t> decode(const std::string& permalink)
{
    return base64_decode(permalink.substr(1, permalink.size() - 2));
}

bool bit_at(const std::vector<uint8_t>& bytes, size_t index)
{
    return ((bytes[index / 8] >> (7 - index % 8)) & 1) != 0;
}

void clear_bit(std::vector<uint8_t>& bytes, size_t index)
{
    bytes[index / 8] &= static_cast<uint8_t>(~(1 << (7 - index % 8)));
}

RandomizerOptions parse(const std::vector<uint8_t>& bytes, const GameData& game_data, const RandomizerWorld& world)
{
    const Json json = { { "permalink", "a" + base64_encode(bytes) + "/" } };
    return RandomizerOptions(json, game_data, world);
}

void test_option_defaults_off_and_roundtrips(const GameData& game_data, const RandomizerWorld& world)
{
    Json omitted = options_json(true, false);
    omitted["gameSettings"].erase("meiaPuzzlesPresolved");
    expect(!RandomizerOptions(omitted, game_data, world).meia_puzzles_presolved(),
           "Omitting meiaPuzzlesPresolved did not stay off");

    const Json preset = default_preset();
    expect(preset["gameSettings"].at("meiaPuzzlesPresolved") == false, "The default preset does not list the option as off");
    expect(!RandomizerOptions(preset, game_data, world).meia_puzzles_presolved(), "The default preset turned the option on");

    for(const bool dreamsanity : { false, true })
    {
        for(const bool presolved : { false, true })
        {
            const std::string label = std::string(" (dreamsanity ") + (dreamsanity ? "on" : "off")
                + ", meiaPuzzlesPresolved " + (presolved ? "on)" : "off)");
            const RandomizerOptions options(options_json(dreamsanity, presolved), game_data, world);
            expect(options.meia_puzzles_presolved() == presolved, "meiaPuzzlesPresolved was read wrong" + label);

            const Json serialized = options.to_json(game_data, world);
            expect(serialized["gameSettings"].at("meiaPuzzlesPresolved") == presolved,
                   "to_json lost meiaPuzzlesPresolved" + label);

            const Json link = { { "permalink", options.permalink() } };
            const RandomizerOptions parsed(link, game_data, world);
            expect(parsed.meia_puzzles_presolved() == presolved, "Permalink lost meiaPuzzlesPresolved" + label);
            expect(parsed.dreamsanity() == dreamsanity, "Permalink changed dreamsanity" + label);
            expect(!parsed.shopsanity(), "Permalink turned shopsanity on" + label);
            expect(parsed.permalink() == options.permalink(), "Permalink did not round-trip" + label);
        }
    }
}

// The bit follows dreamsanity. A permalink written before it existed ends
// on the dreamsanity bit and loads with the option off. Changing the
// starting gold moves that end across every position in a byte.
void test_trailing_permalink_bit(const GameData& game_data, const RandomizerWorld& world)
{
    std::set<size_t> positions;
    for(uint32_t gold = 0; gold <= 9999; gold = gold * 2 + 1)
    {
        Json on_json = options_json(true, true);
        Json off_json = options_json(true, false);
        on_json["gameSettings"]["startingGold"] = gold;
        off_json["gameSettings"]["startingGold"] = gold;
        const std::vector<uint8_t> on = decode(RandomizerOptions(on_json, game_data, world).permalink());
        const std::vector<uint8_t> off = decode(RandomizerOptions(off_json, game_data, world).permalink());
        expect(on.size() == off.size(), "meiaPuzzlesPresolved changed the permalink length");

        size_t at = on.size() * 8;
        for(size_t index = 0; index < on.size() * 8; ++index)
        {
            if(bit_at(on, index) == bit_at(off, index))
                continue;
            expect(at == on.size() * 8 && bit_at(on, index), "meiaPuzzlesPresolved is not a single bit");
            at = index;
        }
        expect(at < on.size() * 8 && at + 8 >= on.size() * 8, "meiaPuzzlesPresolved is not a trailing bit");
        expect(bit_at(on, at - 1), "meiaPuzzlesPresolved does not follow dreamsanity");
        positions.insert(at % 8);

        std::vector<uint8_t> older = on;
        clear_bit(older, at);
        if(at % 8 == 0)
            older.pop_back();
        const RandomizerOptions parsed = parse(older, game_data, world);
        expect(parsed.dreamsanity(), "An older permalink lost dreamsanity");
        expect(!parsed.meia_puzzles_presolved(), "An older permalink turned meiaPuzzlesPresolved on");
        expect(parsed.starting_gold() == gold, "An older permalink changed the starting gold");
    }
    expect(positions.contains(0) && positions.size() > 1, "The byte-boundary case was not covered");
}

std::set<uint16_t> starting_codes(const GameData& game_data)
{
    std::set<uint16_t> codes;
    for(const Flag& flag : game_data.starting_flags())
        codes.insert(flag.event_code());
    return codes;
}

std::set<uint16_t> codes_after(bool dreamsanity, bool presolved)
{
    GameData game_data;
    PatchDreams(dreamsanity, presolved).alter_game_data(game_data);
    return starting_codes(game_data);
}

void test_starting_flags()
{
    const std::set<uint16_t> declared = {
        FLAG_MEIAS_DREAM_PUZZLE_1_SOLVED.event_code(),
        FLAG_MEIAS_DREAM_PUZZLE_2_SOLVED.event_code(),
        FLAG_MEIAS_DREAM_PUZZLE_3_SOLVED.event_code(),
        FLAG_MEIAS_DREAM_PUZZLE_4_SOLVED.event_code(),
        FLAG_MEIAS_DREAM_PUZZLE_5_SOLVED.event_code(),
        FLAG_MEIAS_DREAM_PUZZLE_6_SOLVED.event_code(),
        FLAG_MEIAS_DREAM_DOOR_1_OPEN.event_code(),
        FLAG_MEIAS_DREAM_DOOR_2_OPEN.event_code(),
        FLAG_MEIAS_DREAM_DOOR_3_OPEN.event_code(),
        FLAG_MEIAS_DREAM_DOOR_4_OPEN.event_code(),
        FLAG_MEIAS_DREAM_DOOR_5_OPEN.event_code(),
        FLAG_MEIAS_DREAM_DOOR_6_OPEN.event_code()
    };
    expect(declared == PRESOLVED, "The Meia flags in flags.hpp have the wrong event codes");

    const std::set<uint16_t> untouched = starting_codes(GameData());
    for(const uint16_t code : PRESOLVED)
        expect(!untouched.contains(code), "A Meia flag is a starting flag before the dream patch");

    const std::set<uint16_t> plain = codes_after(true, false);
    for(const uint16_t code : PRESOLVED)
        expect(!plain.contains(code), "dreamsanity alone presolved a Meia puzzle");

    std::set<uint16_t> expected = plain;
    expected.insert(PRESOLVED.begin(), PRESOLVED.end());
    const std::set<uint16_t> presolved = codes_after(true, true);
    expect(!presolved.contains(SPY_THE_GUY_WON), "meiaPuzzlesPresolved skipped Spy the Guy");
    expect(presolved == expected, "meiaPuzzlesPresolved did not add exactly the twelve Meia flags");

    expect(codes_after(false, true) == untouched, "meiaPuzzlesPresolved had an effect with dreamsanity off");
}

std::vector<std::string> placement(bool presolved, const GameData& game_data)
{
    Json preset = default_preset();
    preset["seed"] = 7;
    preset["gameSettings"]["dreamsanity"] = true;
    preset["gameSettings"]["meiaPuzzlesPresolved"] = presolved;
    RandomizerWorld world(game_data);
    const RandomizerOptions options(preset, game_data, world);
    world.apply_options(options, game_data);
    // The default preset leaves some sources empty with dreamsanity on.
    std::ostringstream captured;
    std::streambuf* previous = std::cout.rdbuf(captured.rdbuf());
    try
    {
        WorldShuffler(world, game_data, options).randomize_items();
    }
    catch(...)
    {
        std::cout.rdbuf(previous);
        throw;
    }
    std::cout.rdbuf(previous);

    std::vector<std::string> items;
    for(const ItemSource* source : world.item_sources())
        items.push_back(source->pretty_name() + "=" + (source->item() ? source->item()->name() : ""));
    return items;
}

void test_placement_is_unchanged(const GameData& game_data)
{
    expect(placement(false, game_data) == placement(true, game_data), "meiaPuzzlesPresolved changed the item placement");
}

}

int main()
{
    try
    {
        GameData game_data;
        RandomizerWorld world(game_data);
        test_option_defaults_off_and_roundtrips(game_data, world);
        test_trailing_permalink_bit(game_data, world);
        test_starting_flags();
        test_placement_is_unchanged(game_data);
    }
    catch(const std::exception& error)
    {
        std::cerr << error.what() << std::endl;
        return 1;
    }

    std::cout << "meiaPuzzlesPresolved option tests passed" << std::endl;
    return 0;
}
