#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_string.hpp>
#include <dc/engine/library/GrooveLibrary.h>
#include <dc/engine/sequencer/MidiGrooveWriter.h>

#include <map>
#include <memory>
#include <string>
#include <vector>

using namespace dc;
using Catch::Matchers::ContainsSubstring;

namespace
{
    /** A temporary folder that is deleted at the end of the test. */
    class TempFolder
    {
    public:
        TempFolder()
            : folder (juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("dc-library-test-" + juce::Uuid().toString()))
        {
            REQUIRE (folder.createDirectory().wasOk());
        }

        ~TempFolder() { folder.deleteRecursively(); }

        TempFolder (const TempFolder&) = delete;
        TempFolder& operator= (const TempFolder&) = delete;
        TempFolder (TempFolder&&) = delete;
        TempFolder& operator= (TempFolder&&) = delete;

        [[nodiscard]] juce::File file (const juce::String& relativePath) const { return folder.getChildFile (relativePath); }

        juce::File writeBytes (const juce::String& relativePath, const std::vector<std::byte>& bytes) const
        {
            auto target = file (relativePath);
            REQUIRE (target.getParentDirectory().createDirectory().wasOk());
            REQUIRE (target.replaceWithData (bytes.data(), bytes.size()));
            return target;
        }

    private:
        juce::File folder;
    };

    std::vector<std::byte> grooveBytes (int note, double bpm = 100.0, TimeSignature timeSignature = {})
    {
        Groove groove;
        groove.timeSignature = timeSignature;
        groove.lengthInTicks = 2 * ticksPerBar (timeSignature);
        groove.hits = { { .tick = 0, .note = note, .velocity = 100 } };
        return writeMidiGroove (groove, bpm);
    }

    LibraryEntry shippedEntry()
    {
        return LibraryEntry { .id = "blast",
                              .name = "Blast",
                              .style = "Metal",
                              .part = "Chorus",
                              .bpm = 200.0,
                              .timeSignature = {},
                              .bars = 2,
                              .source = "own",
                              .file = "midi/blast.mid",
                              .origin = {} };
    }

    GrooveLibrary makeLibrary (const juce::File& userFolder)
    {
        using Files = std::map<std::string, std::vector<std::byte>>;
        const auto files = std::make_shared<const Files> (Files { { "midi/blast.mid", grooveBytes (36, 200.0) } });

        return GrooveLibrary (writeGrooveIndex ({ shippedEntry() }), [files] (const std::string& file) -> std::optional<std::vector<std::byte>>
                              {
                                  const auto found = files->find (file);
                                  return found == files->end() ? std::nullopt : std::optional { found->second }; },
                              userFolder);
    }
} // namespace

TEST_CASE ("GrooveLibrary lists and reads the shipped grooves", "[library][user]")
{
    const TempFolder temp;
    const auto library = makeLibrary (temp.file ("user"));

    REQUIRE (library.entries().size() == 1);
    CHECK (library.entries()[0] == shippedEntry());
    CHECK (library.problems().empty());

    const auto read = library.read ("blast");
    REQUIRE (read.groove.has_value());
    const auto groove = read.groove.value_or (Groove {});
    CHECK (groove.name == "Blast");
    CHECK (groove.hits.size() == 1);

    CHECK (library.read ("missing").error.has_value());
    CHECK_FALSE (temp.file ("user").exists()); // nothing is written until something is imported
}

TEST_CASE ("GrooveLibrary imports a MIDI file into My grooves", "[library][user]")
{
    const TempFolder temp;
    const auto source = temp.writeBytes ("My Groove!.mid", grooveBytes (38, 87.0, { .numerator = 6, .denominator = 8 }));
    auto library = makeLibrary (temp.file ("user"));

    const auto imported = library.importFile (source, "  Doom ", "Verse");

    REQUIRE (imported.entry.has_value());
    const auto entry = imported.entry.value_or (LibraryEntry {});
    CHECK (entry.id == "user-my-groove");
    CHECK (entry.name == "My Groove!");
    CHECK (entry.style == "Doom");
    CHECK (entry.part == "Verse");
    CHECK (entry.bpm == Catch::Approx (87.0).margin (0.01));
    CHECK (entry.timeSignature == TimeSignature { .numerator = 6, .denominator = 8 });
    CHECK (entry.bars == 2);
    CHECK (entry.source == "user");
    CHECK (entry.file == "user-my-groove.mid");
    CHECK (temp.file ("user/user-my-groove.mid").existsAsFile());

    REQUIRE (library.entries().size() == 2);
    CHECK (library.read ("user-my-groove").groove.has_value());

    // A second import of a file with the same name gets its own id.
    const auto again = library.importFile (source, "Doom", "Chorus");
    REQUIRE (again.entry.has_value());
    CHECK (again.entry.value_or (LibraryEntry {}).id == "user-my-groove-2");
}

TEST_CASE ("GrooveLibrary keeps My grooves across restarts", "[library][user]")
{
    const TempFolder temp;
    const auto source = temp.writeBytes ("Verse.mid", grooveBytes (38));

    {
        auto library = makeLibrary (temp.file ("user"));
        REQUIRE (library.importFile (source, "Rock", "Verse").entry.has_value());
        REQUIRE (! library.rename ("user-verse", "Better verse").has_value());
    }

    const auto reopened = makeLibrary (temp.file ("user"));
    REQUIRE (reopened.entries().size() == 2);
    CHECK (reopened.entries()[1].name == "Better verse");
    CHECK (reopened.read ("user-verse").groove.has_value());
}

TEST_CASE ("GrooveLibrary rejects invalid imports", "[library][user]")
{
    const TempFolder temp;
    const auto good = temp.writeBytes ("good.mid", grooveBytes (36));
    const auto garbage = temp.writeBytes ("bad.mid", std::vector<std::byte> (32, std::byte { 1 }));
    auto library = makeLibrary (temp.file ("user"));

    CHECK_THAT (library.importFile (good, "", "Verse").error.value_or (""), ContainsSubstring ("style"));
    CHECK_THAT (library.importFile (good, std::string (41, 's'), "Verse").error.value_or (""), ContainsSubstring ("style"));
    CHECK_THAT (library.importFile (good, "Rock", "Solo").error.value_or (""), ContainsSubstring ("song part"));
    CHECK_THAT (library.importFile (garbage, "Rock", "Verse").error.value_or (""), ContainsSubstring ("bad.mid: "));
    CHECK_THAT (library.importFile (temp.file ("missing.mid"), "Rock", "Verse").error.value_or (""), ContainsSubstring ("cannot be read"));

    CHECK (library.entries().size() == 1);
    CHECK_FALSE (temp.file ("user/library.json").exists());
}

TEST_CASE ("GrooveLibrary renames and removes only grooves of My grooves", "[library][user]")
{
    const TempFolder temp;
    const auto source = temp.writeBytes ("Fill.mid", grooveBytes (45));
    auto library = makeLibrary (temp.file ("user"));
    REQUIRE (library.importFile (source, "Rock", "Fill").entry.has_value());

    CHECK (library.rename ("blast", "Mine now").has_value());
    CHECK (library.remove ("blast").has_value());
    CHECK (library.rename ("user-fill", "   ").has_value());
    CHECK (library.rename ("user-fill", std::string (101, 'n')).has_value());

    CHECK_FALSE (library.rename ("user-fill", "  Big fill ").has_value());
    CHECK (library.find ("user-fill")->name == "Big fill");

    CHECK_FALSE (library.remove ("user-fill").has_value());
    CHECK (library.find ("user-fill") == nullptr);
    CHECK_FALSE (temp.file ("user/user-fill.mid").exists());
    CHECK (library.entries().size() == 1);
}

TEST_CASE ("GrooveLibrary refuses to import over a damaged index and skips invalid entries", "[library][user]")
{
    const TempFolder temp;
    const auto source = temp.writeBytes ("Verse.mid", grooveBytes (38));

    SECTION ("damaged index")
    {
        REQUIRE (temp.file ("user").createDirectory().wasOk());
        REQUIRE (temp.file ("user/library.json").replaceWithText ("{ broken"));
        auto library = makeLibrary (temp.file ("user"));

        CHECK (library.problems().size() == 1);
        CHECK_THAT (library.importFile (source, "Rock", "Verse").error.value_or (""), ContainsSubstring ("damaged"));
        CHECK (temp.file ("user/library.json").loadFileAsString() == "{ broken");
    }

    SECTION ("entries that point outside the folder or clash with shipped ids")
    {
        auto outside = shippedEntry();
        outside.id = "user-x";
        outside.source = "user";
        outside.file = "midi/user-x.mid";

        auto clash = shippedEntry();
        clash.source = "user";
        clash.file = "blast.mid";

        auto shippedSource = shippedEntry();
        shippedSource.id = "user-y";
        shippedSource.file = "user-y.mid";

        REQUIRE (temp.file ("user").createDirectory().wasOk());
        REQUIRE (temp.file ("user/library.json").replaceWithText (writeGrooveIndex ({ outside, clash, shippedSource })));
        const auto library = makeLibrary (temp.file ("user"));

        CHECK (library.entries().size() == 1);
        CHECK (library.problems().size() == 3);
    }
}

TEST_CASE ("GrooveLibrary::checkImportCategory checks style and part", "[library][user]")
{
    CHECK_FALSE (GrooveLibrary::checkImportCategory ("Metal", "Breakdown").has_value());
    CHECK_FALSE (GrooveLibrary::checkImportCategory (" My style ", "Intro").has_value());
    CHECK (GrooveLibrary::checkImportCategory ("  ", "Verse").has_value());
    CHECK (GrooveLibrary::checkImportCategory ("Metal", "verse").has_value());
}
