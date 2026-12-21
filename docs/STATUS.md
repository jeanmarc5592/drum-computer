# Status

_Last updated: 2026-12-21_

## Built so far

- **M0 foundation** (merged in PR #1):
  - CMake + CPM build with JUCE 9.0.7 and Catch2 3.16.1. Targets: `DrumComputer` (app), `EngineTests`, `EngineBenchmarks`. The engine library has its first functions: `dc::ticksToSamples` and `dc::barBeatToTicks`.
  - An app window with a JUCE WebView that shows the React UI. Debug builds load the Vite dev server; Release builds embed `ui/dist`. The C++ ↔ JS bridge has the native functions `ping` and `uiReady`, and the event `engineInfo`, which is sent after the handshake.
  - UI: React 19, TypeScript 6, Vite 8, Tailwind v4, a Zustand store with a connection slice, and Vitest with Testing Library.
  - Quality gate: a lefthook pre-commit hook runs clang-format, clang-tidy, ESLint, Prettier, `tsc`, Catch2 and Vitest. It also checks the identity and rejects forbidden patterns (`NOLINT`, `eslint-disable`, `@ts-ignore`, skipped tests).
  - Claude Code protection: deny rules in `.claude/settings.json` and the PreToolUse guard `.claude/hooks/guard-git.sh`. Its self-test is `scripts/hooks/test-guard.sh`.
  - CI workflow (`.github/workflows/ci.yml`): UI checks, C++ format and clang-tidy, builds and tests on macOS and Windows, and ASan/UBSan and RTSan on macOS. It runs on pushes to `main` and on pull requests that are ready for review; draft PRs skip it.
- Project documentation (`AGENTS.md`, `CLAUDE.md`, `docs/`).

## How to build and run

### Prerequisites

- macOS: Xcode or the Xcode command line tools, `brew install cmake ninja ccache llvm lefthook`, Node 22+ and pnpm 11.
- Windows: Visual Studio 2022 with the C++ workload, CMake, Ninja, Node 22+, pnpm 11, LLVM (for clang-format and clang-tidy), lefthook, and the WebView2 SDK. The SDK is the NuGet package `Microsoft.Web.WebView2`, installed in `%USERPROFILE%\AppData\Local\PackageManagement\NuGet\Packages`.

### One-time setup

```sh
pnpm --dir ui install
lefthook install
```

### Development (Debug build, UI with hot reload)

```sh
pnpm --dir ui dev            # terminal 1: Vite dev server on http://localhost:5173
cmake -S . -B build/debug -G Ninja -DCMAKE_BUILD_TYPE=Debug -DDC_BUILD_BENCHMARKS=ON
cmake --build build/debug
open "build/debug/app/DrumComputer_artefacts/Debug/Drum Computer.app"
```

### Release build (UI embedded)

```sh
pnpm --dir ui build
cmake -S . -B build/release -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build/release
open "build/release/app/DrumComputer_artefacts/Release/Drum Computer.app"
```

Release builds of the app use link-time optimisation. For faster builds where runtime speed does not matter (for example in CI), add `-DDC_ENABLE_LTO=OFF`. Tests and benchmarks never use LTO.

### Tests and checks

```sh
ctest --test-dir build/debug --output-on-failure   # C++ engine tests
pnpm --dir ui test                                 # UI tests
pnpm --dir ui lint && pnpm --dir ui typecheck && pnpm --dir ui format:check
lefthook run pre-commit                            # the full pre-commit gate on staged files
scripts/hooks/test-guard.sh                        # guard hook self-test
```

Sanitizers: configure with `-DDC_BUILD_APP=OFF` and one of these:

- `-DDC_ENABLE_SANITIZERS=ON` for ASan and UBSan.
- `-DDC_ENABLE_RTSAN=ON` for RTSan. It needs Homebrew Clang: `-DCMAKE_C_COMPILER=$(brew --prefix llvm)/bin/clang -DCMAKE_CXX_COMPILER=$(brew --prefix llvm)/bin/clang++`.

## Milestones

| Milestone | State |
|---|---|
| M0 Foundation & quality infrastructure | done (without branch protection, see known issues) |
| M1 Make sound | planned: `docs/PLAN_M1.md` |
| M2 Sequencer core | not started |
| M3 Pattern editor | not started |
| M4 Groove library | not started |
| M5 Song arranger | not started |
| M6 Mixer, export, projects | not started |
| M7 Release | not started |

## Known issues

- The Windows app builds and its tests pass in CI, but it has not been started on a Windows machine yet.
- Branch protection on `main` is not active: GitHub offers it for private repositories only with a paid plan. It becomes available once the repository is public.
- The Windows CI build time with a fully warm compiler cache has not been measured yet (last run: about 12 minutes with a partly warm cache).
- `docs/BRAND.md` is not defined yet, so the UI uses placeholder colours.
