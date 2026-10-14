#!/usr/bin/env bash
artifact_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "$artifact_script_dir/../../../lib/artifacts/require_root.sh"
# Phase 5 / P4: async functions return Promise (VM + native).

set -euo pipefail

repo_root="$(cd "$(dirname "$0")/../../../../" && pwd)"
cd "$repo_root"

if [[ ! -x $VJ_ARTIFACT_ROOT/bin/vj ]]; then
    echo "ERROR: $VJ_ARTIFACT_ROOT/bin/vj missing; run zig build first"
    exit 1
fi

smoke_root="$(mktemp -d "${TMPDIR:-/tmp}/vj-promise-p4.XXXXXX")"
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

# Node: START, IN, GOT, MID, AFTER, THEN (caller continues before post-await body).
run_vm_native tests/misc/testAsyncReturnsPromise.vj ASYNC_RETURNS_PROMISE_OK \
    START IN GOT MID AFTER THEN ASYNC_RETURNS_PROMISE_OK

run_vm_native tests/misc/testAsyncRejectsPromise.vj ASYNC_REJECTS_PROMISE_OK \
    CATCH ASYNC_REJECTS_PROMISE_OK

run_vm_native tests/misc/testAsyncPromiseThen.vj ASYNC_PROMISE_THEN_OK \
    THEN ASYNC_PROMISE_THEN_OK

# Prior Promise phases stay green. Nested `await asyncFn()` Node usage is A1
# (await lowers onto Promise); do not gate P4 on that fixture while await is
# still waitFor on task handles.
./scripts/checks/language/concurrency/check_vj_promise_p3.sh

echo "PASS: async returns Promise (P4)"
