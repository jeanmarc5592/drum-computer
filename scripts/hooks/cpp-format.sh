#!/usr/bin/env bash
# Checks (does not fix) formatting of the given C++ files.
source "$(dirname "$0")/common.sh"
[[ $# -eq 0 ]] && exit 0
"$(llvm_tool clang-format)" --dry-run -Werror "$@"
