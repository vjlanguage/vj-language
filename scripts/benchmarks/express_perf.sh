#!/bin/bash
# Express perf-lab timing (macOS/Linux).
#
# This is a small, explicit performance-evidence entrypoint for the current
# Stage 9C Express surface. It profiles the router-focused perf-lab test
# instead of pretending the GA quick/stress batches are benchmark reports.
set -euo pipefail

artifact_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "$artifact_script_dir/../lib/artifacts/require_root.sh"

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PROJECT_ROOT="$(cd "$SCRIPT_DIR/../.." && pwd)"
VJ="$PROJECT_ROOT/$VJ_ARTIFACT_ROOT/bin/vj"
MANIFEST="$PROJECT_ROOT/benchmarks/express_performance_manifest.json"
DEFAULT_FILE="$PROJECT_ROOT/benchmarks/express/routerProfile.vj"
FILE="${1:-$DEFAULT_FILE}"

if [ "${1:-}" = "--manifest" ] || [ "${1:-}" = "--list" ]; then
    echo "=== VJ Express performance manifest ==="
    cat "$MANIFEST"
    exit 0
fi

if [ ! -x "$VJ" ]; then
    echo "Error: vj binary not found at $VJ (run: zig build)" >&2
    exit 1
fi

if [ ! -f "$FILE" ]; then
    echo "Error: file not found: $FILE" >&2
    exit 1
fi

echo "=== VJ Express perf-lab ==="
echo "Binary:   $VJ"
echo "Manifest: $MANIFEST"
echo "Target:   $FILE"
echo ""

if command -v perf >/dev/null 2>&1; then
    echo "(using perf stat)"
    perf stat "$VJ" run "$FILE"
else
    echo "(perf not available - using /usr/bin/time)"
    /usr/bin/time -p "$VJ" run "$FILE"
fi
