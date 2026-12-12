#include <iostream>
#include <string>

#include "../src/tools/exception.hpp"
#include "../src/game/game_data.hpp"
#include "../src/model/randomizer_world.hpp"
#include "../src/randomizer_options.hpp"
#include "../src/tools/argument_dictionary.hpp"
#include "../src/tools/json.hpp"

namespace
{

void expect(bool condition, const std::string& message)
{
    if(!condition)
        throw std::runtime_error(message);
}

ArgumentDictionary args_from(const std::string& flag)
{
    char program[] = "shoulder_equipment_option_test";
    std::string storage = flag;
    char* argv[] = { program, storage.data() };
    return ArgumentDictionary(flag.empty() ? 1 : 2, argv);
}

Json inventory_json(bool include_shoulder, bool shoulder_on)
{
    Json json = {
        { "randomizerSettings", {
            { "startingInventory", { "Dagger", "Cloth Armor", "Short Boots" } }
        }}
    };
    if(include_shoulder)
        json["gameSettings"]["gameplayShoulderEquipment"] = shoulder_on;
    return json;
}

RandomizerOptions options_from(const Json& json, const GameData& game_data, const RandomizerWorld& world)
{
    return RandomizerOptions(json, game_data, world);
}

void test_permalink_keeps_the_choice_and_the_flag_overrides_it(const GameData& game_data, const RandomizerWorld& world)
{
    RandomizerOptions authored = options_from(inventory_json(true, false), game_data, world);
    expect(!authored.gameplay_shoulder_equipment(), "A preset set to off was read as on");

    Json permalink_json = { { "permalink", authored.permalink() } };
    RandomizerOptions from_permalink = options_from(permalink_json, game_data, world);
    expect(!from_permalink.gameplay_shoulder_equipment(),
           "Unpacking a permalink did not restore shoulder equipment off");

    ArgumentDictionary force_on = args_from("--gameplay-shoulder-equipment=ON");
    from_permalink.apply_gameplay_shoulder_equipment_override(force_on);
    expect(from_permalink.gameplay_shoulder_equipment(),
           "--gameplay-shoulder-equipment=ON did not override a permalink");

    ArgumentDictionary force_off = args_from("--gameplay-shoulder-equipment=off");
    from_permalink.apply_gameplay_shoulder_equipment_override(force_off);
    expect(!from_permalink.gameplay_shoulder_equipment(),
           "--gameplay-shoulder-equipment=off did not restore shoulder equipment off");
}

void test_omitted_flag_keeps_the_loaded_value(const GameData& game_data, const RandomizerWorld& world)
{
    RandomizerOptions preset_off = options_from(inventory_json(true, false), game_data, world);
    preset_off.apply_gameplay_shoulder_equipment_override(args_from(""));
    expect(!preset_off.gameplay_shoulder_equipment(), "An omitted flag turned a preset's off into on");

    RandomizerOptions preset_on = options_from(inventory_json(false, true), game_data, world);
    expect(preset_on.gameplay_shoulder_equipment(), "Omitting the setting did not stay on");
}

void test_shopsanity_permalink_roundtrips(const GameData& game_data, const RandomizerWorld& world)
{
    Json on_json = {
        { "gameSettings", { { "shopSanity", true } } },
        { "randomizerSettings", {
            { "startingInventory", { "Dagger", "Cloth Armor", "Short Boots" } }
        }}
    };
    RandomizerOptions authored_on = options_from(on_json, game_data, world);
    expect(authored_on.shopsanity(), "A preset set shopSanity on was read as off");

    Json permalink_on = { { "permalink", authored_on.permalink() } };
    RandomizerOptions from_on = options_from(permalink_on, game_data, world);
    expect(from_on.shopsanity(), "Unpacking a permalink did not restore shopSanity on");

    Json off_json = {
        { "gameSettings", { { "shopSanity", false } } },
        { "randomizerSettings", {
            { "startingInventory", { "Dagger", "Cloth Armor", "Short Boots" } }
        }}
    };
    RandomizerOptions authored_off = options_from(off_json, game_data, world);
    expect(!authored_off.shopsanity(), "A preset set shopSanity off was read as on");

    Json permalink_off = { { "permalink", authored_off.permalink() } };
    RandomizerOptions from_off = options_from(permalink_off, game_data, world);
    expect(!from_off.shopsanity(), "Unpacking a permalink did not restore shopSanity off");
}

void test_bad_flag_is_rejected(const GameData& game_data, const RandomizerWorld& world)
{
    RandomizerOptions options = options_from(inventory_json(false, true), game_data, world);
    bool rejected = false;
    try
    {
        options.apply_gameplay_shoulder_equipment_override(args_from("--gameplay-shoulder-equipment=false"));
    }
    catch(const RandomizerException&)
    {
        rejected = true;
    }
    expect(rejected, "--gameplay-shoulder-equipment=false was accepted");
    expect(options.gameplay_shoulder_equipment(), "A rejected flag changed shoulder equipment");
}

}

int main()
{
    try
    {
        GameData game_data;
        RandomizerWorld world(game_data);
        test_permalink_keeps_the_choice_and_the_flag_overrides_it(game_data, world);
        test_omitted_flag_keeps_the_loaded_value(game_data, world);
        test_bad_flag_is_rejected(game_data, world);
        test_shopsanity_permalink_roundtrips(game_data, world);
    }
    catch(const std::exception& error)
    {
        std::cerr << error.what() << "\n";
        return 1;
    }

    std::cout << "Shoulder equipment option tests passed\n";
    return 0;
}
