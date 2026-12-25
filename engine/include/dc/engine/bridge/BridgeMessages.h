#pragma once

// C++ mirror of the bridge message types in ui/src/bridge/messages.ts. Keep both in sync.

#include <dc/engine/DrumEngine.h>
#include <dc/engine/export/WavFileWriter.h>
#include <dc/engine/library/GrooveIndex.h>
#include <dc/engine/project/ProjectFile.h>
#include <dc/engine/sampler/Kit.h>
#include <dc/engine/sequencer/Groove.h>
#include <dc/engine/sequencer/Sequencer.h>
#include <dc/engine/song/Arrangement.h>

#include <juce_core/juce_core.h>

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace dc::bridge
{
    /** Native function names (JS → C++). */
    namespace nativeFunctions
    {
        inline constexpr const char* chooseKit = "chooseKit";
        inline constexpr const char* triggerPad = "triggerPad";
        inline constexpr const char* openAudioSettings = "openAudioSettings";
        inline constexpr const char* chooseGroove = "chooseGroove";
        inline constexpr const char* updateTransport = "updateTransport";
        inline constexpr const char* setPattern = "setPattern";
        inline constexpr const char* saveGroove = "saveGroove";
        inline constexpr const char* previewGroove = "previewGroove";
        inline constexpr const char* stopPreview = "stopPreview";
        inline constexpr const char* useGroove = "useGroove";
        inline constexpr const char* importGrooves = "importGrooves";
        inline constexpr const char* renameGroove = "renameGroove";
        inline constexpr const char* removeGroove = "removeGroove";
        inline constexpr const char* setSong = "setSong";
        inline constexpr const char* setPlaySource = "setPlaySource";
        inline constexpr const char* setSongPosition = "setSongPosition";
        inline constexpr const char* readLibraryGroove = "readLibraryGroove";
        inline constexpr const char* setMixer = "setMixer";
        inline constexpr const char* exportAudio = "exportAudio";
        inline constexpr const char* cancelExport = "cancelExport";
        inline constexpr const char* exportMidi = "exportMidi";
        inline constexpr const char* provideProjectState = "provideProjectState";
        inline constexpr const char* setProjectDirty = "setProjectDirty";
        inline constexpr const char* projectCommand = "projectCommand";
        inline constexpr const char* choosePadSample = "choosePadSample";
        inline constexpr const char* clearPadSample = "clearPadSample";
    } // namespace nativeFunctions

    /** Event names (C++ → JS). */
    namespace events
    {
        inline constexpr const char* kitState = "kitState";
        inline constexpr const char* grooveState = "grooveState";
        inline constexpr const char* transportState = "transportState";
        inline constexpr const char* playhead = "playhead";
        inline constexpr const char* grooveLibrary = "grooveLibrary";
        inline constexpr const char* libraryPreview = "libraryPreview";
        inline constexpr const char* meters = "meters";
        inline constexpr const char* exportProgress = "exportProgress";
        inline constexpr const char* exportDone = "exportDone";
        inline constexpr const char* projectStateRequest = "projectStateRequest";
        inline constexpr const char* projectLoaded = "projectLoaded";
        inline constexpr const char* projectSaved = "projectSaved";
        inline constexpr const char* projectInfo = "projectInfo";
    } // namespace events

    struct PadHit
    {
        int note = 0;
        int velocity = 0;
    };

    /** Validates the arguments of triggerPad: exactly two whole numbers, note 0–127, velocity 1–127. */
    [[nodiscard]] std::optional<PadHit> parseTriggerPadArgs (const juce::Array<juce::var>& args);

    enum class KitStatus : std::uint8_t
    {
        idle, // no kit loaded yet
        loading, // a kit is being loaded; the previous kit (if any) still plays
        ready, // the kit loaded and plays
        error // the last load failed; the previous kit (if any) still plays
    };

    enum class PadSampleStatus : std::uint8_t
    {
        loading, // the file is being read; the pad plays what it played before
        ready, // the sample plays on its pad
        missing, // a project names the file, but it is not there
        error // the file could not be used: see error
    };

    /** A sample file on a pad (docs/PLAN_M7.md). */
    struct PadSampleState
    {
        int note = 0;
        std::string name; // the file name without its extension
        PadSampleStatus status = PadSampleStatus::loading;
        std::string path;
        std::string error;
    };

    struct KitState
    {
        KitStatus status = KitStatus::idle;
        std::string kitName; // the kit loaded, being loaded or that failed to load
        float progress = 0.0f; // 0–1 while loading
        std::vector<int> availableNotes; // notes the playing kit has regions for, ascending
        std::vector<std::string> warnings;
        std::string error;
        std::vector<PadSampleState> padSamples; // ascending by note
    };

    inline constexpr std::size_t maxWarningsSent = 50;

    /** The event payload: every field is always present. At most maxWarningsSent warnings are sent;
        a last entry says how many were left out. */
    [[nodiscard]] juce::var toVar (const KitState& state);

    /** Validates the argument of choosePadSample and clearPadSample: one whole number, a note 0–127. */
    [[nodiscard]] std::optional<int> parsePadNoteArgs (const juce::Array<juce::var>& args);

    /** The notes (0–127) that at least one region of the kit covers, ascending. */
    [[nodiscard]] std::vector<int> availableNotes (const Kit& kit);

    //==============================================================================
    // Groove and transport (M2)

    /** The argument of updateTransport: every field is optional and changes only that setting. */
    struct TransportUpdate
    {
        std::optional<bool> playing; // true starts from the beginning, false stops
        std::optional<double> bpm;
        std::optional<TimeSignature> timeSignature;
        std::optional<bool> loop;
        std::optional<bool> metronome;
        std::optional<bool> countIn;
        std::optional<float> grooveVolume;
        std::optional<float> metronomeVolume;
        std::optional<float> humanizeTiming;
        std::optional<float> humanizeVelocity;
    };

    struct TransportUpdateResult
    {
        std::optional<TransportUpdate> update;
        std::string error; // names the field that was rejected
    };

    /** Validates the arguments of updateTransport: exactly one object whose fields are all known,
        of the right type and in range (see docs/PLAN_M2.md). */
    [[nodiscard]] TransportUpdateResult parseUpdateTransportArgs (const juce::Array<juce::var>& args);

    enum class GrooveStatus : std::uint8_t
    {
        idle, // no groove loaded yet
        ready, // the groove loaded
        error // the last load failed; the previous groove (if any) stays
    };

    struct GrooveState
    {
        GrooveStatus status = GrooveStatus::idle;
        std::string name; // the groove loaded or that failed to load
        std::int64_t bars = 0; // in the file's time signature
        std::vector<int> notes; // every note the groove plays, ascending
        std::vector<std::string> warnings;
        std::string error;
        std::vector<GrooveHit> hits; // for the editor
        std::int64_t lengthInTicks = 0;
        TimeSignature timeSignature;
        bool edited = false; // changed in the editor since it was loaded or saved
    };

    struct TransportState
    {
        bool playing = false;
        bool countingIn = false;
        TransportSettings settings;
        bool metronome = true;
        float grooveVolume = 1.0f;
        float metronomeVolume = 1.0f;
        float humanizeTiming = 0.0f;
        float humanizeVelocity = 0.0f;
    };

    [[nodiscard]] juce::var grooveStateToVar (const GrooveState& state);
    [[nodiscard]] juce::var transportStateToVar (const TransportState& state);
    /** The playhead event, with the hits played since the last one (for the pads). */
    [[nodiscard]] juce::var playheadToVar (const PlayPosition& position, const std::vector<PlayedHit>& hits = {});

    inline constexpr int maxPatternNameLength = 200;

    struct PatternParseResult
    {
        std::optional<Groove> groove;
        std::string error;
    };

    /** Validates the argument of setPattern: one object with a name (at most 200 characters),
        hits ({tick, note, velocity}, at most maxGrooveHits, each before the end), lengthInTicks
        (whole bars, at most maxGrooveBars) and a supported time signature. The hits come back
        sorted by tick; hits on the same tick keep the order they were sent in. */
    [[nodiscard]] PatternParseResult parseSetPatternArgs (const juce::Array<juce::var>& args);

    /** Every note the groove plays, once each, ascending. */
    [[nodiscard]] std::vector<int> grooveNotes (const Groove& groove);

    //==============================================================================
    // Groove library (M4)

    /** Validates the argument of previewGroove, useGroove and removeGroove: exactly one string
        that is a valid groove id. */
    [[nodiscard]] std::optional<std::string> parseGrooveIdArgs (const juce::Array<juce::var>& args);

    struct ImportRequest
    {
        std::string style;
        std::string part;
    };

    /** Validates the argument of importGrooves: one object with exactly the strings style and
        part. Their content is checked by the library. */
    [[nodiscard]] std::optional<ImportRequest> parseImportGroovesArgs (const juce::Array<juce::var>& args);

    struct RenameRequest
    {
        std::string id;
        std::string name;
    };

    /** Validates the argument of renameGroove: one object with exactly a valid id and a name
        string. The name's content is checked by the library. */
    [[nodiscard]] std::optional<RenameRequest> parseRenameGrooveArgs (const juce::Array<juce::var>& args);

    /** The grooveLibrary event: every entry without its file and origin, and the problems found
        while loading the indexes. */
    [[nodiscard]] juce::var grooveLibraryToVar (const std::vector<LibraryEntry>& entries, const std::vector<std::string>& problems);

    /** The libraryPreview event: the id of the groove being previewed, or an empty string. */
    [[nodiscard]] juce::var libraryPreviewToVar (const std::string& previewId);

    //==============================================================================
    // Song arranger (M5)

    struct SongParseResult
    {
        std::optional<SongDescription> song;
        std::string error;
    };

    /** Validates the argument of setSong: one object with exactly clips ({startBar, lengthBars,
        groove, fill, crashOnDownbeat}, each pattern as setPattern takes it, the fill null or a
        pattern), tempoChanges ({bar, bpm}) and loopRange ({startBar, endBar} or null). At most
        maxSongHits hits may be sent in all. The order and overlaps of the clips are checked by
        arrangeSong. */
    [[nodiscard]] SongParseResult parseSetSongArgs (const juce::Array<juce::var>& args);

    /** A groove as a pattern object ({name, hits, lengthInTicks, timeSignature}), the shape
        setPattern and setSong take; readLibraryGroove replies with it. */
    [[nodiscard]] juce::var patternToVar (const Groove& groove);

    /** Validates the argument of setPlaySource: "pattern" or "song". */
    [[nodiscard]] std::optional<PlaySource> parsePlaySourceArgs (const juce::Array<juce::var>& args);

    /** Validates the argument of setSongPosition: a whole bar number from 0 to maxSongBars - 1. */
    [[nodiscard]] std::optional<std::int64_t> parseSongPositionArgs (const juce::Array<juce::var>& args);

    //==============================================================================
    // Mixer (M6)

    struct MixerParseResult
    {
        std::optional<MixerSettings> mixer;
        std::string error;
    };

    /** Validates the argument of setMixer: one mixer object as projects store it (see parseMixer). */
    [[nodiscard]] MixerParseResult parseSetMixerArgs (const juce::Array<juce::var>& args);

    /** The meters event: {channels: [10 peaks], master, limiterGain}, linear, since the last one. */
    [[nodiscard]] juce::var metersToVar (const MixerMeters& meters);

    //==============================================================================
    // Export (M6)

    inline constexpr int maxExportRepeats = 64;

    /** What an export plays: the song (all of it, or a range of bars) or the editor's pattern. */
    struct ExportSource
    {
        bool song = true;
        std::optional<BarRange> range; // song only
        int repeats = 4; // pattern only, 1–maxExportRepeats
    };

    struct ExportAudioRequest
    {
        ExportSource source;
        WavOptions wav;
    };

    struct ExportMidiRequest
    {
        ExportSource source;
        bool humanize = false;
    };

    /** Validates the argument of exportAudio: one object with exactly source ("song" or
        "pattern"), range (null or {startBar, endBar} within the song limits), repeats (1–64),
        sampleRate (44100, 48000 or 96000) and bitDepth (16, 24 or 32). */
    [[nodiscard]] std::optional<ExportAudioRequest> parseExportAudioArgs (const juce::Array<juce::var>& args);

    /** Validates the argument of exportMidi: one object with exactly source, range and repeats as
        exportAudio, and humanize (true or false). */
    [[nodiscard]] std::optional<ExportMidiRequest> parseExportMidiArgs (const juce::Array<juce::var>& args);

    /** The exportProgress event: {fraction} from 0 to 1. */
    [[nodiscard]] juce::var exportProgressToVar (double fraction);

    struct ExportResult
    {
        bool ok = true;
        bool cancelled = false;
        std::string error; // when not ok
        std::string path; // the written file, when ok and not cancelled
    };

    /** The exportDone event and the reply of exportMidi: {ok, cancelled, path} or {ok: false, error}. */
    [[nodiscard]] juce::var exportResultToVar (const ExportResult& result);

    //==============================================================================
    // Projects (M6)

    /** The UI's part of a project, sent in answer to a projectStateRequest. */
    struct ProvidedProjectState
    {
        std::int64_t requestId = 0;
        juce::var ui; // an object
    };

    /** Validates the arguments of provideProjectState: a whole request id and one object. */
    [[nodiscard]] std::optional<ProvidedProjectState> parseProvideProjectStateArgs (const juce::Array<juce::var>& args);

    /** Validates the argument of setProjectDirty: true or false. */
    [[nodiscard]] std::optional<bool> parseProjectDirtyArgs (const juce::Array<juce::var>& args);

    /** What the File menu does; the UI forwards its shortcuts where the WebView takes them first. */
    enum class ProjectCommand : std::uint8_t
    {
        newProject,
        open,
        save,
        saveAs
    };

    /** Validates the argument of projectCommand: "new", "open", "save" or "saveAs". */
    [[nodiscard]] std::optional<ProjectCommand> parseProjectCommandArgs (const juce::Array<juce::var>& args);

    /** The projectStateRequest event: {requestId}. */
    [[nodiscard]] juce::var projectStateRequestToVar (std::int64_t requestId);

    /** The projectLoaded event: the UI's part, the mixer, and the kit path the project names
        when that kit could not be found (else null). */
    [[nodiscard]] juce::var projectLoadedToVar (const juce::var& ui, const MixerSettings& mixer, const std::optional<std::string>& missingKit);

    /** The projectSaved event: {requestId}, the request whose state is now on disk. */
    [[nodiscard]] juce::var projectSavedToVar (std::int64_t requestId);

    /** The projectInfo event: the project's name, its file (empty before the first save) and
        whether it has unsaved changes. */
    [[nodiscard]] juce::var projectInfoToVar (const std::string& name, const std::string& path, bool dirty);
} // namespace dc::bridge
