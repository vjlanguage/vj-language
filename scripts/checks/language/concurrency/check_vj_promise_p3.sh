#!/usr/bin/env bash
artifact_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "$artifact_script_dir/../../../lib/artifacts/require_root.sh"
# Phase 2 / P3: Promise statics resolve/reject/all/race/allSettled/any (VM + native).

set -euo pipefail

repo_root="$(cd "$(dirname "$0")/../../../../" && pwd)"
cd "$repo_root"

if [[ ! -x $VJ_ARTIFACT_ROOT/bin/vj ]]; then
    echo "ERROR: $VJ_ARTIFACT_ROOT/bin/vj missing; run zig build first"
    exit 1
fi

smoke_root="$(mktemp -d "${TMPDIR:-/tmp}/vj-promise-p3.XXXXXX")"
cleanup() {
    rm -rf "$smoke_root"
}
trap cleanup EXIT

run_vm_native() {
    local fixture="$1"
    local marker="$2"
    local base
    base="$(basename "$fixture" .vj)"

    echo "=== $base (VM) ==="
    $VJ_ARTIFACT_ROOT/bin/vj run "$fixture" >"$smoke_root/${base}.vm.log"
    grep -q "$marker" "$smoke_root/${base}.vm.log"

    echo "=== $base (native) ==="
    $VJ_ARTIFACT_ROOT/bin/vj build "$fixture" --emit exe \
        -o "$smoke_root/${base}.native" >"$smoke_root/${base}.build.log"
    "$smoke_root/${base}.native" >"$smoke_root/${base}.native.log"
    grep -q "$marker" "$smoke_root/${base}.native.log"
}

run_vm_native tests/misc/testPromiseStaticResolveReject.vj PROMISE_STATIC_RESOLVE_REJECT_OK
run_vm_native tests/misc/testPromiseAll.vj PROMISE_ALL_OK
run_vm_native tests/misc/testPromiseRace.vj PROMISE_RACE_OK
run_vm_native tests/misc/testPromiseAllSettled.vj PROMISE_ALL_SETTLED_OK
run_vm_native tests/misc/testPromiseAny.vj PROMISE_ANY_OK

# Keep prior Promise phases green.
./scripts/checks/language/concurrency/check_vj_promise_p2.sh

echo "PASS: Promise P3 statics resolve/reject/all/race/allSettled/any"
