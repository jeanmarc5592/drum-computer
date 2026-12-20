# Process

How we plan, build and check the work. Only the user changes this file.

## 1. Plan

- Read the docs listed in `AGENTS.md` before starting.
- Work milestone by milestone (`docs/PLAN.md`). Each milestone after M0 gets its own plan document (`docs/PLAN_M1.md`, …) agreed with the user before coding.
- Product, tech or design decisions not covered by the docs are the user's call: ask, don't invent.

## 2. Build: test-driven

Every piece of logic is built **test first**:

1. **Red:** write a failing test that describes the behaviour.
2. **Green:** write the simplest code that passes it.
3. **Refactor:** clean up with the tests green.

Exempt: pure layout and styling. Everything else (engine, bridge, stores, components with logic) needs tests.

## 3. Git workflow

- `main` is protected. All work happens on a **feature branch** (`feat/…`, `fix/…`, `chore/…`).
- **Conventional Commits**: `feat:`, `fix:`, `test:`, `refactor:`, `docs:`, `chore:`, `ci:`, `build:`.
- **Commit early and in small steps, never one big-bang commit at the end.** Commit as soon as a coherent slice is green. Typical slices: one TDD cycle (test + implementation), one
  config change, one docs update. Each commit:
  - does one thing that its Conventional Commit message describes,
  - builds and passes the pre-commit hook on its own,
  - leaves the repository in a working state, so it can be reviewed, reverted or bisected on its own.
  - Plan the commit points before starting a step, for example in the milestone plan. If a change grew too large, split it into several commits before pushing, each green through the
    hook. Do not squash unrelated work together.
- Commit messages end with the Claude co-author line when an agent wrote the change.

### Identity: the user's private GitHub account

Agents commit and push **only as the private account `jeanmarc5592`**, never as the work account.

Repo-local settings (set once at `git init`, never global):

```
git config user.name  "Jean-Marc Möckel"
git config user.email "50030203+jeanmarc5592@users.noreply.github.com"
git remote add origin git@github-private:jeanmarc5592/drum-computer.git
```

**Before every commit and push**, check:

```
git config user.email          # must be 50030203+jeanmarc5592@users.noreply.github.com
git remote get-url origin      # must use the github-private host
```

If either is wrong: **stop and ask the user.** Never change the global git config.

For GitHub CLI calls, pass the private token per command and **never run `gh auth switch`** (it would affect the user's work repos):

```
GH_TOKEN=$(gh auth token -u jeanmarc5592) gh <command>
```

### Pull requests

- Always open PRs as **drafts**: `GH_TOKEN=$(gh auth token -u jeanmarc5592) gh pr create --draft …`
- **Only the user** marks a PR "Ready for review" and merges it. Agents never run `gh pr ready` or `gh pr merge`, and never change a PR's draft state any other way.
- The PR description says what changed, why, and how it was tested. Any change to an existing test is called out and justified.

## 4. Check

### Pre-commit hook (lefthook)

Runs before every commit; **all jobs must pass**:

| Step     | C++                                                                       | UI                                                        |
| -------- | ------------------------------------------------------------------------- | --------------------------------------------------------- |
| Identity | `git config user.email` is the private noreply address                    |                                                           |
| Format   | `clang-format --dry-run -Werror` on staged files                          | `prettier --check` on staged files                        |
| Lint     | `clang-tidy` on staged own `.cpp`/`.h`                                    | `eslint --max-warnings 0` on staged files, `tsc --noEmit` |
| Tests    | incremental build of `engine` + `tests`, then `ctest --output-on-failure` | `vitest related --run` on staged files                    |

The formatter only checks. If formatting fails, run the formatter yourself, review the change, and stage the files again.

### When the hook fails

1. Read the output and find the cause.
2. Fix the **code** (or the test, if the test itself is wrong; see below).
3. Commit again.

### Forbidden (never, for any reason, to get a green hook or CI)

- Bypassing the hook: `--no-verify`, `-n`, `git -c …`, `core.hooksPath`, `LEFTHOOK=0`, `HUSKY=0`, `SKIP=…`, uninstalling or editing hooks.
- Deleting, commenting out or disabling tests: Vitest `.skip`, `.only`, `.todo`; Catch2 tags `[.]`, `[!mayfail]`, `[!shouldfail]`; `SKIP()`.
- Weakening assertions or tolerances, or regenerating golden files without an intended, explained sound change.
- Silencing checks: `// NOLINT`, `eslint-disable`, `@ts-ignore`, `@ts-expect-error`.
- Changing quality or process configuration: `lefthook.yml`, `.clang-format`, `.clang-tidy`, ESLint/Prettier/tsconfig/Vitest config, `.claude/`, `AGENTS.md`, `CLAUDE.md`, this file.

If a test change is genuinely required because the specified behaviour changed, explain it in the PR, or ask the user first when in doubt.

These rules are also enforced technically: a Claude Code PreToolUse guard (`.claude/hooks/guard-git.sh`) and deny rules in `.claude/settings.json` block bypass attempts and edits to protected files. CI is the final gate.

### CI (GitHub Actions)

- Triggers: `pull_request` with `types: [opened, synchronize, reopened, ready_for_review]`, and `push` to `main`. Checks run on every push to a draft PR and **again automatically when the user marks it ready for review**.
- Jobs on macOS and Windows: formatting, linting, unit tests, plus everything too slow for the hook: full `clang-tidy`, clean builds, ASan/UBSan, RTSan (macOS), golden-file tests, UI production build.
- Branch protection on `main`: these checks are required to merge.

## 5. Definition of Done

A change is done when:

- [ ] behaviour is covered by tests written first, and all tests pass
- [ ] pre-commit hook and CI are green, without any of the forbidden shortcuts
- [ ] audio-thread rules are respected (`docs/CODE_STANDARDS.md`)
- [ ] `docs/STATUS.md` reflects what was built and how to run it
- [ ] a draft PR exists, committed as `jeanmarc5592`, with a clear description
