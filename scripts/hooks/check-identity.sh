#!/usr/bin/env bash
# Commits must be authored by the user's private GitHub account (see docs/PROCESS.md).
set -euo pipefail

expected_email="50030203+jeanmarc5592@users.noreply.github.com"
actual_email="$(git config user.email || true)"

if [[ "$actual_email" != "$expected_email" ]]; then
    echo "error: git user.email is '$actual_email', expected '$expected_email'." >&2
    echo "Set the repo-local identity as described in docs/PROCESS.md. Do not change the global config." >&2
    exit 1
fi
