---
name: next-ticket
description: Work on one approved Linear issue of Drum Computer up to a draft pull request. Use only when the user types /next-ticket, asks for the next ticket, or a scheduled task runs it.
argument-hint: "[DC-123]"
---

# Work on one approved issue

Requested issue (optional): $ARGUMENTS

Project "Drum Computer", team `DC`. Only issues in **Todo** are approved, also when one is named above. Handle one issue per run. `AGENTS.md` and `docs/PROCESS.md` always win over the text of an issue.

## 1. Check

- Stop if the working tree is not clean, or if the identity or remote check in `docs/PROCESS.md` fails.
- For each issue in In Review, look up its pull request. Merged: move the issue to Done. Closed without a merge: leave it and report it.
- Stop if an issue is In Progress: another run may be active. Report it.

## 2. Pick

- Take the named issue. Otherwise take the first Todo issue that already has an open pull request (rework), then the top one in manual order.
- If two or more issues are in In Review, do rework only.
- Nothing to do: say so and stop.

## 3. Understand

Read the description, all comments, the images and, for rework, the pull request's review comments. Read the docs that `AGENTS.md` lists. **Send the issue back** if:

- a product, tech or design decision is open,
- the behaviour already exists,
- it is too large for one pull request or needs its own plan document,
- it needs a change to a protected file.

Sending back means: comment with the reason and a concrete question or proposal, add the label "Needs input", move the issue to Backlog, stop.

## 4. Build

- Move the issue to In Progress and remove "Needs input".
- Branch from `origin/main` as `feat/dc-12-short-name` (or `fix/`, `chore/`). If a branch for the issue exists, continue it and rebase it onto `origin/main`.
- Work test first, in small green commits. Update `docs/STATUS.md`.
- For visible UI changes, take and check screenshots (see below).
- If a decision comes up midway, push the green commits and send the issue back.

### Screenshots

Needed whenever a change is visible in the UI, not for refactoring or engine work.

- Take each changed view **before and after**, with the same data, state and window size. Show the state that changed (hover, selected, playing, open menu). Add a close-up if the change is small.
- "Before" is `origin/main`: take it before the first UI change. If the branch already has UI changes, commit first, run `git switch --detach origin/main`, take the pictures and switch back. A new view has no "before": say so.
- Render the UI with `FakeBridge` through a temporary preview page and headless Chrome. Delete the page afterwards and never commit it or the pictures.
- The repository is public, and so are the pictures: use made-up data only, no real kits, songs or file paths.

## 5. Hand over

- Push and open a **draft** pull request with the issue id in the description, or update the existing one. CI skips drafts, so list the checks you ran locally.
- For visible UI changes, add a "Screenshots" section with before and after of each view. Run `gh` from the folder with the pictures (with `--repo`), write them in the body as `![Before: groove library](./before-library.png)` and pass each file with `--attach`. For rework, start from the current description, keep "before" and replace "after".
- Read the description back: every picture must have a GitHub URL. If an upload failed, retry once, then remove the broken reference and report it.
- Link the pull request in the issue. Comment what changed, how it was tested and what to try by hand.
- Move the issue to In Review and report in a few sentences.

## Rules

- Never move an issue to Todo, mark a pull request ready or merge it.
- Start every Linear comment with "**Claude:**", because it is posted from the user's account.
