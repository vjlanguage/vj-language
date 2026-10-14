#!/usr/bin/env bash
set -euo pipefail

# Focused WF-POSTGA-010 gate. Keep this deliberately narrower than the final
# workflow corpus: it proves the contextual-control implementation boundary
# and both native link profiles on the current host.
repo_root="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../.." && pwd)"
zig_bin="${VJ_ZIG:-zig}"

cd "$repo_root"

echo "[WF-POSTGA-010 1/4] native grammar ownership"
python3 scripts/workflow/gates/check_native_grammar_inventory.py

echo "[WF-POSTGA-010 2/4] lowering and durable runtime"
"$zig_bin" build \
    test-workflow-contextual-lowering \
    test-workflow-structured-runtime \
    test-workflow-contextual-durable \
    test-workflow-contextual-event-durable \
    -Dre2=false --summary all

echo "[WF-POSTGA-010 3/4] generated native dynamic profile"
"$zig_bin" build test-workflow-native-contextual-controls \
    -Dre2=false --summary all

echo "[WF-POSTGA-010 4/4] generated native static profile"
"$zig_bin" build test-workflow-native-contextual-controls \
    -Dsingle_file_native=true -Dre2=false --summary all

echo "WF-POSTGA-010 focused gate: PASS"
