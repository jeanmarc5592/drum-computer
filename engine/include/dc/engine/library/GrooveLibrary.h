#pragma once

#include <dc/engine/library/GrooveIndex.h>
#include <dc/engine/sequencer/MidiGrooveReader.h>

#include <juce_core/juce_core.h>

#include <array>
#include <cstddef>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace dc
{
    /** The song parts a groove can be filed under (docs/PLAN_M4.md). */
    inline constexpr std::array<std::string_view, 7> songParts { "Intro", "Verse", "Chorus", "Bridge", "Breakdown", "Fill", "Ending" };

    inline constexpr std::size_t maxStyleLength = 40;
    inline constexpr std::size_t maxLibraryNameLength = 100;

    struct ImportResult
    {
        std::optional<LibraryEntry> entry;
        std::vector<std::string> warnings;
        std::optional<std::string> error; // set when entry is empty
    };

    /** The groove library: the shipped grooves (an index and a way to read their files, for example
        from the app's binary data) and "My grooves", a folder with imported MIDI files and an index
        of its own (docs/PLAN_M4.md, "Library"). Not thread-safe; the app uses it on the message
        thread. */
    class GrooveLibrary
    {
    public:
        using ShippedFileReader = std::function<std::optional<std::vector<std::byte>> (const std::string& file)>;

        GrooveLibrary (std::string_view shippedIndexJson, ShippedFileReader readShippedFile, juce::File userFolder);

        /** The shipped grooves, then My grooves. */
        [[nodiscard]] std::vector<LibraryEntry> entries() const;

        [[nodiscard]] const LibraryEntry* find (std::string_view id) const;

        /** Problems found while loading the indexes, for the log and the UI. */
        [[nodiscard]] const std::vector<std::string>& problems() const noexcept { return loadProblems; }

        /** Reads a groove by id. Its name is the name in the library. */
        [[nodiscard]] GrooveReadResult read (std::string_view id) const;

        /** Checks the style and part of an import: an error message, or nothing if both are fine. */
        [[nodiscard]] static std::optional<std::string> checkImportCategory (std::string_view style, std::string_view part);

        /** Checks a MIDI file with the groove reader, copies it into the user folder and adds it to
            My grooves. The name is the file name; style must be 1–40 characters and part one of
            songParts. */
        [[nodiscard]] ImportResult importFile (const juce::File& midiFile, std::string_view style, std::string_view part);

        /** Renames a groove of My grooves; returns an error message on failure. */
        [[nodiscard]] std::optional<std::string> rename (std::string_view id, std::string_view name);

        /** Removes a groove from My grooves and deletes its file; returns an error message on failure. */
        [[nodiscard]] std::optional<std::string> remove (std::string_view id);

    private:
        std::vector<LibraryEntry> shipped;
        std::vector<LibraryEntry> user;
        ShippedFileReader readShipped;
        juce::File userFolder;
        std::vector<std::string> loadProblems;
        bool userIndexDamaged = false;

        [[nodiscard]] juce::File userIndexFile() const;
        [[nodiscard]] std::optional<std::string> saveUserIndex() const;
        [[nodiscard]] std::string uniqueUserId (std::string_view name) const;
        [[nodiscard]] LibraryEntry* findUser (std::string_view id);
    };
} // namespace dc
