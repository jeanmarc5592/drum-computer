# Status

_Last updated: 2027-01-02_

## Built so far

- **M0 foundation** (merged in PR #1):
  - CMake + CPM build with JUCE 9.0.7 and Catch2 3.16.1. Targets: `DrumComputer` (app), `EngineTests`, `EngineBenchmarks`. The engine library has its first functions: `dc::ticksToSamples` and `dc::barBeatToTicks`.
  - An app window with a JUCE WebView that shows the React UI. Debug builds load the Vite dev server; Release builds embed `ui/dist`. The C++ ↔ JS bridge has the native functions `ping` and `uiReady`, and the event `engineInfo`, which is sent after the handshake.
  - UI: React 19, TypeScript 6, Vite 8, Tailwind v4, a Zustand store with a connection slice, and Vitest with Testing Library.
  - Quality gate: a lefthook pre-commit hook runs clang-format, clang-tidy, ESLint, Prettier, `tsc`, Catch2 and Vitest. It also checks the identity and rejects forbidden patterns (`NOLINT`, `eslint-disable`, `@ts-ignore`, skipped tests).
  - Claude Code protection: deny rules in `.claude/settings.json` and the PreToolUse guard `.claude/hooks/guard-git.sh`. Its self-test is `scripts/hooks/test-guard.sh`.
  - CI workflow (`.github/workflows/ci.yml`): UI checks, C++ format and clang-tidy, ASan/UBSan and RTSan on Linux (Clang from apt.llvm.org, `LLVM_VERSION` in the workflow), and builds and tests on macOS and Windows. The two builds run only on `main` and in manual runs, not in pull requests; only the macOS build uses a macOS runner, as those are scarce (ARM macOS jobs are sometimes cancelled after 15 minutes without a runner: re-run them). It runs on pushes to `main` and on pull requests that are ready for review; draft PRs skip it, and so does a commit with `[no-ci]` in its message (checked by the first job, `Preconditions`). `main` is protected: UI, guard, clang-tidy and both sanitizer jobs must pass before a merge.
  - UBSan ignore list (`cmake/ubsan-ignorelist.txt`): narrow exceptions for third-party code, each with its reason. Today only the `function` check in JUCE's bundled libFLAC.
- **M1 make sound** (merged in PR #3, checked by ear with the Salamander kit):
  - SFZ reader for the drum subset of `docs/PLAN_M1.md`: `#define`/`#include`, header inheritance, velocity layers, round-robin (`seq_*`) and random (`lo/hirand`) alternatives, choke groups (`group`/`off_by`/`off_mode`), and MIDI controllers at their default values (`set_cc`, `locc`/`hicc`, `amplitude_oncc`, `pan_oncc`), which real kits use to mix their microphones. Unknown opcodes, invalid values and skipped regions become warnings with file and line.
  - Sampler with 64 voices (plus fade headroom), velocity curves, pitch, pan and fast release. Every sample is decoded into RAM. Real-time entry points are marked `[[clang::nonblocking]]` and tested under RTSan.
  - `DrumEngine` connects the threads: pad hits go through an SPSC FIFO, and kits are handed over atomically and freed off the audio thread.
  - App: the audio output through `AudioDeviceManager`, with the device dialog and the setup saved. Kits load in the background with progress, and the last kit loads again on start.
  - Bridge: `chooseKit`, `triggerPad`, `openAudioSettings` and the `kitState` event. The UI has a kit panel and a GM pad grid with velocity from the click position.
  - A golden-file test (`tests/golden/sampler_synthetic_kit.wav`) and a sampler benchmark (64 voices, 256 samples: about 17 µs on an M-series Mac).
- **M2 sequencer core** (merged in PR #6):
  - MIDI groove import (`dc::readMidiGroove`): note-ons of all tracks (only channel 10 if it is used), converted to 960 PPQ; tempo and time signature from the file; length rounded up to whole bars. Files over 1 MB, SMPTE files and files without notes are rejected.
  - `Sequencer`: hits and metronome clicks on the exact sample, from the sample counter as the master clock. Loop on/off, a one-bar count-in, tempo changes that keep the musical position, time signature changes at the next bar line. Tested for block-size invariance and one hour without drift.
  - `Metronome`: synthesized clicks (1760 Hz accent, 1320 Hz beat).
  - `DrumEngine` transport: play/stop through a command FIFO, settings through atomics, grooves handed over like kits, blocks split at every event, a groove volume ramp, and a published play position.
  - App and bridge: `chooseGroove`, `updateTransport` (validated, one object of optional fields), the events `grooveState`, `transportState` and `playhead` (at most 30 per second). The groove path, loop, metronome, count-in and both volumes are saved.
  - UI: a transport bar (Play/Stop, position, tempo, time signature, loop, metronome, count-in, volumes) and a groove panel that lists the groove notes the kit has no sound for. Space starts and stops playback; pads play with Enter.
  - A golden-file test (`tests/golden/engine_groove_metronome.wav`) and a transport benchmark (dense groove, 64 voices, 1024 samples: about 82 µs on an M-series Mac).
- **M3 pattern editor** (merged in PR #8):
  - Pattern editor: an SVG drum grid with selectable resolution (1/8, 1/16, 1/32 and triplets). Off-grid hits stay where they are. It has a velocity lane, a playhead line, keyboard editing, undo and redo (100 steps, one per velocity drag), a length setting and new patterns. Rows the kit has no sound for are dimmed.
  - The UI owns the pattern while editing and sends it with `setPattern` at most once per animation frame. "Save as MIDI…" writes it with `dc::writeMidiGroove`; the groove panel marks unsaved changes and asks before another groove replaces them.
  - Humanize: two sliders (timing up to ±20 ms, velocity up to ±20 %), applied live. The deviation is a hash of the loop pass and the hit, so it differs per pass but not per block size. Early hits come from a look-ahead with a fixed-size queue on the audio thread.
  - Limits: 64 bars and 20 000 hits per groove, in the editor and in the MIDI reader.
- **M4 groove library** (merged in PR #10; the grooves are not checked by ear yet):
  - 152 shipped grooves in `grooves/`: 52 metal grooves written in a text format (`grooves/metal/*.groove`) and 100 rock and punk clips cut from the Magenta Groove MIDI Dataset (CC BY 4.0, credit in `grooves/ATTRIBUTION.md` and in the app). Beats are 4-bar loops, fills 1 bar; the Magenta notes are mapped to the twelve pads and the timing is unchanged.
  - `GrooveTool` (`engine/tools/`) rebuilds `grooves/midi/` and `grooves/library.json` from the `.groove` files and `grooves/magenta/curation.json`; a Catch2 test checks that the committed files match their sources. The app embeds them as a C++ source that CMake writes at configure time (`cmake/EmbedFiles.cmake`).
  - Library browser: search, filters for style, part, time signature and source, preview in the current tempo (the editor's pattern comes back afterwards; Escape stops), **Use** with a confirmation for unsaved changes.
  - My grooves: "Import MIDI…" checks and copies files into `Grooves/` next to the settings file, filed under a style and part; imported grooves can be renamed and removed. The last library groove loads again on the next start.
- **Design: restyle after `docs/BRAND.md`** (merged in PR #15, `docs/PLAN_DESIGN.md`):
  - The brand tokens in `ui/src/index.css`, plus a few hardware tokens for the raised buttons, LED display and knobs. Inter and JetBrains Mono ship with the UI (Fontsource packages, bundled by Vite).
  - Layout of design draft D: the top bar, the groove library on the left (260px), the work area with tabs (only Editor until M5) and the pads column on the right (260px). The window opens at 1440 × 900 (smaller on a smaller screen) and has a minimum of 1280 × 720.
  - Top bar: raised transport buttons (Stop, Play, Loop, Click, Count-in; the toggles use `aria-pressed`), an LED display with tempo (type, drag or arrow keys), position, time signature (popover) and a text line for the groove, the preview or an error, and four knobs (groove volume, click volume, humanize timing and velocity), whose value shows under their label while they are used, as there is no room above them (DC-8).
  - Shared controls in `ui/src/components/ui/`: `Knob`, `Tabs`, `SegmentedControl` and a `Button` with primary, secondary, hardware and ghost variants.
  - The groove library in the sidebar, with the style as a segmented control and a speaker button per row for the preview (DC-9). The editor with an `EditorHeader` (Open MIDI…, New pattern…, Save as MIDI…, grid, length, undo) and the restyled grid. The pads in a kit layout under Load kit…. The engine panel of M0 shows only in Debug builds.
- **M5 song arranger** (merged in PR #16, `docs/PLAN_M5.md`):
  - Engine: `arrangeSong` expands a song (clips that loop and are cut, fills, a crash on the downbeat, gaps) into an `Arrangement` with all hits, a time signature map and a tempo map, within the limits (1000 bars, 400 000 hits, 500 tempo changes). The `Sequencer` plays an arrangement next to the M2 groove path: tempo and time signature changes on the exact tick, the count-in in the tempo and time signature of the start bar, a start bar, a loop range, and an end of the song with loop off.
  - `DrumEngine`: songs are handed over and freed like grooves; a play source (pattern or song); the start bar; a lock-free queue of the hits it played.
  - App and bridge: `setSong`, `setPlaySource` (a change stops the transport), `setSongPosition` and `readLibraryGroove`; the playhead event carries the song bar and the played hits. A preview plays as a pattern and gives the song back.
  - UI: the **Arranger** tab with the bar ruler (playhead, loop range), the Sections, Grooves, Tempo and Time lanes, a white playhead that follows playback, zoom (8 to 64 px per bar), a toolbar and an inspector. Clips come from the library (drag or "Add to song"), from "+ New groove" or a double-click on a gap; they move, change their length, get a fill and a crash, and open in the editor, where edits change only that clip. Sections take their clips and tempo changes along when they move, are duplicated or removed. The song has its own undo history (100 steps); Cmd/Ctrl+Z undoes in the visible tab.
  - In the Arranger tab the top bar shows the tempo, time signature, section and clip at the playhead; the tempo field edits the song's tempo there.
  - Editor: hits are selected (rectangle, Shift-click, Shift+arrows, Cmd/Ctrl+A) and moved by grid steps or single ticks (Alt), by drag or Cmd/Ctrl+arrows. Pads light up with the hits that play.
- **M6 mixer, export, projects** (merged in PR #18, `docs/PLAN_M6.md`):
  - Mixer: ten channels (Kick, Snare, Hi-hat, Tom 1, Tom 2, Floor tom, Crash 1, Crash 2, Ride, China) plus the master. Each note goes to a channel by the GM map (unknown notes to the nearest pad). The `Sampler` renders each channel in its own buffer with gain and pan that glide over 20 ms, and keeps a peak per channel. Mute and solo resolve into gains; pan is a balance law, unity at the centre.
  - Limiter: a look-ahead peak limiter on the master (1.5 ms, ceiling −0.3 dBFS, 80 ms release). It is on in a new project; in the engine it starts off, and it delays the output only while it is on, so the older golden files still match.
  - Export: `OfflineRenderer` plays the song (all of it or a range of bars) or the pattern (1 to 64 repeats) with its own `DrumEngine` and a copy of the kit, sample for sample as playback does, rings out to −90 dBFS and removes the limiter latency. `WavFileWriter` writes 16 bit (TPDF dither), 24 bit or 32-bit float through a `.part` file. `writeMidiSong` writes a type 1 MIDI file with the tempo and time signature changes, with or without humanize. A golden file for a limited export (`tests/golden/export_pattern_limited.wav`).
  - Projects: `.drumproj` files (JSON, version 1) with the kit path (absolute and relative to the project; the relative one wins), the transport, the mixer and the UI's part (the song and the editor's loose pattern).
  - App and bridge: `setMixer` and the `meters` event; `exportAudio` (background thread, `exportProgress`, `exportDone`), `cancelExport` and `exportMidi`; the project messages `projectStateRequest`/`provideProjectState`, `projectSaved`, `projectLoaded`, `projectInfo`, `setProjectDirty` and `projectCommand`. A native File menu (New, Open…, Open Recent, Save, Save As…, Cmd/Ctrl+N/O/S/Shift+S), the last project opens on start, and Quit, New and Open ask about unsaved changes. The window title names the project.
  - UI: the **Mixer** tab with channel strips (pan knob, mute, solo, meter, fader with drag, keyboard and double-click to 0 dB), the master with the limiter switch, its gain reduction and a dB scale, and "Reset mixer". The tab keeps the play source and folds the library into a rail. An export dialog from the Arranger toolbar and the Editor header (WAV with sample rate and bit depth, or MIDI with humanize; progress and Cancel). The top bar shows the project name with a dot for unsaved changes; a notice offers "Find kit…" for a missing kit.
- **M7 samples on pads** (merged in PR #19, `docs/PLAN_M7.md`):
  - Engine: `loadSampleFile` reads one WAV, AIFF or FLAC file (at most 50 MB and 30 seconds) with a message that names the file; the kit loader shares its decoder. `composeKit` builds the kit that plays from the loaded kit (or none) and the pad samples: a pad sample replaces the kit's regions for its note, regions over several notes are cut around it, and when a hi-hat note has a pad sample, closed and pedal hi-hat turn the open hi-hat off whichever sound each plays. The audio thread is unchanged.
  - Projects store each pad sample with its note and its path, absolute and relative to the project.
  - App and bridge: `choosePadSample` (file dialog) and `clearPadSample`; the samples are read one after another on a background thread, and `kitState` lists them with their state (loading, ready, missing, error). Pad samples belong to the project: another kit keeps them, a new project starts without them, a missing one stays on its pad, and changing them counts as unsaved.
  - UI: a ⋯ menu on every pad (also on pads without a sound) with "Load sample…", "Replace sample…" or "Find sample…" and "Back to kit sound". A pad with its own sample shows the file name and a dot for its state; failed samples are listed under the pads, and the project notice names missing ones. A pad shows the user's own name, else its sample's name, else the GM name (then below the new name); "Rename…" in the pad's menu or in the ⋯ menu of its mixer channel changes it. Each mixer channel carries its pad's name (the hi-hat channel the closed hi-hat's) once the pad has one. Pad names are saved in the UI's part of the project.
- **Add to song from the editor** (JEA-3): "Add to song" in the editor header copies the loose pattern into a new clip at the arranger's playhead, or at the song's end if a clip is there, and opens the arranger with the clip selected. The editor keeps its pattern, undo history and unsaved marker. The button is hidden while a clip is open, and a pattern that does not fit is reported in the editor. The buttons in the header's first row go to a second line when a clip's name and place leave them no room.
- **Bar lines in the arranger** (DC-5): the Sections, Grooves, Tempo and Time lanes show a thin line at every bar and a thicker, brighter one at bars 1, 5, 9 and so on. At the two smallest zooms only the thick lines show. The lines are a repeating CSS background (`laneGrid` in `layout.ts`), so a long song adds no elements.
- **Audio settings in the top bar** (DC-7): a button with a cog at the right end of the top bar opens the native audio settings in every tab. It replaces the button in the kit panel. An error shows in the LED display. While the dialog is open, the button brings it to the front instead of opening a second one.
- Project documentation (`AGENTS.md`, `CLAUDE.md`, `docs/`).

## How to build and run

### Prerequisites

- macOS: Xcode or the Xcode command line tools, `brew install cmake ninja ccache llvm lefthook`, Node 22+ and pnpm 11.
- Windows: Visual Studio 2022 with the C++ workload, CMake, Ninja, Node 22+, pnpm 11, LLVM (for clang-format and clang-tidy), lefthook, and the WebView2 SDK. The SDK is the NuGet package `Microsoft.Web.WebView2`, installed in `%USERPROFILE%\AppData\Local\PackageManagement\NuGet\Packages`.

### One-time setup

```sh
pnpm --dir ui install
lefthook install
```

### Development (Debug build, UI with hot reload)

```sh
pnpm --dir ui dev            # terminal 1: Vite dev server on http://localhost:5173
cmake -S . -B build/debug -G Ninja -DCMAKE_BUILD_TYPE=Debug -DDC_BUILD_BENCHMARKS=ON
cmake --build build/debug
open "build/debug/app/DrumComputer_artefacts/Debug/Drum Computer.app"
```

### Release build (UI embedded)

```sh
pnpm --dir ui build
cmake -S . -B build/release -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build/release
open "build/release/app/DrumComputer_artefacts/Release/Drum Computer.app"
```

Release builds of the app use link-time optimisation. For faster builds where runtime speed does not matter (for example in CI), add `-DDC_ENABLE_LTO=OFF`. Tests and benchmarks never use LTO.

### Test kits

Kits are never committed: put them in `kits/`, which git ignores. Two free kits are used for testing:

- **Muldjord kit** (metal, CC BY 4.0, about 340 MB) from <https://github.com/sfzinstruments/DrumGizmo.MuldjordKit>. Unpack it to `kits/muldjord/` and choose `DrumGizmo/MuldjordKit/Stereo/DrumGizmo MuldjordKit.sfz`. It is almost GM-mapped: only the floor tom sits on 41 instead of 43, and 44 only chokes the hi-hat.
- **Salamander Drumkit** (CC BY-SA 3.0, about 390 MB) from <https://archive.org/details/SalamanderDrumkit>. Unpack it to `kits/salamander/` and choose `ALL.sfz`. Salamander does not use the GM note map, so until the mapping editor exists some pads play other sounds than their names say (note 51 is a ride choke, for example).

### Test grooves

Any MIDI file with GM drum notes works. Like kits, grooves for testing go in `kits/` (for example `kits/grooves/`), so they are never committed. The Magenta dataset zip for `GrooveTool` goes in `kits/magenta/` (see `grooves/ATTRIBUTION.md`).

### Shipped grooves

After changing a `.groove` file or the curation list, rebuild the generated files and commit them with the source:

```sh
cmake --build build/debug --target GrooveTool
build/debug/engine/tools/GrooveTool grooves kits/magenta/groove-v1.0.0-midionly.zip
```

### Tests and checks

```sh
ctest --test-dir build/debug --output-on-failure   # C++ engine tests
pnpm --dir ui test                                 # UI tests
pnpm --dir ui lint && pnpm --dir ui typecheck && pnpm --dir ui format:check
lefthook run pre-commit                            # the full pre-commit gate on staged files
scripts/hooks/test-guard.sh                        # guard hook self-test
```

Sanitizers: configure with `-DDC_BUILD_APP=OFF` and one of these:

- `-DDC_ENABLE_SANITIZERS=ON` for ASan and UBSan.
- `-DDC_ENABLE_RTSAN=ON` for RTSan. It needs Homebrew Clang: `-DCMAKE_C_COMPILER=$(brew --prefix llvm)/bin/clang -DCMAKE_CXX_COMPILER=$(brew --prefix llvm)/bin/clang++`.

## Milestones

| Milestone | State |
|---|---|
| M0 Foundation & quality infrastructure | done |
| M1 Make sound | done: `docs/PLAN_M1.md` |
| M2 Sequencer core | done: `docs/PLAN_M2.md` |
| M3 Pattern editor | done: `docs/PLAN_M3.md` |
| M4 Groove library | done: `docs/PLAN_M4.md` |
| Design: restyle after `docs/BRAND.md` | done: `docs/PLAN_DESIGN.md` |
| M5 Song arranger | done: `docs/PLAN_M5.md` |
| M6 Mixer, export, projects | done: `docs/PLAN_M6.md` |
| M7 Samples on pads | done: `docs/PLAN_M7.md` |
| M8 Release | not started |

## Known issues

- The Windows app builds and its tests pass in CI, but it has not been started on a Windows machine yet.
- The Windows CI build time with a fully warm compiler cache has not been measured yet (last run: about 12 minutes with a partly warm cache).
- At the minimum window size the LED display cuts the groove name short (the full text is in its tooltip), and the editor grid scrolls horizontally for two bars of 16 steps.
- The pads only fit kits that use the GM note map. Kits with another map, such as Salamander, need the mapping editor, which comes after M1.
- Pad clicks go through the WebView and start at the next audio block. That is fine for trying kits, but not for playing live.
- The position display follows the audio by up to one UI frame plus the device latency, and Play/Stop shows its new state once the audio thread has applied it.
- The pads column shows only in the Editor tab, so pad lights are not visible while the arranger plays.
- The pattern grid does not scroll along with the playhead yet.
- With humanize on and loop off, a last hit humanized past the end of the groove is cut off with the transport.
- The metal grooves and the Magenta selection have not been checked by ear yet. The Magenta clips were picked by a script (steady bars, no fills inside a loop); some may still sound odd as loops.
- Only four rock bridges and six punk beats could be cut: the dataset has few half-time and punk beats in 4/4.
- Magenta files imported directly with "Import MIDI…" keep their Roland notes (for example 22 and 26 for the hi-hat edges), so some hits have no pad. The note map applies only to the shipped clips.
- A Magenta hit up to a 32nd note before a clip's first downbeat is moved onto the downbeat, so a pushed first beat loses its push.
- The master meter shows one peak for both sides, not left and right.
- On Windows the File menu is a JUCE menu bar inside the window, not a native one, and the WebView takes the shortcuts first; the UI forwards Cmd/Ctrl+N, O, S and Shift+S to the app.
- The mixer counts as changed until its values match the saved ones again; the song and the pattern count as saved only when undo brings back the saved state itself, not when an edit by hand rebuilds it.
- A project's kit that cannot be found leaves the previous kit playing until "Find kit…" loads another.
- Of the manual check of `docs/PLAN_M7.md` (step 7), loading, naming and renaming pads were tried in the app; hi-hat samples, moving a project with its samples, a missing sample and a WAV export with pad samples have not been tried by hand yet.
- Samples cannot be dragged from Finder or Explorer onto a pad yet: only the pad's menu loads them.
- When a hi-hat note has a pad sample, the kit's closed and pedal hi-hat regions move into one choke group; a kit that gives them different groups loses the difference.
- A round-robin region that covers several notes and is cut around a pad sample counts its turns per piece.
