#!/usr/bin/env bash
# Phase 6 / A1: await lowers onto Promise (not waitFor identity).

set -euo pipefail

artifact_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "$artifact_script_dir/../../../lib/artifacts/require_root.sh"

repo_root="$(cd "$(dirname "$0")/../../../../" && pwd)"
cd "$repo_root"

if [[ ! -x $VJ_ARTIFACT_ROOT/bin/vj ]]; then
    echo "ERROR: $VJ_ARTIFACT_ROOT/bin/vj missing; run zig build first"
    exit 1
fi

python3 ./scripts/checks/language/concurrency/check_vj_await_lowering_not_waitfor.py

smoke_root="$(mktemp -d "${TMPDIR:-/tmp}/vj-await-a1.XXXXXX")"
cleanup() {
    rm -rf "$smoke_root"
}
trap cleanup EXIT

run_vm_native() {
    local fixture="$1"
    local marker="$2"
    shift 2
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

run_vm_native tests/misc/testAwaitNotWaitFor.vj AWAIT_NOT_WAITFOR_OK

echo "=== Node usage: async main + await libuv timer (VM/native) ==="
./scripts/checks/language/concurrency/check_vj_async_await_nodejs_semantics.sh

./scripts/checks/language/concurrency/check_vj_promise_p4.sh

echo "PASS: await lowers onto Promise (A1)"
