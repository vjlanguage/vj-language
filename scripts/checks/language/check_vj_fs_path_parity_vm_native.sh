#!/usr/bin/env bash
# Aggregate VM/native gate for lexical path and filesystem foundation fixtures.

set -euo pipefail

repo_root="$(cd "$(dirname "$0")/../../../" && pwd)"
cd "$repo_root"

scripts/checks/language/check_vj_path_module_vm_native.sh
scripts/checks/language/check_vj_fs_resources_vm_native.sh
scripts/checks/language/check_vj_fs_checked_vm_native.sh
scripts/checks/language/check_vj_fs_traversal_platform_negative.sh
scripts/checks/language/check_vj_fs_product_fixtures_vm_native.sh

echo "VJ filesystem and path aggregate VM-native parity gate passed"
