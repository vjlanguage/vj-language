#!/usr/bin/env bash
# Aggregate VM/native process matrix: positive, negative, and shell rejection.

set -euo pipefail

repo_root="$(cd "$(dirname "$0")/../../../" && pwd)"
cd "$repo_root"

./scripts/checks/language/check_vj_process_vm_native.sh
./scripts/checks/language/check_vj_process_negative_vm_native.sh
./scripts/checks/language/check_vj_process_shell_rejection_vm_native.sh
./scripts/checks/language/check_vj_process_shell_rejection_contract.py

echo "VJ std.process aggregate VM-native matrix passed"
