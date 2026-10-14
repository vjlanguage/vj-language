#!/usr/bin/env bash
# Compatibility wrapper: positive process matrix now covers VM and native.

set -euo pipefail

repo_root="$(cd "$(dirname "$0")/../../../" && pwd)"
exec "$repo_root/scripts/checks/language/check_vj_process_vm_native.sh"
