#!/usr/bin/env bash
artifact_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "$artifact_script_dir/../../lib/artifacts/require_root.sh"
# LT-015.5: aggregate VM/native, diagnostics, formatter, and docs closure.

set -euo pipefail

repo_root="$(cd "$(dirname "$0")/../../../" && pwd)"
cd "$repo_root"

smoke_root="$(mktemp -d "${TMPDIR:-/tmp}/vj-serialization-config-closure.XXXXXX")"
cleanup() { rm -rf "$smoke_root"; }
trap cleanup EXIT

python3 scripts/checks/language/check_vj_serialization_config_boundary_contract.py
python3 scripts/checks/language/check_vj_jsonvalue_static_conversion_contract.py
python3 scripts/checks/language/check_vj_serialization_schema_policy_contract.py
python3 scripts/checks/language/check_vj_product_config_fixtures_contract.py

./scripts/checks/language/check_vj_jsonvalue_static_conversion_vm_native.sh
./scripts/checks/language/check_vj_serialization_schema_policy_vm_native.sh
./scripts/checks/language/check_vj_product_config_fixtures_vm_native.sh

# Soft-assign diagnostic must remain a hard semantic error.
# Capture stdout and stderr; semantic diagnostics are printed on stdout here.
set +e
$VJ_ARTIFACT_ROOT/bin/vj run tests/misc/testJsonValueImplicitAssignForbidden.vj --no-cache \
    >"$smoke_root/soft-assign.stdout" 2>"$smoke_root/soft-assign.stderr"
soft_rc=$?
set -e
cat "$smoke_root/soft-assign.stdout" "$smoke_root/soft-assign.stderr" \
    >"$smoke_root/soft-assign.log"
if [[ "$soft_rc" -eq 0 ]]; then
    echo "ERROR: JsonValue soft assign should fail" >&2
    exit 1
fi
if ! grep -q "Initializer type does not match declared type" "$smoke_root/soft-assign.log"; then
    echo "ERROR: missing soft-assign diagnostic text" >&2
    cat "$smoke_root/soft-assign.log" >&2
    exit 1
fi

$VJ_ARTIFACT_ROOT/bin/vjfmt --check \
    engine/vj/cpp/std/jsonValue.vj \
    tests/misc/testJsonValueExplicitAsCast.vj \
    tests/misc/testJsonSchemaFieldPolicy.vj \
    tests/misc/testProductConfigFixtures.vj

python3 scripts/checks/language/check_vj_serialization_config_docs_contract.py

echo "VJ serialization/configuration LT-015 closure passed"
