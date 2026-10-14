#!/usr/bin/env bash
# Phase 7 / S1: VM park + microtask resume (canonical).

set -euo pipefail

artifact_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "$artifact_script_dir/../../../lib/artifacts/require_root.sh"

repo_root="$(cd "$(dirname "$0")/../../../../" && pwd)"
cd "$repo_root"

if [[ ! -x $VJ_ARTIFACT_ROOT/bin/vj ]]; then
    echo "ERROR: $VJ_ARTIFACT_ROOT/bin/vj missing; run zig build first"
    exit 1
fi

python3 ./scripts/checks/language/concurrency/check_vj_await_s1.py

smoke_root="$(mktemp -d "${TMPDIR:-/tmp}/vj-await-s1.XXXXXX")"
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

run_vm() {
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

run_vm tests/misc/testVmAwaitMicrotaskResume.vj VM_AWAIT_MICROTASK_RESUME_OK \
    START IN GOT AFTER TIMER VM_AWAIT_MICROTASK_RESUME_OK

run_vm tests/misc/testVmAwaitNestedAsync.vj VM_AWAIT_NESTED_ASYNC_OK \
    START IN GOT AFTER VM_AWAIT_NESTED_ASYNC_OK

# Keep await lowering green.
./scripts/checks/language/concurrency/check_vj_await_a2_a3.sh

echo "PASS: VM await microtask resume (S1)"
