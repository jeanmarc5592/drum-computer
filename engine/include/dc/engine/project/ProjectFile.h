#pragma once

#include <dc/engine/MusicalTime.h>
#include <dc/engine/sampler/MixerChannels.h>

#include <juce_core/juce_core.h>

#include <cstddef>
#include <optional>
#include <string>
#include <vector>

namespace dc
{
    /** The format version this app writes; files of a later version are refused. */
    inline constexpr int projectFormatVersion = 1;
    inline constexpr std::size_t maxProjectFileBytes = std::size_t { 64 } * 1024 * 1024;
    inline constexpr const char* projectFileExtension = ".drumproj";

    /** Where a file of the project is (its kit, a pad sample): absolute, and relative to the
        project file (with '/'). */
    struct ProjectKit
    {
        std::string path;
        std::string relativePath;
    };

    /** A sample file the user put on a pad (docs/PLAN_M7.md). */
    struct ProjectPadSample
    {
        int note = 0;
        ProjectKit file;
    };

    struct ProjectTransport
    {
        double bpm = 120.0;
        TimeSignature timeSignature;
        bool loop = true;
        bool metronome = true;
        bool countIn = false;
        float humanizeTiming = 0.0f; // 0–1
        float humanizeVelocity = 0.0f;
    };

    /** A project (docs/PLAN_M6.md, "Projects"). The app owns the kit and the transport; the
        mixer is checked here because the engine plays it. The UI's part (the song, the editor's
        pattern) is kept as JSON: the UI checks it when it loads it, and the engine checks the song
        again when it is sent with setSong. */
    struct Project
    {
        std::optional<ProjectKit> kit;
        std::vector<ProjectPadSample> padSamples; // one per note at most
        ProjectTransport transport;
        MixerSettings mixer;
        juce::var ui; // an object
    };

    struct ProjectReadResult
    {
        std::optional<Project> project;
        std::optional<std::string> error; // set when project is empty
    };

    /** Reads and checks a project file's text. Unknown fields are ignored, missing optional ones
        take their defaults, and invalid values fail with a message that names the field. */
    [[nodiscard]] ProjectReadResult parseProject (const juce::String& json);

    /** The project as JSON text, readable and stable for diffs. */
    [[nodiscard]] juce::String writeProject (const Project& project);

    /** Checks a mixer object: 10 channels in mixerChannelNames order with gainDb, pan, mute and
        solo, plus masterGainDb and limiter. Missing fields take their defaults. */
    [[nodiscard]] std::optional<MixerSettings> parseMixer (const juce::var& value, std::string& error);
    [[nodiscard]] juce::var mixerToVar (const MixerSettings& mixer);

    /** The reference to a kit file (or a pad sample) as a project at projectFile stores it. */
    [[nodiscard]] ProjectKit kitReference (const juce::File& kitFile, const juce::File& projectFile);

    /** The kit file (or pad sample) a reference points to: the relative path wins if that file exists, so a
        project folder with its kit inside can move; otherwise the absolute path. Empty if neither
        exists. */
    [[nodiscard]] std::optional<juce::File> resolveKit (const ProjectKit& kit, const juce::File& projectFile);
} // namespace dc
