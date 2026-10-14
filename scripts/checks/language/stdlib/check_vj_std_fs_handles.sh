#!/usr/bin/env bash
artifact_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "$artifact_script_dir/../../../lib/artifacts/require_root.sh"
# VJLANG-STDLIB-LAYER-002.3: public std.fs handles (VM + native).

set -euo pipefail

repo_root="$(cd "$(dirname "$0")/../../../../" && pwd)"
cd "$repo_root"

vj_bin="${VJ_BIN:-$VJ_ARTIFACT_ROOT/bin/vj}"
if [[ ! -x "$vj_bin" ]]; then
  "$repo_root/scripts/maintenance/vj_build.sh"
fi

echo "=== std.fs handles (VM) ==="
vm_out="$(VJ_RUN_CACHE=0 "$vj_bin" run tests/misc/testStdFsHandles.vj)"
[[ "$vm_out" == *"FS_HANDLES_OK"* ]]

smoke_root="$(mktemp -d "${TMPDIR:-/tmp}/vj-std-fs-handles.XXXXXX")"
cleanup() {
  rm -rf "$smoke_root"
  rm -f /tmp/vj-std-fs-handles-test.txt
}
trap cleanup EXIT

echo "=== std.fs handles (native) ==="
"$vj_bin" build tests/misc/testStdFsHandles.vj -o "$smoke_root/std_fs_handles"
native_out="$("$smoke_root/std_fs_handles")"
[[ "$native_out" == *"FS_HANDLES_OK"* ]]

echo "VJ std.fs handles: VM and native evidence passed"
