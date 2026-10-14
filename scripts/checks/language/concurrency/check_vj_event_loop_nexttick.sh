#!/usr/bin/env bash
artifact_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "$artifact_script_dir/../../../lib/artifacts/require_root.sh"
# Phase 3 / Q2+Q4: nextTick before microtasks + queueMicrotask FIFO (VM + native).

set -euo pipefail

repo_root="$(cd "$(dirname "$0")/../../../../" && pwd)"
cd "$repo_root"

if [[ ! -x $VJ_ARTIFACT_ROOT/bin/vj ]]; then
    echo "ERROR: $VJ_ARTIFACT_ROOT/bin/vj missing; run zig build first"
    exit 1
fi

smoke_root="$(mktemp -d "${TMPDIR:-/tmp}/vj-event-loop-nexttick.XXXXXX")"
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

run_vm_native tests/misc/testNextTickBeforePromise.vj NEXT_TICK_BEFORE_PROMISE_OK \
    SYNC NEXTTICK THEN NEXT_TICK_BEFORE_PROMISE_OK

run_vm_native tests/misc/testNextTickNested.vj NEXT_TICK_NESTED_OK \
    SYNC TICK_OUTER TICK_INNER THEN NEXT_TICK_NESTED_OK

run_vm_native tests/misc/testQueueMicrotask.vj QUEUE_MICROTASK_OK \
    SYNC MICRO_A THEN MICRO_B QUEUE_MICROTASK_OK

# Node oracle order (process.nextTick / queueMicrotask / Promise.then):
# SYNC, TICK_1, TICK_2, MICRO_1, THEN, MICRO_FROM_TICK, TICK_FROM_MICRO.
run_vm_native tests/misc/testNextTickVsMicrotaskMatrix.vj NEXT_TICK_VS_MICROTASK_OK \
    SYNC TICK_1 TICK_2 MICRO_1 THEN MICRO_FROM_TICK TICK_FROM_MICRO NEXT_TICK_VS_MICROTASK_OK

# Keep Q1 green.
./scripts/checks/language/concurrency/check_vj_event_loop_microtask.sh

echo "PASS: event-loop nextTick + queueMicrotask (Q2+Q4)"
