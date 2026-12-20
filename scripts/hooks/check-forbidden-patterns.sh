#!/usr/bin/env bash
# Rejects staged lines that silence checks or disable tests (see docs/PROCESS.md).
set -euo pipefail

paths=(engine app tests benchmarks ui/src ui/__mocks__)
pattern='NOLINT|eslint-disable|@ts-ignore|@ts-expect-error|@ts-nocheck|\b(it|test|describe|suite)\.(skip|only|todo|skipIf|runIf)\b|\bSKIP\s*\(|"\[\.|\[\.\]|\[!mayfail\]|\[!shouldfail\]'

added_lines="$(git diff --cached --unified=0 --no-color -- "${paths[@]}" | grep -E '^\+[^+]' || true)"
matches="$(printf '%s\n' "$added_lines" | grep -nE "$pattern" || true)"

if [[ -n "$matches" ]]; then
    echo "error: staged changes silence a check or disable a test:" >&2
    printf '%s\n' "$matches" >&2
    echo "Fix the underlying problem instead (see docs/PROCESS.md)." >&2
    exit 1
fi
