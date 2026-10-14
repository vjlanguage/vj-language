#!/usr/bin/env bash
artifact_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "$artifact_script_dir/../../lib/artifacts/require_root.sh"
# LT-021.2: three product users for every Stage Two promoted capability.

set -euo pipefail

repo_root="$(cd "$(dirname "$0")/../../../" && pwd)"
cd "$repo_root"

smoke_root="$(mktemp -d "${TMPDIR:-/tmp}/vj-stage-two-users.XXXXXX")"
cleanup() { rm -rf "$smoke_root"; }
trap cleanup EXIT

python3 scripts/checks/stages/check_vj_stage_two_product_users_contract.py

./scripts/checks/language/check_vj_product_fixtures_vm_native.sh
./scripts/checks/language/check_vj_fs_product_fixtures_vm_native.sh
./scripts/checks/language/check_vj_product_config_fixtures_vm_native.sh
./scripts/checks/language/check_vj_product_logging_examples_vm_native.sh
./scripts/checks/language/check_vj_collections_product_parity_vm_native.sh
./scripts/checks/language/check_vj_cli_compiler_tool_fixture_vm_native.sh

fixture=tests/misc/testStageTwoPromotedCapabilityUsers.vj
$VJ_ARTIFACT_ROOT/bin/vj run "$fixture" --no-cache >"$smoke_root/vm.log"
$VJ_ARTIFACT_ROOT/bin/vj build "$fixture" --emit exe -o "$smoke_root/native" \
    >"$smoke_root/build.log"
"$smoke_root/native" >"$smoke_root/native.log"

if ! grep -q "stage two promoted capability users ok" "$smoke_root/vm.log"; then
    echo "ERROR: VM gap-fill missing success marker"
    exit 1
fi
if ! grep -q "stage two promoted capability users ok" "$smoke_root/native.log"; then
    echo "ERROR: native gap-fill missing success marker"
    exit 1
fi

echo "VJ Stage Two three-product-users matrix passed"
