#!/bin/bash
artifact_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "$artifact_script_dir/../lib/artifacts/require_root.sh"
# Lexer hot-path timing (macOS/Linux). Linux users can also run perf stat manually.
set -e

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PROJECT_ROOT="$(dirname "$SCRIPT_DIR")"
VJ="$PROJECT_ROOT/$VJ_ARTIFACT_ROOT/bin/vj"
FILE="${1:-$PROJECT_ROOT/benchmarks/fixtures/largeFile.vj}"

if [ ! -x "$VJ" ]; then
    echo "Error: vj binary not found at $VJ (run: zig build)" >&2
    exit 1
fi

if [ ! -f "$FILE" ]; then
    echo "Error: file not found: $FILE" >&2
    exit 1
fi

echo "=== vj lex perf ==="
echo "Binary: $VJ"
echo "File:   $FILE ($(wc -l < "$FILE") lines)"
echo ""

if command -v perf >/dev/null 2>&1; then
    perf stat "$VJ" lex "$FILE"
else
    echo "(perf not available — using /usr/bin/time)"
    /usr/bin/time -p "$VJ" lex "$FILE" >/dev/null
fi
