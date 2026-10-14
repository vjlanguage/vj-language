#!/usr/bin/env bash
artifact_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "$artifact_script_dir/../../../lib/artifacts/require_root.sh"
# VJLANG-STDLIB-LAYER-002.6: public seeded PRNG (VM + native).

set -euo pipefail

repo_root="$(cd "$(dirname "$0")/../../../../" && pwd)"
cd "$repo_root"

vj_bin="${VJ_BIN:-$VJ_ARTIFACT_ROOT/bin/vj}"
if [[ ! -x "$vj_bin" ]]; then
  "$repo_root/scripts/maintenance/vj_build.sh"
fi

echo "=== std.math PRNG (VM) ==="
vm_out="$(VJ_RUN_CACHE=0 "$vj_bin" run tests/misc/testStdMathPrng.vj)"
echo "$vm_out" | grep -q "MATH_PRNG_OK"

smoke_root="$(mktemp -d "${TMPDIR:-/tmp}/vj-std-math-prng.XXXXXX")"
cleanup() { rm -rf "$smoke_root"; }
trap cleanup EXIT

echo "=== std.math PRNG (native) ==="
"$vj_bin" build tests/misc/testStdMathPrng.vj -o "$smoke_root/std_math_prng"
native_out="$("$smoke_root/std_math_prng")"
echo "$native_out" | grep -q "MATH_PRNG_OK"

echo "VJ std.math PRNG: VM and native evidence passed"
