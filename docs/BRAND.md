# Brand and Look

**Status: agreed with the user on 2026-12-23** (design draft D). The UI has not been restyled yet: that happens in its own pull request before M5. Change this look only after agreeing it with the user.

## Direction

- **Dark only.** There is no light theme.
- **Modern, with hardware accents.** Flat, calm work areas (editor grid, arranger timeline, mixer). The top bar looks like the front of a drum machine, with raised buttons, an LED display and knobs. Use the hardware look only there and for the mixer's faders and meters, not everywhere.
- **One accent colour: ember orange.** It marks what is active, selected or playing. Everything else is neutral grey, so the accent stays meaningful.
- Audience: rock and metal musicians. The app should feel solid and direct, not playful.

## Name and logo

The working name is **Drum Computer**, set in capitals with wide letter spacing (`DRUM COMPUTER`, 0.2em) and the tag line `ROCK / METAL` below it in mono. The final name and logo are decided by M8.

## Colour

All colours are Tailwind tokens (see [Tailwind tokens](#tailwind-tokens)). Use a token, never a raw hex value in a component.

### Neutrals

| Token | Value | Use |
|---|---|---|
| `base` | `#0A0A0C` | App background |
| `well` | `#060607` | Sunken areas: LED display, search fields |
| `canvas` | `#0E0E11` | Background of the tabbed work area |
| `surface` | `#111114` | Side panels: groove library, pads column |
| `panel` | `#141417` | Toolbars, inspector, cards inside the work area |
| `surface-raised` | `#1C1C20` | Buttons, empty grid cells, clips |
| `line` | `#24242A` | Dividers between areas |
| `line-strong` | `#34343B` | Button and input borders |
| `grid-beat` | `#66666F` | Beat lines in the editor grid and the velocity lane |
| `grid-shade` | `#26262B` | Empty cells of every other beat in the editor grid |
| `ink` | `#ECECEE` | Main text and icons |
| `ink-soft` | `#C4C4CC` | Secondary text, links, bar numbers |
| `ink-muted` | `#A1A1AA` | Labels, meta text |
| `ink-faint` | `#8B8B94` | Hints, lowest-priority text. Nothing dimmer is used for text. Also the bar lines in the editor grid and the velocity lane |

### Accent

| Token | Value | Use |
|---|---|---|
| `accent` | `#FF7A1A` | Active and selected state: hits in the grid, the selected clip's border, the active tab's border, focus ring, fader fill |
| `accent-soft` | `#FF9A4D` | Text on `accent-bg`, such as the active tab label |
| `accent-bg` | `#2A1A0E` | Background of a selected or pressed item |
| `on-accent` | `#140A02` | Text on a solid `accent` background |
| `led` | `#FF8A33` | Digits on the LED display, with a glow |
| `led-soft` | `#FFB27A` | Smaller LED text, such as the groove name |
| `led-label` | `#A87450` | Labels on the LED display (`TEMPO`, `POSITION`) |
| `danger` | `#FF6B6B` | Errors |

Velocity is shown by the accent at lower opacity: a soft hit is dimmer, a hard hit is full `accent`.

### Arranger sections

Sections get warm tones by energy, so the song's shape is readable at a glance:

| Section | Background | Text |
|---|---|---|
| Intro, Ending | `#2E2E34` | `ink` |
| Verse | `#4A270D` | `#FFD2B0` |
| Chorus | `#9C4A0E` | `#FFFFFF` |
| Bridge | `#3A3A42` | `ink` |
| Breakdown | `#6A3510` | `#FFE3CC` |

Fills are drawn with diagonal stripes (`#2A1A0E` / `#1F150C`) so they stand out from grooves.

## Typography

- **Inter** (400, 500, 600, 700) for all text.
- **JetBrains Mono** (500, 700) for numbers that change or must line up: tempo, position, bar numbers, lengths, dB values, pad notes.
- Both fonts are under the SIL Open Font License. **Ship them as files with the app.** The WebView loads no remote content, so no Google Fonts link.

| Size | Weight | Use |
|---|---|---|
| 30px mono | 700 | LED digits (tempo, position, time signature) |
| 18px | 600 | Heading in the inspector (selected clip) |
| 16px | 400 / mono | Values in the inspector, LED groove name |
| 13px | 400 | Body text, list rows (the default size) |
| 12px | 600 | Tabs, style filter |
| 11px | 400, uppercase, 0.12em | Panel and lane labels (`GROOVE LIBRARY`, `SECTIONS`) |
| 10px | 400, uppercase, 0.1em | Labels on hardware controls (`LOOP`, `VOLUME`), bar numbers |

## Space, size and shape

- **Spacing** steps of 4px. Panels use 16–20px inner padding; rows in lists 9px × 16px.
- **Radii:** 6px for buttons, clips and grid cells; 8px for inputs and segmented controls; 10px for transport buttons, the LED display and cards.
- **Control height:** 32px for buttons, tabs and inputs; 34px for the search field.
- **Fixed sizes:** top bar 104px; transport buttons 52 × 52px; knobs 52px; groove library 260px; pads column 260px; lane labels in the arranger 112px.
- **Editor grid:** cells 22px wide, 2px gap, 2 bars visible by default. Three levels can be told apart at a glance:
  - **Bar:** a 2px line in `ink-faint` that fills the gap between the cells.
  - **Beat:** a 1px line in `grid-beat` next to the first cell of the beat. The empty cells of every other beat are `grid-shade` instead of `surface-raised`, starting again at each bar. In 6/8, 9/8 and 12/8 a beat is a group of three eighths, in every other time signature one denominator note.
  - **Step:** only the gap between the cells.

  The lines continue in the velocity lane. Hits, the selection, the cursor and the playhead are drawn over them.
- **Arranger:** 20px per bar at the default zoom.

### Hardware accents

Use these only in the top bar and the mixer:

- **Top bar:** gradient `#1B1B1F` → `#141417`, 1px top highlight `#2C2C32`, bottom border `#2A2A30`.
- **Raised button:** gradient `#26262B` → `#1B1B1F`, border `line-strong`, shadow `0 2px 0 #050506`. When on: border `accent`, background `#3A220F` → `#2A170A`, glow `0 0 20px rgb(255 122 26 / 0.35)`.
- **Status LED** on a button: a 6px dot, `accent` with a 6px glow when on, `#3A3A42` when off.
- **LED display:** `well` background, `#2A2A30` border, inner shadow `inset 0 2px 8px #000`; digits in `led` with `text-shadow: 0 0 12px rgb(255 122 26 / 0.6)`.
- **Knob:** 270° arc, track `#2A2A30`, value in `accent`, cap `#202025` with a white pointer.

## Layout

Minimum window **1280 × 720**. The layout fills larger windows; it does not scale.

1. **Top bar (always visible):** name, transport (Stop, Play, Loop, Click), LED display (tempo, position, time signature, what is playing), the knobs (volume, timing and velocity humanize) and, at the right end, a 32px raised button with a cog for the audio settings; its tooltip shows below the line of the knobs' labels. In windows narrower than 1360px the gaps of the top bar and the LED display shrink from 24px to 16px, so the text in the display keeps its room.
2. **Groove library (left, always visible):** search, style filter (Rock, Punk, Metal), the groove list with a speaker button per row that previews the groove (`ink-faint`, `ink` on hover, `accent` with a soft glow while it plays), and Import. In the mixer it folds into a narrow rail.
3. **Work area with tabs:** `EDITOR`, `ARRANGER`, `MIXER`. The active tab has an `accent` border, `accent-bg` background and `accent-soft` label.
   - **Editor:** the step grid, with velocity bars below. The header names the clip being edited and its bars ("only this clip"), with a link back to the arranger. The pads column sits on the right (editor only).
   - **Arranger:** a toolbar (**+ New groove** as the one solid `accent` button, Add section, Duplicate, Remove, zoom, follow playhead), then the lanes Sections, Grooves, Tempo and Time with a white playhead, and an inspector for the selected clip below. An empty spot in the Grooves lane shows a dashed outline with "+ New"; double-clicking it creates a groove there.
   - **Mixer:** one channel strip per kit piece plus the master, each with meter, fader, pan, mute and solo.

## States and accessibility

- **Selected / active:** `accent` border or fill, `accent-bg` background, optionally a soft glow. Never colour alone: pressed buttons also set `aria-pressed`, the current tab `aria-current`.
- **Playing:** the white playhead line (`ink` with a soft glow) in the editor and arranger.
- **Focus:** a 2px `accent` outline on every focusable control. Every control works with the keyboard.
- **Contrast** (WCAG 2.1, checked for these pairs): `ink` on `base` 16.8:1; `ink-muted` on `surface` 7.4:1; `ink-faint` on `surface` 5.6:1; `accent` on `base` 7.6:1; `on-accent` on `accent` 7.5:1; `led` on `well` 8.6:1. Grid lines on `canvas` have at least 3:1: `ink-faint` 5.7:1, `grid-beat` 3.4:1. Text stays at 4.5:1 or more; do not use a dimmer grey for text than `ink-faint`.
- Respect `prefers-reduced-motion`: no glow pulsing or animated transitions then.

## Tailwind tokens

`ui/src/index.css` gets this `@theme` block in the restyle. The existing tokens keep their names (`surface`, `surface-raised`, `ink`, `ink-muted`, `accent`, `danger`) with the values above, so current classes keep working.

```css
@theme {
  --color-base: #0a0a0c;
  --color-well: #060607;
  --color-canvas: #0e0e11;
  --color-surface: #111114;
  --color-panel: #141417;
  --color-surface-raised: #1c1c20;
  --color-line: #24242a;
  --color-line-strong: #34343b;
  --color-grid-beat: #66666f;
  --color-grid-shade: #26262b;

  --color-ink: #ececee;
  --color-ink-soft: #c4c4cc;
  --color-ink-muted: #a1a1aa;
  --color-ink-faint: #8b8b94;

  --color-accent: #ff7a1a;
  --color-accent-soft: #ff9a4d;
  --color-accent-bg: #2a1a0e;
  --color-on-accent: #140a02;
  --color-led: #ff8a33;
  --color-led-soft: #ffb27a;
  --color-led-label: #a87450;
  --color-danger: #ff6b6b;

  --font-sans: "Inter", system-ui, sans-serif;
  --font-mono: "JetBrains Mono", ui-monospace, monospace;

  --radius-sm: 6px;
  --radius-md: 8px;
  --radius-lg: 10px;
}
```
