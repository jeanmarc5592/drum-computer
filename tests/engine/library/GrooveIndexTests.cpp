#include <catch2/catch_test_macros.hpp>
#include <dc/engine/library/GrooveIndex.h>

#include <string>
#include <vector>

using namespace dc;

namespace
{
    LibraryEntry entry (std::string id, std::string style, std::string part, std::string name)
    {
        return LibraryEntry { .id = std::move (id),
                              .name = std::move (name),
                              .style = std::move (style),
                              .part = std::move (part),
                              .bpm = 140.0,
                              .timeSignature = { .numerator = 7, .denominator = 8 },
                              .bars = 2,
                              .source = "own",
                              .file = "midi/x.mid",
                              .origin = {} };
    }

    std::string replaced (std::string text, const std::string& from, const std::string& to)
    {
        const auto at = text.find (from);
        REQUIRE (at != std::string::npos);
        return text.replace (at, from.size(), to);
    }
} // namespace

TEST_CASE ("isValidGrooveId accepts lowercase letters, digits and dashes", "[library][index]")
{
    CHECK (isValidGrooveId ("blast-beat-2"));
    CHECK_FALSE (isValidGrooveId (""));
    CHECK_FALSE (isValidGrooveId ("Blast"));
    CHECK_FALSE (isValidGrooveId ("blast beat"));
    CHECK_FALSE (isValidGrooveId ("../x"));
    CHECK_FALSE (isValidGrooveId (std::string (65, 'a')));
}

TEST_CASE ("isSafeLibraryFile accepts only relative MIDI paths inside the folder", "[library][index]")
{
    CHECK (isSafeLibraryFile ("midi/blast.mid"));
    CHECK (isSafeLibraryFile ("blast.mid"));
    CHECK_FALSE (isSafeLibraryFile (""));
    CHECK_FALSE (isSafeLibraryFile ("/etc/blast.mid"));
    CHECK_FALSE (isSafeLibraryFile ("../blast.mid"));
    CHECK_FALSE (isSafeLibraryFile ("midi/../../blast.mid"));
    CHECK_FALSE (isSafeLibraryFile ("midi//blast.mid"));
    CHECK_FALSE (isSafeLibraryFile ("./blast.mid"));
    CHECK_FALSE (isSafeLibraryFile ("midi\\blast.mid"));
    CHECK_FALSE (isSafeLibraryFile ("C:/blast.mid"));
    CHECK_FALSE (isSafeLibraryFile ("midi/blast.txt"));
}

TEST_CASE ("writeGrooveIndex and readGrooveIndex round-trip every field", "[library][index]")
{
    auto magenta = entry ("rock-1", "Rock", "Verse", "Steady");
    magenta.source = "magenta";
    magenta.origin = "drummer1/session1/1_rock_120_beat_4-4.mid";
    magenta.bpm = 97.5;

    const std::vector<LibraryEntry> entries { entry ("blast", "Metal", "Chorus", "Blast"), magenta };
    const auto read = readGrooveIndex (writeGrooveIndex (entries));

    REQUIRE (! read.error.has_value());
    REQUIRE (read.entries.size() == 2);
    CHECK (read.entries[0] == entries[0]);
    CHECK (read.entries[1] == entries[1]);
}

TEST_CASE ("writeGrooveIndex sorts by style, part, name and id", "[library][index]")
{
    const auto read = readGrooveIndex (writeGrooveIndex ({ entry ("d", "Rock", "Verse", "A"),
                                                           entry ("c", "Metal", "Verse", "B"),
                                                           entry ("b", "Metal", "Chorus", "Z"),
                                                           entry ("a", "Metal", "Verse", "B") }));

    REQUIRE (read.entries.size() == 4);
    CHECK (read.entries[0].id == "b");
    CHECK (read.entries[1].id == "a");
    CHECK (read.entries[2].id == "c");
    CHECK (read.entries[3].id == "d");
}

TEST_CASE ("writeGrooveIndex gives the same text for the same entries", "[library][index]")
{
    const std::vector<LibraryEntry> entries { entry ("a", "Metal", "Verse", "B"), entry ("b", "Rock", "Fill", "C") };
    CHECK (writeGrooveIndex (entries) == writeGrooveIndex ({ entries[1], entries[0] }));
}

TEST_CASE ("readGrooveIndex rejects broken indexes as a whole", "[library][index]")
{
    const auto good = writeGrooveIndex ({ entry ("a", "Metal", "Verse", "B") });

    CHECK (readGrooveIndex ("not json").error.has_value());
    CHECK (readGrooveIndex ("{\"grooves\": []}").error.has_value());
    CHECK (readGrooveIndex (replaced (good, "\"version\": 1", "\"version\": 2")).error.has_value());
    CHECK (readGrooveIndex ("{\"version\": 1}").error.has_value());
    CHECK (readGrooveIndex (writeGrooveIndex ({ entry ("a", "Metal", "Verse", "B"), entry ("a", "Rock", "Verse", "C") })).error.has_value());

    const std::vector<std::pair<std::string, std::string>> breakages {
        { R"("id": "a")", R"("id": "A")" },
        { R"("name": "B")", R"("name": "")" },
        { R"("source": "own")", R"("source": "web")" },
        { R"("file": "midi/x.mid")", R"("file": "../x.mid")" },
        { R"("bpm": 140.0)", R"("bpm": 900)" },
        { R"("bars": 2)", R"("bars": 65)" },
        { R"("bars": 2)", R"("bars": 1.5)" },
        { R"("denominator": 8)", R"("denominator": 3)" },
    };

    for (const auto& [from, to] : breakages)
    {
        INFO (to);
        const auto read = readGrooveIndex (replaced (good, from, to));
        CHECK (read.error.has_value());
        CHECK (read.entries.empty());
    }
}

TEST_CASE ("readGrooveIndex accepts an empty list", "[library][index]")
{
    const auto read = readGrooveIndex (writeGrooveIndex ({}));
    CHECK_FALSE (read.error.has_value());
    CHECK (read.entries.empty());
}
