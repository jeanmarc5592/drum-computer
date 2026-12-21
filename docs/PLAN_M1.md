# M1 Plan: Make sound

Goal: load an SFZ drum kit and play it by clicking pads in the UI. Velocity layers, round-robin and the hi-hat choke work. Agreed with the user on 2026-12-21.

## Decisions

| Topic | Decision |
|---|---|
| SFZ scope | Drum core subset (see below). Unknown opcodes and headers produce one warning each; the kit still loads. |
| Sample loading | All samples are decoded into RAM when the kit loads. No disk streaming in M1. The engine interface must allow adding streaming later. |
| Sample formats | WAV, AIFF and FLAC through JUCE's audio formats. |
| Audio device | JUCE's `AudioDeviceSelectorComponent` in a native dialog, opened from the web UI. A custom web UI may replace it later. |
| Look | Functional, accessible pads with the placeholder `@theme` tokens. `docs/BRAND.md` is decided before M3. |
| Pads | Fixed General MIDI pads (list below). Pads without a matching region in the kit are disabled. A mapping editor for non-GM kits comes later. |
| Velocity | From the click position: the bottom edge of a pad is soft (1), the top edge is loud (127). Keyboard activation (Enter/Space) plays velocity 100. |
| Kit selection | Native file dialog for a `.sfz` file. The path is saved in the app settings and the kit loads automatically on the next start. |
| Local test kits | Not committed (`kits/` is in `.gitignore`). Start with the **Salamander Drumkit** (~370 MB, CC-BY-SA 3.0); check with **Big Rusty Drums** by Karoryfer (~2.3 GB, CC0) before M1 is done. Automated tests use tiny synthetic kits generated in test code. |

## SFZ subset

- **Headers:** `<control>`, `<global>`, `<master>`, `<group>`, `<region>`. Opcodes inherit control → global → master → group → region; a lower level overrides a higher one.
- **Preprocessor:** `#define $NAME value`, `#include "file.sfz"` (relative to the kit folder, as in sfizz, with a depth limit to stop include cycles), comments `//` and `/* */`. As in ARIA and sfizz, directives may follow a header or each other on one line, and a define's name and value are single words.
- **Paths:** `default_path` (in `<control>`), `sample` relative to the `.sfz` file. Backslashes are treated as path separators. Sample names may contain spaces. `sample=*silence` is a region that plays nothing (used for chokes); other generated samples skip their region.
- **Mapping:** `key` (sets `lokey`, `hikey` and `pitch_keycenter`), `lokey`, `hikey`, `pitch_keycenter`, `pitch_keytrack`; note names (`c4`, `f#2`) as well as numbers.
- **Velocity:** `lovel`, `hivel`, `amp_veltrack`, `amp_velcurve_N`.
- **Round-robin:** `seq_length`, `seq_position`, `lorand`, `hirand`.
- **Choke:** `group`, `off_by`, `off_mode` (`fast` and `normal`).
- **Sound:** `volume`, `amplitude`, `pan`, `tune`, `transpose`, `ampeg_release`.
- **Controllers** (added after M1's first kit tests, see below): `set_ccN` and `set_hdccN` (in `<control>`), `locc`/`hicc`, `amplitude_onccN`, `amplitude_curveccN`, `pan_onccN`, `pan_curveccN`.
- **Accepted without effect:** `label_ccN`, `loop_mode=one_shot` and `no_loop` (every region plays its sample once).

`amp_veltrack` and `pitch_keytrack` were added to the agreed list because SFZ's default values for them change how kits sound (velocity gain and pitch), so they must be honoured to play kits correctly.

### Behaviour notes

- **Round-robin counter:** each region counts the note-ons that fall in its key and velocity range; it plays when `count % seq_length + 1 == seq_position`.
- **Random:** one random value in [0, 1) per note-on; a region plays when `lorand <= value < hirand`.
- **Velocity gain:** SFZ default curve (with `amp_veltrack=100`: gain = (velocity / 127)²), replaced by linear interpolation between the `amp_velcurve_N` points when they are set.
- **Pitch:** the playback rate combines the sample's sample rate vs. the device rate, `tune`, `transpose` and `(note - pitch_keycenter) * pitch_keytrack`. Linear interpolation in M1; a better interpolator can be added later.
- **Choke:** a note-on in group G releases every playing voice whose region has `off_by=G`. `off_mode=fast` fades out over a fixed short time (about 5 ms) instead of cutting, to avoid clicks; `off_mode=normal` uses `ampeg_release`.
- **Pan:** constant-power pan law; mono samples are placed with `pan`, stereo samples are balanced.
- **Regions that cannot play in M1:** regions with a `trigger` other than `attack` (release samples and the like) are skipped, with one warning per kit.
- **Controllers:** there is no MIDI input, so every controller keeps its default value: `set_ccN`/`set_hdccN`, otherwise 0, except CC 7 (100), CC 10 (centre) and CC 11 (127), as in sfizz. Extended controllers (128–511) are 0. At these values `locc`/`hicc` decide whether a region plays (one warning per kit), so exactly one variant of a controller-switched sound plays. `amplitude_onccN` contributions multiply and `pan_onccN` contributions add, through the built-in curves 0–6 (linear, bipolar, inverted, inverted bipolar, x², √x, √(1−x)); custom `<curve>` headers are not supported. Real kits such as the Muldjord kit mix their microphones this way.
- **Errors:** a missing sample file skips its region with a warning. A kit with no playable region is an error. Parse errors report file and line.

## GM pads

| Pad | Note |
|---|---|
| Kick | 36 |
| Snare | 38 |
| Hi-hat closed | 42 |
| Hi-hat pedal | 44 |
| Hi-hat open | 46 |
| Tom 1 | 48 |
| Tom 2 | 45 |
| Floor tom | 43 |
| Crash 1 | 49 |
| Crash 2 | 57 |
| Ride | 51 |
| China | 52 |

The list is defined once on each side (`engine` and `ui/src/…`) and kept in sync by tests on both sides.

## Architecture

```
UI (React)                         app (C++)                           engine (C++)
PadGrid ── triggerPad(note,vel) ─► validate ─► SPSC FIFO ───────────► Sampler::renderBlock  (audio thread)
KitPanel ── chooseKit() ─────────► FileChooser ─► KitLoader thread ─► SfzParser + sample decoding
         ◄── kitState event ────── progress / ready / error / warnings
         ── openAudioSettings() ─► AudioDeviceSelectorComponent dialog
```

- **engine:**
  - `SfzParser`: text → kit description (regions with resolved opcodes, warnings). Pure, no file system access; includes are resolved through an injected file reader so it can be tested with strings.
  - `KitLoader`: kit description → `Kit` (regions plus decoded sample buffers in memory) on a background thread, with progress reporting and cancellation.
  - `RegionSelector`: (note, velocity, round-robin state, random value) → regions to play.
  - `Voice` and `Sampler`: a fixed pool of **64 voices** allocated in `prepare`. When the pool is full, the oldest voice is stolen with a short fade. `Sampler::renderBlock` is marked `[[clang::nonblocking]]`.
- **Threads:**
  - Pad events go from the message thread to the audio thread through a single-producer/single-consumer FIFO. In M1 they apply at the start of the next block; sample-accurate timing comes with the sequencer in M2.
  - A loaded kit is handed to the audio thread with farbot `RealtimeObject`. On a kit change all voices fade out, and the old kit is freed on the message thread once the audio thread no longer uses it.
- **app:** `AudioDeviceManager` with our own `AudioIODeviceCallback` that calls `DrumEngine::process` (`AudioSourcePlayer` takes a lock in the audio callback); settings (kit path, audio device state as XML) in `juce::PropertiesFile`; native functions `chooseKit`, `triggerPad`, `openAudioSettings`; event `kitState` (status `idle | loading | ready | error`, kit name, progress, available notes, warnings, error message). All arguments from JS are validated.
- **ui:** a `kit` slice in the store (mirrors `kitState`), `KitPanel` (choose kit, progress, warnings, audio settings button) and `PadGrid`/`Pad` in `features/kit/`; message types in `bridge/messages.ts`.

## Steps

Each step is test-first and lands as one or more small commits that pass the pre-commit hook.

1. **Dependencies:** add farbot via CPM (pinned commit); compile a smoke test in `EngineTests`.
2. **SFZ lexer/parser:** headers, opcodes, comments, values with spaces, note names; parse errors with line numbers.
3. **Preprocessor:** `#define`, `#include` with an injected file reader and an include depth limit.
4. **Opcode resolution:** inheritance across header levels into flat region structs; defaults; warnings for unknown opcodes; `default_path` and sample path handling.
5. **Region selection:** key/velocity ranges, `seq_length`/`seq_position`, `lorand`/`hirand`.
6. **Velocity and pitch math:** velocity gain (default curve, `amp_veltrack`, `amp_velcurve_N`), playback rate, pan law.
7. **Voice:** sample playback with linear interpolation, gain, pan, release and fast fade; sample-accurate tests on synthetic buffers.
8. **Sampler:** voice pool, stealing, choke groups (`group`/`off_by`/`off_mode`), event FIFO, `renderBlock`.
9. **Kit loader:** decode WAV/AIFF/FLAC into memory on a background thread, progress, cancellation, missing-file warnings. Tests write synthetic sample files to a temporary folder.
10. **Golden test and benchmark:** render a fixed hit sequence on a synthetic kit offline and compare it with `tests/golden/` within an RMS/max-abs tolerance (regenerated only with an explicit flag). Benchmark 64 voices at common block sizes. RTSan covers the render path.
11. **App audio:** `AudioDeviceManager`, a lock-free audio callback, the device dialog, saving and restoring the device state.
12. **App kit loading:** `chooseKit`, `KitLoader` on a background thread, `RealtimeObject` hand-over, the `kitState` event, saving the kit path and loading it on start.
13. **Bridge:** `triggerPad` with validation, message types in `messages.ts` and the C++ mirror.
14. **UI kit slice and KitPanel:** status, progress, warnings, error display, audio settings button.
15. **UI pads:** `PadGrid` with the GM list, disabled pads, velocity from the click position, keyboard activation.
16. **Manual check with the local test kits, then `docs/STATUS.md`.**

## Out of scope for M1

Disk streaming, sequencer and transport (M2), MIDI input, mixer (M6), mapping editor for non-GM kits, keyboard shortcuts for pads, a custom audio settings UI, the brand look, ASIO.

## Risks and notes

- **RAM:** samples are kept as 32-bit float. A 2.3 GB kit of 24-bit files needs about 3 GB of RAM. Acceptable for the MVP; streaming or 16-bit storage can come later.
- **Pad latency:** clicks go through the WebView, so they are not tight enough to play live. That is fine for testing kits; live MIDI input is not in the MVP.
- **ASIO** on Windows needs Steinberg's ASIO SDK. M1 uses WASAPI/DirectSound; whether and how to add ASIO is decided later.
- **Windows** is only built in CI so far; the audio path is checked there manually once a Windows machine is available.

## Verification

- `ctest` and `pnpm test` are green; ASan/UBSan and RTSan report nothing.
- The Salamander Drumkit loads with a progress display and lists its warnings; all available pads play.
- Soft and hard clicks select different velocity layers; repeated hits cycle round-robin samples.
- Hi-hat open is choked by hi-hat closed and pedal.
- Changing the audio device or buffer size in the dialog keeps the sound working; the device and the kit are restored after a restart.
- Big Rusty Drums loads and plays.
