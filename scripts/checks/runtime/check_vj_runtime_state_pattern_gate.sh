#!/usr/bin/env bash
set -euo pipefail

check_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
repo_root="$(cd "$check_script_dir/../../.." && pwd)"
cd "$repo_root"

artifact_root="${VJ_ARTIFACT_ROOT:-$(scripts/lib/artifacts/resolve_root.sh)}"
export VJ_ARTIFACT_ROOT="$artifact_root"

bash scripts/checks/runtime/check_vj_task_typed_state_vm_native.sh
bash scripts/checks/runtime/check_vj_net_http_response_state_vm_native.sh
bash scripts/checks/runtime/check_vj_compiler_worker_state_vm_native.sh
bash scripts/checks/runtime/check_vj_match_exhaustiveness_vm_native.sh
python3 scripts/checks/stages/check_vj_startup_state_relocation_boundary.py
python3 scripts/checks/runtime/check_vj_durable_workflow_state_contract.py

echo "VJ runtime state and pattern gate: PASS"
