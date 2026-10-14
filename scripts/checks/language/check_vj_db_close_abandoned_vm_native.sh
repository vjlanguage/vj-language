#!/usr/bin/env bash
# Verify explicit db close/resultFree and fail-closed reuse on VM and native,
# plus VM abandoned-handle cleanup at destroy.

set -euo pipefail

artifact_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "$artifact_script_dir/../../lib/artifacts/require_root.sh"

repo_root="$(cd "$(dirname "$0")/../../../" && pwd)"
cd "$repo_root"

smoke_root="$(mktemp -d "${TMPDIR:-/tmp}/vj-db-close-abandoned.XXXXXX")"
cleanup() { rm -rf "$smoke_root"; }
trap cleanup EXIT

fixture=tests/misc/testDbCloseAbandoned.vj
$VJ_ARTIFACT_ROOT/bin/vj run "$fixture" >"$smoke_root/vm.log"
$VJ_ARTIFACT_ROOT/bin/vj build "$fixture" --emit exe -o "$smoke_root/native" >"$smoke_root/build.log"
"$smoke_root/native" >"$smoke_root/native.log"

"$repo_root/scripts/maintenance/vj_build.sh" test-vm

echo "VJ std.db close/abandoned VM-native matrix passed"
