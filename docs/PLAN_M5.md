# M5 Plan: Song arranger

Goal: turn grooves into songs. An arranger places clips of grooves on a timeline, groups them into sections, adds tempo and time signature changes, and plays the whole song. In the pattern editor, existing hits can be moved by dragging. Agreed with the user on 2026-12-23.

## Decisions

| Topic | Decision |
|---|---|
| Tempo and time signature | Both can change within a song, at bar lines and without ramps. The **Tempo** lane holds the song's tempo changes. The **Time** lane shows the time signature, which comes from the clips. The engine gets a tempo map and a time signature map. |
| Clips | As in design draft D. A clip is its own copy of a groove (edits change only this clip) and has its own length in bars: the groove loops until the length is reached. Optionally a **fill** replaces the last bars, and a **crash on the downbeat** adds a crash on its first beat. |
| What Play plays | It depends on the tab. In **Arranger**, Play plays the song from the playhead. In **Editor**, the clip or pattern being edited loops, as before. Loop in the song repeats the loop range, which is the whole song unless the user marks a range. |
| Placing clips | Free placement. Clips snap to bar lines and gaps are allowed: a gap plays silence (the metronome keeps running if it is on). A clip dropped onto another one shortens the covered clip, or replaces it if it is covered completely. |
| Sections | A section is a named range of bars with a type (Intro, Verse, Chorus, Bridge, Breakdown, Ending), coloured as in `docs/BRAND.md`. Moving, duplicating or removing a section takes the clips and tempo changes inside it along, so a whole chorus can be copied in one step. |
| Before M6 | The song lives only in memory, like the pattern. It is lost when the app quits, until projects come in M6. This is a known issue in `docs/STATUS.md`. |
| Moving hits | Several hits can be selected with a rectangle or with Shift-click and dragged together: horizontally in time, snapping to the grid, and vertically to another pad. The keyboard can do the same. |
| Pads | The pads light up with the hits of the groove or song that is playing (left open in the restyle). |

Defaults we set ourselves (not discussed separately; say so in the PR if one should change):

- **New song:** the app starts with an empty song ("Untitled song") that has a tempo of 120 BPM at bar 1. The song's tempo starts at the current transport tempo the first time a clip is placed.
- **Clip lengths:** a clip is placed with the length of its groove and can be 1 to 256 bars long. Its right edge can be dragged, snapping to bars, or the length can be typed in the inspector. If the length is not a multiple of the groove's length, the last pass is cut at the clip's end.
- **Fill:** "Fill at the end" picks a groove from the library (filtered to the part Fill, but any groove is allowed). Its copy replaces the last bars of the clip; a fill as long as the clip or longer is refused. "None" removes it.
- **Crash on the downbeat:** off by default. When on, it adds a crash 1 (note 49) at velocity 115 on the clip's first tick, unless the clip already has a crash there. Nothing is removed.
- **Time signature of a clip:** the clip uses its groove's time signature. A fill with a different time signature is refused. A gap keeps the time signature of the clip before it, or 4/4 at the song's start.
- **Tempo lane:** clicking the lane at a bar adds a tempo change there, with the tempo at that point. Changes can be dragged to another bar and edited or removed in the inspector. Bar 1 always has a tempo. In the Arranger tab the tempo field in the top bar shows the tempo at the playhead, and editing it changes the tempo change in force there. The time signature picker is disabled in the Arranger tab, because the time signature comes from the clips.
- **Playhead and transport in the song:** clicking the bar ruler sets the playhead. Play starts there; Stop sets the playhead back to where playback started. With loop off, playback stops at the end of the song. The count-in plays one bar in the time signature and tempo at the playhead. The loop range is set by dragging in the bar ruler and cleared with a double-click on it.
- **Switching tabs while playing:** switching between Editor and Arranger stops the transport, because the source changes. (The Mixer tab in M6 will keep the current source.)
- **Editing while playing** is allowed in both tabs. Playback continues at the same musical position, as with editing a pattern in M3.
- **Sections:** "Add section" adds a section over the selected clips, or over 8 bars at the playhead if nothing is selected. The name is the type plus a number ("Verse 2"), and it can be renamed in the inspector. Sections cannot overlap. Moving a section by dragging uses the same rule as clips (it covers what is at the target). **Duplicate** puts the copy directly after the section and pushes everything after it to the right. **Remove** deletes the section with its clips and tempo changes, and closes the gap.
- **Duplicate and Remove** act on the selection: the selected section, or else the selected clips. A duplicated clip goes directly after the original and covers what is there, as with placing clips.
- **New groove:** "+ New groove" asks for the number of bars (1 to 16, default 4, the current time signature) and places an empty clip at the playhead, or at the end of the song if a clip is there. Double-clicking an empty spot in the Grooves lane creates an empty clip that fills the gap, up to 4 bars. Both open the new clip in the editor.
- **Editing a clip:** "Open in editor" (or a double-click on the clip) opens the clip's groove in the Editor tab. The header names the clip and its start bar ("only this clip") and has a "Back to arranger" link. Edits change only this clip. Without an open clip, the editor shows the loose pattern of M3 and M4, as before.
- **Undo:** the arranger has its own history of 100 steps. Cmd/Ctrl+Z works on the song in the Arranger tab and on the pattern in the Editor tab. Editing a clip in the editor counts as one song step per editor visit.
- **Library and song:** in the Arranger tab a groove can be dragged from the library onto the Grooves lane, or added with an "Add to song" button in its row, which places it at the playhead. In the Editor tab, **Use** works as in M4. Previewing a groove while the song is the source works as in M4: the preview takes over the playback, and the song comes back when it ends.
- **Display:** in the Arranger tab the LED display shows `SONG` with the section and clip at the playhead ("VERSE 1 · GALLOP VERSE"), and the position counts bars from the song's start.
- **Zoom and follow:** 20px per bar by default, zoomable from 8 to 64px per bar. **Follow playhead** is on by default and scrolls the timeline while playing.
- **Limits:** a song has at most 1000 bars and 400 000 hits after the clips are expanded, and at most 500 tempo changes. Larger songs are refused with an error.
- **Moving hits:** a drag moves the selection by whole grid steps, so off-grid hits keep their offset. Holding Alt moves by single ticks. A moved hit that lands on a hit of the same pad at the same tick replaces it. The selection cannot be moved outside the pattern or the rows. One drag is one undo step.
- **Clicking in the grid:** a click on a cell without moving adds or removes hits, as in M3. A drag that starts on a hit moves the selection (the hit is selected first if it is not). A drag that starts on an empty spot draws a selection rectangle. Shift-click adds hits to the selection or removes them from it. Escape clears the selection; Delete or Backspace removes the selected hits; Cmd/Ctrl+A selects all hits.
- **Keyboard for hits:** Shift+arrow keys extend a rectangular selection from the cursor cell. Cmd/Ctrl+arrow keys move the selection (or the hits in the cursor cell, if nothing is selected) by one grid step or one row. The M3 keys keep working (arrows move the cursor, Enter adds or removes, Alt+Up/Down changes velocity).
- **Pad lights:** a pad lights up for 120 ms with each hit, brighter for louder hits. Pad clicks light it too. With `prefers-reduced-motion` the light switches on and off without fading.
- **Keyboard in the arranger:** the lanes are focusable. Left/Right move the selection between clips or sections, Alt+Left/Right move the selected clip or section by one bar, Shift+Alt+Left/Right change the clip's length, Enter opens the clip in the editor, Delete removes. The inspector holds every setting as a normal form control.

## Song model

The UI owns the song, as it owns the pattern while editing (`docs/PLAN_M3.md`). Every change goes to the store first; then the whole song goes to the engine.

```ts
interface Song {
  name: string;
  clips: Clip[]; // sorted by startBar, never overlapping
  sections: Section[]; // sorted by startBar, never overlapping
  tempoChanges: { bar: number; bpm: number }[]; // sorted, bar 0 always present
  loopRange: { startBar: number; endBar: number } | null;
}

interface Clip {
  id: string;
  startBar: number; // zero-based
  lengthBars: number;
  groove: Pattern; // its own copy: name, hits, length, time signature
  fill: Pattern | null;
  crashOnDownbeat: boolean;
}

interface Section {
  id: string;
  type: 'intro' | 'verse' | 'chorus' | 'bridge' | 'breakdown' | 'ending';
  name: string;
  startBar: number;
  lengthBars: number;
}
```

Bars are the unit on the timeline, because the bars of a song can have different lengths in ticks. Sections are only needed by the UI; the engine never sees them.

## Playback

- **Arrangement:** a pure engine function `arrangeSong` expands a song into an `Arrangement`: all hits in ticks from the song's start (clips looped and cut, fills put in, crashes added, gaps empty), a **time signature map** (the bar at which each time signature starts and its tick) and a **tempo map** (the tick at which each tempo starts). Converting bar ↔ tick ↔ sample uses these maps.
- **One timeline for both sources:** the sequencer plays an `Arrangement` in both tabs. A single groove becomes an arrangement with one time signature and the transport's tempo, so the editor loop and the song share the same timing code. The tempo field changes the transport tempo for a pattern and the tempo map for a song.
- **Timing:** the sample counter stays the master clock (`docs/PLAN_M2.md`). A tempo change starts a new tempo segment at its exact tick, as live tempo changes already do. Humanize looks ahead across tempo changes the same way. Block-size invariance and the drift tests extend to songs with tempo and time signature changes.
- **Start, loop and end:** playback starts at a bar; the loop range wraps back to its start bar; without loop, playback stops at the end of the song, as a groove does with loop off in M2.
- **Pad lights:** the audio thread writes the note and velocity of every played hit into a lock-free queue. The message thread collects them and sends them with the playhead event, at 30 Hz.

## Architecture

```
UI (React)                                    app (C++)                                  engine (C++)
Arranger ── setSong({...}) ─────────────────► validate ─► arrangeSong ─► Arrangement ───► DrumEngine::setArrangement
         ◄── reply ok / error
         ── setPlaySource('song'|'pattern') ► picks which arrangement plays ─────────────► DrumEngine
         ── setSongPosition(bar) ───────────► start bar ─────────────────────────────────► DrumEngine
PatternEditor ── setPattern({...}) ─────────► as in M3, as a one-groove arrangement
TopBar / Pads ◄── playhead event (30 Hz) ──── bar, beat, tick, song bar, hits since the last event
```

- **engine:**
  - `Arrangement` and `arrangeSong` (pure, with the limits), in `engine/src/song/`.
  - `Sequencer`: plays an `Arrangement` with its time signature and tempo maps, from a start bar, with a loop range; reports the position in the song.
  - `DrumEngine`: `setArrangement` with the same atomic handover and delayed freeing as grooves; the play source; the start bar; a lock-free queue of played hits for the pads.
- **app:** native functions `setSong` (validated JSON → song → `arrangeSong`), `setPlaySource` and `setSongPosition`; the playhead event gets the song bar and the played hits. The app keeps the last song and pattern so a preview can restore the right one.
- **ui:**
  - a `song` slice: the song, the selection, the playhead bar, zoom, follow and the song's undo history. All song edits are pure functions with their own tests: placing and covering clips, moving and resizing, duplicating, removing with and without closing the gap, sections with their content, tempo changes, fills and limits.
  - `features/arranger/`: `Arranger`, `ArrangerToolbar`, `BarRuler`, `SectionLane`, `GrooveLane`, `TempoLane`, `TimeLane`, `Playhead`, `ClipInspector`. Only the bars in view are rendered.
  - Drag and drop from the library with pointer events (not the HTML drag-and-drop API, which behaves differently in the WebViews of macOS and Windows).
  - editor: a selection in the `pattern` slice, with pure functions for selecting, moving with snapping, and replacing hits; `EditorHeader` names the open clip.
  - pads: a light per pad, driven by the hits in the playhead event.
  - the work area gets the tab **Arranger** next to **Editor**.

## Steps

Each step is test-first and lands as one or more small commits that pass the pre-commit hook.

1. **Arrangement:** `arrangeSong` with looping and cutting clips, fills, crashes on the downbeat, gaps, the time signature and tempo maps, bar ↔ tick conversion, and the limits.
2. **Sequencer: time signature map.** Play an arrangement whose bars have different time signatures; the groove path becomes a one-groove arrangement. The existing sequencer tests stay unchanged and green.
3. **Sequencer: tempo map.** Tempo changes at their exact tick, humanize across them, block-size invariance and no drift over a long song.
4. **Sequencer: start bar, loop range and song end**, the count-in at the start bar, and the position in the song.
5. **DrumEngine:** `setArrangement` with delayed freeing, the play source, the start bar, and the queue of played hits.
6. **App and bridge:** `setSong` with validation, `setPlaySource`, `setSongPosition`, the song position and hits in the playhead event, the preview restoring the song.
7. **Song slice:** the song model and every edit as pure functions, the undo history.
8. **Arranger screen:** the tab, the toolbar, the bar ruler with playhead and loop range, the lanes, zoom and follow, selection and keyboard, the inspector.
9. **Clips from the library:** dragging onto the Grooves lane, "Add to song", "+ New groove", the double-click on a gap.
10. **Clips in the editor:** "Open in editor", the header with "Back to arranger", edits flowing back into the clip, undo per tab.
11. **Top bar in the song:** the tempo at the playhead, the disabled time signature picker, the display with section and clip, stopping on tab switches.
12. **Moving hits:** selection by rectangle, Shift-click, keyboard and Cmd/Ctrl+A; moving by drag and keyboard with snapping, Alt for single ticks, replacing hits, one undo step per drag.
13. **Pad lights.**
14. **Manual check** with the Muldjord kit: build a song of about 3 minutes with every section type, tempo and time signature changes (including a 7/8 groove), fills and crashes; play it through with loop on and off, at several buffer sizes; edit clips while playing; move hits in the editor. Then `docs/STATUS.md`.

## Out of scope for M5

Saving and loading songs (M6), WAV and MIDI export of a song (M6), tempo ramps, linked clips that share their edits, copy and paste of hits between patterns, more than one Grooves lane, markers other than sections, swing, a song-level humanize per section.

## Risks and notes

- **The sequencer is the timing core.** Steps 2–4 change it for every playback. The existing tests (block-size invariance, one hour without drift, tempo changes, loop ends) must stay unchanged and green; new tests cover tempo and time signature changes at block boundaries and inside the humanize look-ahead.
- **Expanding songs on the message thread:** `arrangeSong` allocates and may take a few milliseconds for a long song. It runs on the message thread and hands the result over atomically, like grooves; at most one update per animation frame goes to the engine while dragging.
- **Copies use memory:** every clip copies its groove (at most 20 000 hits each). The limits keep a song under about 10 MB after expanding.
- **Drag and drop in the WebView:** pointer events with pointer capture behave the same on WKWebView and WebView2; a test with user-event covers the logic, and the manual check covers both platforms.
- **Clicks versus drags in the grid:** the 3px threshold that the tempo field uses keeps a click a click. Tests cover click-to-toggle, drag-to-move and the selection rectangle.

## Verification

- `ctest` and `pnpm test` are green; ASan/UBSan and RTSan report nothing.
- A song with tempo and time signature changes plays sample-accurately at several buffer sizes and does not drift over its length; the count-in and the song end behave as defined.
- The editor loop sounds exactly as before M5.
- Editing a clip changes only that clip; duplicating and removing sections take their clips and tempo changes along.
- Moving hits keeps their velocity and their offset from the grid; one drag undoes in one step.
- The pads light up in time with the hits of the editor loop and the song.
- The arranger stays responsive with a 1000-bar song.
