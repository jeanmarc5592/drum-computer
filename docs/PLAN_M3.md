# M3 Plan: Pattern editor

Goal: build and edit your own beats in a drum grid with per-hit velocity, make them sound less mechanical with humanize, and save them as MIDI files. Agreed with the user on 2026-12-21.

## Decisions

| Topic | Decision |
|---|---|
| Grid | Selectable resolution: 1/8, 1/16, 1/32, 1/8 triplets and 1/16 triplets. Hits stay stored in ticks (960 per quarter note), so off-grid hits from imported grooves keep their position and can still be edited. |
| What gets edited | The loaded MIDI groove, or a new empty pattern. **Save as MIDI…** writes a `.mid` file. Projects come in M6. |
| Velocity | Clicking a cell adds or removes a hit at a default velocity. A velocity lane under the grid shows the hits of the selected row as bars that can be dragged up and down, as in DAWs. |
| Humanize | Live and non-destructive: timing and velocity vary a little on every loop pass. The stored pattern and the saved file stay exact. |

Defaults we set ourselves (not discussed separately; say so in the PR if one should change):

- **Rows:** the twelve GM pads of M1, cymbals at the top and the kick at the bottom, as in drum editors. A note in the pattern that is not one of them gets its own row, labelled with its number. Rows the kit has no sound for are dimmed but stay editable.
- **Clicking a cell:** if the cell holds hits of that row, they are removed. Otherwise one hit is added at the start of the cell. The default velocity is 100.
- **New pattern:** "New pattern" asks for the number of bars (1 to 16, default 2) and uses the current time signature. The name is "Untitled".
- **Pattern length:** bars can be added and removed at the end (1 to 64 bars). Removing bars deletes the hits in them.
- **Undo and redo:** Cmd/Ctrl+Z and Shift+Cmd/Ctrl+Z, for up to 100 edits. Loading or creating a pattern clears the history.
- **Unsaved changes:** the groove panel marks an edited pattern. Loading another groove or creating a new pattern while there are unsaved changes asks for confirmation. There is no warning on quit in M3 (see "Out of scope").
- **Humanize:** two sliders, **Timing** and **Velocity**, both 0 to 100 %, off by default. At 100 % the timing varies by up to ±20 ms and the velocity by up to ±20 %. Small deviations are much more likely than large ones. The metronome and the count-in stay exact. Both values are saved with the other settings.
- **Saving:** the file gets the current tempo and the pattern's time signature, channel 10, 960 ticks per quarter note, and note-offs a 32nd note after each hit. After saving, the groove takes the file's name and loads again on the next start.
- **Editing while playing** is allowed. The groove continues at the same position, as with loading a groove in M2.
- **Limits:** at most 64 bars and 20 000 hits per pattern. The MIDI reader rejects larger files with an error.

## Editor

- **Grid:** SVG, rendered only for the bars in view, with horizontal scrolling. Beats and bar lines are drawn stronger than grid lines. Hits are drawn at their real position, so off-grid hits show where they sit within a cell, and their brightness shows their velocity.
- **Playhead:** a line that moves with playback. To make it smooth, the `playhead` event gets the position in ticks and is sent at 30 Hz while playing, not only when the beat changes.
- **Keyboard:** the arrow keys move a cell cursor, Enter adds or removes a hit, and Up/Down with Alt changes the velocity of the hits in the cursor cell. Space stays Play/Stop.
- **Velocity lane:** shows the hits of the selected row (the row with the cursor, or the row last clicked). Dragging a bar sets the velocity (1 to 127). While dragging, at most one pattern update per animation frame goes to the engine.

## Humanize

- **Deterministic random:** each hit's deviation comes from a hash of (seed, loop pass, hit index), not from a running random generator. Different loop passes sound different, but the output stays the same for every block size and the tests stay exact.
- **Distribution:** the sum of two uniform random values (a triangular distribution), scaled by the amount and clamped to the maximum. Small deviations are the most likely.
- **Early hits:** a hit can sound before its grid position. The sequencer therefore looks ahead by the maximum shift (20 ms) and keeps shifted hits that fall into a later block in a small fixed-size queue, so it does not allocate on the audio thread.
- **Velocity:** the deviation is applied to the MIDI velocity and clamped to 1 to 127, before the sampler picks the velocity layer.

## Architecture

```
UI (React)                                 app (C++)                           engine (C++)
PatternEditor ── setPattern({...}) ──────► validate ─► Groove ──────────────► DrumEngine::setGroove (as in M2)
  (owns the pattern while editing,         ◄── reply ok / error
   undo history)
GroovePanel ─── saveGroove() ────────────► FileChooser ─► MidiGrooveWriter ──► .mid file
            ◄── grooveState event ───────  name, hits, length, time signature, edited
TransportBar ── updateTransport({humanizeTiming, humanizeVelocity}) ────────► atomics ─► Sequencer
            ◄── playhead event (30 Hz) ─── bar, beat, tick
```

- **Who owns the pattern:** while editing, the UI owns it: every edit changes the store first, then the whole pattern goes to the engine with `setPattern`. C++ validates it, builds a `Groove` and hands it over to the audio thread. `setPattern` replies only with ok or an error; it sends no `grooveState` back, so an echo can never overwrite an edit in progress. `grooveState` is sent when a groove is loaded or saved and now includes the hits, the length in ticks and the time signature.
- **engine:**
  - `MidiGrooveWriter`: `Groove` plus tempo → MIDI file bytes. Tested by reading the bytes back with `MidiGrooveReader`.
  - `Sequencer`: humanize, with the look-ahead and the queue for shifted hits.
  - `DrumEngine`: two more atomics for the humanize amounts; the play position includes the tick within the groove.
- **app:** native functions `setPattern` and `saveGroove`; `updateTransport` gets `humanizeTiming` and `humanizeVelocity`. The app keeps the current pattern so it can save it, and saves the humanize settings.
- **ui:** a `pattern` slice (the pattern, the grid resolution, the cursor, the selected row and the undo history); the editor in `features/editor/`: `PatternEditor`, `PatternGrid`, `VelocityLane` and `EditorToolbar`. The grid logic (cells, hits in a cell, adding, removing, resizing) is pure functions with their own tests.

## Steps

Each step is test-first and lands as one or more small commits that pass the pre-commit hook.

1. **MIDI writer:** `MidiGrooveWriter`, round trip through the reader, the hit limit in the reader.
2. **Humanize in the sequencer:** deterministic deviations, triangular distribution, look-ahead and queue for early hits, velocity clamping. Block-size invariance and "off means exact" tests, plus a test that loop passes differ.
3. **DrumEngine and position:** humanize atomics, the tick in the play position, RTSan.
4. **App:** `setPattern` with validation, `saveGroove` with the save dialog, the extended `grooveState`, humanize settings saved and restored, `playhead` with ticks at 30 Hz.
5. **Bridge:** the new message types on both sides.
6. **Grid logic and pattern slice:** pure grid functions, the slice with undo and redo, `setPattern` calls throttled to one per animation frame.
7. **Grid component:** rows, cells, off-grid hits, velocity brightness, playhead, cursor and keyboard, scrolling.
8. **Velocity lane, toolbar and groove panel:** resolution, bars, new pattern, undo and redo, save, the unsaved-changes mark and confirmation, and the humanize sliders in the transport bar.
9. **Manual check** with the Muldjord kit: program a beat, edit an imported groove, save it and load it again, listen to humanize. Then `docs/STATUS.md`.

## Out of scope for M3

Copy and paste, selecting several hits, note lengths, swing, flams and rolls as their own tools, a warning on quit with unsaved changes (comes with projects in M6), the groove library (M4), song arrangement (M5), a mapping editor for kits that are not GM-mapped.

## Risks and notes

- **Early humanized hits** are the trickiest part of the audio code. The look-ahead must not move a hit across the loop end twice or lose it when the tempo changes; the sequencer tests cover both.
- **Grid size:** 64 bars at 1/32 are more than 24 000 cells. Rendering only the visible bars keeps the WebView fast. If SVG turns out too slow, the grid can move to a canvas without changing the slice or the grid logic.
- **Update rate:** dragging velocities or clicking quickly sends many `setPattern` calls. Throttling to one per animation frame keeps the engine and the audio thread calm; each call replaces the whole groove, which is fine at 20 000 hits.
- **Imported grooves with odd timing** (live-played files) have hits between grid lines. Clicking such a cell removes those hits; the grid shows them at their real position, so it is clear what a click will do.

## Verification

- `ctest` and `pnpm test` are green; ASan/UBSan and RTSan report nothing.
- A beat programmed from scratch plays as drawn at every grid resolution, including triplets.
- An imported groove keeps its feel after editing a few hits and saving.
- A saved file loads again in the app and in a DAW with the same hits, tempo and time signature.
- With humanize at 0 the output is identical to M2; turned up, the groove varies from pass to pass without drifting, and the metronome stays exact.
- Editing while playing never stops or jumps the playback.
- Undo and redo restore every edit, and the editor stays responsive with a 64-bar pattern at 1/32.
