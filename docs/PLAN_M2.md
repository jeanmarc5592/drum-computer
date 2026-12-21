# M2 Plan: Sequencer core

Goal: load a MIDI groove, set the tempo and play along while it loops, with a metronome and a count-in. This is the first usable prototype. Agreed with the user on 2026-12-21.

## Decisions

| Topic | Decision |
|---|---|
| Groove source | A MIDI file (`.mid`, `.midi`) chosen in a native file dialog. The path is saved and the groove loads again on the next start. The shipped groove library is M4. |
| Tempo and time signature | Taken from the file when it loads (first tempo and time signature event; otherwise 120 BPM and 4/4). After that the user sets both freely. Tempo changes inside the file are ignored. |
| Transport | Play/Stop, BPM, time signature, loop on/off, metronome on/off, and a position display (bar and beat). |
| Count-in | One bar of metronome before the groove starts, can be switched on and off. |
| Volumes | One slider for the groove and one for the metronome. The real mixer is M6. |
| Keyboard | Space starts and stops playback. |
| Test kit | The Muldjord kit (almost GM, see `docs/STATUS.md`). Automated tests use synthetic kits and grooves built in test code. |

Defaults we set ourselves (not discussed separately; say so in the PR if one should change):

- **Play always starts at the beginning of the groove.** There is no pause and resume in M2.
- **Stop lets sounding hits ring out** (cymbals decay naturally), as DAWs do. The metronome stops at once.
- **With loop off** the groove plays once to its end, and then the transport stops by itself.
- **Space now always means Play/Stop.** In M1, Space also played a focused pad. Pads keep Enter (velocity 100), so the two uses no longer clash.
- **The metronome clicks on every beat of the time signature** (quarter notes in 4/4, eighth notes in 6/8). The first beat of a bar is accented.
- **Saved settings:** the groove path, both volumes, metronome on/off, count-in on/off and loop on/off. BPM and time signature come from the file each time it loads.
- **Range checks:** BPM 20–300, numerator 1–16, denominator 2, 4, 8 or 16, volumes 0–1.

## MIDI import

- **Reading:** `juce::MidiFile` (part of `juce_audio_basics`, so the engine stays GUI-free). Files over 1 MB and files with SMPTE time code instead of ticks per quarter note are rejected with an error.
- **Notes:**
  - Only note-ons with velocity > 0 are used; note-offs are ignored, because drum hits are one-shots.
  - If any note is on MIDI channel 10, only channel 10 is used (the GM drum channel). Otherwise all channels are used, because many DAW exports put drums on channel 1.
  - All tracks are merged. Ticks are converted to our resolution of 960 per quarter note, rounded to the nearest tick.
  - Note numbers stay as they are (GM). The note map for the Magenta dataset (Roland TD-11) comes with the groove library in M4.
- **Length:** the later of the last note and the end-of-track event, rounded up to whole bars of the file's time signature, and at least one bar.
- **Problems:**
  - Warnings: tempo changes that are ignored.
  - Errors: a file with no notes, and files that cannot be read.
  - Notes the current kit has no sound for are shown in the groove panel. The UI computes them from the groove's note numbers and the kit's available notes, so the list stays correct when the kit changes.

## Timing

- **Musical position:** the sequencer keeps its position in ticks as a `double` and advances it per sample with `ticks per sample = bpm / 60 * 960 / sampleRate`. Hits are scheduled at the exact sample in the block where their tick falls. Rounding never accumulates: the next hit's sample offset is computed from the position, not added up from the previous one.
- **Tempo changes** take effect at the start of the next audio block. The musical position is kept, so the groove does not jump.
- **Time signature changes** take effect at the next bar line. They change the metronome and the bar display; the groove's notes and loop length stay as they are.
- **Loop:** at the loop end the position wraps to 0 inside the block. Hits right at the wrap point play exactly once.
- **Block splitting:** `DrumEngine::process` splits each audio block at every hit and renders the sampler in between, so the sampler needs no changes. Pad hits from the UI still apply at the start of the next block.
- **No drift:** a test simulates an hour of playback at several tempos, sample rates and block sizes and checks that every hit lands on the sample the formula gives.

## Architecture

```
UI (React)                               app (C++)                         engine (C++)
GroovePanel ── chooseGroove() ─────────► FileChooser ─► MIDI import ─────► Groove (notes, length, time signature)
            ◄── grooveState event ─────  name, bars, notes, warnings, error
TransportBar ── updateTransport({...}) ► validate ─► atomics/commands ──► Sequencer + Metronome  (audio thread)
            ◄── transportState event ── playing, counting in, settings
            ◄── playhead event (≤ 30/s)  bar, beat ◄── atomic position ── published per block
```

- **engine:**
  - `Groove`: an immutable list of hits (tick, note, velocity), sorted by tick, plus length in ticks and the file's tempo and time signature.
  - `MidiGrooveReader`: MIDI file bytes → `Groove` plus warnings or an error. Pure, tested with MIDI files built in test code.
  - `Sequencer`: (groove, transport settings, sample rate, block size) → hits with sample offsets. It is a pure function of its inputs and is tested without an audio device.
  - `Metronome`: a synthesized click, two short decaying sine bursts (accent and normal) rendered into buffers in `prepare`. It plays on beats during count-in and playback.
  - `DrumEngine` gets the transport: grooves are handed to the audio thread the same way as kits (generation counter, freed off the audio thread). Play and stop go through a command FIFO; tempo, time signature, loop, metronome, count-in and volumes are atomics. Volume changes are ramped over one block to avoid clicks. The audio thread publishes the position atomically.
- **app:** native functions `chooseGroove` and `updateTransport` (one object with optional fields, each validated); events `grooveState`, `transportState` and `playhead`. A timer sends `playhead` at most 30 times a second and only when the beat changed. The groove path and the transport settings are saved with the other settings.
- **ui:** a `transport` slice and a `groove` slice in the store; `TransportBar` and `GroovePanel` in `features/transport/` and `features/groove/`; Space handling at the app level; message types in `bridge/messages.ts` and the C++ mirror.

## Steps

Each step is test-first and lands as one or more small commits that pass the pre-commit hook.

1. **Groove model and MIDI reader:** `Groove`, tick conversion to 960 PPQ, channel 10 rule, length rounding, tempo and time signature from the file, size and format errors, warnings.
2. **Sequencer:** hit scheduling with sample offsets, loop wrap, loop off ending the transport, tempo changes at block starts, time signature changes at bar lines. Includes the one-hour drift test at several tempos, sample rates and block sizes.
3. **Metronome and count-in:** click synthesis, accents, one bar of count-in before the groove.
4. **DrumEngine transport:** groove hand-over, command FIFO, atomics, block splitting, volume ramps, published position. RTSan covers `process`.
5. **Golden test and benchmark:** a synthetic groove with metronome on a synthetic kit, rendered offline at different block sizes (identical output) and compared with a new golden file. Benchmark a dense groove with 64 voices.
6. **App:** `chooseGroove`, the MIDI import on the message thread, `updateTransport` with validation, the three events, saving and restoring settings.
7. **Bridge:** message types and validation on both sides.
8. **UI slices:** transport and groove slices, bridge calls, Space handling (not inside text fields).
9. **UI components:** `TransportBar` (Play/Stop, BPM, time signature, loop, metronome, count-in, two volume sliders, position) and `GroovePanel` (load, name, bars, warnings, error, notes the kit has no sound for).
10. **Manual check** with the Muldjord kit and a few MIDI grooves, then `docs/STATUS.md`.

## Out of scope for M2

Pattern editing and humanize (M3), the groove library and the Magenta note map (M4), song arrangement (M5), mixer and MIDI/WAV export (M6), tempo changes inside a file, swing, pause and resume, sync to an external clock, MIDI input.

## Risks and notes

- **Kits that are not GM-mapped:** grooves sound wrong or incomplete on them (on Muldjord the floor tom sits on 41 instead of 43). The kit warnings name the notes that have no sound. A mapping editor stays after the MVP.
- **UI rate:** the playhead is sent at most 30 times a second, so the WebView is not flooded. The display may lag the audio by up to one frame plus the device latency; that is fine for a bar and beat display.
- **Device latency:** a large buffer delays Play/Stop and BPM changes by one block. The audio device dialog from M1 is the place to lower it.

## Verification

- `ctest` and `pnpm test` are green; ASan/UBSan and RTSan report nothing.
- A groove loops without dropouts or drift at 60, 120 and 240 BPM and with buffer sizes from 64 to 2048 samples.
- Tempo changes while playing keep the groove in place; the metronome stays on the beat.
- Count-in plays exactly one bar, then the groove starts on beat one.
- Loop off plays the groove once and stops.
- Space starts and stops playback; Enter on a focused pad still plays it.
- The groove, the volumes and the switches are restored after a restart.
