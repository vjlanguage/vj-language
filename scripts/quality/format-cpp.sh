#!/bin/bash
# format-cpp.sh — clang-format all project C++ sources (Week 18 Day 88)
#
# Usage:
#   ./scripts/quality/format-cpp.sh          # rewrite files in place
#   ./scripts/quality/format-cpp.sh --check  # dry-run (exit 1 if diffs needed)

set -euo pipefail

VJ_ROOT="$(cd "$(dirname "$0")/../../" && pwd)"
cd "$VJ_ROOT"

if ! command -v clang-format &>/dev/null; then
    echo "clang-format not found. Install: brew install clang-format" >&2
    exit 1
fi

CHECK=false
[[ "${1:-}" == "--check" ]] && CHECK=true

FILE_LIST=$(mktemp)
trap 'rm -f "$FILE_LIST"' EXIT

find include/vj src tests \
    \( -name '*.cpp' -o -name '*.hpp' \) \
    ! -path '*/vendor/*' \
    ! -path '*/third_party/*' \
    >"$FILE_LIST"

COUNT=$(wc -l <"$FILE_LIST" | tr -d ' ')
echo "Formatting $COUNT C++ file(s) with $(clang-format --version | head -1)"

if [[ "$CHECK" == true ]]; then
    xargs clang-format --dry-run -Werror <"$FILE_LIST"
else
    xargs clang-format -i <"$FILE_LIST"
fi

echo "Done."
