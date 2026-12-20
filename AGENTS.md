# Drum Computer

A free, open-source (AGPLv3) drum computer for rock and metal, as an alternative to EZdrummer or Bogren Digital. It is a **standalone desktop app** for macOS and Windows (no DAW plugin in the MVP). Users load their own drum kits as SFZ, pick or program grooves, arrange songs, and export the result as WAV or MIDI. Use cases: practising/jamming, beat programming, songwriting.

Tech in one line: C++20 audio engine on **JUCE 9**, UI in **React + TypeScript** rendered inside a JUCE WebView, built with CMake; strict TDD; a pre-commit hook gates every commit.

### Start here

IMPORTANT: before you plan, build or change anything in the product, or answer questions about it, read each of these files in full:

1. `docs/SPEC.md`: what the product needs to do
2. `docs/TECH_STACK.md`: the tech choices
3. `docs/CODE_STANDARDS.md`: how to write the code
4. `docs/PROCESS.md`: how to plan, build and check the work
5. `docs/BRAND.md`: the look
6. `docs/STATUS.md`: what's built so far and how to run it
7. `docs/PLAN.md`: the plan for the MVP. Future plans go in their own documents, such as `docs/PLAN_M1.md`, as we get there

### Non-negotiable rules (details in `docs/PROCESS.md`)

- **Never bypass the pre-commit hook.** No `--no-verify`, no `-n`, no `core.hooksPath` overrides, no `LEFTHOOK=0` or similar. If the hook fails, find the cause and fix the code.
- **Never weaken tests to get green.** Do not delete, comment out, skip or loosen tests, assertions, tolerances or golden files, and do not add `NOLINT`, `eslint-disable`, `@ts-ignore` or `@ts-expect-error` to silence a check. If a test change is genuinely required, explain why in the PR or ask the user first.
- **Do not change quality or process configuration** (`lefthook.yml`, `.clang-format`, `.clang-tidy`, ESLint/Prettier/tsconfig/Vitest config, `.claude/`, `AGENTS.md`, `CLAUDE.md`, `docs/PROCESS.md`). Only the user changes these.
- **Commit and push only as the user's private GitHub account** (`jeanmarc5592`). Before every commit/push, check the repo-local identity and remote as described in `docs/PROCESS.md`. If either is wrong, stop and ask. Never change the global git config and never run `gh auth switch`.
- **Pull requests are always drafts** (`gh pr create --draft`). Never mark a PR ready for review and never merge: the user does both.
- **Write everything in English**: code, comments, commit messages and docs.
