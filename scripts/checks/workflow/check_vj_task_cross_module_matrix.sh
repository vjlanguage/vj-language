#!/usr/bin/env bash
artifact_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "$artifact_script_dir/../../lib/artifacts/require_root.sh"
# Run cross-module task functions and closures through VM/native paths.

set -euo pipefail

repo_root="$(cd "$(dirname "$0")/../../../" && pwd)"
cd "$repo_root"

smoke_root="$(mktemp -d "${TMPDIR:-/tmp}/vj-task-cross-module.XXXXXX")"
cleanup() {
    rm -rf "$smoke_root"
}
trap cleanup EXIT

fixture=tests/misc/testTaskCrossModuleClosure.vj
$VJ_ARTIFACT_ROOT/bin/vj run "$fixture" >"$smoke_root/vm.log"
$VJ_ARTIFACT_ROOT/bin/vj build "$fixture" --emit exe \
    -o "$smoke_root/native" >"$smoke_root/build.log"
"$smoke_root/native" >"$smoke_root/native.log"

echo "VJ task cross-module VM-native matrix passed"
