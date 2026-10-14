#!/usr/bin/env bash
artifact_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "$artifact_script_dir/../../lib/artifacts/require_root.sh"
# LT-018.5: typed collections product / negative / lookup parity (VM + native).

set -euo pipefail

repo_root="$(cd "$(dirname "$0")/../../../" && pwd)"
cd "$repo_root"

smoke_root="$(mktemp -d "${TMPDIR:-/tmp}/vj-collections-parity.XXXXXX")"
cleanup() { rm -rf "$smoke_root"; }
trap cleanup EXIT

run_fixture() {
    local fixture="$1"
    local name
    name="$(basename "$fixture" .vj)"
    $VJ_ARTIFACT_ROOT/bin/vj run "$fixture" --no-cache >"$smoke_root/$name.vm.log"
    $VJ_ARTIFACT_ROOT/bin/vj build "$fixture" --emit exe -o "$smoke_root/$name.native" \
        >"$smoke_root/$name.build.log"
    "$smoke_root/$name.native" >"$smoke_root/$name.native.log"
}

python3 scripts/checks/language/check_vj_collections_iteration_audit.py
python3 scripts/checks/language/check_vj_collections_missing_ops.py
python3 scripts/checks/language/check_vj_collections_semantics_contract.py

run_fixture tests/misc/testTypedMapLookupContract.vj
run_fixture tests/misc/testTypedCollectionsNegativeContract.vj
run_fixture tests/misc/testTypedCollectionsProductWorkloads.vj
run_fixture tests/misc/testTypedCollectionsVjValueContract.vj

echo "VJ collections product/negative/parity VM-native matrix passed"
