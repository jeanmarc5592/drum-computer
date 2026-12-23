#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_string.hpp>
#include <dc/engine/library/GrooveText.h>

#include <array>
#include <string>
#include <string_view>

using namespace dc;
using Catch::Matchers::ContainsSubstring;

namespace
{
    constexpr std::string_view headerText = "name: Blast beat\n"
                                            "style: Metal\n"
                                            "part: Chorus\n"
                                            "bpm: 210\n"
                                            "time: 4/4\n"
                                            "grid: 1/16\n"
                                            "\n";

    std::string header()
    {
        return std::string (headerText);
    }

    GrooveText parseOk (const std::string& text)
    {
        auto result = parseGrooveText (text);
        INFO (result.error.value_or (""));
        REQUIRE (result.groove.has_value());
        return result.groove.value_or (GrooveText {});
    }

    std::string errorOf (const std::string& text)
    {
        const auto result = parseGrooveText (text);
        REQUIRE (! result.groove.has_value());
        return result.error.value_or ("");
    }
} // namespace

TEST_CASE ("parseGrooveText reads the header", "[library][text]")
{
    const auto parsed = parseOk (header() + "kick x...............\n");

    CHECK (parsed.groove.name == "Blast beat");
    CHECK (parsed.style == "Metal");
    CHECK (parsed.part == "Chorus");
    CHECK (parsed.groove.bpm == 210.0);
    CHECK (parsed.groove.timeSignature.numerator == 4);
    CHECK (parsed.groove.timeSignature.denominator == 4);
    CHECK (parsed.groove.lengthInTicks == ticksPerQuarterNote * 4);
}

TEST_CASE ("parseGrooveText reads a bpm with decimals and rejects other number forms", "[library][text]")
{
    const auto withBpm = [] (const std::string& bpm)
    { return "name: n\nstyle: s\npart: p\nbpm: " + bpm + "\ntime: 4/4\ngrid: 1/16\nkick x...............\n"; };

    CHECK (parseOk (withBpm ("92.5")).groove.bpm == 92.5);
    CHECK (parseOk (withBpm ("120.25")).groove.bpm == 120.25);

    for (const auto* bpm : { "92.", ".5", "1e2", "92.5.1", "+120", "12 0" })
    {
        INFO (bpm);
        CHECK_THAT (errorOf (withBpm (bpm)), ContainsSubstring ("bpm must be a number"));
    }
}

TEST_CASE ("parseGrooveText turns steps into hits on the grid", "[library][text]")
{
    const auto parsed = parseOk (header() + "ride  x.x.x.x.x.x.x.x.\n"
                                            "snare .x.x.x.x.x.x.x.x\n"
                                            "kick  x.x.x.x.x.x.x.x.\n");
    const auto& hits = parsed.groove.hits;

    REQUIRE (hits.size() == 24);
    // Sorted by tick, then by note.
    CHECK (hits[0].tick == 0);
    CHECK (hits[0].note == 36);
    CHECK (hits[1].tick == 0);
    CHECK (hits[1].note == 51);
    CHECK (hits[2].tick == 240);
    CHECK (hits[2].note == 38);
    CHECK (hits.back().tick == 15 * 240);
    CHECK (hits.back().note == 38);
}

TEST_CASE ("parseGrooveText maps the step characters to velocities", "[library][text]")
{
    const auto parsed = parseOk (header() + "snare xXog............\n");
    const auto& hits = parsed.groove.hits;

    REQUIRE (hits.size() == 4);
    CHECK (hits[0].velocity == 100);
    CHECK (hits[1].velocity == 120);
    CHECK (hits[2].velocity == 70);
    CHECK (hits[3].velocity == 40);
}

TEST_CASE ("parseGrooveText knows every pad name and plain note numbers", "[library][text]")
{
    const auto parsed = parseOk (header() + "kick   x...............\n"
                                            "snare  .x..............\n"
                                            "hihat  ..x.............\n"
                                            "pedal  ...x............\n"
                                            "open   ....x...........\n"
                                            "tom1   .....x..........\n"
                                            "tom2   ......x.........\n"
                                            "floor  .......x........\n"
                                            "crash1 ........x.......\n"
                                            "crash2 .........x......\n"
                                            "ride   ..........x.....\n"
                                            "china  ...........x....\n"
                                            "37     ............x...\n");

    const std::vector<int> expected { 36, 38, 42, 44, 46, 48, 45, 43, 49, 57, 51, 52, 37 };
    REQUIRE (parsed.groove.hits.size() == expected.size());

    for (std::size_t i = 0; i < expected.size(); ++i)
        CHECK (parsed.groove.hits[i].note == expected[i]);
}

TEST_CASE ("parseGrooveText ignores bar separators, spaces, comments and blank lines", "[library][text]")
{
    const auto parsed = parseOk ("# A comment before the header\n" + header() + "# rows\n\n"
                                 + "kick x... x... | x... x...\n");

    CHECK (parsed.groove.hits.size() == 4);
    CHECK (parsed.groove.lengthInTicks == ticksPerQuarterNote * 4);
}

TEST_CASE ("parseGrooveText continues a long row into the next bars", "[library][text]")
{
    const auto parsed = parseOk (header() + "kick x...............|x...............|x...............\n");

    CHECK (parsed.groove.lengthInTicks == ticksPerQuarterNote * 3 * 4);
    REQUIRE (parsed.groove.hits.size() == 3);
    CHECK (parsed.groove.hits[2].tick == ticksPerQuarterNote * 2 * 4);
}

TEST_CASE ("parseGrooveText supports every grid of the editor", "[library][text]")
{
    struct Case
    {
        const char* grid;
        const char* steps;
        std::int64_t stepTicks;
    };

    const std::array<Case, 5> cases { {
        { .grid = "1/8", .steps = ".x......", .stepTicks = 480 },
        { .grid = "1/16", .steps = ".x..............", .stepTicks = 240 },
        { .grid = "1/32", .steps = ".x..............................", .stepTicks = 120 },
        { .grid = "1/8T", .steps = ".x..........", .stepTicks = 320 },
        { .grid = "1/16T", .steps = ".x......................", .stepTicks = 160 },
    } };

    for (const auto& c : cases)
    {
        INFO (c.grid);
        const auto text = std::string ("name: n\nstyle: s\npart: p\nbpm: 120\ntime: 4/4\ngrid: ") + c.grid + "\nkick " + c.steps + "\n";
        const auto parsed = parseOk (text);
        REQUIRE (parsed.groove.hits.size() == 1);
        CHECK (parsed.groove.hits[0].tick == c.stepTicks);
    }
}

TEST_CASE ("parseGrooveText supports odd time signatures", "[library][text]")
{
    const auto parsed = parseOk ("name: Seven\nstyle: Metal\npart: Verse\nbpm: 140\ntime: 7/8\ngrid: 1/16\n"
                                 "kick x.............|x.............\n");

    CHECK (parsed.groove.timeSignature.numerator == 7);
    CHECK (parsed.groove.timeSignature.denominator == 8);
    CHECK (parsed.groove.lengthInTicks == 2 * ticksPerBar ({ .numerator = 7, .denominator = 8 }));
}

TEST_CASE ("parseGrooveText reports missing or invalid header fields", "[library][text]")
{
    const std::string rows = "kick x...............\n";

    CHECK_THAT (errorOf ("style: s\npart: p\nbpm: 120\ntime: 4/4\ngrid: 1/16\n" + rows), ContainsSubstring ("name"));
    CHECK_THAT (errorOf ("name: n\npart: p\nbpm: 120\ntime: 4/4\ngrid: 1/16\n" + rows), ContainsSubstring ("style"));
    CHECK_THAT (errorOf ("name: n\nstyle: s\nbpm: 120\ntime: 4/4\ngrid: 1/16\n" + rows), ContainsSubstring ("part"));
    CHECK_THAT (errorOf ("name: n\nstyle: s\npart: p\ntime: 4/4\ngrid: 1/16\n" + rows), ContainsSubstring ("bpm"));
    CHECK_THAT (errorOf ("name: n\nstyle: s\npart: p\nbpm: 120\ngrid: 1/16\n" + rows), ContainsSubstring ("time"));
    CHECK_THAT (errorOf ("name: n\nstyle: s\npart: p\nbpm: 120\ntime: 4/4\n" + rows), ContainsSubstring ("grid"));

    CHECK_THAT (errorOf ("name: n\nstyle: s\npart: p\nbpm: fast\ntime: 4/4\ngrid: 1/16\n" + rows), ContainsSubstring ("line 4"));
    CHECK_THAT (errorOf ("name: n\nstyle: s\npart: p\nbpm: 900\ntime: 4/4\ngrid: 1/16\n" + rows), ContainsSubstring ("line 4"));
    CHECK_THAT (errorOf ("name: n\nstyle: s\npart: p\nbpm: 120\ntime: 4/3\ngrid: 1/16\n" + rows), ContainsSubstring ("line 5"));
    CHECK_THAT (errorOf ("name: n\nstyle: s\npart: p\nbpm: 120\ntime: 4/4\ngrid: 1/12\n" + rows), ContainsSubstring ("line 6"));
    CHECK_THAT (errorOf ("name: n\nstyle: s\npart: p\nbpm: 120\ntime: 4/4\ngrid: 1/16\ncolour: red\n" + rows), ContainsSubstring ("line 7"));
    CHECK_THAT (errorOf ("name: n\nname: m\nstyle: s\npart: p\nbpm: 120\ntime: 4/4\ngrid: 1/16\n" + rows), ContainsSubstring ("line 2"));
}

TEST_CASE ("parseGrooveText reports invalid rows with their line", "[library][text]")
{
    // The header has 6 lines and a blank line, so the first row is line 8.
    CHECK_THAT (errorOf (header() + "cowbell x...............\n"), ContainsSubstring ("line 8"));
    CHECK_THAT (errorOf (header() + "kick x..y............\n"), ContainsSubstring ("line 8"));
    CHECK_THAT (errorOf (header() + "128 x...............\n"), ContainsSubstring ("line 8"));
    CHECK_THAT (errorOf (header() + "kick\n"), ContainsSubstring ("line 8"));
    CHECK_THAT (errorOf (header() + "kick x...............\nkick x...............\n"), ContainsSubstring ("line 9"));
    CHECK_THAT (errorOf (header() + "kick x...............\nsnare x.......\n"), ContainsSubstring ("line 9"));
    CHECK_THAT (errorOf (header() + "kick x..........\n"), ContainsSubstring ("whole bars"));
    CHECK_THAT (errorOf (header() + "kick x...............\nbpm: 100\n"), ContainsSubstring ("line 9"));
}

TEST_CASE ("parseGrooveText needs at least one row and respects the groove limits", "[library][text]")
{
    CHECK_THAT (errorOf (header()), ContainsSubstring ("no rows"));

    std::string tooLong = header() + "kick ";
    for (int bar = 0; bar <= maxGrooveBars; ++bar)
        tooLong += "x...............";

    CHECK_THAT (errorOf (tooLong + "\n"), ContainsSubstring ("64 bars"));
}

TEST_CASE ("parseGrooveText accepts Windows line endings", "[library][text]")
{
    const auto parsed = parseOk ("name: n\r\nstyle: s\r\npart: p\r\nbpm: 120\r\ntime: 4/4\r\ngrid: 1/16\r\nkick x...............\r\n");

    CHECK (parsed.groove.name == "n");
    CHECK (parsed.groove.hits.size() == 1);
}
