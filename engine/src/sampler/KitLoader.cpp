#include <dc/engine/sampler/KitLoader.h>

#include <juce_audio_formats/juce_audio_formats.h>

#include <algorithm>
#include <limits>
#include <map>

namespace dc
{
    namespace
    {
        /** Turns a kit-relative path with '/' separators into a file inside the kit folder. */
        juce::File resolveInKitFolder (const juce::File& folder, const std::string& relativePath)
        {
            auto native = juce::String (relativePath);

            if (juce::File::getSeparatorChar() != '/')
                native = native.replaceCharacter ('/', juce::File::getSeparatorChar());

            return folder.getChildFile (native);
        }

        std::shared_ptr<const SampleData> decode (juce::AudioFormatManager& formats, const juce::File& file)
        {
            if (! file.existsAsFile())
                return nullptr;

            const std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (file));

            if (reader == nullptr || reader->lengthInSamples <= 0 || reader->lengthInSamples > std::numeric_limits<int>::max())
                return nullptr;

            const auto numFrames = static_cast<int> (reader->lengthInSamples);
            const auto numChannels = std::min (static_cast<int> (reader->numChannels), 2);

            auto data = std::make_shared<SampleData>();
            data->sampleRate = reader->sampleRate;
            data->audio.setSize (numChannels, numFrames);

            if (! reader->read (&data->audio, 0, numFrames, 0, true, numChannels > 1))
                return nullptr;

            return data;
        }

        /** The distinct sample files of a kit, in order of first use. */
        struct SampleFiles
        {
            std::vector<std::string> paths;
            std::vector<sfz::SourceLocation> firstUse;
            std::vector<std::size_t> indexOfRegion; // regions[i] uses paths[indexOfRegion[i]]
        };

        SampleFiles collectSampleFiles (const std::vector<sfz::RegionDescription>& regions)
        {
            SampleFiles files;
            std::map<std::string, std::size_t, std::less<>> indexOfPath;
            files.indexOfRegion.reserve (regions.size());

            for (const auto& region : regions)
            {
                const auto [entry, isNew] = indexOfPath.try_emplace (region.sample, files.paths.size());

                if (isNew)
                {
                    files.paths.push_back (region.sample);
                    files.firstUse.push_back (region.location);
                }

                files.indexOfRegion.push_back (entry->second);
            }

            return files;
        }
    } // namespace

    std::string describe (const sfz::Diagnostic& diagnostic)
    {
        const auto& location = diagnostic.location;

        if (location.file.empty())
            return diagnostic.message;

        if (location.line <= 0)
            return location.file + ": " + diagnostic.message;

        return location.file + ":" + std::to_string (location.line) + ": " + diagnostic.message;
    }

    KitLoadResult loadKit (const juce::File& sfzFile, const KitLoadProgress& progress)
    {
        KitLoadResult result;

        if (! sfzFile.existsAsFile())
        {
            result.error = "cannot read the kit file " + sfzFile.getFullPathName().toStdString();
            return result;
        }

        const auto folder = sfzFile.getParentDirectory();
        const sfz::FileReader readIncludedFile = [&folder] (const std::string& path) -> std::optional<std::string>
        {
            const auto file = resolveInKitFolder (folder, path);

            if (! file.existsAsFile())
                return std::nullopt;

            return file.loadFileAsString().toStdString();
        };

        auto description = sfz::readKitDescription (sfzFile.loadFileAsString().toStdString(),
                                                    sfzFile.getFileName().toStdString(),
                                                    readIncludedFile);
        result.warnings = std::move (description.warnings);

        if (description.error.has_value())
        {
            result.error = describe (*description.error);
            return result;
        }

        const auto files = collectSampleFiles (description.regions);
        std::vector<std::shared_ptr<const SampleData>> decoded (files.paths.size());

        juce::AudioFormatManager formats;
        formats.registerBasicFormats();

        for (std::size_t i = 0; i < files.paths.size(); ++i)
        {
            decoded[i] = files.paths[i] == sfz::silentSample ? std::make_shared<const SampleData>()
                                                             : decode (formats, resolveInKitFolder (folder, files.paths[i]));

            if (decoded[i] == nullptr)
                result.warnings.push_back ({ .location = files.firstUse[i],
                                             .message = "cannot read sample \"" + files.paths[i] + "\", its regions are skipped" });

            const auto fraction = static_cast<float> (i + 1) / static_cast<float> (files.paths.size());

            if (progress && ! progress (fraction))
            {
                result.error = "loading the kit was cancelled";
                return result;
            }
        }

        std::vector<sfz::RegionDescription> regions;
        std::vector<std::shared_ptr<const SampleData>> regionSamples;

        for (std::size_t i = 0; i < description.regions.size(); ++i)
        {
            if (auto sample = decoded[files.indexOfRegion[i]]; sample != nullptr)
            {
                regions.push_back (std::move (description.regions[i]));
                regionSamples.push_back (std::move (sample));
            }
        }

        if (regions.empty())
        {
            result.error = "the kit has no playable regions: none of its samples could be read";
            return result;
        }

        result.kit = std::make_unique<Kit> (sfzFile.getFileNameWithoutExtension().toStdString(),
                                            std::move (regions),
                                            std::move (regionSamples),
                                            result.warnings);
        return result;
    }
} // namespace dc
