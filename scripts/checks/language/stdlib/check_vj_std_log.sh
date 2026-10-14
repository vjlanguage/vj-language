#!/usr/bin/env bash
artifact_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "$artifact_script_dir/../../../lib/artifacts/require_root.sh"
# VJLANG-STDLIB-LAYER-002.2: public std.log (VM + native).

set -euo pipefail

repo_root="$(cd "$(dirname "$0")/../../../../" && pwd)"
cd "$repo_root"

vj_bin="${VJ_BIN:-$VJ_ARTIFACT_ROOT/bin/vj}"
if [[ ! -x "$vj_bin" ]]; then
  "$repo_root/scripts/maintenance/vj_build.sh"
fi

echo "=== std.log (VM) ==="
vm_out="$(VJ_RUN_CACHE=0 "$vj_bin" run tests/misc/testStdLog.vj)"
echo "$vm_out" | grep -q "LOG_OK"

smoke_root="$(mktemp -d "${TMPDIR:-/tmp}/vj-std-log.XXXXXX")"
cleanup() { rm -rf "$smoke_root"; }
trap cleanup EXIT

echo "=== std.log (native) ==="
"$vj_bin" build tests/misc/testStdLog.vj -o "$smoke_root/std_log"
native_out="$("$smoke_root/std_log")"
echo "$native_out" | grep -q "LOG_OK"

echo "VJ std.log: VM and native evidence passed"
