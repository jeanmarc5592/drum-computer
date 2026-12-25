#include <dc/engine/project/ProjectFile.h>
#include <dc/engine/sequencer/Groove.h>

#include <algorithm>
#include <cmath>

namespace dc
{
    namespace
    {
        constexpr const char* formatName = "drum-computer-project";

        bool isNumber (const juce::var& value) noexcept
        {
            return (value.isDouble() || value.isInt() || value.isInt64()) && std::isfinite (static_cast<double> (value));
        }

        /** Reads an optional number in [minimum, maximum] into `target`; false and an error if it
            is there but invalid. */
        template <typename Number>
        bool readNumber (const juce::var& object, const char* key, Number& target, double minimum, double maximum, const std::string& field, std::string& error)
        {
            const auto& value = object[key];

            if (value.isVoid())
                return true;

            if (! isNumber (value) || static_cast<double> (value) < minimum || static_cast<double> (value) > maximum)
            {
                error = field + " must be a number from " + juce::String (minimum).toStdString() + " to " + juce::String (maximum).toStdString();
                return false;
            }

            target = static_cast<Number> (static_cast<double> (value));
            return true;
        }

        bool readBool (const juce::var& object, const char* key, bool& target, const std::string& field, std::string& error)
        {
            const auto& value = object[key];

            if (value.isVoid())
                return true;

            if (! value.isBool())
            {
                error = field + " must be true or false";
                return false;
            }

            target = static_cast<bool> (value);
            return true;
        }

        bool isObjectOrVoid (const juce::var& value) noexcept
        {
            return value.isVoid() || value.getDynamicObject() != nullptr;
        }

        std::optional<ProjectTransport> parseTransport (const juce::var& value, std::string& error)
        {
            ProjectTransport transport;

            if (! isObjectOrVoid (value))
            {
                error = "transport must be an object";
                return std::nullopt;
            }

            if (! readNumber (value, "bpm", transport.bpm, minBpm, maxBpm, "transport.bpm", error)
                || ! readBool (value, "loop", transport.loop, "transport.loop", error)
                || ! readBool (value, "metronome", transport.metronome, "transport.metronome", error)
                || ! readBool (value, "countIn", transport.countIn, "transport.countIn", error)
                || ! readNumber (value, "humanizeTiming", transport.humanizeTiming, 0.0, 1.0, "transport.humanizeTiming", error)
                || ! readNumber (value, "humanizeVelocity", transport.humanizeVelocity, 0.0, 1.0, "transport.humanizeVelocity", error))
                return std::nullopt;

            if (const auto& meter = value["timeSignature"]; ! meter.isVoid())
            {
                TimeSignature timeSignature { .numerator = 0, .denominator = 0 };

                if (meter.getDynamicObject() == nullptr
                    || ! readNumber (meter, "numerator", timeSignature.numerator, 1.0, 32.0, "transport.timeSignature", error)
                    || ! readNumber (meter, "denominator", timeSignature.denominator, 1.0, 32.0, "transport.timeSignature", error)
                    || ! isSupportedTimeSignature (timeSignature))
                {
                    error = "transport.timeSignature is not a supported time signature";
                    return std::nullopt;
                }

                transport.timeSignature = timeSignature;
            }

            return transport;
        }

        std::optional<ProjectKit> parseKit (const juce::var& value, std::string& error)
        {
            if (value.getDynamicObject() == nullptr || ! value["path"].isString()
                || ! (value["relativePath"].isVoid() || value["relativePath"].isString()))
            {
                error = "kit must be null or an object with a path";
                return std::nullopt;
            }

            return ProjectKit { .path = value["path"].toString().toStdString(), .relativePath = value["relativePath"].toString().toStdString() };
        }

        std::optional<std::vector<ProjectPadSample>> parsePadSamples (const juce::var& value, std::string& error)
        {
            std::vector<ProjectPadSample> padSamples;

            if (value.isVoid() || value.isUndefined())
                return padSamples;

            const auto* const entries = value.getArray();

            if (entries == nullptr)
            {
                error = "padSamples must be a list";
                return std::nullopt;
            }

            for (int i = 0; i < entries->size(); ++i)
            {
                const auto& entry = entries->getReference (i);
                const auto name = "padSamples[" + std::to_string (i) + "]";
                const auto& note = entry["note"];

                if (entry.getDynamicObject() == nullptr || ! (note.isInt() || note.isInt64()) || static_cast<int> (note) < 0 || static_cast<int> (note) > 127)
                {
                    error = name + ".note must be a MIDI note from 0 to 127";
                    return std::nullopt;
                }

                if (std::ranges::any_of (padSamples, [&note] (const ProjectPadSample& known)
                                         { return known.note == static_cast<int> (note); }))
                {
                    error = name + ".note is on another pad sample already";
                    return std::nullopt;
                }

                if (! entry["path"].isString() || ! (entry["relativePath"].isVoid() || entry["relativePath"].isString()))
                {
                    error = name + ".path must be text";
                    return std::nullopt;
                }

                padSamples.push_back ({ .note = static_cast<int> (note),
                                        .file = { .path = entry["path"].toString().toStdString(), .relativePath = entry["relativePath"].toString().toStdString() } });
            }

            return padSamples;
        }

        juce::var objectWith (std::initializer_list<std::pair<const char*, juce::var>> properties)
        {
            auto* const object = new juce::DynamicObject(); // owned by the var
            juce::var result (object);

            for (const auto& [key, value] : properties)
                object->setProperty (key, value);

            return result;
        }
    } // namespace

    std::optional<MixerSettings> parseMixer (const juce::var& value, std::string& error)
    {
        MixerSettings mixer;

        if (value.isVoid())
            return mixer;

        if (value.getDynamicObject() == nullptr)
        {
            error = "mixer must be an object";
            return std::nullopt;
        }

        if (const auto& channels = value["channels"]; ! channels.isVoid())
        {
            const auto* const list = channels.getArray();

            if (list == nullptr || std::cmp_not_equal (list->size(), mixerChannelCount))
            {
                error = "mixer.channels must be a list of " + std::to_string (mixerChannelCount) + " channels";
                return std::nullopt;
            }

            for (std::size_t i = 0; i < mixerChannelCount; ++i)
            {
                const auto& channel = list->getReference (static_cast<int> (i));
                auto& target = mixer.channels[i];
                const auto field = "mixer.channels[" + std::to_string (i) + "]";

                if (channel.getDynamicObject() == nullptr)
                {
                    error = field + " must be an object";
                    return std::nullopt;
                }

                if (! readNumber (channel, "gainDb", target.gainDecibels, minFaderDecibels, maxFaderDecibels, field + ".gainDb", error)
                    || ! readNumber (channel, "pan", target.pan, -100.0, 100.0, field + ".pan", error)
                    || ! readBool (channel, "mute", target.mute, field + ".mute", error)
                    || ! readBool (channel, "solo", target.solo, field + ".solo", error))
                    return std::nullopt;
            }
        }

        if (! readNumber (value, "masterGainDb", mixer.masterGainDecibels, minFaderDecibels, maxFaderDecibels, "mixer.masterGainDb", error)
            || ! readBool (value, "limiter", mixer.limiter, "mixer.limiter", error))
            return std::nullopt;

        return mixer;
    }

    juce::var mixerToVar (const MixerSettings& mixer)
    {
        juce::Array<juce::var> channels;

        for (const auto& channel : mixer.channels)
            channels.add (objectWith ({ { "gainDb", channel.gainDecibels }, { "pan", channel.pan }, { "mute", channel.mute }, { "solo", channel.solo } }));

        return objectWith ({ { "channels", channels }, { "masterGainDb", mixer.masterGainDecibels }, { "limiter", mixer.limiter } });
    }

    ProjectReadResult parseProject (const juce::String& json)
    {
        const auto fail = [] (std::string message)
        { return ProjectReadResult { .project = std::nullopt, .error = std::move (message) }; };

        if (static_cast<std::size_t> (json.getNumBytesAsUTF8()) > maxProjectFileBytes)
            return fail ("the file is larger than a project can be");

        juce::var root;

        if (const auto parsed = juce::JSON::parse (json, root); parsed.failed() || root.getDynamicObject() == nullptr || root["format"] != juce::var (formatName))
            return fail ("this is not a Drum Computer project");

        const auto& version = root["version"];

        if (! version.isInt() && ! version.isInt64())
            return fail ("version must be a whole number");

        if (static_cast<int> (version) > projectFormatVersion)
            return fail ("this project was saved by a newer version of Drum Computer");

        if (static_cast<int> (version) < 1)
            return fail ("version must be a whole number from 1");

        Project project;
        std::string error;

        if (const auto& kit = root["kit"]; ! kit.isVoid() && ! kit.isUndefined() && kit != juce::var())
        {
            auto reference = parseKit (kit, error);

            if (! reference.has_value())
                return fail (error);

            project.kit = std::move (reference);
        }

        auto padSamples = parsePadSamples (root["padSamples"], error);

        if (! padSamples.has_value())
            return fail (error);

        project.padSamples = std::move (*padSamples);

        auto transport = parseTransport (root["transport"], error);
        auto mixer = parseMixer (root["mixer"], error);

        if (! transport.has_value() || ! mixer.has_value())
            return fail (error);

        project.transport = *transport;
        project.mixer = *mixer;

        if (const auto& ui = root["ui"]; ! ui.isVoid())
        {
            if (ui.getDynamicObject() == nullptr)
                return fail ("ui must be an object");

            project.ui = ui;
        }
        else
        {
            project.ui = juce::var (new juce::DynamicObject());
        }

        return { .project = std::move (project), .error = std::nullopt };
    }

    juce::String writeProject (const Project& project)
    {
        const auto& transport = project.transport;
        const auto timeSignature = objectWith ({ { "numerator", transport.timeSignature.numerator }, { "denominator", transport.timeSignature.denominator } });
        const auto kit = project.kit.has_value() ? objectWith ({ { "path", juce::String (project.kit->path) }, { "relativePath", juce::String (project.kit->relativePath) } })
                                                 : juce::var();

        juce::Array<juce::var> padSamples;

        for (const auto& padSample : project.padSamples)
            padSamples.add (objectWith ({ { "note", padSample.note },
                                          { "path", juce::String (padSample.file.path) },
                                          { "relativePath", juce::String (padSample.file.relativePath) } }));

        const auto root = objectWith ({
            { "format", formatName },
            { "version", projectFormatVersion },
            { "kit", kit },
            { "padSamples", padSamples },
            { "transport",
              objectWith ({ { "bpm", transport.bpm },
                            { "timeSignature", timeSignature },
                            { "loop", transport.loop },
                            { "metronome", transport.metronome },
                            { "countIn", transport.countIn },
                            { "humanizeTiming", transport.humanizeTiming },
                            { "humanizeVelocity", transport.humanizeVelocity } }) },
            { "mixer", mixerToVar (project.mixer) },
            { "ui", project.ui.getDynamicObject() != nullptr ? project.ui : juce::var (new juce::DynamicObject()) },
        });

        return juce::JSON::toString (root, juce::JSON::FormatOptions {}.withSpacing (juce::JSON::Spacing::multiLine));
    }

    ProjectKit kitReference (const juce::File& kitFile, const juce::File& projectFile)
    {
        return { .path = kitFile.getFullPathName().toStdString(),
                 .relativePath = kitFile.getRelativePathFrom (projectFile.getParentDirectory()).replaceCharacter ('\\', '/').toStdString() };
    }

    std::optional<juce::File> resolveKit (const ProjectKit& kit, const juce::File& projectFile)
    {
        if (! kit.relativePath.empty() && ! juce::File::isAbsolutePath (kit.relativePath))
            if (auto relative = projectFile.getParentDirectory().getChildFile (juce::String (kit.relativePath)); relative.existsAsFile())
                return relative;

        if (juce::File::isAbsolutePath (kit.path))
            if (juce::File absolute (kit.path); absolute.existsAsFile())
                return absolute;

        return std::nullopt;
    }
} // namespace dc
