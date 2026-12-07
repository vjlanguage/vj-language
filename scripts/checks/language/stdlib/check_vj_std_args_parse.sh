#!/usr/bin/env bash
artifact_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "$artifact_script_dir/../../../lib/artifacts/require_root.sh"
# VJLANG-CWAVE-001: std.args declarative parse / nested CLI / short clusters.

set -euo pipefail

repo_root="$(cd "$(dirname "$0")/../../../../" && pwd)"
cd "$repo_root"

vj_bin="${VJ_BIN:-$VJ_ARTIFACT_ROOT/bin/vj}"
if [[ ! -x "$vj_bin" ]]; then
  "$repo_root/scripts/maintenance/vj_build.sh"
fi

# Keep installed stdlib in sync for `vj run` (loads zig-out/stdlib).
mkdir -p zig-out/stdlib/std
cp -f engine/vj/cpp/std/args.vj zig-out/stdlib/std/args.vj

echo "=== std.args parse (VM) ==="
vm_out="$(VJ_RUN_CACHE=0 "$vj_bin" run tests/misc/testStdArgsParse.vj)"
echo "$vm_out" | grep -q "ARGS_PARSE_OK"

smoke_root="$(mktemp -d "${TMPDIR:-/tmp}/vj-std-args-parse.XXXXXX")"
cleanup() { rm -rf "$smoke_root"; }
trap cleanup EXIT

echo "=== std.args parse (native) ==="
"$vj_bin" build tests/misc/testStdArgsParse.vj -o "$smoke_root/args_parse"
native_out="$("$smoke_root/args_parse")"
echo "$native_out" | grep -q "ARGS_PARSE_OK"

echo "VJ std.args parse: VM and native evidence passed"
