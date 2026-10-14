#!/usr/bin/env bash

set -euo pipefail

artifact_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "$artifact_script_dir/../../../lib/artifacts/require_root.sh"

repo_root="$(cd "$(dirname "$0")/../../../../" && pwd)"
cd "$repo_root"

if [[ ! -x $VJ_ARTIFACT_ROOT/bin/vj ]]; then
    echo "ERROR: $VJ_ARTIFACT_ROOT/bin/vj missing; run zig build first"
    exit 1
fi

smoke_root="$(mktemp -d "${TMPDIR:-/tmp}/vj-std-result-cancel-fatal.XXXXXX")"
source_pack_root="$(mktemp -d "${TMPDIR:-/tmp}/vj-std-result-cancel-fatal-pack.XXXXXX")"
cleanup() {
    rm -rf "$smoke_root" "$source_pack_root"
}
trap cleanup EXIT

export VJ_STDLIB_SEMANTIC_PACK="$source_pack_root/missing.vjsi"
export VJ_STDLIB_MODULE_PACK_DIR="$source_pack_root/missing-pack"

positive=tests/misc/testStdResultCancellationFatalContract.vj
negative=tests/misc/testStdResultAsyncInvalid.vj

echo "=== positive VM ==="
$VJ_ARTIFACT_ROOT/bin/vj run "$positive" >"$smoke_root/positive.vm.log"
grep -q "STD_RESULT_CANCELLATION_FATAL_OK" "$smoke_root/positive.vm.log"

echo "=== positive native ==="
$VJ_ARTIFACT_ROOT/bin/vj build "$positive" --emit exe \
    -o "$smoke_root/positive.native" >"$smoke_root/positive.build.log"
"$smoke_root/positive.native" >"$smoke_root/positive.native.log"
grep -q "STD_RESULT_CANCELLATION_FATAL_OK" "$smoke_root/positive.native.log"

echo "=== negative VM ==="
if $VJ_ARTIFACT_ROOT/bin/vj run "$negative" \
    >"$smoke_root/negative.vm.log" 2>"$smoke_root/negative.vm.err"; then
    echo "ERROR: invalid async Result payload should fail"
    exit 1
fi
grep -q "Enum constructor payload type mismatch" "$smoke_root/negative.vm.err"

echo "=== negative native ==="
if $VJ_ARTIFACT_ROOT/bin/vj build "$negative" --emit exe \
    -o "$smoke_root/negative.native" >"$smoke_root/negative.build.log" \
    2>"$smoke_root/negative.build.err"; then
    echo "ERROR: invalid async Result payload should fail native compilation"
    exit 1
fi
grep -q "Enum constructor payload type mismatch" "$smoke_root/negative.build.err"

echo "VJ std Result cancellation/fatal VM-native matrix passed"
