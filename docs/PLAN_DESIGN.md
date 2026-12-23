# Design Plan: Restyle

Goal: give the app the look of `docs/BRAND.md` (design draft D) before M5 adds new screens. Only the UI changes: no new features, no engine or bridge changes, except the window's minimum size. Agreed with the user on 2026-12-23.

## Decisions

| Topic | Decision |
|---|---|
| Tabs | The work area has the tab bar of draft D, but only **Editor** is shown. Arranger and Mixer get their tabs with M5 and M6. |
| Top bar | Transport buttons Stop, Play, Loop, Click and **Count-in** (raised buttons with a status LED). **Knobs** for groove volume, click volume, humanize timing and humanize velocity. |
| Knobs | A real rotary control of our own (see [Knob](#knob)), as in draft D, not a restyled range input. |
| Tempo and time signature | Edited **in the LED display**: click the tempo digits to type, or drag vertically or use the arrow keys; click the time signature to choose from a small popover. |
| Panels | "Load kit…" and the kit name go to the top of the pads column. The editor header shows the pattern name, the unsaved marker, "Open MIDI…" and "New pattern". The ping panel of M0 is shown only in debug builds. |

Defaults we set ourselves (not discussed separately; say so in the PR if one should change):

- **Fonts:** Inter and JetBrains Mono from the npm packages `@fontsource-variable/inter` and `@fontsource/jetbrains-mono` (SIL Open Font License), bundled by Vite into the UI build. The app already serves `.woff2` with the right MIME type.
- **Window:** minimum size 1280 × 720 (JUCE resize limits); it opens at 1440 × 900, or smaller if the screen is smaller.
- **Errors** (tempo out of range, transport actions) appear in the LED display's text line in `danger`, as `role="alert"`, instead of below the transport.
- **Pads column** sits on the right of the editor, 260px wide, as in draft D.
- **Library:** the M4 library moves into the 260px sidebar. The style filter becomes the segmented control of draft D; the part and time-signature filters become compact selects under it. Import and My grooves (rename, remove) keep working as in M4.

## Components

| Area | Component | Notes |
|---|---|---|
| Shell | `AppShell` | Top bar, library sidebar, work area with tabs, pads column. Replaces the stacked panels in `App.tsx`. |
| Top bar | `TopBar`, `TransportButton`, `LedDisplay`, `TempoField`, `TimeSignaturePicker`, `Knob` | Takes over the logic of `TransportBar` (Space to play, tempo check, error text). |
| Work area | `Tabs` | `role="tablist"`; one tab for now, ready for more. |
| Editor | `EditorHeader`, `PatternGrid`, `VelocityLane` | The header merges `GroovePanel` and `EditorToolbar`. Grid cells 22px with a 2px gap and a brighter line every beat. |
| Pads | `PadColumn`, `Pad` | The header holds `KitPanel`'s content. |
| Library | `GrooveLibrary`, `GrooveRow`, `LibraryFilters`, `ImportForm` | Restyled for the sidebar, with an LED dot on the groove that is previewing. |
| Base | `Button` | Variants `primary` (solid accent), `secondary` (raised), `hardware` (top bar). |

### Knob

- `role="slider"` with `aria-valuemin`, `aria-valuemax`, `aria-valuenow`, `aria-valuetext` (such as "72 %" or "±8 ms") and the label of the current slider, so tests and screen readers find it as before.
- Drag vertically (fine steps with Shift), mouse wheel, arrow keys, Page Up/Down for big steps, Home/End for the limits, double-click resets to the default value.
- 270° arc as in `docs/BRAND.md`; the value is shown as a tooltip while dragging or focused.

## Steps

Each step is its own commit; tests first wherever there is logic.

1. **Tokens and fonts:** the `@theme` block from `docs/BRAND.md` in `ui/src/index.css`, the two font packages, base styles (`base` background, Inter as default). Existing screens still work, in the new colours.
2. **`Knob`** with tests: keyboard, drag, wheel, double-click, ARIA values.
3. **Shell and tabs:** `AppShell` and `Tabs`, the panels moved into it unchanged; window size limits in `app/src/MainComponent.cpp` and `app/src/Main.cpp`.
4. **Top bar:** transport buttons, LED display with `TempoField` and `TimeSignaturePicker`, the four knobs, errors in the display; `TransportBar` and `VolumeSlider` are removed.
5. **Library sidebar:** restyle of the M4 library.
6. **Editor:** `EditorHeader` (from `GroovePanel` and `EditorToolbar`), grid and velocity lane restyled.
7. **Pads column:** `PadColumn` with the kit loader; the ping panel only in debug builds.
8. **Status and screenshots:** `docs/STATUS.md`; screenshots at 1280 × 720 and 1440 × 900 in the PR.

## Tests

- All UI tests stay green. Where a control changes its role, the test changes with it, and the PR lists each such change with its reason. Known ones: Loop, Metronome and Count-in become toggle buttons (`aria-pressed`) instead of checkboxes; the volume and humanize sliders become `Knob`s (still `role="slider"`, same names).
- New tests for `Knob`, `TempoField`, `TimeSignaturePicker`, `Tabs` and the debug-only ping panel.
- No engine changes, so the C++ tests are untouched; the window limits are checked by hand.

## Out of scope

Arranger and Mixer screens (M5, M6), moving hits in the editor (M5), the final name and logo (M7), a light theme, animations beyond the glows of `docs/BRAND.md`.

## Risks and notes

- **Controls change roles:** the toggle buttons and knobs change how tests find them. Keeping the accessible names the same keeps those changes small.
- **Fixed sizes vs. the minimum window:** at 1280px the editor area is 1280 − 260 (library) − 260 (pads) = 760px wide. Two bars of 16 steps need about 770px (22px cells, 2px gaps) plus the row labels, so at the minimum size the grid scrolls horizontally; at 1440px two bars fit. Longer patterns always scroll.
- **Fonts in the WebView:** checked in the release build, which serves the UI through the resource provider.

## Verification

- `pnpm lint`, `pnpm typecheck`, `pnpm test` and the hook are green; CI is green.
- The app runs at 1280 × 720 and at full screen without overlap or clipping; it can be used with the keyboard alone (tab order, focus ring, knobs, tempo, time signature).
- The text and background pairs keep the contrast listed in `docs/BRAND.md`.
- The user compares the app with design draft D.
