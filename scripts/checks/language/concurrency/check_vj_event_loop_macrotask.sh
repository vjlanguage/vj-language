#!/usr/bin/env bash
artifact_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "$artifact_script_dir/../../../lib/artifacts/require_root.sh"
# Phase 4 / Q3+Q5: libuv macrotask phases + owner drainUntilIdle (VM + native).

set -euo pipefail

repo_root="$(cd "$(dirname "$0")/../../../../" && pwd)"
cd "$repo_root"

if [[ ! -x $VJ_ARTIFACT_ROOT/bin/vj ]]; then
    echo "ERROR: $VJ_ARTIFACT_ROOT/bin/vj missing; run zig build first"
    exit 1
fi

smoke_root="$(mktemp -d "${TMPDIR:-/tmp}/vj-event-loop-macrotask.XXXXXX")"
cleanup() {
    rm -rf "$smoke_root"
}
trap cleanup EXIT

expect_order() {
    local log="$1"
    shift
    local prev=""
    local line
    for token in "$@"; do
        line="$(grep -n -F "$token" "$log" | head -n1 | cut -d: -f1 || true)"
        if [[ -z "$line" ]]; then
            echo "ERROR: missing token '$token' in $log"
            cat "$log"
            exit 1
        fi
        if [[ -n "$prev" && "$line" -le "$prev" ]]; then
            echo "ERROR: token '$token' (line $line) not after previous (line $prev) in $log"
            cat "$log"
            exit 1
        fi
        prev="$line"
    done
}

run_vm_native() {
    local fixture="$1"
    local marker="$2"
    shift 2
    local base
    base="$(basename "$fixture" .vj)"

    echo "=== $base (VM) ==="
    $VJ_ARTIFACT_ROOT/bin/vj run "$fixture" >"$smoke_root/${base}.vm.log"
    grep -q "$marker" "$smoke_root/${base}.vm.log"
    expect_order "$smoke_root/${base}.vm.log" "$@"

    echo "=== $base (native) ==="
    $VJ_ARTIFACT_ROOT/bin/vj build "$fixture" --emit exe \
        -o "$smoke_root/${base}.native" >"$smoke_root/${base}.build.log"
    "$smoke_root/${base}.native" >"$smoke_root/${base}.native.log"
    grep -q "$marker" "$smoke_root/${base}.native.log"
    expect_order "$smoke_root/${base}.native.log" "$@"
}

# Node: Promise.then before setTimeout(0).
run_vm_native tests/misc/testTimerAfterMicrotask.vj TIMER_AFTER_MICROTASK_OK \
    SYNC THEN TIMER TIMER_AFTER_MICROTASK_OK

# Node: from a timer callback, setImmediate before setTimeout(0).
run_vm_native tests/misc/testImmediatePhase.vj IMMEDIATE_PHASE_OK \
    SYNC IMM TIMER IMMEDIATE_PHASE_OK

# Node: microtasks between two timer callbacks.
run_vm_native tests/misc/testMacrotaskInterleavedMicrotasks.vj MACROTASK_INTERLEAVED_OK \
    SYNC T1 M1 T2 MACROTASK_INTERLEAVED_OK

# Owner drain stays alive for a pending timer.
run_vm_native tests/misc/testEventLoopDrainAlive.vj EVENT_LOOP_DRAIN_ALIVE_OK \
    SYNC SCHEDULED TIMER EVENT_LOOP_DRAIN_ALIVE_OK

# Keep Q2/Q4 green.
./scripts/checks/language/concurrency/check_vj_event_loop_nexttick.sh

echo "PASS: event-loop macrotask + drainUntilIdle (Q3+Q5)"
