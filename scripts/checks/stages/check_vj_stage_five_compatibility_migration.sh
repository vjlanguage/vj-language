#!/usr/bin/env bash
artifact_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "$artifact_script_dir/../../lib/artifacts/require_root.sh"
# LT-043: Stage Five compatibility/migration gate.

set -euo pipefail

repo_root="$(cd "$(dirname "$0")/../../../" && pwd)"
cd "$repo_root"

python3 scripts/checks/stages/check_vj_stage_five_compatibility_migration_contract.py

fixture=tests/misc/testStageFiveCompatibilityCamelCase.vj
expected='STAGE5_COMPAT camelCase=ok aliases=rejected exit=0'

if [[ ! -x $VJ_ARTIFACT_ROOT/bin/vj ]]; then
    echo "ERROR: missing $VJ_ARTIFACT_ROOT/bin/vj"
    exit 1
fi

smoke="$(mktemp -d "${TMPDIR:-/tmp}/vj-stage5-compat.XXXXXX")"
cleanup() { rm -rf "$smoke"; }
trap cleanup EXIT

$VJ_ARTIFACT_ROOT/bin/vj run "$fixture" >"$smoke/vm.out"
$VJ_ARTIFACT_ROOT/bin/vj build "$fixture" --emit exe -o "$smoke/native" >"$smoke/build.log"
"$smoke/native" >"$smoke/native.out"

vm_line="$(grep -E '^STAGE5_COMPAT ' "$smoke/vm.out" | tail -n 1 || true)"
native_line="$(grep -E '^STAGE5_COMPAT ' "$smoke/native.out" | tail -n 1 || true)"
if [[ "$vm_line" != "$expected" || "$native_line" != "$expected" ]]; then
    echo "ERROR: compatibility fixture mismatch"
    echo "  expected: $expected"
    echo "  vm:       $vm_line"
    echo "  native:   $native_line"
    exit 1
fi

echo "VJ Stage Five compatibility/migration gate passed"
echo "VJ Stage Five: completes VJLANG-LT-043"
