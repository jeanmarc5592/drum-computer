// GrooveTool: rebuilds grooves/midi and grooves/library.json from the sources in grooves/
// (docs/PLAN_M4.md, "Groove tool").
//
//   GrooveTool <grooves folder> [<groove-v1.0.0-midionly.zip>]
//
// The zip is needed only when grooves/magenta/curation.json lists clips.

#include <dc/engine/library/GrooveIndex.h>
#include <dc/engine/library/ShippedGrooves.h>

#include <juce_core/juce_core.h>
#include <juce_cryptography/juce_cryptography.h>

#include <exception>
#include <iostream>
#include <memory>
#include <set>
#include <span>
#include <string>
#include <vector>

namespace
{
    struct Build
    {
        std::vector<dc::GeneratedGroove> grooves;
        std::vector<std::string> warnings;
        std::vector<std::string> errors;

        void add (dc::GenerateResult result)
        {
            warnings.insert (warnings.end(), result.warnings.begin(), result.warnings.end());

            if (result.groove.has_value())
                grooves.push_back (std::move (*result.groove));
            else
                errors.push_back (result.error.value_or ("unknown error"));
        }
    };

    std::string readText (const juce::File& file)
    {
        return file.loadFileAsString().toStdString();
    }

    void buildOwnGrooves (const juce::File& folder, Build& build)
    {
        auto files = folder.findChildFiles (juce::File::findFiles, false, "*.groove");
        files.sort();

        for (const auto& file : files)
            build.add (dc::generateOwnGroove (file.getFileNameWithoutExtension().toStdString(), readText (file)));
    }

    std::optional<std::string> checkZip (const juce::File& zip, const dc::MagentaCuration& curation)
    {
        if (! zip.existsAsFile())
            return "the dataset zip " + zip.getFullPathName().toStdString() + " does not exist";

        const auto hash = juce::SHA256 (zip).toHexString().toStdString();

        if (hash != curation.sha256)
            return "the dataset zip has SHA-256 " + hash + ", the curation list expects " + curation.sha256;

        return std::nullopt;
    }

    void buildMagentaClips (const juce::File& zipFile, const dc::MagentaCuration& curation, Build& build)
    {
        juce::ZipFile zip (zipFile);

        for (const auto& clip : curation.clips)
        {
            const auto* const entry = zip.getEntry (juce::String (clip.file));

            if (entry == nullptr)
            {
                build.errors.push_back (clip.id + ": " + clip.file + " is not in the dataset");
                continue;
            }

            const std::unique_ptr<juce::InputStream> stream (zip.createStreamForEntry (*entry));
            juce::MemoryBlock data;

            if (stream == nullptr || stream->readIntoMemoryBlock (data) == 0)
            {
                build.errors.push_back (clip.id + ": " + clip.file + " cannot be read");
                continue;
            }

            const std::span bytes (static_cast<const std::byte*> (data.getData()), data.getSize());
            build.add (dc::generateMagentaClip (clip, bytes));
        }
    }

    void checkIds (Build& build)
    {
        std::set<std::string> ids;

        for (const auto& groove : build.grooves)
            if (! ids.insert (groove.entry.id).second)
                build.errors.push_back (groove.entry.id + ": the id is used twice");
    }

    bool writeOutput (const juce::File& groovesFolder, const Build& build)
    {
        const auto midiFolder = groovesFolder.getChildFile (juce::String (std::string (dc::generatedMidiFolder)));

        for (const auto& old : midiFolder.findChildFiles (juce::File::findFiles, false, "*.mid"))
            if (! old.deleteFile())
                return false;

        if (! midiFolder.createDirectory())
            return false;

        std::vector<dc::LibraryEntry> entries;

        for (const auto& groove : build.grooves)
        {
            const auto file = groovesFolder.getChildFile (juce::String (groove.entry.file));

            if (! file.replaceWithData (groove.midi.data(), groove.midi.size()))
                return false;

            entries.push_back (groove.entry);
        }

        return groovesFolder.getChildFile ("library.json").replaceWithText (juce::String (dc::writeGrooveIndex (entries)), false, false, "\n");
    }

    int run (const std::vector<std::string>& arguments)
    {
        if (arguments.empty() || arguments.size() > 2)
        {
            std::cerr << "usage: GrooveTool <grooves folder> [<groove-v1.0.0-midionly.zip>]\n";
            return 2;
        }

        const juce::File groovesFolder (juce::File::getCurrentWorkingDirectory().getChildFile (juce::String (arguments[0])));
        const auto curationResult = dc::readMagentaCuration (readText (groovesFolder.getChildFile ("magenta/curation.json")));

        if (! curationResult.curation.has_value())
        {
            std::cerr << "error: magenta/curation.json: " << curationResult.error.value_or ("") << "\n";
            return 1;
        }

        const auto& curation = *curationResult.curation;
        Build build;
        buildOwnGrooves (groovesFolder.getChildFile ("metal"), build);

        if (! curation.clips.empty())
        {
            if (arguments.size() < 2)
            {
                std::cerr << "error: the curation list has clips, so the dataset zip is needed\n";
                return 2;
            }

            const auto zip = juce::File::getCurrentWorkingDirectory().getChildFile (juce::String (arguments[1]));

            if (const auto problem = checkZip (zip, curation))
            {
                std::cerr << "error: " << *problem << "\n";
                return 1;
            }

            buildMagentaClips (zip, curation, build);
        }

        checkIds (build);

        for (const auto& warning : build.warnings)
            std::cout << "warning: " << warning << "\n";

        for (const auto& error : build.errors)
            std::cerr << "error: " << error << "\n";

        if (! build.errors.empty())
            return 1;

        if (! writeOutput (groovesFolder, build))
        {
            std::cerr << "error: cannot write to " << groovesFolder.getFullPathName() << "\n";
            return 1;
        }

        std::cout << "wrote " << build.grooves.size() << " grooves and library.json\n";
        return 0;
    }
} // namespace

int main (int argc, char* argv[])
{
    try
    {
        const std::span args (argv, static_cast<std::size_t> (argc));
        return run ({ args.begin() + 1, args.end() });
    }
    catch (const std::exception& error)
    {
        std::cerr << "error: " << error.what() << "\n";
        return 1;
    }
}
