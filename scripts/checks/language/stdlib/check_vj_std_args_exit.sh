#!/usr/bin/env bash
artifact_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "$artifact_script_dir/../../../lib/artifacts/require_root.sh"
# VJLANG-STDLIB-LAYER-002.1: public std.args + std.process.exit (VM + native).

set -euo pipefail

repo_root="$(cd "$(dirname "$0")/../../../../" && pwd)"
cd "$repo_root"

vj_bin="${VJ_BIN:-$VJ_ARTIFACT_ROOT/bin/vj}"
if [[ ! -x "$vj_bin" ]]; then
  "$repo_root/scripts/maintenance/vj_build.sh"
fi

echo "=== std.args snapshot (VM) ==="
vm_out="$(VJ_RUN_CACHE=0 "$vj_bin" run tests/misc/testStdArgsSnapshot.vj hello world)"
echo "$vm_out" | grep -q "ARGS_OK"

echo "=== std.process.exit modulo 256 (VM) ==="
set +e
VJ_RUN_CACHE=0 "$vj_bin" run tests/misc/testStdProcessExit.vj >/tmp/vj-std-process-exit-vm.out 2>/tmp/vj-std-process-exit-vm.err
vm_rc=$?
set -e
if [[ "$vm_rc" -ne 42 ]]; then
  echo "ERROR: expected exit 42 (298%256), got $vm_rc" >&2
  cat /tmp/vj-std-process-exit-vm.out /tmp/vj-std-process-exit-vm.err >&2 || true
  exit 1
fi
if grep -q "EXIT_UNREACHABLE" /tmp/vj-std-process-exit-vm.out 2>/dev/null; then
  echo "ERROR: exit returned to caller" >&2
  exit 1
fi

smoke_root="$(mktemp -d "${TMPDIR:-/tmp}/vj-std-args-exit.XXXXXX")"
cleanup() { rm -rf "$smoke_root"; }
trap cleanup EXIT

echo "=== std.args + exit (native) ==="
"$vj_bin" build tests/misc/testStdArgsSnapshot.vj -o "$smoke_root/args_snap"
native_out="$("$smoke_root/args_snap" hello world)"
echo "$native_out" | grep -q "ARGS_OK"

"$vj_bin" build tests/misc/testStdProcessExit.vj -o "$smoke_root/exit_mod"
set +e
"$smoke_root/exit_mod"
native_rc=$?
set -e
if [[ "$native_rc" -ne 42 ]]; then
  echo "ERROR: native expected exit 42, got $native_rc" >&2
  exit 1
fi

echo "VJ std.args/exit: VM and native evidence passed"
