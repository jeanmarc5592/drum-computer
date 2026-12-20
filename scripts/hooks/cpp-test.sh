#!/usr/bin/env bash
# Incrementally builds all C++ targets, runs the engine tests, then runs clang-tidy on the
# given C++ source files (headers are checked through them). Sequential, so the shared
# build directory is configured only once.
source "$(dirname "$0")/common.sh"
ensure_configured
cmake --build "$BUILD_DIR"
ctest --test-dir "$BUILD_DIR" --output-on-failure

sources=()
for file in "$@"; do
    [[ "$file" == *.cpp ]] && sources+=("$file")
done
[[ ${#sources[@]} -eq 0 ]] && exit 0
"$(llvm_tool clang-tidy)" -p "$BUILD_DIR" --quiet "${sources[@]}"
