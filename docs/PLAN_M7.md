# M7 Plan: Samples on pads

Goal: put a single sample file, such as one kick, on any of the twelve pads. It replaces the kit's sound for that pad, or plays without any kit at all, so users can build a kit from single samples or swap one piece of an SFZ kit. Agreed with the user on 2026-12-25. The release moves to M8.

## Decisions

| Topic | Decision |
|---|---|
| What a pad sample does | A WAV, AIFF or FLAC file on one of the twelve pads replaces the kit's sound for that pad's note. Pads with a sample also play when no kit is loaded. |
| Samples per pad | One. The velocity sets the volume; velocity layers and round-robin per pad come later. |
| Hi-hat | A fixed hi-hat group: Hi-hat closed (42) and Hi-hat pedal (44) cut off Hi-hat open (46), whichever sound each pad plays: kit or sample. |
| Saving | The project stores each sample's path, absolute and relative to the project file, as for the kit. Samples are never copied. A project whose sample files are missing opens anyway and names them. |
| Kit layout | The twelve GM pads stay. Configuring your own layout (for example two kicks or four toms, each with its own sample) comes after the MVP. |

Defaults we set ourselves (not discussed separately; say so in the PR if one should change):

- **Assigning:** each pad gets a small menu button (shown on hover and focus, reachable by keyboard) with "Load sample…" and "Back to kit sound". "Load sample…" opens the native file dialog for WAV, AIFF and FLAC. Dropping a file from Finder or Explorer onto a pad comes too, if the WebView passes the file's path to us (see Risks); otherwise the dialog is the only way, and the PR says so.
- **What the pad shows:** a pad with a sample shows the file name (without extension) under the pad name and an accent dot. Pads without a sound (no kit, no sample) stay dimmed as today.
- **Pad samples belong to the project, not to the kit:** loading another kit keeps them. "Back to kit sound" brings back whatever the current kit has for that note.
- **Sound:** the sample plays from its start to its end at its own pitch, in any sample rate (resampled like kit samples), mono or stereo, with the sampler's default velocity curve (as an SFZ region with `amp_veltrack=100`). No tuning, trimming or envelope per pad in this milestone.
- **Limits:** files up to 50 MB and 30 seconds; longer or larger files are refused with a message. Decoded into RAM, like kit samples.
- **Mixer:** a pad sample goes to the mixer channel of its pad, as kit sounds do.
- **Unsaved changes:** assigning or removing a pad sample counts as a change of the project (the app's part, next to the kit).
- **Missing samples:** the notice of M6 lists them, with "Find sample…" per pad and "Back to kit sound".
- **Export:** WAV export plays the pad samples like playback, without extra work, because it copies the kit that plays.

## Sound

- **Composing the kit:** the engine builds the kit that plays from the loaded SFZ kit (if any) and the pad samples: for each pad with a sample, the kit's regions for that note are left out and one region for the sample takes their place. Regions that cover several notes are cut around the note, so their other notes keep sounding. The composed kit is built off the audio thread and handed over like any kit; the samples are shared, not copied.
- **Hi-hat choke:** the composed kit puts the three hi-hat notes in one choke group: 42 and 44 cut off 46. When all three come from the kit, its own groups stay as they are.
- **No new real-time code:** the sampler plays the composed kit as it plays SFZ kits today, so the audio thread does not change.

## Architecture

```
UI                                    App (message thread)                         Engine
Pad menu ── choosePadSample(note) ──► file dialog ─► decode in background ──────► SampleData
         ── clearPadSample(note) ───► compose kit (base kit + pad samples) ───────► composeKit ─► DrumEngine::setKit
kitState ◄── + padSamples [{note, name, status}] ◄──
Project  ◄── projectLoaded / save ──► padSamples in the .drumproj (path + relative path)
```

- **engine:**
  - `sampler/`: decoding one sample file (taken out of `KitLoader`, with the limits); `composeKit` (regions cut around overridden notes, the hi-hat group).
  - `project/`: the project file gets `padSamples` (note, path, relative path), read and checked like the kit.
- **app:** the base kit and the pad samples are kept apart; every change composes a new kit. Pad samples decode on the kit loader's background thread. Native functions `choosePadSample`, `clearPadSample`; `kitState` gets the pad samples with their state (loading, ready, missing, error).
- **ui:**
  - the kit slice gets the pad samples;
  - `features/kit/`: the pad menu, the marker and file name on the pad, and drag and drop if possible;
  - the project notice lists missing samples.

## Steps

1. **One sample file:** decoding a single file out of `KitLoader`, with the limits and their errors.
2. **Composed kit:** `composeKit` with notes overridden, regions cut around them, a kit-less composition, and the hi-hat group. The existing sampler tests and golden files stay unchanged.
3. **Project file:** `padSamples` read, checked and written; relative paths; round-trip tests.
4. **App:** pad samples loaded in the background, the kit composed on every change, `choosePadSample` and `clearPadSample`, the pad samples in `kitState`, in the project (save, open, missing, unsaved changes) and in the export.
5. **Bridge in the UI:** the messages, types, guards and the fake bridge.
6. **Pads:** the pad menu, the marker and name, "Back to kit sound", the missing-samples notice; drag and drop from the file manager if the WebView gives us the path. Screenshots at 1280 × 720 and 1440 × 900 in the PR.
7. **Manual check** with the Muldjord kit and single samples: put a kick on the Kick pad and compare it with the kit's kick; play pads with samples and no kit; open and closed hi-hat from samples and mixed with the kit; save, move the project folder with its samples, reopen; open a project with a missing sample; export a song with pad samples. Then `docs/STATUS.md`.

## Out of scope for M7

Configuring the kit layout (more pads, two kicks, four toms; after the MVP), several samples per pad (velocity layers, round-robin), tuning, trimming, volume or envelope per pad, copying samples into a project folder, saving the composed kit as an SFZ file, samples from inside another SFZ kit (only single files).

## Risks and notes

- **File drops in the WebView:** WKWebView and WebView2 hand a dropped file to the page as a browser `File` without its path. JUCE may let us catch the drop natively instead. Step 6 tries it; if it does not work on both systems, drag and drop stays out and the PR says so.
- **Kits with unusual groups:** some kits choke the hi-hat with groups that also hold other notes. The composed kit changes groups only when a hi-hat note has a pad sample, and step 2 tests that the kit's other choke groups still work.
- **Memory:** a pad sample stays in RAM while it is assigned; replacing it frees the old one off the audio thread, as replaced kits are freed today.
- **Pad samples are user input:** the decoder checks size, length and format, and paths from a project are used only to load the sample.

## Verification

- A pad with a sample plays it, with the volume following the velocity; the kit's sound for that note is gone, its other notes play as before.
- Pads with samples play without a kit; pads without a sound stay silent and dimmed.
- Closed and pedal hi-hat cut off the open hi-hat, from samples, from the kit, and mixed.
- A saved project reopens with its pad samples; a project folder with its samples inside can move; missing samples are named and can be found again.
- A WAV export with pad samples matches playback.
- The existing golden files are unchanged; RTSan reports nothing.
