#!/usr/bin/env bash
artifact_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "$artifact_script_dir/../../../lib/artifacts/require_root.sh"
# VJLANG-CWAVE-003: typed Map/Set for-in library-first proof (VM + native).

set -euo pipefail

repo_root="$(cd "$(dirname "$0")/../../../../" && pwd)"
cd "$repo_root"

vj_bin="${VJ_BIN:-$VJ_ARTIFACT_ROOT/bin/vj}"
if [[ ! -x "$vj_bin" ]]; then
  "$repo_root/scripts/maintenance/vj_build.sh"
fi

mkdir -p zig-out/stdlib/std
cp -f engine/vj/cpp/std/collections.vj zig-out/stdlib/std/collections.vj

fixture=tests/misc/testStdTypedForInLibraryProof.vj

echo "=== typed for-in library proof (VM) ==="
vm_out="$(VJ_RUN_CACHE=0 "$vj_bin" run "$fixture")"
echo "$vm_out" | grep -q "TYPED_FOR_IN_LIBRARY_OK"

smoke_root="$(mktemp -d "${TMPDIR:-/tmp}/vj-typed-for-in-library.XXXXXX")"
cleanup() { rm -rf "$smoke_root"; }
trap cleanup EXIT

echo "=== typed for-in library proof (native) ==="
"$vj_bin" build "$fixture" -o "$smoke_root/typed_for_in"
native_out="$("$smoke_root/typed_for_in")"
echo "$native_out" | grep -q "TYPED_FOR_IN_LIBRARY_OK"

python3 - <<'PY'
from pathlib import Path
text = Path("engine/vj/cpp/std/collections.vj").read_text(encoding="utf-8")
for phrase in (
    "export func typedMapEntries(",
    "export func typedSetValues(",
    "for entry in typedMapEntries",
    "for value in typedSetValues",
):
    if phrase not in text:
        raise SystemExit(f"missing collections surface/docs: {phrase}")
print("typed Map/Set library iteration surface present")
PY

echo "VJ typed for-in library proof: VM and native evidence passed"
