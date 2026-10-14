#!/usr/bin/env bash
artifact_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "$artifact_script_dir/../../../lib/artifacts/require_root.sh"
# VJLANG-STDLIB-LAYER-002.5: filesystem-aware resolveWithin / resolveSymlinks (VM + native).

set -euo pipefail

repo_root="$(cd "$(dirname "$0")/../../../../" && pwd)"
cd "$repo_root"

vj_bin="${VJ_BIN:-$VJ_ARTIFACT_ROOT/bin/vj}"
if [[ ! -x "$vj_bin" ]]; then
  "$repo_root/scripts/maintenance/vj_build.sh"
fi

test_root="$(mktemp -d "${TMPDIR:-/tmp}/vj-resolve-within-test.XXXXXX")"
cleanup() {
  rm -rf "$test_root"
}
trap cleanup EXIT

has_symlink=0
if ln -s / "$test_root/escape_link" 2>/dev/null; then
  has_symlink=1
fi

export VJ_RESOLVE_WITHIN_ROOT="$test_root"
export VJ_RESOLVE_WITHIN_HAS_SYMLINK="$has_symlink"

echo "=== resolveWithin / resolveSymlinks (VM) ==="
vm_out="$(VJ_RUN_CACHE=0 "$vj_bin" run tests/misc/testStdPathResolveWithin.vj)"
[[ "$vm_out" == *"RESOLVE_WITHIN_OK"* ]]

rm -rf "$test_root"
mkdir -p "$test_root"
if [[ "$has_symlink" == "1" ]]; then
  ln -s / "$test_root/escape_link"
fi

echo "=== resolveWithin / resolveSymlinks (native) ==="
"$vj_bin" build tests/misc/testStdPathResolveWithin.vj -o "$test_root/std_path_resolve_within"
native_out="$("$test_root/std_path_resolve_within")"
[[ "$native_out" == *"RESOLVE_WITHIN_OK"* ]]

echo "VJ std.path resolveWithin: VM and native evidence passed"
