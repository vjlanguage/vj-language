#!/usr/bin/env bash
# B06-02: libuv network completion must checkpoint the owning VM/native queue
# before the next network callback is dispatched.

set -euo pipefail

artifact_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "$artifact_script_dir/../../../lib/artifacts/require_root.sh"

repo_root="$(cd "$(dirname "$0")/../../../../" && pwd)"
cd "$repo_root"

if [[ ! -x $VJ_ARTIFACT_ROOT/bin/vj ]]; then
    echo "ERROR: $VJ_ARTIFACT_ROOT/bin/vj missing; run make build first"
    exit 1
fi

smoke_root="$(mktemp -d "${TMPDIR:-/tmp}/vj-b06-02.XXXXXX")"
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

fixture="tests/misc/testTaskNetworkMicrotaskInterleaving.vj"
expected=(
    NETWORK_A_CONT
    NETWORK_THEN_A
    NETWORK_B_CONT
    NETWORK_THEN_B
    TASK_NETWORK_MICROTASK_INTERLEAVING_OK
)

echo "=== testTaskNetworkMicrotaskInterleaving (VM) ==="
"$VJ_ARTIFACT_ROOT/bin/vj" run "$fixture" >"$smoke_root/network.vm.log"
expect_order "$smoke_root/network.vm.log" "${expected[@]}"

echo "=== testTaskNetworkMicrotaskInterleaving (native) ==="
"$VJ_ARTIFACT_ROOT/bin/vj" build "$fixture" --emit exe \
    -o "$smoke_root/network.native" >"$smoke_root/network.build.log"
"$smoke_root/network.native" >"$smoke_root/network.native.log"
expect_order "$smoke_root/network.native.log" "${expected[@]}"

echo "PASS: B06-02 network Promise/microtask interleaving (VM + native)"
