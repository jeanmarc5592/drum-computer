# MVP Plan

Goal: the MVP described in `docs/SPEC.md`, built milestone by milestone. Each milestone after M0 gets its own detailed plan (`docs/PLAN_M1.md`, …) agreed with the user before coding.

## Roadmap

| # | Milestone | Outcome |
|---|---|---|
| **M0** | **Foundation & quality infrastructure**: repo, CMake/JUCE 9, `engine` library + `tests`, Vite/React UI in the WebView, C++ ↔ JS bridge, formatter/linter/tests, lefthook, hook protection, CI on macOS + Windows | Empty app window, a UI button calls C++ and back; every commit is gated |
| **M1** | **Make sound**: SFZ parser (drum subset), sampler voices (velocity layers, round-robin, choke groups), audio device selection, clickable drum pads | Load a kit and play it by clicking |
| **M2** | **Sequencer core**: transport, BPM, time signature, metronome, sample-accurate timing on the audio thread, pattern data model, load and loop a MIDI groove | **First usable prototype: a groove to play along with** |
| **M3** | **Pattern editor**: drum grid, per-hit velocity, humanize | Build your own beats |
| **M4** | **Groove library**: browser with categories and preview, MIDI import, shipped grooves (Magenta rock subset + our metal grooves) | Find grooves instead of programming them |
| **Design** | **Restyle** after `docs/BRAND.md`, in its own PR: `@theme` tokens, Inter and JetBrains Mono shipped as files, the layout of design draft D (top bar with transport, LED display and knobs; groove library on the left; work area with the tabs Editor, Arranger and Mixer), existing components restyled | The app has its look before M5 adds new screens |
| **M5** | **Song arranger**: timeline, drag & drop, whole-song playback; in the pattern editor, move existing hits by dragging: horizontally in time (snapping to the grid) and vertically to another pad | Songwriting |
| **M6** | **Mixer, export, projects**: mixer, offline WAV export, MIDI export, save/load | Mix, export and keep your work |
| **M7** | **Samples on pads**: a single WAV, AIFF or FLAC file on any pad, replacing the kit's sound or playing without a kit, saved with the project | Build a kit from single samples, swap one kit piece |
| **M8** | **Release**: installers, signing decision, docs, first GitHub release | v0.1 |

## M0 – steps

1. `git init` with repo-local identity and remote as in `docs/PROCESS.md`; `.gitignore`, `LICENSE` (AGPLv3), `README.md`.
2. CMake skeleton with CPM (JUCE 9.x and Catch2 v3, pinned tags): targets `engine` (INTERFACE library, see `docs/TECH_STACK.md`), `DrumComputer` (app), `tests`, `benchmarks`; `CMAKE_EXPORT_COMPILE_COMMANDS=ON`, Ninja, ccache.
3. First TDD test in `tests/` (e.g. bar/beat position → sample position) and its implementation in `engine/`.
4. `ui/` with Vite (React + TS), Tailwind v4, Zustand, ESLint/Prettier/Vitest as in `docs/CODE_STANDARDS.md`; first test for a store slice.
5. WebView integration: Debug loads the Vite dev server, Release serves the built files through the resource provider; a `ping` native function round-trip between C++ and JS.
6. `.clang-format`, `.clang-tidy`, `lefthook.yml`; `lefthook install`.
7. `.claude/settings.json` (deny rules) and `.claude/hooks/guard-git.sh` (PreToolUse guard).
8. GitHub Actions on macOS and Windows (format, lint, tests, builds), RTSan job on macOS; repo under `jeanmarc5592`, branch protection on `main`.
9. First commit through the hook (must be green), first draft PR.

## M0 – verification

- The app starts locally on macOS; the WebView shows the React UI; `ping` works both ways.
- `ctest` and `pnpm test` are green.
- **Hook test:** a deliberately misformatted file, a lint error and a failing test each block the commit; a wrong `user.email` blocks the commit.
- **Guard test:** `git commit --no-verify`, `git commit -anm x`, `LEFTHOOK=0 git commit`, `git -c core.hooksPath=/dev/null commit`, `gh pr ready`, `gh pr merge` and `gh pr create` without `--draft` are blocked by Claude Code.
- CI is green on macOS and Windows; marking the draft PR ready for review re-runs the checks.

## Later verification

- **M1:** a local SFZ test kit (not committed) loads; all pads play; velocity layers and hi-hat choke work.
- **M2:** a groove loops without dropouts or drift at different tempos and buffer sizes; RTSan reports nothing.
- **M6:** exported WAV matches playback; exported MIDI imports into a DAW.
- **M7:** a single sample on a pad replaces the kit's sound for that pad, plays without a kit and comes back with the project.
