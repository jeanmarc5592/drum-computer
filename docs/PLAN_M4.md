# M4 Plan: Groove library

Goal: find grooves instead of programming them. A browser lists shipped and imported grooves by style and song part, plays them in the current tempo, and puts the chosen one into the editor. Agreed with the user on 2026-12-21.

## Decisions

| Topic | Decision |
|---|---|
| Magenta grooves | A tool in the repo picks rock and punk 4/4 performances from the Magenta Groove MIDI Dataset (CC BY 4.0), cuts beats into 4-bar loops and fills into 1-bar pieces, and maps the notes to GM. The feel stays: nothing is quantized. The credit goes into the app and the repo. |
| Own metal grooves | Written in a compact text format in the repo. The same tool turns them into MIDI files, so every groove can be reviewed in a diff and rebuilt. The user checks them by ear. |
| Library and import | Shipped grooves are sorted by style and song part and described by a JSON index (name, style, part, tempo, time signature, bars, source), with search and filters. Importing copies MIDI files into a user folder that shows up as **My grooves**; style and part are chosen when importing. |
| Preview | Clicking a groove plays it in a loop in the current tempo, in place of the editor pattern. The pattern, including unsaved changes, stays in the UI and comes back when the preview ends. **Use** loads the groove into the editor. |

Defaults we set ourselves (not discussed separately; say so in the PR if one should change):

- **Styles:** Rock, Punk and Metal for the shipped grooves. Imported grooves can use these or a style name of their own.
- **Song parts:** Intro, Verse, Chorus, Bridge, Breakdown, Fill and Ending. Each Magenta clip gets its part in the curation list (for example lighter hi-hat beats as Verse, crash or ride beats as Chorus).
- **Amount:** about 100 Magenta clips and about 50 metal grooves (double kick, blast beats, half-time, gallops, d-beat, fills), all in 4/4 except a few metal grooves in 3/4, 6/8 and 7/8.
- **Note map for Magenta** (Roland TD-11 → the twelve GM pads of M1): 36 → 36; 38, 40, 37 → 38; 48, 50 → 48; 45, 47 → 45; 43, 58 → 43; 42, 22 → 42; 44 → 44; 46, 26 → 46; 49, 55 → 49; 57, 52 → 57; 51, 59, 53 → 51. Unlike the simplified map on the dataset page, this keeps the pedal hi-hat, the second crash and both rack toms apart, because the pads have them. Hi-hat pedal position (CC 4) is dropped.
- **Shipping:** the generated MIDI files and the index are committed in `grooves/` and embedded in the app as binary data, like the UI. They are small (a few hundred kB), and no install path is needed on either platform.
- **Tempo:** the preview and **Use** keep the current tempo; the time signature follows the groove. "Choose groove…" from a file keeps the M2 behaviour (tempo from the file). The index shows each groove's original tempo.
- **Preview and transport:** if the transport is stopped, a preview starts it and ending the preview stops it again. If it is playing, the preview takes over at the same position, as when loading a groove in M2. Escape or a second click on the groove ends the preview.
- **Import:** "Import MIDI…" accepts several files at once. Each file is checked with the M2 reader (same limits) before it is copied, and a file that fails is reported and skipped. The name is the file name; it can be renamed in My grooves. Imported grooves can be removed again from My grooves (with confirmation); shipped ones cannot.
- **Search:** the search field matches name, style and part; the filters are style, part and time signature. Results are sorted by style, part and name.

## Groove tool

A small command-line target, `GrooveTool`, built from the engine code so that the MIDI reading and writing is the same code the app uses:

- `groovetool magenta <zip folder> <curation.json> <out>`: reads the listed Magenta files, checks the zip's SHA-256, maps the notes, cuts the listed bars and writes one MIDI file per clip.
- `groovetool compile <grooves/metal/*.groove> <out>`: turns text definitions into MIDI files.
- `groovetool index <out>`: writes `grooves/library.json` from the generated files and their metadata.

The dataset zip (3.1 MB, `groove-v1.0.0-midionly.zip`) is downloaded by hand into `kits/` (ignored by git); only the curation list, the text definitions and the generated files are committed. A Catch2 test compiles every committed `.groove` file and compares the result and the index with the committed files, so they cannot drift apart; it runs in the pre-commit hook and in CI without changing the workflow. The Magenta clips cannot be rebuilt there (the dataset is not in the repo); their test checks that each clip loads and uses only the twelve pads.

**Text format** (one groove per file, one row per pad, one character per grid step):

```
name: Blast beat (traditional)
style: Metal
part: Chorus
bpm: 210
time: 4/4
grid: 1/16

ride  x.x.x.x.x.x.x.x.
snare .x.x.x.x.x.x.x.x
kick  x.x.x.x.x.x.x.x.
```

`x` is a normal hit (velocity 100), `X` an accent (120), `o` a soft hit (70), `g` a ghost note (40) and `.` a rest. A row longer than one bar continues into the next bars; `grid` also takes the triplet values of M3. The parser and the Magenta cutting are pure engine functions with their own tests.

## Library

- **Index:** `library.json` lists each groove with an id, name, style, part, original tempo, time signature, bars, source (`magenta`, `own` or `user`) and file. The shipped index is read from the binary data; My grooves has its own index in the user's app data folder next to the settings.
- **Credit:** an "About the grooves" note in the library names the Magenta Groove MIDI Dataset, its license (CC BY 4.0) and the paper (Gillick et al., "Learning to Groove with Inverse Sequence Transformations", ICML 2019). `grooves/ATTRIBUTION.md` and the README say the same.

## Architecture

```
UI (React)                                   app (C++)                                 engine (C++)
GrooveLibrary ── listGrooves() ───────────►  shipped index (binary data) + My grooves
              ◄── grooveLibrary event ─────  entries (no hits)
              ── previewGroove(id) ───────►  read MIDI ─► Groove ──────────────────────► DrumEngine::setGroove
              ── stopPreview() ───────────►  restores the editor pattern ─────────────► DrumEngine::setGroove
              ── useGroove(id) ───────────►  read MIDI ─► grooveState (hits) as in M3
              ── importGrooves(style, part)► FileChooser ─► check ─► copy ─► index
              ── renameGroove / removeGroove(id) ─► My grooves index
```

- **engine:** the text-format parser, the Magenta note map and the cutting of a groove into clips, all as pure functions; no change on the audio thread. The preview reuses `DrumEngine::setGroove`.
- **app:** a `GrooveLibrary` class that loads the shipped index, keeps the My grooves folder and index, and reads groove files by id. Native functions `listGrooves`, `previewGroove`, `stopPreview`, `useGroove`, `importGrooves`, `renameGroove` and `removeGroove`, all validated. While a preview plays, the app keeps the last pattern from `setPattern` and sends it to the engine again when the preview ends.
- **ui:** a `library` slice (entries, search, filters, the previewed id), and `features/library/` with `GrooveLibrary`, `GrooveList`, `LibraryFilters` and `ImportForm`. The filtering and sorting are pure functions with their own tests. **Use** with unsaved changes asks first, like "Choose groove…" in M3.
- **tools:** `tools/groovetool/` with the CLI; the curation list in `grooves/magenta/curation.json`, the metal definitions in `grooves/metal/`.

## Steps

Each step is test-first and lands as one or more small commits that pass the pre-commit hook.

1. **Text format:** parser for `.groove` files (header, rows, velocity characters, triplet grids, odd time signatures), errors with line numbers.
2. **Magenta map and cutting:** the TD-11 → GM note map, cutting a groove into bar ranges (hits keep their exact offset), dropping CC 4.
3. **GrooveTool:** `compile`, `magenta` (with the SHA-256 check) and `index`; the test that the generated files match.
4. **Metal grooves:** about 50 definitions, generated and indexed.
5. **Magenta curation:** pick about 100 rock and punk clips, generate and index them, add the credit.
6. **App library:** binary data, `GrooveLibrary` with the shipped index and My grooves, the native functions, import with checks.
7. **Preview:** preview and restore in the app, transport start and stop, the `previewing` state in `grooveState`.
8. **Bridge and UI:** message types, the library slice, the browser with search and filters, preview, **Use**, import, rename and remove, the credit note.
9. **Manual check** with the Muldjord kit: listen through the metal grooves and a sample of the Magenta clips, preview while editing, import a few DAW files. Then `docs/STATUS.md`.

## Out of scope for M4

Saving the editor pattern directly into My grooves (use "Save as MIDI…" and import), folders inside My grooves, tags of one's own, tap-to-find (a non-goal), dragging grooves into a song (M5), favourites and ratings, grooves in other time signatures from Magenta.

## Risks and notes

- **Cutting live performances:** drummers drift slightly against the click. Cutting at bar lines can leave a hit just before the cut that belongs to the next bar. The cutter moves hits within a 32nd note before a bar line into the following clip, and the curation picks segments without tempo changes or count-ins.
- **Repo size and licences:** only the generated clips and a curation list are committed, not the dataset. Each clip's index entry records its source file, so the credit is traceable.
- **Quality of the metal grooves** depends on listening. The tool makes changes cheap: edit the text, rebuild, listen again.
- **Preview and the editor:** the preview must never overwrite the pattern in the UI. The UI keeps the pattern; the app only restores what it last received, and the tests cover preview → stop and preview → use → undo.

## Verification

- `ctest` and `pnpm test` are green; ASan/UBSan and RTSan report nothing.
- The generated metal grooves and the index match a fresh run of the tool.
- Every shipped groove loads, plays and saves without errors; its notes all hit one of the twelve pads.
- Preview while editing never loses the edited pattern, and the transport ends in the state it had before the preview.
- An imported file shows up in My grooves with the chosen style and part, survives a restart and can be removed.
- The library stays responsive with all shipped grooves and a few hundred imported ones.
