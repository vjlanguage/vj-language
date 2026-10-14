#!/usr/bin/env bash
artifact_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "$artifact_script_dir/../../lib/artifacts/require_root.sh"
# Verify LT-015.4 product-shaped configuration fixtures on VM and native.

set -euo pipefail

repo_root="$(cd "$(dirname "$0")/../../../" && pwd)"
cd "$repo_root"

smoke_root="$(mktemp -d "${TMPDIR:-/tmp}/vj-product-config.XXXXXX")"
cleanup() { rm -rf "$smoke_root"; }
trap cleanup EXIT

fixture=tests/misc/testProductConfigFixtures.vj
$VJ_ARTIFACT_ROOT/bin/vj run "$fixture" --no-cache >"$smoke_root/vm.log"
$VJ_ARTIFACT_ROOT/bin/vj build "$fixture" --emit exe -o "$smoke_root/native" >"$smoke_root/build.log"
"$smoke_root/native" >"$smoke_root/native.log"

python3 scripts/checks/language/check_vj_product_config_fixtures_contract.py

echo "VJ product configuration fixtures VM-native matrix passed"
