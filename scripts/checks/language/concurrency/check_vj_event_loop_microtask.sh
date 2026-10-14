#!/usr/bin/env bash
# Phase 1 / Q1: microtask queue FIFO + nested drain (VM + native).

set -euo pipefail

artifact_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "$artifact_script_dir/../../../lib/artifacts/require_root.sh"

repo_root="$(cd "$(dirname "$0")/../../../../" && pwd)"
cd "$repo_root"

if [[ ! -x $VJ_ARTIFACT_ROOT/bin/vj ]]; then
    echo "ERROR: $VJ_ARTIFACT_ROOT/bin/vj missing; run zig build first"
    exit 1
fi

smoke_root="$(mktemp -d "${TMPDIR:-/tmp}/vj-event-loop-microtask.XXXXXX")"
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

run_vm_native tests/misc/testMicrotaskOrderBasic.vj MICROTASK_ORDER_BASIC_OK \
    SYNC_A SYNC_B MICRO_1 MICRO_2 MICROTASK_ORDER_BASIC_OK

run_vm_native tests/misc/testMicrotaskNested.vj MICROTASK_NESTED_OK \
    SYNC OUTER INNER MICROTASK_NESTED_OK

echo "=== testEventLoopDrainOnce (VM) ==="
$VJ_ARTIFACT_ROOT/bin/vj run tests/misc/testEventLoopDrainOnce.vj \
    >"$smoke_root/drain.vm.log"
grep -q "DRAINED" "$smoke_root/drain.vm.log"
grep -q "EVENT_LOOP_DRAIN_ONCE_OK" "$smoke_root/drain.vm.log"
expect_order "$smoke_root/drain.vm.log" DRAINED EVENT_LOOP_DRAIN_ONCE_OK

echo "=== testEventLoopDrainOnce (native) ==="
$VJ_ARTIFACT_ROOT/bin/vj build tests/misc/testEventLoopDrainOnce.vj --emit exe \
    -o "$smoke_root/drain.native" >"$smoke_root/drain.build.log"
"$smoke_root/drain.native" >"$smoke_root/drain.native.log"
grep -q "DRAINED" "$smoke_root/drain.native.log"
grep -q "EVENT_LOOP_DRAIN_ONCE_OK" "$smoke_root/drain.native.log"
expect_order "$smoke_root/drain.native.log" DRAINED EVENT_LOOP_DRAIN_ONCE_OK

echo "PASS: event-loop microtask queue (Q1 Phase 1)"
