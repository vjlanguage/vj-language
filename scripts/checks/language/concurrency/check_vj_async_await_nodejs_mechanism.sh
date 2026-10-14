#!/usr/bin/env bash
artifact_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "$artifact_script_dir/../../../lib/artifacts/require_root.sh"
# G1: Node.js-aligned async/await mechanism gate (Promise + queues + await).

set -euo pipefail

repo_root="$(cd "$(dirname "$0")/../../../../" && pwd)"
cd "$repo_root"

if [[ ! -x $VJ_ARTIFACT_ROOT/bin/vj ]]; then
    echo "ERROR: $VJ_ARTIFACT_ROOT/bin/vj missing; run zig build first"
    exit 1
fi

echo "=== G1: event-loop queues (Q1/Q2/Q3/Q4/Q5) ==="
./scripts/checks/language/concurrency/check_vj_event_loop_microtask.sh
./scripts/checks/language/concurrency/check_vj_event_loop_nexttick.sh
./scripts/checks/language/concurrency/check_vj_event_loop_macrotask.sh

echo "=== G1: Promise API (P1–P3) ==="
./scripts/checks/language/concurrency/check_vj_promise_p1.sh
./scripts/checks/language/concurrency/check_vj_promise_p2.sh
./scripts/checks/language/concurrency/check_vj_promise_p3.sh

echo "=== G1: async→Promise, await, park, host, native product model (P4–S2) ==="
# check-vj-await-s2 nests H1/H2 → S1 → A2/A3 → A1 → Node usage → P4.
./scripts/checks/language/concurrency/check_vj_await_s2.sh

echo "=== G1: docs claim wall (fiber not product model) ==="
python3 ./scripts/checks/language/check_vj_native_async_not_fiber_product.py

if [[ ! -f docs/reference/vj-promise-api.md ]]; then
    echo "ERROR: docs/reference/vj-promise-api.md missing (G2 surface)"
    exit 1
fi
if ! grep -q 'std.promise' docs/reference/vj-promise-api.md; then
    echo "ERROR: vj-promise-api.md must document std.promise"
    exit 1
fi
if ! grep -q 'Claim wall' docs/reference/language-reference.md; then
    echo "ERROR: language-reference Claim wall missing"
    exit 1
fi

echo "PASS: Node.js async/await mechanism gate (G1)"
