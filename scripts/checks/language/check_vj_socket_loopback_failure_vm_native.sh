#!/usr/bin/env bash
# Verify std.socket loopback and failure fixtures on VM and native.

set -euo pipefail

artifact_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "$artifact_script_dir/../../lib/artifacts/require_root.sh"

repo_root="$(cd "$(dirname "$0")/../../../" && pwd)"
cd "$repo_root"

smoke_root="$(mktemp -d "${TMPDIR:-/tmp}/vj-socket-vm-native.XXXXXX")"
cleanup() { rm -rf "$smoke_root"; }
trap cleanup EXIT

for fixture in tests/misc/testSocketLoopback.vj tests/misc/testSocketFailure.vj; do
    name="$(basename "$fixture" .vj)"
    $VJ_ARTIFACT_ROOT/bin/vj run "$fixture" >"$smoke_root/${name}.vm.log"
    $VJ_ARTIFACT_ROOT/bin/vj build "$fixture" --emit exe -o "$smoke_root/${name}.native" \
        >"$smoke_root/${name}.build.log"
    "$smoke_root/${name}.native" >"$smoke_root/${name}.native.log"
done

echo "VJ std.socket loopback and failure VM-native matrix passed"
