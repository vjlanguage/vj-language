#!/usr/bin/env bash
artifact_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "$artifact_script_dir/../../../lib/artifacts/require_root.sh"
# Phase 6 / A2–A3: await plain + rejected Promise throws.

set -euo pipefail

repo_root="$(cd "$(dirname "$0")/../../../../" && pwd)"
cd "$repo_root"

if [[ ! -x $VJ_ARTIFACT_ROOT/bin/vj ]]; then
    echo "ERROR: $VJ_ARTIFACT_ROOT/bin/vj missing; run zig build first"
    exit 1
fi

smoke_root="$(mktemp -d "${TMPDIR:-/tmp}/vj-await-a2a3.XXXXXX")"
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
    $VJ_ARTIFACT_ROOT/bin/vj build "$fixture" --emit exe \
        -o "$smoke_root/${base}.native" >"$smoke_root/${base}.build.log"
    "$smoke_root/${base}.native" >"$smoke_root/${base}.native.log"
    grep -q "$marker" "$smoke_root/${base}.native.log"
    if [[ $# -gt 0 ]]; then
        expect_order "$smoke_root/${base}.native.log" "$@"
    fi
}

# Node: await 1 continues after caller GOT, before timer macrotask.
run_vm_native tests/misc/testAwaitPlainValue.vj AWAIT_PLAIN_VALUE_OK \
    START IN GOT AFTER TIMER AWAIT_PLAIN_VALUE_OK

run_vm_native tests/misc/testAwaitRejectedPromise.vj AWAIT_REJECTED_PROMISE_OK \
    CATCH AWAIT_REJECTED_PROMISE_OK

run_vm_native tests/misc/testAwaitAsyncThrow.vj AWAIT_ASYNC_THROW_OK \
    CATCH AWAIT_ASYNC_THROW_OK

./scripts/checks/language/concurrency/check_vj_await_a1.sh

echo "PASS: await plain + reject (A2/A3)"
