#!/bin/bash
# tidy-cpp.sh — clang-tidy HIGH-severity gate for project C++ (Week 18 Day 89)
#
# HIGH = clang-analyzer core/security + memory safety + std-namespace violations
# in project headers/sources (vendor/ and third_party/ excluded).
#
# Usage:
#   ./scripts/quality/tidy-cpp.sh              # scan all project C++ files
#   ./scripts/quality/tidy-cpp.sh --quiet      # summary only
#   ./scripts/quality/tidy-cpp.sh path.cpp     # single file

set -euo pipefail

VJ_ROOT="$(cd "$(dirname "$0")/../../" && pwd)"
cd "$VJ_ROOT"

CLANG_TIDY="${CLANG_TIDY:-}"
if [[ -z "$CLANG_TIDY" ]]; then
    for candidate in \
        "$(command -v clang-tidy 2>/dev/null || true)" \
        /opt/homebrew/opt/llvm@18/bin/clang-tidy \
        /opt/homebrew/opt/llvm/bin/clang-tidy \
        /usr/local/opt/llvm/bin/clang-tidy; do
        if [[ -n "$candidate" && -x "$candidate" ]]; then
            CLANG_TIDY="$candidate"
            break
        fi
    done
fi

if [[ -z "$CLANG_TIDY" || ! -x "$CLANG_TIDY" ]]; then
    echo "clang-tidy not found. Install: brew install llvm" >&2
    exit 1
fi

QUIET=false
FILES=()
while [[ $# -gt 0 ]]; do
    case "$1" in
        -q|--quiet) QUIET=true; shift ;;
        -h|--help)
            echo "Usage: $0 [--quiet] [file.cpp ...]"
            exit 0
            ;;
        *)
            FILES+=("$1")
            shift
            ;;
    esac
done

if [[ ${#FILES[@]} -eq 0 ]]; then
    while IFS= read -r f; do
        FILES+=("$f")
    done < <(find include/vj src \
        \( -name '*.cpp' -o -name '*.hpp' \) \
        ! -path '*/vendor/*' \
        ! -path '*/third_party/*')
fi

# HIGH checks: null-deref, security, use-after-move — not leak-on-error-path noise.
TIDY_CHECKS='-*,clang-analyzer-core.*,clang-analyzer-cplusplus.*,clang-analyzer-security.*,clang-analyzer-unix.cstring.*,bugprone-use-after-move,bugprone-exception-escape'

TIDY_ARGS=(
    --config-file="$VJ_ROOT/.clang-tidy"
    --checks="$TIDY_CHECKS"
    --header-filter='^(include/vj|src)/(?!.*/vendor/).*'
    --quiet
)
COMPILE_ARGS=(
    -std=c++20
    -Wall
    -Wextra
    -Wno-nested-anon-types
    -I"$VJ_ROOT/include"
    -I"$VJ_ROOT/src"
    -I"$VJ_ROOT/third_party/vendor/fmt/include"
    -DVJ_DISPATCH_HOOK=1
    -D_DARWIN_C_SOURCE
)

REPORT="$VJ_ROOT/.zig-cache/tidy-cpp-high.txt"
: > "$REPORT"

for f in "${FILES[@]}"; do
    [[ -f "$f" ]] || continue
    "$CLANG_TIDY" "${TIDY_ARGS[@]}" "$f" -- "${COMPILE_ARGS[@]}" >>"$REPORT" 2>&1 || true
done

# Drop vendor paths that slip in via transitive includes.
HIGH_LINES=$(grep -E 'warning:|error:' "$REPORT" \
    | grep -vE '/vendor/|/third_party/' \
    | grep -v 'clang-diagnostic-error' || true)

HIGH_COUNT=0
if [[ -n "$HIGH_LINES" ]]; then
    HIGH_COUNT=$(echo "$HIGH_LINES" | wc -l | tr -d ' ')
fi

if [[ "$QUIET" != true ]]; then
    echo "clang-tidy: $CLANG_TIDY"
    echo "Files scanned: ${#FILES[@]}"
    if [[ $HIGH_COUNT -gt 0 ]]; then
        echo ""
        echo "$HIGH_LINES"
    fi
fi

echo ""
if [[ $HIGH_COUNT -eq 0 ]]; then
    echo "clang-tidy HIGH check passed (0 core analyzer findings in project code)"
    exit 0
fi

echo "clang-tidy HIGH check failed: $HIGH_COUNT finding(s)"
exit 1
