#!/usr/bin/env bash
artifact_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "$artifact_script_dir/../../lib/artifacts/require_root.sh"
# Verify LT-015.3 schema/nullability/defaults field policy on VM and native.

set -euo pipefail

repo_root="$(cd "$(dirname "$0")/../../../" && pwd)"
cd "$repo_root"

smoke_root="$(mktemp -d "${TMPDIR:-/tmp}/vj-serialization-schema-policy.XXXXXX")"
cleanup() { rm -rf "$smoke_root"; }
trap cleanup EXIT

fixture=tests/misc/testJsonSchemaFieldPolicy.vj
$VJ_ARTIFACT_ROOT/bin/vj run "$fixture" --no-cache >"$smoke_root/vm.log"
$VJ_ARTIFACT_ROOT/bin/vj build "$fixture" --emit exe -o "$smoke_root/native" >"$smoke_root/build.log"
"$smoke_root/native" >"$smoke_root/native.log"

python3 scripts/checks/language/check_vj_serialization_schema_policy_contract.py

echo "VJ serialization schema field policy VM-native matrix passed"
