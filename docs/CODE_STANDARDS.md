# Code Standards

Everything is written in **English**. Formatting and most rules are enforced by tools; this document explains the rules the tools cannot fully check.

## C++ / JUCE

### Style

We follow the **JUCE coding standards** (https://juce.com/discover/coding-standards/), so our code reads like the JUCE API it calls.

- `PascalCase` for classes, structs and enums; `camelCase` for functions, methods and variables. No Hungarian notation, no leading or trailing underscores, no single-letter template parameter names.
- Allman braces, 4 spaces, no tabs.
- A space before parentheses of non-empty calls: `foo (x)`, but `foo()`.
- A space after logical not: `! x`.
- `T* p` (pointer binds to the type), `const` before the type.
- Compare pointers explicitly: `if (p != nullptr)`.
- `override` without `virtual`; `noexcept` where it holds.
- No `else` after `return`.
- No raw `new`/`delete`; use RAII and `std::unique_ptr` (or JUCE owners where the API requires them).
- `auto` where it improves readability.
- Include individual JUCE module headers (e.g. `<juce_audio_basics/juce_audio_basics.h>`), not `JuceHeader.h`.

`.clang-format` encodes the formatting rules; `.clang-tidy` enables `clang-analyzer-*`, `bugprone-*`, `performance-*`, `modernize-*`, `cppcoreguidelines-*` and parts of `readability-*`, with warnings as errors. Both are owned by the user.

### Real-time audio thread rules (mandatory)

Code that runs in the audio callback (`getNextAudioBlock`, `processBlock`, `renderNextBlock`, and everything they call) must never:

- allocate or free memory (`new`, `malloc`, `std::vector::push_back` beyond reserved capacity, `std::function` that allocates, creating `juce::String` or `juce::var`)
- take a lock (`std::mutex`, `juce::CriticalSection`, …) or wait on another thread
- call the `MessageManager`
- touch files or the network
- log or print
- throw exceptions
- run unbounded algorithms

Instead:

- Pre-allocate voices and buffers in `prepareToPlay`.
- Exchange data with `std::atomic` (check `is_always_lock_free`) for scalars, a single-producer/single-consumer FIFO (`juce::AbstractFifo` or farbot `fifo`) for commands and meter/playhead data, and farbot `RealtimeObject` for swapping whole kit or pattern snapshots.
- Free memory off the audio thread (e.g. farbot `AsyncCaller` or a release queue).
- Mark real-time entry points `[[clang::nonblocking]]`. RTSan checks them in CI.

### Architecture

- `engine/` holds all product logic (SFZ parser, voices, sequencer, humanize, renderer, MIDI import/export) and depends only on `juce_core`, `juce_audio_basics` and `juce_audio_formats`. No GUI, no audio device code.
- The sequencer is a pure function of (pattern, tempo, sample rate, block size) so it can be tested sample-accurately without an audio device.
- `app/` wires the engine to the audio device, the window and the WebView bridge. Keep it thin.

### Tests

- **Catch2 v3**, one test file per unit under `tests/`.
- Golden-file tests render a fixed pattern offline and compare with a reference WAV in `tests/golden/` using a tolerance (RMS / max-abs difference), never byte equality. References are regenerated only through an explicit flag and only when a sound change is intended and explained.
- Benchmarks live in the separate `benchmarks/` target.

### WebView security

- The Vite dev-server URL is used only in Debug builds.
- `pageAboutToLoad` allows only the dev-server origin (Debug) or the app's own resource root.
- Validate every argument a native function receives from JS.
- Load no remote content.
- Do not emit events to JS before the page signals it is ready (handshake).

## TypeScript / React

### TypeScript

- TypeScript 6.x with `strict` plus `noUncheckedIndexedAccess`, `exactOptionalPropertyTypes`, `noImplicitOverride`, `noFallthroughCasesInSwitch`, `noPropertyAccessFromIndexSignature`, `verbatimModuleSyntax`, `isolatedModules`, `erasableSyntaxOnly`.
- `erasableSyntaxOnly` means **no `enum`s and no parameter properties**: use union types and `as const` objects.
- No `any`. Narrow `unknown` with type guards.
- All message types between C++ and JS are defined in one place (e.g. `ui/src/bridge/messages.ts`) and mirrored in C++.

### React

- React 19 with **React Compiler**: function components and hooks only; manual `useMemo`/`useCallback` only where profiling proves a need.
- One component per file, `PascalCase.tsx`; hooks are `useSomething.ts`.
- Organize by feature: `features/sequencer/`, `features/mixer/`, `features/library/`, `features/arranger/`; shared primitives in `components/ui/`.
- Follow "You might not need an effect": derive values during render, handle actions in event handlers, use effects only to sync with external systems.
- Accessible markup: real buttons and labels, keyboard operable controls.

### State (Zustand)

- The **engine (C++) owns the truth** for pattern, song, transport and mixer. The UI store mirrors it.
- `bridge.ts` lives outside React: it subscribes to engine events and calls `useStore.setState(...)`; store actions send commands to the engine.
- Split the store into slices; apply middleware only to the combined store.
- Select atomically (`useStore((s) => s.bpm)`); use `useShallow` when selecting objects or arrays.

### Styling (Tailwind v4)

- Design tokens in `@theme` (see `docs/BRAND.md`).
- Combine classes with `cn()` (`twMerge(clsx(...))`); use `cva` for component variants.
- No `@apply`; extract a component instead.
- Class order is handled by `prettier-plugin-tailwindcss`.

### Tests (Vitest)

- Vitest 5 + jsdom + React Testing Library + `user-event` (`userEvent.setup()`).
- Query by role first (`getByRole`), then label/text; `getByTestId` only as a last resort.
- Store logic is tested as plain unit tests with a fake bridge; stores are reset between tests.
- Test what the user sees and does, not implementation details.
