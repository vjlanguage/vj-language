#!/usr/bin/env bash
artifact_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "$artifact_script_dir/../../../lib/artifacts/require_root.sh"
# VJLANG-CWAVE-002: opt-in task closeOnCancel (VM + native).

set -euo pipefail

repo_root="$(cd "$(dirname "$0")/../../../../" && pwd)"
cd "$repo_root"

vj_bin="${VJ_BIN:-$VJ_ARTIFACT_ROOT/bin/vj}"
if [[ ! -x "$vj_bin" ]]; then
  "$repo_root/scripts/maintenance/vj_build.sh"
fi

mkdir -p zig-out/stdlib/std
cp -f engine/vj/cpp/std/task.vj zig-out/stdlib/std/task.vj

echo "=== std.task closeOnCancel (VM) ==="
vm_out="$(VJ_RUN_CACHE=0 "$vj_bin" run tests/misc/testStdTaskCloseOnCancel.vj)"
echo "$vm_out" | grep -q "CLOSE_ON_CANCEL_OK"

smoke_root="$(mktemp -d "${TMPDIR:-/tmp}/vj-task-close-on-cancel.XXXXXX")"
cleanup() { rm -rf "$smoke_root"; }
trap cleanup EXIT

echo "=== std.task closeOnCancel (native) ==="
"$vj_bin" build tests/misc/testStdTaskCloseOnCancel.vj -o "$smoke_root/close_on_cancel"
native_out="$("$smoke_root/close_on_cancel")"
echo "$native_out" | grep -q "CLOSE_ON_CANCEL_OK"

echo "VJ std.task closeOnCancel: VM and native evidence passed"
