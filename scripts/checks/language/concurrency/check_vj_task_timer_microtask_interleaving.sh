#!/usr/bin/env bash
# B06-01: libuv task completion must checkpoint the owning VM/native queue
# before the next libuv callback is dispatched.

set -euo pipefail

artifact_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "$artifact_script_dir/../../../lib/artifacts/require_root.sh"

repo_root="$(cd "$(dirname "$0")/../../../../" && pwd)"
cd "$repo_root"

if [[ ! -x $VJ_ARTIFACT_ROOT/bin/vj ]]; then
    echo "ERROR: $VJ_ARTIFACT_ROOT/bin/vj missing; run make build first"
    exit 1
fi

smoke_root="$(mktemp -d "${TMPDIR:-/tmp}/vj-b06-01.XXXXXX")"
cleanup() {
    rm -rf "$smoke_root"
}
trap cleanup EXIT

expect_order() {
    local log="$1"
    shift
    local previous=0
    local token
    local line
    for token in "$@"; do
        line="$(awk -v token="$token" '$0 == token { print NR; exit }' "$log")"
        if [[ -z "$line" ]]; then
            echo "ERROR: missing token '$token' in $log"
            cat "$log"
            exit 1
        fi
        if (( line <= previous )); then
            echo "ERROR: token '$token' (line $line) is out of order in $log"
            cat "$log"
            exit 1
        fi
        previous="$line"
    done
}

fixture="tests/misc/testTaskTimerMicrotaskInterleaving.vj"
expected=(
    CANCELLED_TIMER_OK
    TIMER_A_CONT
    THEN_A
    TIMER_B_CONT
    THEN_B
    TASK_TIMER_MICROTASK_INTERLEAVING_OK
)

echo "=== testTaskTimerMicrotaskInterleaving (VM) ==="
"$VJ_ARTIFACT_ROOT/bin/vj" run "$fixture" >"$smoke_root/timer.vm.log"
expect_order "$smoke_root/timer.vm.log" "${expected[@]}"

echo "=== testTaskTimerMicrotaskInterleaving (native) ==="
"$VJ_ARTIFACT_ROOT/bin/vj" build "$fixture" --emit exe \
    -o "$smoke_root/timer.native" >"$smoke_root/timer.build.log"
"$smoke_root/timer.native" >"$smoke_root/timer.native.log"
expect_order "$smoke_root/timer.native.log" "${expected[@]}"

echo "PASS: B06-01 task timer Promise/microtask interleaving (VM + native)"
