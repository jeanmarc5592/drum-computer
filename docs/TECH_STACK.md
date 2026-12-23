# Tech Stack

## Overview

| Layer | Choice | Why |
|---|---|---|
| Audio engine, app shell | **JUCE 9.x**, **C++20** | Industry standard for audio apps. Brings audio device handling (CoreAudio/WASAPI/ASIO), sampler building blocks, disk streaming, MIDI and audio file I/O. Cross-platform from one codebase. A plugin build can be added later without a rewrite. |
| UI | **React 19 + TypeScript 6.x** in a JUCE `WebBrowserComponent` (WKWebView on macOS, WebView2 on Windows) | Modern, fast-to-build UI with web tooling, while audio stays native. |
| UI build | **Vite**, **pnpm** | Fast dev server with hot reload; the production build is bundled into the app. |
| Styling | **Tailwind CSS v4** (`@tailwindcss/vite`) | Design tokens via `@theme`, no hand-written CSS sprawl. |
| UI state | **Zustand** | Small store that mirrors engine state; easy to test. |
| C++ ↔ JS bridge | JUCE native functions and events, JS side via **`@juce-framework/webview`** | Official JUCE 9 interop package with TypeScript types. |
| Kit format | **SFZ** (drum-relevant subset) | Open text standard, many free kits already exist. |
| Groove format | **Standard MIDI files**, General MIDI drum map | Universal; works with every DAW. |
| Project format | **JSON** | Human-readable, diff-friendly. |
| Build | **CMake + Ninja**, dependencies via **CPM.cmake** with pinned tags, `CPM_SOURCE_CACHE`, ccache | Reproducible builds, no repeated downloads. |
| Lock-free helpers | `std::atomic`, `juce::AbstractFifo`, **farbot** (`RealtimeObject`, `fifo`) | Safe data exchange with the audio thread. |
| License | **AGPLv3** | Compatible with JUCE's open-source license. |

## Quality tooling

| Purpose | C++ | TypeScript |
|---|---|---|
| Formatter | `clang-format` (JUCE style) | Prettier + `prettier-plugin-tailwindcss` |
| Linter | `clang-tidy` | ESLint 9 flat config + typescript-eslint (type-checked), react-hooks, react-refresh, jsx-a11y; `tsc --noEmit` |
| Unit tests | **Catch2 v3** via CTest; golden-file audio tests | **Vitest 5** + jsdom + React Testing Library + user-event |
| Sanitizers (CI) | ASan, UBSan, **RTSan** (`-fsanitize=realtime`, LLVM ≥ 20, macOS/Linux only) | – |
| Benchmarks | Catch2 `BENCHMARK`, separate target | – |
| Git hooks | **lefthook** (single binary, works for C++ and TS, runs jobs in parallel) | |
| CI | GitHub Actions: builds on macOS and Windows; clang-tidy and sanitizers on Linux | |

## Repository layout

```
drum-computer/
  CMakeLists.txt     # CPM: JUCE 9.x + Catch2 v3, pinned
  engine/            # engine library (CMake INTERFACE target); only juce_core, juce_audio_basics, juce_audio_formats. No GUI code.
  app/               # juce_add_gui_app: window, WebBrowserComponent, bridge, audio device
  tests/             # Catch2 tests for engine; tests/golden/ holds reference WAVs
  benchmarks/        # separate target, CI/manual only
  ui/                # Vite + React + TypeScript (pnpm)
  cmake/             # CPM.cmake (pinned), sanitizer and warning helpers
  scripts/hooks/     # scripts run by lefthook, guard self-test
  docs/              # this documentation
  .claude/           # Claude Code settings and guard hook
  .github/workflows/ # CI
```

## Notable version notes

- **JUCE 9** is current (9.0.7, December 2026). The JS interop moved to TypeScript and ships as the npm package `@juce-framework/webview`.
- **TypeScript 6.x**, not 7: typescript-eslint does not support TS 7 yet.
- **Vitest 5**: many tutorials still assume v3/v4; check the migration notes.
- **RTSan** is not available on Windows; it runs in a Linux CI job with Clang from apt.llvm.org, on the same LLVM major version as the Homebrew LLVM the pre-commit hook uses.
- **ESLint 9**, not 10: `eslint-plugin-jsx-a11y` does not support ESLint 10 yet.
- **React Compiler** runs through Babel (`@rolldown/plugin-babel` + `reactCompilerPreset` from `@vitejs/plugin-react` 6); the plugin's Rust compiler option is still experimental.
- **The engine is a CMake `INTERFACE` target**, not a static library. JUCE modules must be linked `PRIVATE` into real targets; a static engine library would compile JUCE a second time into the app (ODR risk, see JUCE's `docs/CMake API.md`). App, tests and benchmarks each compile the engine sources. The tests link only the non-GUI modules, so GUI code in the engine breaks the test build.
- **Catch2 is a `SYSTEM` dependency**, so its macros do not trigger our strict warnings with newer Clang.

## Signing and distribution

Local builds run without code signing. Signing/notarization for public releases (Apple Developer account, Windows certificate or SignPath Foundation) is decided at milestone M7.
