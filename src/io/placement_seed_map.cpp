#include "placement_seed_map.hpp"

#include <charconv>
#include <cstdint>
#include <fstream>
#include <limits>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <system_error>

#include "../constants/item_codes.hpp"
#include "../game/game_data.hpp"
#include "../model/data/hint_source.json.hxx"
#include "../model/hint_source.hpp"
#include "../model/item_source.hpp"
#include "../model/randomizer_world.hpp"
#include "../randomizer_options.hpp"
#include "../tools/exception.hpp"

namespace
{
    constexpr int format_number(placement_seed_map::PlacementFormat format)
    {
        return static_cast<int>(format);
    }

    bool parse_location_id(const std::string& key, uint16_t& location_id)
    {
        if(key.empty())
            return false;

        for(char character : key)
        {
            if(character < '0' || character > '9')
                return false;
        }

        uint16_t value = 0;
        const char* begin = key.data();
        const char* end = key.data() + key.size();
        const std::from_chars_result result = std::from_chars(begin, end, value);
        if(result.ec != std::errc() || result.ptr != end)
            return false;

        // Reject leading zeros so "01" and "1" cannot both appear.
        if(std::to_string(value) != key)
            return false;

        location_id = value;
        return true;
    }

    void require_remote_text(const std::string& text, const std::string& field, std::size_t limit,
                             const std::string& location_key)
    {
        if(text.empty() || text.size() > limit)
        {
            throw RandomizerException("Remote " + field + " for location " + location_key
                                      + " must be 1.." + std::to_string(limit) + " characters.");
        }

        bool non_space = false;
        for(unsigned char character : text)
        {
            if(character < 0x20 || character > 0x7E || character == '\\')
            {
                throw RandomizerException("Remote " + field + " for location " + location_key
                                          + " must be printable ASCII without backslash controls.");
            }
            if(character != ' ')
                non_space = true;
        }

        if(!non_space)
        {
            throw RandomizerException("Remote " + field + " for location " + location_key
                                      + " must contain a visible character.");
        }
    }

    RemoteClassification read_classification(const std::string& text, const std::string& location_key)
    {
        if(text == "progression")
            return RemoteClassification::Progression;
        if(text == "useful")
            return RemoteClassification::Useful;
        if(text == "filler")
            return RemoteClassification::Filler;
        if(text == "trap")
            return RemoteClassification::Trap;

        throw RandomizerException("Remote classification for location " + location_key
                                  + " must be progression, useful, filler, or trap.");
    }

    std::optional<uint16_t> read_remote_price(const Json& value, const std::string& location_key)
    {
        if(!value.contains("price"))
            return std::nullopt;

        const Json& price = value.at("price");
        if(!price.is_number_integer())
        {
            throw RandomizerException("Remote shop price for location " + location_key
                                      + " must be an integer.");
        }

        int64_t amount = 0;
        try
        {
            amount = price.get<int64_t>();
        }
        catch(const Json::exception&)
        {
            amount = -1;
        }

        if(amount < 0 || amount > 9999)
        {
            throw RandomizerException("Remote shop price for location " + location_key
                                      + " must be from 0 to 9999 gilder.");
        }

        return static_cast<uint16_t>(amount);
    }

    RemoteContents read_remote_object(const Json& value, const std::string& location_key)
    {
        if(!value.is_object())
        {
            throw RandomizerException("Placement for location " + location_key
                                      + " must be an item id or a remote item object.");
        }

        for(auto& [key, _] : value.items())
        {
            if(key == "player" || key == "item" || key == "classification" || key == "price")
                continue;
            throw RandomizerException("Unknown key '" + key + "' in remote item for location " + location_key + ".");
        }

        if(!value.contains("player") || !value.at("player").is_string()
           || !value.contains("item") || !value.at("item").is_string()
           || !value.contains("classification") || !value.at("classification").is_string())
        {
            throw RandomizerException("Remote item for location " + location_key
                                      + " needs string keys player, item, and classification.");
        }

        RemoteContents remote;
        remote.player = value.at("player").get<std::string>();
        remote.item = value.at("item").get<std::string>();
        require_remote_text(remote.player, "player", placement_seed_map::REMOTE_PLAYER_NAME_MAX, location_key);
        require_remote_text(remote.item, "item", placement_seed_map::REMOTE_ITEM_NAME_MAX, location_key);
        remote.classification = read_classification(value.at("classification").get<std::string>(), location_key);
        remote.price = read_remote_price(value, location_key);
        return remote;
    }

    placement_seed_map::Placement read_item_id(const Json& value, const std::string& location_key)
    {
        if(!value.is_number_integer())
        {
            throw RandomizerException("Placement item id for location " + location_key
                                      + " must be an integer item id.");
        }

        const int64_t raw_item_id = value.get<int64_t>();
        if(raw_item_id < 0 || raw_item_id >= ITEM_COUNT)
        {
            throw RandomizerException("Placement item id " + std::to_string(raw_item_id)
                                      + " for location " + location_key + " is not a valid item id.");
        }

        placement_seed_map::Placement placement;
        placement.item_id = static_cast<uint8_t>(raw_item_id);
        return placement;
    }

    std::map<uint16_t, placement_seed_map::Placement> read_placements_object(const Json& object, placement_seed_map::PlacementFormat format)
    {
        if(!object.is_object())
        {
            throw RandomizerException("Placement seed map \"placements\" must be a JSON object "
                                      "mapping location ids to item ids.");
        }
        if(object.empty())
            throw RandomizerException("Placement seed map contains no locations.");

        std::map<uint16_t, placement_seed_map::Placement> placements;
        for(auto& [key, value] : object.items())
        {
            uint16_t location_id = 0;
            if(!parse_location_id(key, location_id))
            {
                throw RandomizerException("Placement location id '" + key
                                          + "' must be a decimal id with no leading zeros.");
            }

            placement_seed_map::Placement placement;
            if(format == placement_seed_map::PlacementFormat::Multiworld && value.is_object())
            {
                placement.remote = true;
                placement.remote_item = read_remote_object(value, key);
            }
            else
            {
                placement = read_item_id(value, key);
            }

            placements.emplace(location_id, std::move(placement));
        }

        return placements;
    }

    bool is_bare_placement_map(const Json& json)
    {
        if(!json.is_object() || json.empty())
            return false;

        for(auto& [key, _] : json.items())
        {
            uint16_t location_id = 0;
            if(!parse_location_id(key, location_id))
                return false;
        }

        return true;
    }

    void read_optional_string(const Json& json, const char* key, std::string& output)
    {
        if(!json.contains(key))
            return;

        if(!json.at(key).is_string())
            throw RandomizerException(std::string("Placement seed map \"") + key + "\" must be a string.");

        output = json.at(key).get<std::string>();
    }

    bool is_dotted_version(const std::string& text)
    {
        // major.minor.patch. Each component is a non-empty run of digits.
        int dots = 0;
        bool digits = false;
        for(unsigned char character : text)
        {
            if(character == '.')
            {
                if(!digits)
                    return false;
                ++dots;
                digits = false;
                continue;
            }
            if(character < '0' || character > '9')
                return false;
            digits = true;
        }
        return dots == 2 && digits;
    }

    bool is_slot_player_name(const std::string& text)
    {
        // The login name. ASCII controls are refused. Other bytes, including
        // UTF-8, stay, because the room matches the YAML name unchanged.
        bool visible = false;
        for(unsigned char character : text)
        {
            if(character < 0x20 || character == 0x7F)
                return false;
            if(character != ' ')
                visible = true;
        }
        return visible;
    }

    std::set<std::string> hint_source_ids()
    {
        const Json sources = Json::parse(HINT_SOURCES_JSON);
        std::set<std::string> ids;
        for(auto& [key, _] : sources.items())
            ids.insert(key);
        return ids;
    }

    bool is_hint_sentence(const std::string& text)
    {
        if(text.empty())
            return false;
        for(unsigned char character : text)
        {
            if(character < 0x20 || character == 0x7F)
                return false;
        }
        return true;
    }

    int64_t read_hint_integer(const Json& value, const std::string& speaker, const std::string& field)
    {
        if(!value.is_number_integer())
        {
            throw RandomizerException("Hint for '" + speaker + "' " + field + " must be an integer.");
        }

        try
        {
            return value.get<int64_t>();
        }
        catch(const Json::exception&)
        {
            throw RandomizerException("Hint for '" + speaker + "' " + field
                                      + " does not fit in a 64-bit integer.");
        }
    }

    void read_hints(const Json& json, placement_seed_map::PlacementFormat format,
                    placement_seed_map::Contents& contents)
    {
        if(!json.contains("hints"))
            return;
        if(format != placement_seed_map::PlacementFormat::Multiworld)
        {
            throw RandomizerException("Placement seed map \"hints\" belongs on the Multiworld format.");
        }

        const Json& rows = json.at("hints");
        if(!rows.is_array())
            throw RandomizerException("Placement seed map \"hints\" must be an array of spoken lines.");

        const std::set<std::string> speakers = hint_source_ids();
        std::set<std::string> seen;
        for(const Json& row : rows)
        {
            if(!row.is_object())
                throw RandomizerException("A speaker hint must be an object with speaker, text, and location.");

            for(auto& [key, _] : row.items())
            {
                if(key == "speaker" || key == "text" || key == "location" || key == "player")
                    continue;
                throw RandomizerException("Unknown key '" + key + "' in a speaker hint.");
            }

            if(!row.contains("speaker") || !row.at("speaker").is_string()
               || !row.contains("text") || !row.at("text").is_string()
               || !row.contains("location"))
            {
                throw RandomizerException("A speaker hint needs string keys speaker and text, and location.");
            }

            placement_seed_map::SpeakerHint hint;
            hint.speaker = row.at("speaker").get<std::string>();
            if(!speakers.contains(hint.speaker))
            {
                throw RandomizerException("Hint speaker '" + hint.speaker + "' is not a hint source.");
            }
            if(!seen.insert(hint.speaker).second)
            {
                throw RandomizerException("Speaker '" + hint.speaker + "' has more than one hint row.");
            }

            hint.text = row.at("text").get<std::string>();
            if(!is_hint_sentence(hint.text))
            {
                throw RandomizerException("Hint for '" + hint.speaker
                                          + "' needs a sentence without control characters.");
            }

            hint.location = read_hint_integer(row.at("location"), hint.speaker, "location");
            if(hint.location < 0)
            {
                throw RandomizerException("Hint for '" + hint.speaker + "' needs an integer location id.");
            }
            if(row.contains("player"))
            {
                const int64_t player = read_hint_integer(row.at("player"), hint.speaker, "player");
                if(player < 1 || player > static_cast<int64_t>(std::numeric_limits<int>::max()))
                {
                    throw RandomizerException("Hint for '" + hint.speaker
                                              + "' needs the other player's slot.");
                }
                hint.player = static_cast<int>(player);
            }
            else if(hint.location > static_cast<int64_t>(std::numeric_limits<uint16_t>::max())
                    || !contents.placements.contains(static_cast<uint16_t>(hint.location)))
            {
                throw RandomizerException("Hint for '" + hint.speaker + "' names location "
                                          + std::to_string(hint.location) + ", which is not in \"placements\".");
            }

            contents.hints.push_back(std::move(hint));
        }

        contents.has_hints = true;
    }

    void read_slot_identity(const Json& json, placement_seed_map::PlacementFormat format,
                            placement_seed_map::Contents& contents)
    {
        const bool names_the_slot = json.contains("apworldVersion") || json.contains("player");
        if(format != placement_seed_map::PlacementFormat::Multiworld)
        {
            if(names_the_slot)
            {
                throw RandomizerException(
                    "Placement seed map \"apworldVersion\" and \"player\" belong on the Multiworld format.");
            }
            return;
        }

        read_optional_string(json, "apworldVersion", contents.apworld_version);
        if(json.contains("apworldVersion") && !is_dotted_version(contents.apworld_version))
        {
            throw RandomizerException("Placement seed map \"apworldVersion\" must be major.minor.patch.");
        }

        read_optional_string(json, "player", contents.player);
        if(json.contains("player") && !is_slot_player_name(contents.player))
        {
            throw RandomizerException(
                "Placement seed map \"player\" must be this slot's login name, with no ASCII control characters.");
        }
    }

    std::map<uint16_t, ItemSource*> index_item_sources(const RandomizerWorld& world)
    {
        std::map<uint16_t, ItemSource*> by_location_id;
        for(ItemSource* source : world.item_sources())
        {
            const uint16_t location_id = source->id();
            if(location_id == 0)
                throw RandomizerException("Item source '" + source->name() + "' has no location id.");

            if(by_location_id.contains(location_id))
            {
                throw RandomizerException("Duplicate location id " + std::to_string(location_id)
                                          + " on item source '" + source->name() + "'.");
            }

            by_location_id.emplace(location_id, source);
        }

        return by_location_id;
    }
}

placement_seed_map::Contents placement_seed_map::read(const std::filesystem::path& path)
{
    std::ifstream input(path);
    if(!input)
        throw RandomizerException("Could not open placement seed map '" + path.string() + "'.");

    std::stringstream buffer;
    buffer << input.rdbuf();

    Json json;
    try
    {
        json = Json::parse(buffer.str(), nullptr, true, true);
    }
    catch(const Json::parse_error& error)
    {
        throw RandomizerException("Malformed placement seed map '" + path.string() + "': " + error.what());
    }

    if(!json.is_object())
        throw RandomizerException("Placement seed map '" + path.string() + "' must be a JSON object.");

    Contents contents;
    if(is_bare_placement_map(json))
    {
        contents.placements = read_placements_object(json, placement_seed_map::PlacementFormat::Alundra);
        return contents;
    }

    placement_seed_map::PlacementFormat format = placement_seed_map::PlacementFormat::Alundra;
    if(json.contains("format"))
    {
        if(!json.at("format").is_number_integer())
        {
            throw RandomizerException("Unsupported placement seed map format in '" + path.string()
                                      + "'. This build reads Alundra (1) and Multiworld (2).");
        }

        const int format_value = json.at("format").get<int>();
        if(format_value == format_number(placement_seed_map::PlacementFormat::Alundra))
            format = placement_seed_map::PlacementFormat::Alundra;
        else if(format_value == format_number(placement_seed_map::PlacementFormat::Multiworld))
            format = placement_seed_map::PlacementFormat::Multiworld;
        else
        {
            throw RandomizerException("Unsupported placement seed map format in '" + path.string()
                                      + "'. This build reads Alundra (1) and Multiworld (2).");
        }
    }

    read_optional_string(json, "permalink", contents.permalink);
    if(json.contains("permalink") && contents.permalink.empty())
        throw RandomizerException("Placement seed map permalink is empty.");

    std::string hash_sentence;
    read_optional_string(json, "hashSentence", hash_sentence);
    (void)hash_sentence;

    if(!contents.permalink.empty())
    {
        if(json.contains("seed") || json.contains("gameSettings") || json.contains("randomizerSettings"))
        {
            throw RandomizerException("Placement seed map '" + path.string()
                                      + "' contains a permalink and also seed or settings. Keep only one.");
        }

        contents.has_options = true;
        contents.options_json["permalink"] = contents.permalink;
    }
    else
    {
        if(json.contains("seed"))
        {
            if(!json.at("seed").is_number_integer())
                throw RandomizerException("Placement seed map \"seed\" must be an integer.");

            const int64_t seed = json.at("seed").get<int64_t>();
            if(seed < 0 || seed > static_cast<int64_t>(std::numeric_limits<uint32_t>::max()))
                throw RandomizerException("Placement seed map \"seed\" does not fit in an unsigned 32-bit value.");

            contents.options_json["seed"] = seed;
        }
        if(json.contains("gameSettings"))
        {
            if(!json.at("gameSettings").is_object())
                throw RandomizerException("Placement seed map \"gameSettings\" must be a JSON object.");
            contents.options_json["gameSettings"] = json.at("gameSettings");
        }
        if(json.contains("randomizerSettings"))
        {
            if(!json.at("randomizerSettings").is_object())
                throw RandomizerException("Placement seed map \"randomizerSettings\" must be a JSON object.");
            contents.options_json["randomizerSettings"] = json.at("randomizerSettings");
        }

        contents.has_options = !contents.options_json.empty();
    }

    if(!json.contains("placements"))
    {
        throw RandomizerException("Placement seed map '" + path.string()
                                  + "' is missing \"placements\" (location id to item id).");
    }

    contents.placements = read_placements_object(json.at("placements"), format);
    read_slot_identity(json, format, contents);
    read_hints(json, format, contents);

    for(auto& [key, _] : json.items())
    {
        if(key == "format" || key == "permalink" || key == "hashSentence" || key == "seed"
           || key == "gameSettings" || key == "randomizerSettings" || key == "placements")
            continue;
        if(format == placement_seed_map::PlacementFormat::Multiworld
           && (key == "apworldVersion" || key == "player" || key == "hints"))
            continue;

        throw RandomizerException("Unknown key '" + key + "' in placement seed map '" + path.string()
                                  + "'. Location ids belong inside \"placements\".");
    }

    return contents;
}

void placement_seed_map::write(const std::filesystem::path& path, const RandomizerOptions& options, const RandomizerWorld& world)
{
    const std::map<uint16_t, ItemSource*> by_location_id = index_item_sources(world);

    Json placements = Json::object();
    for(const auto& [location_id, source] : by_location_id)
    {
        if(source->is_remote())
        {
            throw RandomizerException("Location " + std::to_string(location_id) + " (" + source->name()
                                      + ") holds another world's item. This program writes the Alundra format and cannot "
                                        "send an Alundra item out, or record a remote item.");
        }

        if(source->item() == nullptr)
        {
            throw RandomizerException("Location " + std::to_string(location_id) + " (" + source->name()
                                      + ") has no item to record in the placement seed map.");
        }

        placements[std::to_string(location_id)] = static_cast<int>(source->item()->id());
    }

    Json json = Json::object();
    json["format"] = format_number(placement_seed_map::PlacementFormat::Alundra);
    json["permalink"] = options.permalink();
    json["hashSentence"] = options.hash_sentence();
    json["placements"] = std::move(placements);

    std::ofstream output(path);
    if(!output)
        throw RandomizerException("Could not open placement seed map for writing at path '" + path.string() + "'.");

    output << json.dump(4);
    if(!output)
        throw RandomizerException("Could not write placement seed map at path '" + path.string() + "'.");
}

void placement_seed_map::apply(RandomizerWorld& world, const GameData& game_data,
                               const std::map<uint16_t, Placement>& placements)
{
    const std::map<uint16_t, ItemSource*> by_location_id = index_item_sources(world);

    for(const auto& [location_id, placement] : placements)
    {
        const auto found = by_location_id.find(location_id);
        if(found == by_location_id.end())
        {
            throw RandomizerException("Placement seed map refers to unknown location id "
                                      + std::to_string(location_id) + ".");
        }

        if(placement.remote)
        {
            if(placement.remote_item.price.has_value() && found->second->price_addresses().empty()
               && !found->second->shopsanity())
            {
                throw RandomizerException("Location " + std::to_string(location_id) + " ("
                                          + found->second->name() + ") has a shop price and is not a shop.");
            }
            found->second->remote(placement.remote_item);
            continue;
        }

        if(placement.item_id >= ITEM_COUNT)
        {
            throw RandomizerException("Placement item id " + std::to_string(placement.item_id) + " for location "
                                      + std::to_string(location_id) + " is not a valid item id.");
        }

        found->second->item(game_data.item(placement.item_id));
    }

    for(const auto& [location_id, source] : by_location_id)
    {
        if(!placements.contains(location_id))
        {
            throw RandomizerException("Placement seed map is missing location id " + std::to_string(location_id)
                                      + " (" + source->name() + ").");
        }
    }
}

void placement_seed_map::apply_hints(RandomizerWorld& world, const std::vector<SpeakerHint>& hints)
{
    for(const SpeakerHint& hint : hints)
    {
        if(hint.text.empty())
        {
            throw RandomizerException("Hint for '" + hint.speaker + "' needs a sentence.");
        }

        HintSource* source = nullptr;
        try
        {
            source = world.hint_source(hint.speaker);
        }
        catch(const std::out_of_range&)
        {
            throw RandomizerException("Hint speaker '" + hint.speaker + "' is not a hint source.");
        }
        source->text(hint.text);
    }
}
