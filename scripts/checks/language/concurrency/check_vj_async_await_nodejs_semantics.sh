#!/usr/bin/env bash
artifact_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "$artifact_script_dir/../../../lib/artifacts/require_root.sh"
# Node.js usage parity for async/await with libuv-driven completion.

set -euo pipefail

repo_root="$(cd "$(dirname "$0")/../../../../" && pwd)"
cd "$repo_root"

if [[ ! -x $VJ_ARTIFACT_ROOT/bin/vj ]]; then
    echo "ERROR: $VJ_ARTIFACT_ROOT/bin/vj missing; run zig build first"
    exit 1
fi

smoke_root="$(mktemp -d "${TMPDIR:-/tmp}/vj-async-await-nodejs.XXXXXX")"
cleanup() {
    rm -rf "$smoke_root"
}
trap cleanup EXIT

echo "=== Node usage: async main + await libuv timer (VM) ==="
$VJ_ARTIFACT_ROOT/bin/vj run tests/misc/testAsyncAwaitNodejsSemantics.vj \
    >"$smoke_root/nodejs.vm.log"
grep -q "ASYNC_AWAIT_NODEJS_SEMANTICS_OK" "$smoke_root/nodejs.vm.log"

echo "=== Node usage: async main + await libuv timer (native) ==="
$VJ_ARTIFACT_ROOT/bin/vj build tests/misc/testAsyncAwaitNodejsSemantics.vj --emit exe \
    -o "$smoke_root/nodejs.native" >"$smoke_root/nodejs.build.log"
"$smoke_root/nodejs.native" >"$smoke_root/nodejs.native.log"
grep -q "ASYNC_AWAIT_NODEJS_SEMANTICS_OK" "$smoke_root/nodejs.native.log"

echo "=== Node usage: await in for + try/catch (VM) ==="
$VJ_ARTIFACT_ROOT/bin/vj run tests/misc/testAsyncAwaitControlFlow.vj \
    >"$smoke_root/control.vm.log"
grep -q "ASYNC_AWAIT_CONTROL_FLOW_OK" "$smoke_root/control.vm.log"

echo "=== Node usage: await in for + try/catch (native) ==="
$VJ_ARTIFACT_ROOT/bin/vj build tests/misc/testAsyncAwaitControlFlow.vj --emit exe \
    -o "$smoke_root/control.native" >"$smoke_root/control.build.log"
"$smoke_root/control.native" >"$smoke_root/control.native.log"
grep -q "ASYNC_AWAIT_CONTROL_FLOW_OK" "$smoke_root/control.native.log"

echo "=== interim checker still green ==="
./scripts/checks/language/concurrency/check_vj_async_await_vm_native.sh

echo "PASS: async/await Node.js usage + libuv semantics"
