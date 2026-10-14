#!/usr/bin/env bash
# Verify deterministic native task teardown and the task lifecycle matrix.

set -euo pipefail

repo_root="$(cd "$(dirname "$0")/../../../" && pwd)"
cd "$repo_root"

"$repo_root/scripts/maintenance/vj_build.sh" test-native-runtime-strings
scripts/checks/workflow/check_vj_task_vm_native_parity.sh

echo "VJ task shutdown/leak gate passed"
