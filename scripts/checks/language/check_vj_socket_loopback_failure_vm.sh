#!/usr/bin/env bash
# Verify std.socket loopback and failure fixtures on the VM path.
# Native and clean-environment verification:
# scripts/checks/language/check_vj_socket_loopback_failure_vm_native.sh
# scripts/checks/language/check_vj_socket_native_clean_env.sh

set -euo pipefail

artifact_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "$artifact_script_dir/../../lib/artifacts/require_root.sh"

repo_root="$(cd "$(dirname "$0")/../../../" && pwd)"
cd "$repo_root"

smoke_root="$(mktemp -d "${TMPDIR:-/tmp}/vj-socket-loopback.XXXXXX")"
cleanup() { rm -rf "$smoke_root"; }
trap cleanup EXIT

$VJ_ARTIFACT_ROOT/bin/vj run tests/misc/testSocketLoopback.vj >"$smoke_root/loopback.log"
$VJ_ARTIFACT_ROOT/bin/vj run tests/misc/testSocketFailure.vj >"$smoke_root/failure.log"

echo "VJ std.socket loopback and failure VM fixtures passed"
