#include <dc/engine/library/GrooveLibrary.h>

#include <algorithm>
#include <span>
#include <utility>

namespace dc
{
    namespace
    {
        constexpr std::size_t maxSlugLength = 40;

        std::string_view trimmed (std::string_view text)
        {
            const auto isSpace = [] (char c)
            { return c == ' ' || c == '\t' || c == '\r' || c == '\n'; };

            while (! text.empty() && isSpace (text.front()))
                text.remove_prefix (1);

            while (! text.empty() && isSpace (text.back()))
                text.remove_suffix (1);

            return text;
        }

        /** Lowercase letters and digits of the name, other runs of characters as one dash. */
        std::string slugOf (std::string_view name)
        {
            std::string slug;

            for (const char c : name)
            {
                const auto lower = static_cast<char> (c >= 'A' && c <= 'Z' ? c - 'A' + 'a' : c);

                if ((lower >= 'a' && lower <= 'z') || (lower >= '0' && lower <= '9'))
                    slug.push_back (lower);
                else if (! slug.empty() && slug.back() != '-')
                    slug.push_back ('-');

                if (slug.size() >= maxSlugLength)
                    break;
            }

            while (! slug.empty() && slug.back() == '-')
                slug.pop_back();

            return slug.empty() ? std::string ("groove") : slug;
        }

        std::optional<std::vector<std::byte>> readFileBytes (const juce::File& file)
        {
            if (! file.existsAsFile() || file.getSize() > static_cast<juce::int64> (maxMidiFileBytes))
                return std::nullopt;

            juce::MemoryBlock data;

            if (! file.loadFileAsData (data))
                return std::nullopt;

            const auto* const begin = static_cast<const std::byte*> (data.getData());
            return std::vector<std::byte> (begin, begin + data.getSize());
        }

        /** A user entry must point at a file directly in the user folder. */
        bool isValidUserEntry (const LibraryEntry& entry)
        {
            return entry.source == "user" && entry.file == entry.id + ".mid";
        }
    } // namespace

    GrooveLibrary::GrooveLibrary (std::string_view shippedIndexJson, ShippedFileReader readShippedFile, juce::File folder)
        : readShipped (std::move (readShippedFile)),
          userFolder (std::move (folder))
    {
        auto shippedIndex = readGrooveIndex (shippedIndexJson);

        if (shippedIndex.error.has_value())
            loadProblems.push_back ("shipped grooves: " + *shippedIndex.error);
        else
            shipped = std::move (shippedIndex.entries);

        const auto indexFile = userIndexFile();

        if (! indexFile.existsAsFile())
            return;

        auto userIndex = readGrooveIndex (indexFile.loadFileAsString().toStdString());

        if (userIndex.error.has_value())
        {
            // Keep the file as it is: importing would overwrite what is left of it.
            userIndexDamaged = true;
            loadProblems.push_back ("My grooves: " + *userIndex.error);
            return;
        }

        for (auto& entry : userIndex.entries)
        {
            if (! isValidUserEntry (entry) || find (entry.id) != nullptr)
                loadProblems.push_back ("My grooves: skipped the invalid entry \"" + entry.id + "\"");
            else
                user.push_back (std::move (entry));
        }
    }

    std::vector<LibraryEntry> GrooveLibrary::entries() const
    {
        auto all = shipped;
        all.insert (all.end(), user.begin(), user.end());
        return all;
    }

    const LibraryEntry* GrooveLibrary::find (std::string_view id) const
    {
        for (const auto* list : { &shipped, &user })
            for (const auto& entry : *list)
                if (entry.id == id)
                    return &entry;

        return nullptr;
    }

    LibraryEntry* GrooveLibrary::findUser (std::string_view id)
    {
        const auto found = std::ranges::find (user, id, &LibraryEntry::id);
        return found == user.end() ? nullptr : &*found;
    }

    GrooveReadResult GrooveLibrary::read (std::string_view id) const
    {
        GrooveReadResult result;
        const auto* const entry = find (id);

        if (entry == nullptr)
        {
            result.error = "there is no groove \"" + std::string (id) + "\" in the library";
            return result;
        }

        const auto bytes = entry->source == "user" ? readFileBytes (userFolder.getChildFile (juce::String (entry->file)))
                                                   : (readShipped ? readShipped (entry->file) : std::nullopt);

        if (! bytes.has_value())
        {
            result.error = "the file of \"" + entry->name + "\" cannot be read";
            return result;
        }

        return readMidiGroove (*bytes, entry->name);
    }

    std::optional<std::string> GrooveLibrary::checkImportCategory (std::string_view style, std::string_view part)
    {
        const auto cleanStyle = trimmed (style);

        if (cleanStyle.empty() || cleanStyle.size() > maxStyleLength)
            return "the style must have 1 to 40 characters";

        if (std::ranges::find (songParts, part) == songParts.end())
            return "unknown song part \"" + std::string (part) + "\"";

        return std::nullopt;
    }

    ImportResult GrooveLibrary::importFile (const juce::File& midiFile, std::string_view style, std::string_view part)
    {
        ImportResult result;
        const auto fileName = midiFile.getFileName().toStdString();
        const auto fail = [&result, &fileName] (const std::string& message)
        {
            result.error = fileName + ": " + message;
            return result;
        };

        if (auto problem = checkImportCategory (style, part))
            return fail (*problem);

        const auto cleanStyle = trimmed (style);

        if (userIndexDamaged)
            return fail ("the index of My grooves is damaged, so nothing can be added");

        const auto bytes = readFileBytes (midiFile);

        if (! bytes.has_value())
            return fail ("the file cannot be read or is larger than 1 MB");

        auto name = midiFile.getFileNameWithoutExtension().toStdString().substr (0, maxLibraryNameLength);
        auto read = readMidiGroove (*bytes, name);
        result.warnings = std::move (read.warnings);

        if (! read.groove.has_value())
            return fail (read.error.value_or ("the file is not a groove"));

        const auto id = uniqueUserId (name);
        const auto target = userFolder.getChildFile (juce::String (id + ".mid"));

        if (userFolder.createDirectory().failed() || ! target.replaceWithData (bytes->data(), bytes->size()))
            return fail ("the file cannot be copied to " + userFolder.getFullPathName().toStdString());

        const auto& groove = *read.groove;
        LibraryEntry entry { .id = id,
                             .name = name.empty() ? std::string ("Untitled") : name,
                             .style = std::string (cleanStyle),
                             .part = std::string (part),
                             .bpm = groove.bpm,
                             .timeSignature = groove.timeSignature,
                             .bars = groove.lengthInTicks / ticksPerBar (groove.timeSignature),
                             .source = "user",
                             .file = id + ".mid",
                             .origin = {} };
        user.push_back (entry);

        if (const auto error = saveUserIndex())
        {
            user.pop_back();
            static_cast<void> (target.deleteFile());
            return fail (*error);
        }

        result.entry = std::move (entry);
        return result;
    }

    std::optional<std::string> GrooveLibrary::rename (std::string_view id, std::string_view name)
    {
        auto* const entry = findUser (id);

        if (entry == nullptr)
            return "only grooves in My grooves can be renamed";

        const auto cleanName = trimmed (name);

        if (cleanName.empty() || cleanName.size() > maxLibraryNameLength)
            return "the name must have 1 to 100 characters";

        auto previous = std::exchange (entry->name, std::string (cleanName));

        if (auto error = saveUserIndex())
        {
            entry->name = std::move (previous);
            return error;
        }

        return std::nullopt;
    }

    std::optional<std::string> GrooveLibrary::remove (std::string_view id)
    {
        const auto found = std::ranges::find (user, id, &LibraryEntry::id);

        if (found == user.end())
            return "only grooves in My grooves can be removed";

        auto removed = std::move (*found);
        user.erase (found);

        if (auto error = saveUserIndex())
        {
            user.push_back (removed);
            return error;
        }

        static_cast<void> (userFolder.getChildFile (juce::String (removed.file)).deleteFile());
        return std::nullopt;
    }

    juce::File GrooveLibrary::userIndexFile() const
    {
        return userFolder.getChildFile ("library.json");
    }

    std::optional<std::string> GrooveLibrary::saveUserIndex() const
    {
        // replaceWithText writes a temporary file first, so a failed write keeps the old index.
        if (userFolder.createDirectory().failed() || ! userIndexFile().replaceWithText (juce::String (writeGrooveIndex (user)), false, false, "\n"))
            return "the index of My grooves cannot be written";

        return std::nullopt;
    }

    std::string GrooveLibrary::uniqueUserId (std::string_view name) const
    {
        const auto base = "user-" + slugOf (name);
        auto id = base;

        for (int n = 2; find (id) != nullptr; ++n)
            id = base + "-" + std::to_string (n);

        return id;
    }
} // namespace dc
