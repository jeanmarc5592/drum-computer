#!/usr/bin/env bash
# PreToolUse guard for the Bash tool (see docs/PROCESS.md).
# Blocks commands that bypass the pre-commit hook, change git identity/hook configuration,
# touch protected process files, or take PR decisions that belong to the user.
# Exit code 2 blocks the call and shows stderr to Claude. Only the user changes this file.
set -uo pipefail

input="$(cat)"
command="$(printf '%s' "$input" | jq -r '.tool_input.command // empty' 2>/dev/null)"
[[ -z "$command" ]] && exit 0

block() {
    echo "Blocked by .claude/hooks/guard-git.sh: $1" >&2
    echo "This is not allowed for agents (see AGENTS.md and docs/PROCESS.md). Fix the cause or ask the user." >&2
    exit 2
}

matches() { printf '%s' "$command" | grep -Eq -- "$1"; }

# --- Bypassing git hooks -----------------------------------------------------------------
# --no-verify and its unambiguous abbreviations (git accepts prefixes of long options).
matches '(^|[[:space:]])--no-v(e(r(i(fy?)?)?)?)?([[:space:]=]|$)' && block "--no-verify skips the pre-commit hook"
# -n inside a short-flag cluster of git commit (e.g. -n, -an, -anm). Quoted strings such as the
# commit message are removed first; commands run through a sub-shell are checked as written.
commit_n='\bgit\b[^|;&]*\bcommit\b([^|;&]*[[:space:]])?-[a-zA-Z]*n[a-zA-Z]*([[:space:]]|$)'
unquoted="$(printf '%s' "$command" | sed -E "s/'[^']*'//g; s/\"[^\"]*\"//g")"
printf '%s' "$unquoted" | grep -Eq -- "$commit_n" && block "git commit -n skips the pre-commit hook"
matches '\b(bash|sh|zsh|eval)\b' && matches "$commit_n" && block "git commit -n skips the pre-commit hook"
# Per-command config overrides and hook path changes.
matches '\bgit([[:space:]]+-[^[:space:]]+)*[[:space:]]+(-c|--config-env)([[:space:]=]|$)' && block "git -c / --config-env can disable hooks"
matches 'hooks[Pp]ath' && block "changing core.hooksPath disables the hooks"
matches '\.git/hooks' && block ".git/hooks is managed by lefthook"
matches '\bGIT_CONFIG(_[A-Z]+)?=' && block "GIT_CONFIG* environment overrides can disable hooks"
matches '(^|[[:space:]]|export[[:space:]]+)(LEFTHOOK|LEFTHOOK_EXCLUDE|LEFTHOOK_SKIP|HUSKY|SKIP)=' && block "hook-skipping environment variables are not allowed"
matches '\blefthook[[:space:]]+uninstall\b' && block "lefthook uninstall removes the hooks"

# --- Git identity and global configuration -----------------------------------------------
matches '\bgit[[:space:]]+config[[:space:]]+[^|;&]*--(global|system)\b' && block "the global/system git config must not be changed"
matches '\bgit[[:space:]]+config[[:space:]]+(--local[[:space:]]+)?user\.(name|email)[[:space:]]+[^|;&[:space:]]' && block "the git identity is set by the user only"
matches '\bgh[[:space:]]+auth[[:space:]]+(switch|login|logout)\b' && block "gh auth changes affect the user's work account"

# --- Pull requests are the user's decision ------------------------------------------------
matches '\bgh[[:space:]]+pr[[:space:]]+(ready|merge)\b' && block "only the user marks PRs ready and merges them"
if matches '\bgh[[:space:]]+pr[[:space:]]+create\b' && ! matches '(^|[[:space:]])(--draft|-d)([[:space:]]|$)'; then
    block "PRs must be created with --draft"
fi
matches '\bgh[[:space:]]+api\b.*(markPullRequestReadyForReview|mergePullRequest|enablePullRequestAutoMerge)' && block "only the user marks PRs ready and merges them"
matches '\bgh[[:space:]]+api\b.*pulls/[0-9]+/merge' && block "only the user merges PRs"
matches '\bgh[[:space:]]+api\b.*pulls/[0-9]+' && matches '(-X|--method)[[:space:]=]*(PATCH|PUT|POST)' && block "changing PRs through the API is not allowed"

# --- Protected process and quality files ---------------------------------------------------
protected='(lefthook\.yml|\.clang-format|\.clang-tidy|scripts/hooks/|\.claude/|AGENTS\.md|CLAUDE\.md|docs/PROCESS\.md|eslint\.config\.|\.prettierrc|tsconfig[^[:space:]]*\.json|vitest\.config\.|\.github/workflows/)'
writes='(>|\btee\b|\bsed[[:space:]]+(-[a-zA-Z]*i|--in-place)|\bperl[[:space:]]+-[a-zA-Z]*i|\brm\b|\bmv\b|\bcp\b|\bln\b|\btruncate\b|\bchmod\b|\bgit[[:space:]]+(checkout|restore|rm|mv)\b|\bpython3?\b|\bnode\b)'
if matches "$protected" && matches "$writes"; then
    block "protected process/quality files may only be changed by the user"
fi

exit 0
