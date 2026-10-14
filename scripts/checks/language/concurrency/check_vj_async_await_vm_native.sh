#!/usr/bin/env bash
artifact_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "$artifact_script_dir/../../../lib/artifacts/require_root.sh"
# VM/native parity for accepted async/await syntax (PROP-2026-07-31).

set -euo pipefail

repo_root="$(cd "$(dirname "$0")/../../../../" && pwd)"
cd "$repo_root"

if [[ ! -x $VJ_ARTIFACT_ROOT/bin/vj ]]; then
    echo "ERROR: $VJ_ARTIFACT_ROOT/bin/vj missing; run zig build first"
    exit 1
fi

smoke_root="$(mktemp -d "${TMPDIR:-/tmp}/vj-async-await.XXXXXX")"
cleanup() {
    rm -rf "$smoke_root"
}
trap cleanup EXIT

echo "=== negative: await outside async ==="
if $VJ_ARTIFACT_ROOT/bin/vj run tests/misc/testAsyncAwaitOutsideAsync.vj \
    >"$smoke_root/outside.vm.log" 2>"$smoke_root/outside.vm.err"; then
    echo "ERROR: await outside async should fail"
    exit 1
fi
if ! grep -q "await" "$smoke_root/outside.vm.err"; then
    echo "ERROR: expected await diagnostic"
    cat "$smoke_root/outside.vm.err"
    exit 1
fi
echo "PASS: await outside async rejected"

echo "=== positive: server pipeline VM + native ==="
$VJ_ARTIFACT_ROOT/bin/vj run tests/misc/testAsyncAwaitServerPipeline.vj \
    >"$smoke_root/pipeline.vm.log"
grep -q "ASYNC_AWAIT_SERVER_PIPELINE_OK" "$smoke_root/pipeline.vm.log"

$VJ_ARTIFACT_ROOT/bin/vj build tests/misc/testAsyncAwaitServerPipeline.vj --emit exe \
    -o "$smoke_root/pipeline.native" >"$smoke_root/pipeline.build.log"
"$smoke_root/pipeline.native" >"$smoke_root/pipeline.native.log"
grep -q "ASYNC_AWAIT_SERVER_PIPELINE_OK" "$smoke_root/pipeline.native.log"

echo "=== library pressure still green ==="
$VJ_ARTIFACT_ROOT/bin/vj run tests/misc/testAsyncAwaitLibraryPressure.vj \
    >"$smoke_root/pressure.vm.log"
grep -q "ASYNC_AWAIT_LIBRARY_PRESSURE_OK" "$smoke_root/pressure.vm.log"

echo "PASS: async/await VM-native checker"
