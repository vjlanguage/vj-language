#!/usr/bin/env bash
artifact_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "$artifact_script_dir/../../../lib/artifacts/require_root.sh"
# VJLANG-STDLIB-LAYER-002.4: public std.bytes (VM + native).

set -euo pipefail

repo_root="$(cd "$(dirname "$0")/../../../../" && pwd)"
cd "$repo_root"

vj_bin="${VJ_BIN:-$VJ_ARTIFACT_ROOT/bin/vj}"
if [[ ! -x "$vj_bin" ]]; then
  "$repo_root/scripts/maintenance/vj_build.sh"
fi

echo "=== std.bytes (VM) ==="
vm_out="$(VJ_RUN_CACHE=0 "$vj_bin" run tests/misc/testStdBytes.vj)"
echo "$vm_out" | grep -q "BYTES_OK"

smoke_root="$(mktemp -d "${TMPDIR:-/tmp}/vj-std-bytes.XXXXXX")"
cleanup() { rm -rf "$smoke_root"; }
trap cleanup EXIT

echo "=== std.bytes (native) ==="
"$vj_bin" build tests/misc/testStdBytes.vj -o "$smoke_root/std_bytes"
native_out="$("$smoke_root/std_bytes")"
echo "$native_out" | grep -q "BYTES_OK"

echo "VJ std.bytes: VM and native evidence passed"
