// Checks the committed groove library in grooves/ against its sources, so the generated files
// cannot drift from the .groove files and the curation list (docs/PLAN_M4.md, "Groove tool").
// After changing a source, run: GrooveTool grooves [<groove-v1.0.0-midionly.zip>]

#include <catch2/catch_test_macros.hpp>
#include <dc/engine/GmDrumMap.h>
#include <dc/engine/library/GrooveIndex.h>
#include <dc/engine/library/ShippedGrooves.h>
#include <dc/engine/sequencer/MidiGrooveReader.h>

#include <juce_core/juce_core.h>

#include <algorithm>
#include <map>
#include <set>
#include <span>
#include <string>
#include <vector>

using namespace dc;

namespace
{
    juce::File groovesFolder()
    {
        return { juce::String (DC_GROOVES_DIR) };
    }

    std::vector<std::byte> bytesOf (const juce::File& file)
    {
        juce::MemoryBlock data;
        REQUIRE (file.loadFileAsData (data));
        const auto* const begin = static_cast<const std::byte*> (data.getData());
        return { begin, begin + data.getSize() };
    }

    std::map<std::string, LibraryEntry> committedIndex()
    {
        const auto read = readGrooveIndex (groovesFolder().getChildFile ("library.json").loadFileAsString().toStdString());
        INFO (read.error.value_or (""));
        REQUIRE (! read.error.has_value());

        std::map<std::string, LibraryEntry> entries;

        for (const auto& entry : read.entries)
            entries.emplace (entry.id, entry);

        return entries;
    }

    juce::Array<juce::File> ownGrooveFiles()
    {
        auto files = groovesFolder().getChildFile ("metal").findChildFiles (juce::File::findFiles, false, "*.groove");
        files.sort();
        return files;
    }

    MagentaCuration curation()
    {
        const auto read = readMagentaCuration (groovesFolder().getChildFile ("magenta/curation.json").loadFileAsString().toStdString());
        INFO (read.error.value_or (""));
        REQUIRE (read.curation.has_value());
        return read.curation.value_or (MagentaCuration {});
    }
} // namespace

TEST_CASE ("the committed own grooves match their .groove sources", "[library][shipped]")
{
    const auto index = committedIndex();

    for (const auto& file : ownGrooveFiles())
    {
        const auto id = file.getFileNameWithoutExtension().toStdString();
        INFO (id);

        const auto generated = generateOwnGroove (id, file.loadFileAsString().toStdString());
        INFO (generated.error.value_or (""));
        REQUIRE (generated.groove.has_value());
        const auto& groove = generated.groove.value_or (GeneratedGroove {});

        const auto entry = index.find (id);
        REQUIRE (entry != index.end());
        CHECK (entry->second == groove.entry);
        CHECK (bytesOf (groovesFolder().getChildFile (juce::String (groove.entry.file))) == groove.midi);
    }
}

TEST_CASE ("the committed Magenta clips match the curation list", "[library][shipped]")
{
    const auto index = committedIndex();

    for (const auto& clip : curation().clips)
    {
        INFO (clip.id);
        const auto entry = index.find (clip.id);
        REQUIRE (entry != index.end());

        const auto& e = entry->second;
        CHECK (e.name == clip.range.name);
        CHECK (e.style == clip.style);
        CHECK (e.part == clip.part);
        CHECK (e.bars == clip.range.bars);
        CHECK (e.source == "magenta");
        CHECK (e.origin == clip.file);
        CHECK (e.file == std::string (generatedMidiFolder) + "/" + clip.id + ".mid");

        const auto read = readMidiGroove (bytesOf (groovesFolder().getChildFile (juce::String (e.file))), e.name);
        REQUIRE (read.groove.has_value());
        const auto groove = read.groove.value_or (Groove {});
        CHECK (groove.bpm == e.bpm);
        CHECK (groove.timeSignature == e.timeSignature);
        CHECK (groove.lengthInTicks == e.bars * ticksPerBar (e.timeSignature));
    }
}

TEST_CASE ("the committed index lists exactly the generated grooves", "[library][shipped]")
{
    const auto index = committedIndex();
    std::set<std::string> expectedIds;

    for (const auto& file : ownGrooveFiles())
        expectedIds.insert (file.getFileNameWithoutExtension().toStdString());

    for (const auto& clip : curation().clips)
        expectedIds.insert (clip.id);

    std::set<std::string> indexIds;

    for (const auto& [id, entry] : index)
        indexIds.insert (id);

    CHECK (indexIds == expectedIds);

    std::set<std::string> files;

    for (const auto& file : groovesFolder().getChildFile (juce::String (std::string (generatedMidiFolder))).findChildFiles (juce::File::findFiles, false, "*.mid"))
        files.insert (std::string (generatedMidiFolder) + "/" + file.getFileName().toStdString());

    std::set<std::string> indexFiles;

    for (const auto& [id, entry] : index)
        indexFiles.insert (entry.file);

    CHECK (files == indexFiles);
}

TEST_CASE ("every shipped groove uses only the twelve pads", "[library][shipped]")
{
    std::set<int> pads;

    for (const auto& pad : gmPads)
        pads.insert (pad.note);

    for (const auto& [id, entry] : committedIndex())
    {
        INFO (id);
        const auto read = readMidiGroove (bytesOf (groovesFolder().getChildFile (juce::String (entry.file))), entry.name);
        REQUIRE (read.groove.has_value());
        CHECK (read.warnings.empty());

        for (const auto& hit : read.groove.value_or (Groove {}).hits)
            CHECK (pads.contains (hit.note));
    }
}
