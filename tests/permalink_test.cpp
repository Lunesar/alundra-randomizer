#include <cstdint>
#include <functional>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

#include "../src/game/game_data.hpp"
#include "../src/model/randomizer_world.hpp"
#include "../src/randomizer_options.hpp"
#include "../src/tools/base64.hpp"
#include "../src/tools/bitstream_reader.hpp"
#include "../src/tools/bitstream_writer.hpp"
#include "../src/tools/exception.hpp"
#include "../src/tools/json.hpp"

namespace
{

constexpr const char* TRUNCATED_MESSAGE =
    "This permalink is truncated, please make sure you copied the full permalink string.";

void expect(bool condition, const std::string& message)
{
    if(!condition)
        throw std::runtime_error(message);
}

void expect_truncated(const std::function<void()>& action, const std::string& label)
{
    try
    {
        action();
    }
    catch(const RandomizerException& error)
    {
        expect(std::string(error.what()) == TRUNCATED_MESSAGE,
               label + " gave an unexpected error: " + error.what());
        return;
    }
    throw std::runtime_error(label + " was accepted instead of being rejected as truncated");
}

void expect_rejected(const std::function<void()>& action, const std::string& expected, const std::string& label)
{
    try
    {
        action();
    }
    catch(const RandomizerException& error)
    {
        expect(std::string(error.what()).find(expected) != std::string::npos,
               label + " gave an unexpected error: " + error.what());
        return;
    }
    throw std::runtime_error(label + " was accepted instead of being rejected");
}

std::string encode(const std::vector<uint8_t>& bytes)
{
    if(bytes.empty())
        return "a/";
    return "a" + base64_encode(bytes) + "/";
}

std::vector<uint8_t> decode(const std::string& permalink)
{
    return base64_decode(permalink.substr(1, permalink.size() - 2));
}

bool bit_at(const std::vector<uint8_t>& bytes, size_t index)
{
    return ((bytes[index / 8] >> (7 - index % 8)) & 1) != 0;
}

std::string on_off(bool value)
{
    return value ? "on" : "off";
}

struct Choices
{
    bool shopsanity = false;
    bool dreamsanity = false;
    bool meia = false;
};

RandomizerOptions make_options(const Choices& choices, uint32_t seed,
                               const GameData& game_data, const RandomizerWorld& world)
{
    const Json json = {
        { "seed", seed },
        { "gameSettings", {
            { "shopsanity", choices.shopsanity },
            { "dreamsanity", choices.dreamsanity },
            { "skipMeiaPuzzles", choices.meia }
        }},
        { "randomizerSettings", {
            { "startingInventory", { "Dagger", "Cloth Armor", "Short Boots" } }
        }}
    };
    return RandomizerOptions(json, game_data, world);
}

std::string label_of(const Choices& choices)
{
    return "shopsanity " + on_off(choices.shopsanity)
        + ", dreamsanity " + on_off(choices.dreamsanity)
        + ", skipMeiaPuzzles " + on_off(choices.meia);
}

void test_reader_bounds()
{
    const std::vector<uint8_t> empty;
    BitstreamReader empty_reader(empty);
    expect_truncated([&] { empty_reader.next_bit(); }, "Reading an empty buffer");

    const std::vector<uint8_t> bytes = { 0b10100101, 0b11000000 };
    BitstreamReader reader(bytes);
    expect(reader.read_bits(8) == 0b10100101, "First byte was read incorrectly");
    expect(reader.next_bit(), "Ninth bit was read incorrectly");
    expect(reader.next_bit(), "Tenth bit was read incorrectly");
    expect(reader.read_bits(6) == 0, "Remaining bits were read incorrectly");
    expect_truncated([&] { reader.next_bit(); }, "Reading past the end");
    expect_truncated([&] { reader.next_bit(); }, "Reading past the end a second time");

    BitstreamReader skipper(bytes);
    skipper.next_bit();
    skipper.skip_byte_remainder();
    expect(skipper.read_bits(3) == 0b110, "Skipping to the next byte read the wrong bits");
    skipper.skip_byte_remainder();
    expect_truncated([&] { skipper.next_bit(); }, "Reading after skipping to the end");
}

void test_permalinks(const GameData& game_data, const RandomizerWorld& world)
{
    const auto parse = [&](const std::string& permalink)
    {
        const Json json = { { "permalink", permalink } };
        return RandomizerOptions(json, game_data, world);
    };

    for(const std::string permalink : { "a/", "aA/", "a====/", "aAAAA/" })
        expect_truncated([&] { parse(permalink); }, "Permalink '" + permalink + "'");

    for(const bool shopsanity : { false, true })
    for(const bool dreamsanity : { false, true })
    for(const bool meia : { false, true })
    {
        const Choices choices { shopsanity, dreamsanity, meia };
        const std::string label = label_of(choices);
        const RandomizerOptions original = make_options(choices, 123456, game_data, world);
        const std::string permalink = original.permalink();
        const RandomizerOptions parsed = parse(permalink);

        expect(parsed.shopsanity() == shopsanity, "Permalink changed shopsanity (" + label + ")");
        expect(parsed.dreamsanity() == dreamsanity, "Permalink changed dreamsanity (" + label + ")");
        expect(parsed.skip_meia_puzzles() == meia, "Permalink changed skipMeiaPuzzles (" + label + ")");
        expect(parsed.seed() == original.seed(), "Permalink changed the seed (" + label + ")");
        expect(parsed.permalink() == permalink, "Permalink did not round-trip (" + label + ")");

        // Remove the terminating slash and the last few base64 characters, then restore the slash.
        const std::string body = permalink.substr(0, permalink.size() - 1);
        for(size_t cut = 1; cut <= 8; ++cut)
        {
            const std::string shortened = body.substr(0, body.size() - cut) + "/";
            // Cutting only base64 padding characters can leave the decoded bytes unchanged.
            if(decode(shortened).size() == decode(permalink).size())
            {
                expect(parse(shortened).permalink() == permalink,
                       "Removing base64 padding changed the permalink (" + label + ")");
                continue;
            }
            expect_truncated([&] { parse(shortened); },
                             label + ", cut " + std::to_string(cut) + " character(s)");
        }

        // Every shorter prefix of the decoded data must be rejected without reading past it.
        const std::vector<uint8_t> bytes = decode(permalink);
        for(size_t length = 0; length < bytes.size(); ++length)
        {
            const std::vector<uint8_t> prefix(bytes.begin(), bytes.begin() + length);
            expect_truncated([&] { parse(encode(prefix)); },
                             label + ", prefix of " + std::to_string(length) + " byte(s)");
        }
    }
}

// Layout: version, 32-bit seed, allow spoiler log, original game balance,
// megaliths on start, skip last dungeon, split boots, progressive items,
// gameplay shoulder equipment, then shopsanity, dreamsanity and
// skipMeiaPuzzles. Each of those three is one bit, and flipping one
// changes exactly that bit.
void test_packed_positions(const GameData& game_data, const RandomizerWorld& world)
{
    const auto bytes_of = [&](const Choices& choices)
    {
        return decode(make_options(choices, 123456, game_data, world).permalink());
    };

    const std::vector<uint8_t> base = bytes_of(Choices {});
    BitstreamReader reader(base);
    const uint32_t stored_version = reader.unpack<uint8_t>();
    expect(stored_version == (uint8_t)MAJOR_RELEASE, "The permalink does not start with this version");
    expect(MAJOR_RELEASE == 15, "MAJOR_RELEASE is not 15 for 1.5.0");

    // version (15 = 0000 1 0000, 9 bits) + seed 32 + allow spoiler log 1 + six game bools 6
    const size_t first = 9 + 32 + 1 + 6;

    const auto changed_bits = [&](const std::vector<uint8_t>& a, const std::vector<uint8_t>& b)
    {
        expect(a.size() == b.size(), "Changing an option changed the permalink length");
        std::vector<size_t> changed;
        for(size_t index = 0; index < a.size() * 8; ++index)
            if(bit_at(a, index) != bit_at(b, index))
                changed.push_back(index);
        return changed;
    };

    const std::vector<size_t> shop = changed_bits(base, bytes_of(Choices { true, false, false }));
    expect(shop.size() == 1 && shop[0] == first, "shopsanity is not packed right after gameplay shoulder equipment");
    expect(bit_at(bytes_of(Choices { true, false, false }), first), "The shopsanity bit is not set when shopsanity is on");

    const std::vector<size_t> dream = changed_bits(base, bytes_of(Choices { false, true, false }));
    expect(dream.size() == 1 && dream[0] == first + 1, "dreamsanity is not packed right after shopsanity");

    const std::vector<size_t> meia = changed_bits(base, bytes_of(Choices { false, false, true }));
    expect(meia.size() == 1 && meia[0] == first + 2, "skipMeiaPuzzles is not packed right after dreamsanity");

    // None of the three is a trailing bit any more: each sits well before the end.
    expect(first + 2 + 8 < base.size() * 8, "The three option bits are still at the end of the permalink");
}

// Old permalinks are a clean break: the version field rejects them.
void test_old_versions_rejected(const GameData& game_data, const RandomizerWorld& world)
{
    const auto parse = [&](const std::string& permalink)
    {
        const Json json = { { "permalink", permalink } };
        return RandomizerOptions(json, game_data, world);
    };

    const std::vector<uint8_t> current = decode(make_options(Choices { true, true, true }, 123456, game_data, world).permalink());

    // 1.5.0 writes version 15 as 000010000 (9 bits). 1.4.x wrote 14 as 0001111 (7 bits).
    for(const uint8_t old_version : { (uint8_t)14, (uint8_t)13 })
    {
        // Rebuild the bit stream: old version field, then everything after the 9-bit 1.5.0 version field.
        std::vector<bool> version_bits;
        {
            BitstreamWriter old;
            old.pack(old_version);
            BitstreamReader probe(old.bytes());
            uint16_t exponent = 0;
            while(!probe.next_bit())
            {
                version_bits.push_back(false);
                exponent += 1;
            }
            version_bits.push_back(true);
            for(uint16_t i = 0; i < exponent; ++i)
                version_bits.push_back(probe.next_bit());
        }
        BitstreamWriter rebuilt;
        for(bool bit : version_bits)
            rebuilt.add_bit(bit);
        for(size_t index = 9; index < current.size() * 8; ++index)
            rebuilt.add_bit(bit_at(current, index));

        const std::string permalink = encode(rebuilt.bytes());
        expect_rejected([&] { parse(permalink); },
                        "incompatible version (" + std::to_string(old_version) + ")",
                        "A permalink with version " + std::to_string(old_version));
    }

    // A 1.4.x-style permalink that carried the three options as trailing bits is
    // rejected by its version before any of those bits are read.
    expect(parse(encode(current)).shopsanity(), "The current permalink did not load");
}

}

int main()
{
    try
    {
        test_reader_bounds();
        GameData game_data;
        RandomizerWorld world(game_data);
        test_permalinks(game_data, world);
        test_packed_positions(game_data, world);
        test_old_versions_rejected(game_data, world);
    }
    catch(const std::exception& error)
    {
        std::cerr << error.what() << "\n";
        return 1;
    }

    std::cout << "Permalink tests passed\n";
    return 0;
}
