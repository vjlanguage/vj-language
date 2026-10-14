#!/usr/bin/env bash
artifact_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "$artifact_script_dir/../../../lib/artifacts/require_root.sh"
# Phase 9 / S2: native stackless product model (fiber private interim only).

set -euo pipefail

repo_root="$(cd "$(dirname "$0")/../../../../" && pwd)"
cd "$repo_root"

if [[ ! -x $VJ_ARTIFACT_ROOT/bin/vj ]]; then
    echo "ERROR: $VJ_ARTIFACT_ROOT/bin/vj missing; run zig build first"
    exit 1
fi

python3 ./scripts/checks/language/check_vj_native_async_not_fiber_product.py

smoke_root="$(mktemp -d "${TMPDIR:-/tmp}/vj-await-s2.XXXXXX")"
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
    if [[ $# -gt 0 ]]; then
        expect_order "$smoke_root/${base}.vm.log" "$@"
    fi

    echo "=== $base (native) ==="
    local out="$smoke_root/${base}.native"
    $VJ_ARTIFACT_ROOT/bin/vj build "$fixture" --emit exe -o "$out"
    "$out" >"$smoke_root/${base}.native.log"
    grep -q "$marker" "$smoke_root/${base}.native.log"
    if [[ $# -gt 0 ]]; then
        expect_order "$smoke_root/${base}.native.log" "$@"
    fi

    # F-S2-01: token parity between VM and native for mechanism markers.
    if ! diff -u "$smoke_root/${base}.vm.log" "$smoke_root/${base}.native.log" >/dev/null; then
        # Allow VJ run banner differences: compare marker-bearing lines only.
        local vm_marks native_marks
        vm_marks="$(grep -E '^(START|IN|GOT|AFTER|TIMER|CATCH|NATIVE_AWAIT_DEEP_STACK_OK|NATIVE_STACKLESS_ASYNC_CFG_OK|AWAIT_|ASYNC_|PROMISE_|VM_|PENDING_)' "$smoke_root/${base}.vm.log" || true)"
        native_marks="$(grep -E '^(START|IN|GOT|AFTER|TIMER|CATCH|NATIVE_AWAIT_DEEP_STACK_OK|NATIVE_STACKLESS_ASYNC_CFG_OK|AWAIT_|ASYNC_|PROMISE_|VM_|PENDING_)' "$smoke_root/${base}.native.log" || true)"
        if [[ "$vm_marks" != "$native_marks" ]]; then
            echo "ERROR: VM/native token parity mismatch for $base"
            echo "--- VM ---"
            echo "$vm_marks"
            echo "--- native ---"
            echo "$native_marks"
            exit 1
        fi
    fi
}

# F-S2-01 reuse: await / async Promise path on native with VM token parity.
run_vm_native tests/misc/testAwaitPlainValue.vj AWAIT_PLAIN_VALUE_OK \
    START IN GOT AFTER TIMER AWAIT_PLAIN_VALUE_OK
run_vm_native tests/misc/testAsyncReturnsPromise.vj ASYNC_RETURNS_PROMISE_OK
run_vm_native tests/misc/testNativeAwaitDeepStack.vj NATIVE_AWAIT_DEEP_STACK_OK \
    START IN GOT AFTER NATIVE_AWAIT_DEEP_STACK_OK
run_vm_native tests/misc/testNativeStacklessAsyncCfg.vj NATIVE_STACKLESS_ASYNC_CFG_OK

# Keep host lifetime + unhandled rejection + S1 green.
./scripts/checks/language/concurrency/check_vj_await_h1_h2.sh

echo "PASS: native async stackless product model (S2; fiber private interim)"
