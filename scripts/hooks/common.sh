#!/usr/bin/env bash
# Shared helpers for the git hook scripts. Only the user changes these files.
set -euo pipefail

REPO_ROOT="$(git rev-parse --show-toplevel)"
BUILD_DIR="${DC_HOOK_BUILD_DIR:-$REPO_ROOT/build/debug}"

# Find an LLVM tool: PATH first, then Homebrew's keg-only LLVM.
llvm_tool() {
    local name="$1"
    if command -v "$name" >/dev/null 2>&1; then
        command -v "$name"
    elif [[ -x "/opt/homebrew/opt/llvm/bin/$name" ]]; then
        echo "/opt/homebrew/opt/llvm/bin/$name"
    elif [[ -x "/usr/local/opt/llvm/bin/$name" ]]; then
        echo "/usr/local/opt/llvm/bin/$name"
    else
        echo "error: $name not found. Install LLVM (macOS: brew install llvm)." >&2
        exit 1
    fi
}

# Configure the Debug build once; later runs are incremental.
ensure_configured() {
    if [[ ! -f "$BUILD_DIR/build.ninja" ]]; then
        cmake -S "$REPO_ROOT" -B "$BUILD_DIR" -G Ninja -DCMAKE_BUILD_TYPE=Debug -DDC_BUILD_BENCHMARKS=ON >/dev/null
    fi
}
