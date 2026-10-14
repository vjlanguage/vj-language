#!/usr/bin/env bash
# LT-029.4: aggregate Stage Four server VM/native acceptance commands.

set -euo pipefail

repo_root="$(cd "$(dirname "$0")/../../../" && pwd)"
cd "$repo_root"

contract=docs/plan/vj-language-stage-four-server-repeatable-commands-2026-07-30.md
if [[ ! -f "$contract" ]]; then
    echo "ERROR: missing 029.4 commands contract"
    exit 1
fi
for phrase in \
    "VJLANG-LT-029.4" \
    "check_vj_stage_four_server_observables_contract.py" \
    "check_vj_stage_four_server_vm_native_compare.sh" \
    "check_vj_stage_four_server_module_package_ffi_resource.sh" \
    "check-vj-stage-four-server" \
    "check_vj_stage_four_server_acceptance.sh" \
    "Forbidden"
do
    if ! grep -Fq "$phrase" "$contract"; then
        echo "ERROR: 029.4 contract missing: $phrase"
        exit 1
    fi
done

python3 scripts/checks/stages/check_vj_stage_four_server_observables_contract.py
./scripts/checks/stages/check_vj_stage_four_server_module_package_ffi_resource.sh
make check-vj-stage-four-server

echo "VJ Stage Four 029.4: repeatable server acceptance commands passed"
echo "VJ Stage Four 029: server VM/native acceptance complete"
