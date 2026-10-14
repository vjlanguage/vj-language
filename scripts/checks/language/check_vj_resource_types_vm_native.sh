#!/usr/bin/env bash
artifact_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "$artifact_script_dir/../../lib/artifacts/require_root.sh"
# LT-019.5: aggregate verification across all shipped resource-handle classes.

set -euo pipefail

repo_root="$(cd "$(dirname "$0")/../../../" && pwd)"
cd "$repo_root"

smoke_root="$(mktemp -d "${TMPDIR:-/tmp}/vj-resource-types.XXXXXX")"
cleanup() { rm -rf "$smoke_root"; }
trap cleanup EXIT

python3 scripts/checks/language/check_vj_resource_handle_inventory.py
python3 scripts/checks/language/check_vj_resource_ownership_defer_contract.py
python3 scripts/checks/language/check_vj_resource_gc_abandoned_cleanup_contract.py
python3 scripts/checks/language/check_vj_resource_invalid_use_diagnostics_contract.py
python3 scripts/checks/language/check_vj_resource_verification_matrix_contract.py

./scripts/checks/language/check_vj_fs_resources_vm_native.sh
./scripts/checks/language/check_vj_socket_loopback_failure_vm_native.sh
./scripts/checks/language/check_vj_process_matrix_vm_native.sh
./scripts/checks/workflow/check_vj_task_close_matrix.sh

python3 scripts/checks/language/check_vj_database_abandoned_cleanup_contract.py
fixture=tests/misc/testDbCloseAbandoned.vj
$VJ_ARTIFACT_ROOT/bin/vj run "$fixture" >"$smoke_root/db.vm.log"
$VJ_ARTIFACT_ROOT/bin/vj build "$fixture" --emit exe -o "$smoke_root/db.native" \
    >"$smoke_root/db.build.log"
"$smoke_root/db.native" >"$smoke_root/db.native.log"

./scripts/checks/language/check_vj_typed_collections_lookup_vm_native.sh

echo "VJ resource-handle cross-type VM-native matrix passed"
