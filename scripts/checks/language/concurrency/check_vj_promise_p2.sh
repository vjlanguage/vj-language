#!/usr/bin/env bash
# Phase 2 / P2: Promise then/catch/finally + microtask reactions (VM + native).

set -euo pipefail

artifact_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "$artifact_script_dir/../../../lib/artifacts/require_root.sh"

repo_root="$(cd "$(dirname "$0")/../../../../" && pwd)"
cd "$repo_root"

if [[ ! -x $VJ_ARTIFACT_ROOT/bin/vj ]]; then
    echo "ERROR: $VJ_ARTIFACT_ROOT/bin/vj missing; run zig build first"
    exit 1
fi

smoke_root="$(mktemp -d "${TMPDIR:-/tmp}/vj-promise-p2.XXXXXX")"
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
    if [[ "$#" -gt 0 ]]; then
        expect_order "$smoke_root/${base}.vm.log" "$@"
    fi

    echo "=== $base (native) ==="
    $VJ_ARTIFACT_ROOT/bin/vj build "$fixture" --emit exe \
        -o "$smoke_root/${base}.native" >"$smoke_root/${base}.build.log"
    "$smoke_root/${base}.native" >"$smoke_root/${base}.native.log"
    grep -q "$marker" "$smoke_root/${base}.native.log"
    if [[ "$#" -gt 0 ]]; then
        expect_order "$smoke_root/${base}.native.log" "$@"
    fi
}

run_vm_native tests/misc/testPromiseThenCatchFinally.vj PROMISE_THEN_CATCH_FINALLY_OK \
    SYNC PROMISE_THEN_CATCH_FINALLY_OK

run_vm_native tests/misc/testPromiseThenableAdopt.vj PROMISE_THENABLE_ADOPT_OK

run_vm_native tests/misc/testPromiseReactionMicrotask.vj PROMISE_REACTION_MICROTASK_OK \
    SYNC THEN MICRO TIMER PROMISE_REACTION_MICROTASK_OK

# Keep P1 green.
./scripts/checks/language/concurrency/check_vj_promise_p1.sh

echo "PASS: Promise P2 then/catch/finally + microtask reactions"
