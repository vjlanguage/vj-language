#!/usr/bin/env bash
artifact_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "$artifact_script_dir/../../lib/artifacts/require_root.sh"
# LT-018.4: typedMap TryGet/GetOr/Len + entries for-in on VM and native.

set -euo pipefail

repo_root="$(cd "$(dirname "$0")/../../../" && pwd)"
cd "$repo_root"

smoke_root="$(mktemp -d "${TMPDIR:-/tmp}/vj-typed-lookup.XXXXXX")"
cleanup() { rm -rf "$smoke_root"; }
trap cleanup EXIT

fixture=tests/misc/testTypedMapLookupContract.vj

$VJ_ARTIFACT_ROOT/bin/vj run "$fixture" --no-cache >"$smoke_root/vm.log"
$VJ_ARTIFACT_ROOT/bin/vj build "$fixture" --emit exe -o "$smoke_root/native" >"$smoke_root/build.log"
"$smoke_root/native" >"$smoke_root/native.log"

python3 - <<'PY'
from pathlib import Path
root = Path(".")
text = (root / "engine/vj/cpp/std/collections.vj").read_text(encoding="utf-8")
for phrase in (
    "export func typedMapTryGet(",
    "export func typedMapGetOr(",
    "export func typedMapLen(",
    "export func typedSetLen(",
    "for entry in typedMapEntries",
    "for value in typedSetValues",
):
    if phrase not in text:
        raise SystemExit(f"missing public surface: {phrase}")
print("typed collection lookup surface present in std.collections")
PY

echo "VJ typed collection lookup VM-native matrix passed"
