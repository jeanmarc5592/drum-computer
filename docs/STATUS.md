# Status

_Last updated: 2026-12-20_

## Built so far

- **M0 foundation** (branch `chore/m0-foundation`, not merged yet):
  - CMake + CPM build with JUCE 9.0.7 and Catch2 3.16.1. Targets: `DrumComputer` (app), `EngineTests`, `EngineBenchmarks`. The engine library has its first functions: `dc::ticksToSamples` and `dc::barBeatToTicks`.
  - An app window with a JUCE WebView that shows the React UI. Debug builds load the Vite dev server; Release builds embed `ui/dist`. The C++ ↔ JS bridge has the native functions `ping` and `uiReady`, and the event `engineInfo`, which is sent after the handshake.
  - UI: React 19, TypeScript 6, Vite 8, Tailwind v4, a Zustand store with a connection slice, and Vitest with Testing Library.
  - Quality gate: a lefthook pre-commit hook runs clang-format, clang-tidy, ESLint, Prettier, `tsc`, Catch2 and Vitest. It also checks the identity and rejects forbidden patterns (`NOLINT`, `eslint-disable`, `@ts-ignore`, skipped tests).
  - Claude Code protection: deny rules in `.claude/settings.json` and the PreToolUse guard `.claude/hooks/guard-git.sh`. Its self-test is `scripts/hooks/test-guard.sh`.
  - CI workflow (`.github/workflows/ci.yml`): UI checks, C++ format and clang-tidy, builds and tests on macOS and Windows, and ASan/UBSan and RTSan on macOS. It has not run yet because there is no GitHub repository yet.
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
| M0 Foundation & quality infrastructure | in progress: local work is done; the GitHub repo, the first CI run and branch protection are pending |
| M1 Make sound | not started |
| M2 Sequencer core | not started |
| M3 Pattern editor | not started |
| M4 Groove library | not started |
| M5 Song arranger | not started |
| M6 Mixer, export, projects | not started |
| M7 Release | not started |

## Known issues

- The Windows build has not been tried yet. It will first run in CI.
- `docs/BRAND.md` is not defined yet, so the UI uses placeholder colours.
