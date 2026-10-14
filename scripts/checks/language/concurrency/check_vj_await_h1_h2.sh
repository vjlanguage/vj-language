#!/usr/bin/env bash
artifact_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "$artifact_script_dir/../../../lib/artifacts/require_root.sh"
# Phase 8 / H1–H2: async main lifetime + unhandled rejection.

set -euo pipefail

repo_root="$(cd "$(dirname "$0")/../../../../" && pwd)"
cd "$repo_root"

if [[ ! -x $VJ_ARTIFACT_ROOT/bin/vj ]]; then
    echo "ERROR: $VJ_ARTIFACT_ROOT/bin/vj missing; run zig build first"
    exit 1
fi

python3 ./scripts/checks/language/concurrency/check_vj_await_h1_h2.py

smoke_root="$(mktemp -d "${TMPDIR:-/tmp}/vj-await-h1-h2.XXXXXX")"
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

run_vm_ok() {
    local fixture="$1"
    local marker="$2"
    shift 2
    local base
    base="$(basename "$fixture" .vj)"
    echo "=== $base (VM) ==="
    $VJ_ARTIFACT_ROOT/bin/vj run "$fixture" >"$smoke_root/${base}.vm.log"
    grep -q "$marker" "$smoke_root/${base}.vm.log"
    if [[ $# -gt 0 ]]; then
        expect_order "$smoke_root/${base}.vm.log" "$@"
    fi
}

run_native_ok() {
    local fixture="$1"
    local marker="$2"
    shift 2
    local base
    base="$(basename "$fixture" .vj)"
    echo "=== $base (native) ==="
    local out="$smoke_root/${base}.native"
    $VJ_ARTIFACT_ROOT/bin/vj build "$fixture" --emit exe -o "$out"
    "$out" >"$smoke_root/${base}.native.log"
    grep -q "$marker" "$smoke_root/${base}.native.log"
    if [[ $# -gt 0 ]]; then
        expect_order "$smoke_root/${base}.native.log" "$@"
    fi
}

run_vm_ok tests/misc/testAsyncMainDrain.vj ASYNC_MAIN_DRAIN_OK \
    START ASYNC_MAIN_DRAIN_OK
run_native_ok tests/misc/testAsyncMainDrain.vj ASYNC_MAIN_DRAIN_OK \
    START ASYNC_MAIN_DRAIN_OK

run_vm_ok tests/misc/testPendingPromiseKeepsAlive.vj PENDING_PROMISE_KEEPALIVE_OK \
    START SCHEDULED THEN PENDING_PROMISE_KEEPALIVE_OK
run_native_ok tests/misc/testPendingPromiseKeepsAlive.vj PENDING_PROMISE_KEEPALIVE_OK \
    START SCHEDULED THEN PENDING_PROMISE_KEEPALIVE_OK

echo "=== testUnhandledRejectionDefault (VM fail-closed) ==="
set +e
$VJ_ARTIFACT_ROOT/bin/vj run tests/misc/testUnhandledRejectionDefault.vj \
    >"$smoke_root/unhandled.vm.out" 2>"$smoke_root/unhandled.vm.err"
vm_rc=$?
set -e
if [[ "$vm_rc" -eq 0 ]]; then
    echo "ERROR: unhandled rejection VM run should be non-zero"
    cat "$smoke_root/unhandled.vm.out" "$smoke_root/unhandled.vm.err"
    exit 1
fi
grep -q "UnhandledPromiseRejection" "$smoke_root/unhandled.vm.err"
grep -q "boom-unhandled" "$smoke_root/unhandled.vm.err"

echo "=== testUnhandledRejectionDefault (native fail-closed) ==="
set +e
$VJ_ARTIFACT_ROOT/bin/vj build tests/misc/testUnhandledRejectionDefault.vj --emit exe \
    -o "$smoke_root/unhandled.native"
"$smoke_root/unhandled.native" >"$smoke_root/unhandled.native.out" \
    2>"$smoke_root/unhandled.native.err"
native_rc=$?
set -e
if [[ "$native_rc" -eq 0 ]]; then
    echo "ERROR: unhandled rejection native run should be non-zero"
    cat "$smoke_root/unhandled.native.out" "$smoke_root/unhandled.native.err"
    exit 1
fi
grep -q "UnhandledPromiseRejection" "$smoke_root/unhandled.native.err"
grep -q "boom-unhandled" "$smoke_root/unhandled.native.err"

run_vm_ok tests/misc/testUnhandledRejectionHook.vj UNHANDLED_REJECTION_HOOK_OK \
    SCHEDULED HOOK UNHANDLED_REJECTION_HOOK_OK
run_native_ok tests/misc/testUnhandledRejectionHook.vj UNHANDLED_REJECTION_HOOK_OK \
    SCHEDULED HOOK UNHANDLED_REJECTION_HOOK_OK

# Note: HOOK runs at host after-main flush (after SCHEDULED).

# Keep S1 green.
./scripts/checks/language/concurrency/check_vj_await_s1.sh

echo "PASS: async main lifetime + unhandledRejection (H1/H2)"
