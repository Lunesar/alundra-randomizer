#include <algorithm>
#include <cctype>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <map>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>

#include "../src/game/game_data.hpp"
#include "../src/model/data/item_source.json.hxx"
#include "../src/model/data/world_node.json.hxx"
#include "../src/model/data/world_region.json.hxx"
#include "../src/model/item_source.hpp"
#include "../src/model/randomizer_world.hpp"
#include "../src/tools/json.hpp"

// Checks the shipped model JSON files against each other: location ids, names,
// addresses, event codes, nodes, regions, and the Dream Sanity and Shop Sanity
// id ranges. item_sources_unused.json is not built into the randomizer, so it
// is read from the source tree.

namespace
{

constexpr uint16_t FIRST_ID = 1;
constexpr uint16_t LAST_ID = 373;
constexpr uint16_t FIRST_DREAM_CHEST = 314;
constexpr uint16_t LAST_DREAM_CHEST = 354;
constexpr uint16_t FIRST_DREAM_KEY = 355;
constexpr uint16_t LAST_DREAM_KEY = 366;
constexpr uint16_t FIRST_SHOP_SHELF = 367;
constexpr uint16_t LAST_SHOP_SHELF = 373;
constexpr size_t DREAM_NODE_COUNT = 8;

void expect(bool condition, const std::string& message)
{
    if(!condition)
        throw std::runtime_error(message);
}

template <typename Key>
std::string lookup(const std::map<Key, std::string>& entries, const Key& key)
{
    const auto found = entries.find(key);
    return found == entries.end() ? std::string() : found->second;
}

std::string describe(const Json& entry)
{
    std::string text = entry.value("name", std::string("<unnamed>"));
    if(entry.contains("id"))
        text = "id " + std::to_string(entry["id"].get<uint16_t>()) + " (" + text + ")";
    return text;
}

Json load_unused_sources()
{
    const std::string path = std::string(MODEL_DATA_DIR) + "/item_sources_unused.json";
    std::ifstream input(path);
    expect(input.good(), "Could not open " + path);
    return Json::parse(input);
}

bool flag(const Json& entry, const std::string& key)
{
    return entry.contains(key) && entry[key].get<bool>();
}

// Addresses are one hex string or a list of them. Empty strings are not addresses.
std::vector<std::string> addresses(const Json& entry)
{
    std::vector<std::string> result;
    if(!entry.contains("address"))
        return result;
    const Json& value = entry["address"];
    std::vector<std::string> raw;
    if(value.is_string())
        raw.emplace_back(value.get<std::string>());
    else if(value.is_array())
        for(const Json& item : value)
            if(item.is_string())
                raw.emplace_back(item.get<std::string>());
    for(std::string address : raw)
    {
        if(address.empty())
            continue;
        std::transform(address.begin(), address.end(), address.begin(),
                       [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
        result.emplace_back(address);
    }
    return result;
}

std::vector<uint16_t> ids_where(const Json& entries, const std::string& key)
{
    std::vector<uint16_t> ids;
    for(const Json& entry : entries)
        if(entry.contains("id") && flag(entry, key))
            ids.emplace_back(entry["id"].get<uint16_t>());
    std::sort(ids.begin(), ids.end());
    return ids;
}

std::vector<uint16_t> range(uint16_t first, uint16_t last)
{
    std::vector<uint16_t> ids;
    for(uint16_t id = first; id <= last; ++id)
        ids.emplace_back(id);
    return ids;
}

std::string join(const std::vector<uint16_t>& ids)
{
    std::string text;
    for(uint16_t id : ids)
        text += (text.empty() ? "" : ", ") + std::to_string(id);
    return text;
}

// Active sources and unused entries that carry an id. Unused rows without an
// id are notes the loader skips, such as "Nadia's Shop: Unbuyable slot".
std::vector<const Json*> tracked_entries(const Json& sources, const Json& unused)
{
    std::vector<const Json*> entries;
    for(const Json& entry : sources)
        entries.emplace_back(&entry);
    for(const Json& entry : unused)
        if(entry.contains("id"))
            entries.emplace_back(&entry);
    return entries;
}

void test_ids_cover_1_to_373_once(const Json& sources, const Json& unused)
{
    std::map<uint16_t, std::string> seen;
    for(const Json& source : sources)
        expect(source.contains("id"), "Active source " + describe(source) + " has no id");
    for(const Json* entry : tracked_entries(sources, unused))
    {
        const uint16_t id = (*entry)["id"].get<uint16_t>();
        expect(!seen.contains(id), "id " + std::to_string(id) + " is used by both " + lookup(seen, id)
                                   + " and " + describe(*entry));
        seen[id] = describe(*entry);
    }
    for(uint16_t id : range(FIRST_ID, LAST_ID))
        expect(seen.contains(id), "No location has id " + std::to_string(id));
    expect(seen.size() == static_cast<size_t>(LAST_ID - FIRST_ID + 1),
           "Location ids go outside " + std::to_string(FIRST_ID) + ".." + std::to_string(LAST_ID));
}

void test_option_groups_use_their_id_ranges(const Json& sources, const Json& unused)
{
    const std::vector<uint16_t> dream_chests = ids_where(sources, "dreamsanity");
    expect(dream_chests == range(FIRST_DREAM_CHEST, LAST_DREAM_CHEST),
           "Dream Sanity chests are not ids 314..354: " + join(dream_chests));

    const std::vector<uint16_t> dream_keys = ids_where(unused, "dreamsanity");
    expect(dream_keys == range(FIRST_DREAM_KEY, LAST_DREAM_KEY),
           "Dream keys are not ids 355..366: " + join(dream_keys));

    const std::vector<uint16_t> shelves = ids_where(sources, "shopsanity");
    expect(shelves == range(FIRST_SHOP_SHELF, LAST_SHOP_SHELF),
           "Shop Sanity shelves are not ids 367..373: " + join(shelves));

    expect(ids_where(unused, "shopsanity").empty(), "An unused entry is marked shopsanity");
    for(const Json* entry : tracked_entries(sources, unused))
        expect(!(flag(*entry, "dreamsanity") && flag(*entry, "shopsanity")),
               describe(*entry) + " is marked both dreamsanity and shopsanity");

    // Dream chests sit before the unique shelves, so the shelves keep ids after 366.
    uint16_t last_dream_chest_position = 0;
    uint16_t first_shelf_position = static_cast<uint16_t>(sources.size());
    for(size_t i = 0; i < sources.size(); ++i)
    {
        if(flag(sources[i], "dreamsanity"))
            last_dream_chest_position = static_cast<uint16_t>(i);
        if(flag(sources[i], "shopsanity"))
            first_shelf_position = std::min(first_shelf_position, static_cast<uint16_t>(i));
    }
    expect(last_dream_chest_position < first_shelf_position,
           "A Shop Sanity shelf is listed before the Dream Sanity chests");
}

void test_names_addresses_are_unique(const Json& sources, const Json& unused)
{
    std::map<std::string, std::string> names;
    std::map<std::string, std::string> pretty_names;
    std::map<std::string, std::string> seen_addresses;
    for(const Json* entry : tracked_entries(sources, unused))
    {
        const std::string name = entry->value("name", std::string());
        expect(!name.empty(), describe(*entry) + " has an empty name");
        expect(!names.contains(name), "Name '" + name + "' is used by both " + lookup(names, name)
                                      + " and " + describe(*entry));
        names[name] = describe(*entry);

        std::string pretty = name;
        if(entry->contains("vanillaItem") && (*entry)["vanillaItem"].is_string())
            pretty += " (" + (*entry)["vanillaItem"].get<std::string>() + ")";
        expect(!pretty_names.contains(pretty), "Display name '" + pretty + "' is used by both "
                                               + lookup(pretty_names, pretty) + " and " + describe(*entry));
        pretty_names[pretty] = describe(*entry);

        for(const std::string& address : addresses(*entry))
        {
            expect(!seen_addresses.contains(address), "Address " + address + " is used by both "
                                                      + lookup(seen_addresses, address) + " and " + describe(*entry));
            seen_addresses[address] = describe(*entry);
        }
    }
}

void test_nodes_exist_and_belong_to_one_region(const Json& sources, const Json& unused,
                                               const Json& nodes, const Json& regions)
{
    for(const Json* entry : tracked_entries(sources, unused))
    {
        expect(entry->contains("nodeId"), describe(*entry) + " has no nodeId");
        const std::string node_id = (*entry)["nodeId"].get<std::string>();
        expect(nodes.contains(node_id), describe(*entry) + " is in unknown node '" + node_id + "'");
    }

    std::map<std::string, std::string> owners;
    for(const Json& region : regions)
    {
        const std::string region_name = region["name"].get<std::string>();
        for(const Json& node : region["nodeIds"])
        {
            const std::string node_id = node.get<std::string>();
            expect(nodes.contains(node_id), "Region '" + region_name + "' lists unknown node '" + node_id + "'");
            expect(!owners.contains(node_id), "Node '" + node_id + "' is in both '" + lookup(owners, node_id)
                                              + "' and '" + region_name + "'");
            owners[node_id] = region_name;
        }
    }
    for(auto& [node_id, _] : nodes.items())
        expect(owners.contains(node_id), "Node '" + node_id + "' is not in any region");
}

void test_dream_entries_are_complete(const Json& sources, const Json& unused)
{
    std::map<uint16_t, std::string> event_codes;
    for(const Json* entry : tracked_entries(sources, unused))
    {
        if(!flag(*entry, "dreamsanity"))
            continue;
        expect(entry->contains("eventCode") && (*entry)["eventCode"].is_number(),
               describe(*entry) + " has no eventCode");
        const uint16_t code = (*entry)["eventCode"].get<uint16_t>();
        expect(!event_codes.contains(code), "Dream eventCode " + std::to_string(code) + " is used by both "
                                            + lookup(event_codes, code) + " and " + describe(*entry));
        event_codes[code] = describe(*entry);

        expect(!addresses(*entry).empty(), describe(*entry) + " has no address");
        expect(entry->contains("vanillaItem") && (*entry)["vanillaItem"].is_string()
               && !(*entry)["vanillaItem"].get<std::string>().empty(),
               describe(*entry) + " has no vanillaItem");
        expect(!flag(*entry, "forbidPreciousItems"), describe(*entry) + " refuses precious items");
    }

    for(const Json& entry : unused)
    {
        if(!flag(entry, "dreamsanity"))
            continue;
        expect(entry.contains("id"), "Dream key " + describe(entry) + " has no id");
        expect(entry.value("vanillaItem", std::string()) == "Key",
               describe(entry) + " is a dreamsanity entry that is not a Key");
    }
}

void test_dream_regions_can_be_hinted(const Json& sources, const Json& unused, const Json& regions)
{
    // The dream nodes are the nodes holding dream chests or dream keys.
    std::set<std::string> dream_nodes;
    for(const Json* entry : tracked_entries(sources, unused))
        if(flag(*entry, "dreamsanity"))
            dream_nodes.insert((*entry)["nodeId"].get<std::string>());
    expect(dream_nodes.size() == DREAM_NODE_COUNT,
           "Dream Sanity entries are in " + std::to_string(dream_nodes.size()) + " nodes, not 8");

    for(const Json* entry : tracked_entries(sources, unused))
    {
        const std::string node_id = (*entry)["nodeId"].get<std::string>();
        if(dream_nodes.contains(node_id))
            expect(flag(*entry, "dreamsanity"),
                   describe(*entry) + " is in dream node '" + node_id + "' but is not marked dreamsanity");
    }

    std::set<std::string> hint_names;
    for(const std::string& node_id : dream_nodes)
    {
        const Json* owner = nullptr;
        for(const Json& region : regions)
            for(const Json& node : region["nodeIds"])
                if(node.get<std::string>() == node_id)
                    owner = &region;
        expect(owner != nullptr, "Dream node '" + node_id + "' is not in any region");
        const std::string region_name = (*owner)["name"].get<std::string>();
        expect(owner->contains("canBeHintedAsRequired") && (*owner)["canBeHintedAsRequired"].get<bool>(),
               "Dream region '" + region_name + "' cannot be hinted as required");
        const std::string hint_name = owner->value("hintName", std::string());
        expect(!hint_name.empty(), "Dream region '" + region_name + "' has no hintName");
        expect(hint_names.insert(hint_name).second,
               "Dream region '" + region_name + "' repeats hintName '" + hint_name + "'");
    }
}

void test_loaded_world_matches_the_json(const GameData& game_data, const Json& sources)
{
    RandomizerWorld world(game_data);
    expect(world.item_sources().size() == sources.size(),
           "The loaded world has " + std::to_string(world.item_sources().size()) + " sources, JSON has "
           + std::to_string(sources.size()));
    for(const Json& entry : sources)
    {
        const uint16_t id = entry["id"].get<uint16_t>();
        const ItemSource* source = nullptr;
        for(const ItemSource* candidate : world.item_sources())
            if(candidate->id() == id)
                source = candidate;
        expect(source != nullptr, "Loaded world is missing " + describe(entry));
        expect(source->name() == entry["name"].get<std::string>(),
               "Loaded id " + std::to_string(id) + " has a different name");
        expect(source->dreamsanity() == flag(entry, "dreamsanity"),
               "Loaded " + describe(entry) + " has a different dreamsanity flag");
        expect(source->shopsanity() == flag(entry, "shopsanity"),
               "Loaded " + describe(entry) + " has a different shopsanity flag");
    }
}

}

int main()
{
    try
    {
        const Json sources = Json::parse(reinterpret_cast<const char*>(ITEM_SOURCES_JSON));
        const Json nodes = Json::parse(reinterpret_cast<const char*>(WORLD_NODES_JSON));
        const Json regions = Json::parse(reinterpret_cast<const char*>(WORLD_REGIONS_JSON));
        const Json unused = load_unused_sources();
        const GameData game_data;

        test_ids_cover_1_to_373_once(sources, unused);
        test_option_groups_use_their_id_ranges(sources, unused);
        test_names_addresses_are_unique(sources, unused);
        test_nodes_exist_and_belong_to_one_region(sources, unused, nodes, regions);
        test_dream_entries_are_complete(sources, unused);
        test_dream_regions_can_be_hinted(sources, unused, regions);
        test_loaded_world_matches_the_json(game_data, sources);

        std::cout << "Data integrity tests passed." << std::endl;
        return 0;
    }
    catch(const std::exception& error)
    {
        std::cerr << error.what() << std::endl;
        return 1;
    }
}
