#!/usr/bin/env bash
artifact_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "$artifact_script_dir/../../lib/artifacts/require_root.sh"
# Run the task success/result fixtures through both VM and native execution.

set -euo pipefail

repo_root="$(cd "$(dirname "$0")/../../../" && pwd)"
cd "$repo_root"

smoke_root="$(mktemp -d "${TMPDIR:-/tmp}/vj-task-success-result.XXXXXX")"
cleanup() {
    rm -rf "$smoke_root"
}
trap cleanup EXIT

run_fixture() {
    local fixture="$1"
    local name
    name="$(basename "$fixture" .vj)"
    $VJ_ARTIFACT_ROOT/bin/vj run "$fixture" >"$smoke_root/$name.vm.log"
    $VJ_ARTIFACT_ROOT/bin/vj build "$fixture" --emit exe \
        -o "$smoke_root/$name.native" >"$smoke_root/$name.build.log"
    "$smoke_root/$name.native" >"$smoke_root/$name.native.log"
}

run_fixture tests/misc/testTaskLifecycleParity.vj
run_fixture tests/misc/testTaskOwnerBridge.vj

echo "VJ task success/result VM-native matrix passed"
