# M6 Plan: Mixer, export, projects

Goal: make the MVP feature-complete. A mixer sets the level, pan, mute and solo of each kit piece and the master, with a limiter that keeps the output from clipping. Songs and patterns export as WAV and MIDI files. Projects save and load everything the user made. Agreed with the user on 2026-12-25.

## Decisions

| Topic | Decision |
|---|---|
| Mixer channels | One channel per kit piece: Kick, Snare, Hi-hat (closed, pedal and open together), Tom 1, Tom 2, Floor tom, Crash 1, Crash 2, Ride, China, plus the Master. Each has a peak meter, a fader, pan, mute and solo (the master has no pan, mute or solo). |
| Limiter | A transparent peak limiter on the master, on by default, with a switch in the mixer. It works in playback and in the WAV export alike. |
| Mixer screen | As in `docs/BRAND.md`: a `MIXER` tab with channel strips in the hardware look, and the groove library folded into a narrow rail. A draft on the design canvas is agreed with the user before the screen is built. |
| WAV export | In the Arranger tab the whole song, or only its loop range. In the Editor tab the pattern, repeated a chosen number of times. The samples ring out to silence at the end. Rendered offline, faster than real time, and identical to playback (mixer, limiter and humanize included). |
| WAV format | A dialog with the sample rate (44.1, 48 or 96 kHz) and the bit depth (16 bit, 24 bit or 32-bit float); 48 kHz and 24 bit by default. 16 bit is dithered. |
| MIDI export | The same range as the WAV export, on GM channel 10, with the song's tempo and time signature changes. A checkbox "Include humanize", off by default. |
| Project content | The song, the loose editor pattern, the kit path, the mixer, and the transport settings (tempo, loop, metronome, count-in, humanize). The audio device and its settings stay global. The kit is never copied. |
| Missing kit | The project opens anyway; a notice names the missing kit and offers "Find kit…". |
| Project commands | A native **File** menu (macOS menu bar, Windows window menu): New, Open…, Open Recent, Save, Save As…, with Cmd/Ctrl+N, O, S and Shift+S. The top bar shows the project name, with a dot while there are unsaved changes. |
| Start and quit | The app opens the last saved project on start. Quit, New and Open ask "Save / Don't save / Cancel" when there are unsaved changes. |

Defaults we set ourselves (not discussed separately; say so in the PR if one should change):

- **Other GM notes** go to the nearest kit piece: side stick and electric snare to Snare, ride bell to Ride, splash to Crash 2, tambourine and cowbell to China, and anything else to the channel of the pad it is closest to in `gmDrumMap`. The table lives in the engine and has its own test.
- **Mixer ranges:** faders from −inf to +6 dB, 0 dB by default, in a dB scale; pan from hard left to hard right with a constant-power law. Changes are smoothed over about 20 ms so dragging does not click. Double-click resets a fader to 0 dB or the pan to centre. Mute and solo behave as usual: any solo silences the channels without solo; mute wins over solo on the same channel.
- **Meters:** peak meters with a hold of 1 s, from −60 to +6 dBFS, sent with the playhead event at 30 Hz. The master meter shows a clip light when the output passes 0 dBFS (with the limiter off) or when the limiter reduces the level by more than 6 dB.
- **Limiter:** a look-ahead peak limiter with a ceiling of −0.3 dBFS, 1.5 ms look-ahead and an automatic release. The look-ahead adds 1.5 ms of latency to the output, always, so switching it does not shift the timing; the export compensates for it.
- **The mixer is part of the project**, not a global setting. A new project starts with every fader at 0 dB, centred, and the limiter on.
- **The metronome** is not in the mixer: it keeps its own volume knob and is never exported.
- **Export file names** default to the song or pattern name. Exporting runs in the background with a progress bar and a Cancel button; playback stops during the export. A song of 5 minutes should export in a few seconds.
- **Ring-out:** rendering continues after the last hit until the output stays below −90 dBFS for 100 ms, at most 10 s.
- **Pattern repeats:** 1 to 64, 4 by default. The export plays the pattern as the editor loop does, so humanize differs per pass.
- **MIDI file:** type 1 with a tempo track and one drum track, 960 PPQ. Fills and crashes are written as the hits they add. Without humanize, the hits are written as programmed.
- **Project file:** JSON with the extension `.drumproj` and a format version (`"version": 1`). The kit path is stored absolute and relative to the project file; on open the relative path wins if it exists, so a project folder with a kit inside can move. Files of a later version are refused with a message.
- **New project:** an empty song ("Untitled song"), an empty 2-bar pattern, the current kit, a fresh mixer and the transport defaults. It replaces the editor's pattern and the song; their undo histories are cleared.
- **Unsaved changes** are every change to the song, the pattern, the mixer, the kit or the project's transport settings. Undoing back to the saved state counts as saved.
- **Open Recent** holds the last 10 projects; missing files are removed when chosen. The last project's path is a global setting.
- **What happens to "Save as MIDI…"** in the editor header: it stays, and writes the pattern as before.

## Mixing

- **Channels in the sampler:** every voice belongs to a channel, from the note of its region, through the note → channel table. The sampler renders each channel into its own buffer (allocated in `prepare`), then applies the channel's smoothed gain and pan, sums into the master and measures the peaks. Solo and mute are resolved on the message thread into one gain per channel, so the audio thread only reads gains.
- **Master:** master gain, then the limiter, then the output. The metronome is added after the limiter, as it is not part of the music.
- **Settings to the audio thread:** the mixer is a small fixed struct of numbers (11 gains, 10 pans, the limiter switch), handed over through atomics or a triple buffer: no allocation and no locks.
- **Meters:** the audio thread keeps the peak per channel since the last read in atomics; the message thread reads and resets them at 30 Hz.

## Export

- **Offline renderer:** a pure engine class renders an `Arrangement` (or a groove repeated N times) with a kit, a mixer and the humanize settings into a buffer at any sample rate, block by block, with the same `Sequencer` and `Sampler` code as playback. It runs on a background thread with its own sampler and sequencer; the kit is shared read-only.
- **Same as playback:** the renderer and the live engine share one processing path, so a test can compare a live render with an offline render sample by sample (both offline in the test, at different block sizes).
- **WAV writer:** JUCE's WAV writer with 16-bit (TPDF dither), 24-bit and 32-bit float output.
- **MIDI writer:** `dc::writeMidiGroove` grows into a writer for an arrangement with its tempo and time signature maps. With humanize, the writer uses the same deviation function as the sequencer, so the file matches what plays.

## Projects

- **Format:** a pure engine module reads and writes the project JSON: the song (as the bridge's `setSong` already validates it), the pattern (as `setPattern`), the kit paths, the mixer and the transport settings. Unknown fields are ignored, missing optional fields take their defaults, invalid values fail with a message that names the field.
- **Who owns what:** the UI owns the song, the pattern and the mixer, as in M3 and M5; the app owns the kit, the transport settings and the files. Save asks the UI for its part with `getProjectState`, adds its own, and writes the file. Open reads and validates the file, loads the kit, applies the transport settings and sends the UI its part with the event `projectLoaded`.
- **Unsaved changes:** the UI tracks them for its part (comparing with the state at the last save) and reports them with `setProjectDirty`; the app adds its own (kit, transport) and decides whether to ask on quit, New and Open.

## Architecture

```
UI (React)                                       app (C++)                                    engine (C++)
Mixer ── setMixer({...}) ──────────────────────► validate ─────────────────────────────────► DrumEngine::setMixer
TopBar / Mixer ◄── playhead event (30 Hz) ────── + meters per channel and master
Export dialog ── exportAudio({...}) ───────────► arrange ─► background render ─► WAV file    OfflineRenderer
              ◄── exportProgress / exportDone
              ── exportMidi({...}) ─────────────► arrange ─► MIDI file                         MidiArrangementWriter
File menu (native) ───────────────────────────► New / Open / Save / Save As / Recent
              ◄── projectLoaded({...}) ──────── read + validate project, load kit             ProjectFile
              ── getProjectState() ──────────► write project
              ── setProjectDirty(bool) ──────► title, quit warning
```

- **engine:**
  - `sampler/`: the note → channel table, channels in the `Sampler` with gain, pan and peaks; `MixerSettings`.
  - `mixer/` (new): `Limiter` and the master path.
  - `export/` (new): `OfflineRenderer`, the WAV options, the arrangement MIDI writer.
  - `project/` (new): `ProjectFile` (read, validate, write).
  - `DrumEngine`: `setMixer`, the meters, the latency of the limiter.
- **app:** native functions `setMixer`, `exportAudio`, `cancelExport`, `exportMidi`, `getProjectState` (called from C++), `setProjectDirty`, `findKit`; events `exportProgress`, `exportDone`, `projectLoaded`, `projectState`; the playhead event gets the meters. A `ProjectController` with the File menu, the recent list, the last project on start, the quit warning and the window title.
- **ui:**
  - a `mixer` slice: the channels, the limiter switch, the meters; sync to the engine at most once per animation frame, like the pattern and the song.
  - `features/mixer/`: `Mixer`, `ChannelStrip`, `Fader`, `Meter`, with the shared `Knob` for pan. Mixer changes are not part of the song's or the pattern's undo history.
  - `features/export/`: the WAV and MIDI export dialogs, with the progress bar.
  - a `project` slice: the name, the path, the saved state to compare with, the dirty flag; applying a loaded project to the song, pattern and mixer slices.
  - the work area gets the tab **Mixer**; switching to it keeps the play source and playback; the library folds into a rail there.

## Steps

Each step is test-first and lands as one or more small commits that pass the pre-commit hook.

1. **Channels:** the note → channel table; channels in the `Sampler` with smoothed gain and constant-power pan, mute and solo resolved into gains, peaks per channel. The existing sampler tests and golden files stay unchanged and green with a neutral mixer.
2. **Limiter:** look-ahead peak limiter with the ceiling, the switch, a fixed latency, and the master path in `DrumEngine` (the metronome after the limiter). Tests with sine bursts and with the loud double-kick case.
3. **Offline renderer:** render a song or a repeated pattern at any sample rate with ring-out; the comparison with the live path at different block sizes; WAV writing in the three formats; a golden file.
4. **MIDI export:** the arrangement writer with tempo and time signature changes, with and without humanize; the M2 reader reads the files back.
5. **Project file:** read, validate and write; version, defaults, unknown fields, kit paths absolute and relative; round-trip tests.
6. **App and bridge: mixer and meters:** `setMixer`, the meters in the playhead event.
7. **App and bridge: export:** `exportAudio` on a background thread with progress and cancel, `exportMidi`, the file choosers.
8. **App: projects:** the File menu with shortcuts, New, Open, Save, Save As, Open Recent, the last project on start, the missing kit with "Find kit…", the dirty flag, the quit warning, the window title.
9. **Mixer design:** a draft of the Mixer tab on the design canvas, agreed with the user.
10. **Mixer screen:** the mixer slice and sync, the tab, the channel strips with meters, faders, pan, mute and solo, the limiter switch, the library rail, keyboard control.
11. **Export dialogs:** WAV (range, repeats, sample rate, bit depth) and MIDI (range, humanize), progress and cancel, error messages.
12. **Projects in the UI:** the project slice, `getProjectState`, applying `projectLoaded`, the dirty tracking, the project name in the top bar.
13. **Manual check** with the Muldjord kit: mix a song, export it as WAV at 44.1 and 48 kHz and compare it with playback by ear and in a DAW; import the MIDI export into a DAW (tempo and time signature changes in place); save, quit, reopen, move a project folder with its kit; open a project whose kit is missing; quit with unsaved changes. Then `docs/STATUS.md`.

## Out of scope for M6

Multi-mic mixing and per-track (stem) export, effects other than the limiter (EQ, compression, reverb), sends and buses, automation, MP3 or FLAC export, exporting the metronome, autosave and crash recovery, copying the kit into a project folder, several kits per project, installers and signing (M7).

## Risks and notes

- **The sampler is the hot path.** Rendering channels into separate buffers costs memory bandwidth; the sampler benchmark must stay within about 20 % of today's (17 µs for 64 voices and 256 samples), and RTSan must stay quiet.
- **Golden files:** with every fader at 0 dB, centred and the limiter off, the output must equal today's sample for sample, so the M1 and M2 golden files stay unchanged. Pan at centre with a constant-power law lowers each side by 3 dB, so the pan law is normalised to unity at centre.
- **Limiter latency:** 1.5 ms is added to the output in playback. Pad clicks feel the same, and the position display already follows the device latency. The export removes the look-ahead from its start.
- **Same as playback:** the offline path must not take any shortcut the live path does not take (block splitting, ramps, humanize look-ahead). A test compares both renders; the golden file guards against drift later.
- **Native menu and the WebView:** on macOS the menu's key equivalents reach the app even when the WebView has focus. On Windows, WebView2 may take Ctrl+S and Ctrl+O first; the UI then forwards these shortcuts to the app. The manual check covers both platforms.
- **Project files are user input:** the reader validates everything with the bridge's limits and never trusts paths for anything but loading the kit.

## Verification

- `ctest` and `pnpm test` are green; ASan/UBSan and RTSan report nothing.
- With a neutral mixer and the limiter off, the output equals the M5 output (golden files unchanged).
- Faders, pan, mute and solo change the right kit pieces without clicks; the meters follow the audio.
- The limiter keeps the loudest case (Muldjord, 16th-note double kick, full volume) under −0.3 dBFS.
- An exported WAV equals the playback render sample for sample at the same sample rate, and sounds the same at the others.
- An exported MIDI file opens in a DAW with the right tempo and time signature changes.
- A saved project reopens exactly as it was saved (song, pattern, kit, mixer, transport); unsaved changes are never lost without a question.
