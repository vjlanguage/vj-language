#!/usr/bin/env bash
artifact_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "$artifact_script_dir/../../lib/artifacts/require_root.sh"
# Verify negative std.process handle and spawn-failure behavior on VM/native.

set -euo pipefail

repo_root="$(cd "$(dirname "$0")/../../../" && pwd)"
cd "$repo_root"

# This negative fixture must compile the maintained std.process source.  Without
# an explicit source root, an installed module-pack can satisfy the import and
# make the VM lane exercise a stale module instead of the current implementation.
export VJ_STDLIB_PATH="$repo_root/engine/vj/cpp/std"

smoke_root="$(mktemp -d "${TMPDIR:-/tmp}/vj-process-negative.XXXXXX")"
cleanup() { rm -rf "$smoke_root"; }
trap cleanup EXIT

fixture=tests/misc/testProcessNegative.vj
$VJ_ARTIFACT_ROOT/bin/vj run "$fixture" >"$smoke_root/vm.log"
$VJ_ARTIFACT_ROOT/bin/vj build "$fixture" --emit exe -o "$smoke_root/native" >"$smoke_root/build.log"
"$smoke_root/native" >"$smoke_root/native.log"

echo "VJ std.process negative VM-native matrix passed"
