#!/usr/bin/env bash
artifact_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "$artifact_script_dir/../../lib/artifacts/require_root.sh"
# Verify explicit JsonValue→static conversion and soft-assign rejection on VM/native.

set -euo pipefail

repo_root="$(cd "$(dirname "$0")/../../../" && pwd)"
cd "$repo_root"

smoke_root="$(mktemp -d "${TMPDIR:-/tmp}/vj-jsonvalue-static-conversion.XXXXXX")"
cleanup() { rm -rf "$smoke_root"; }
trap cleanup EXIT

positive=tests/misc/testJsonValueExplicitAsCast.vj
negative=tests/misc/testJsonValueImplicitAssignForbidden.vj

$VJ_ARTIFACT_ROOT/bin/vj run "$positive" --no-cache >"$smoke_root/vm-positive.log"
$VJ_ARTIFACT_ROOT/bin/vj build "$positive" --emit exe -o "$smoke_root/native" >"$smoke_root/build.log"
"$smoke_root/native" >"$smoke_root/native-positive.log"

set +e
$VJ_ARTIFACT_ROOT/bin/vj run "$negative" --no-cache >"$smoke_root/vm-negative.log"
neg_rc=$?
set -e
if [[ "$neg_rc" -eq 0 ]]; then
    echo "ERROR: soft JsonValue assign should fail semantic analysis" >&2
    exit 1
fi

python3 scripts/checks/language/check_vj_jsonvalue_static_conversion_contract.py

echo "VJ JsonValue explicit static conversion VM-native matrix passed"
