#!/usr/bin/env bash
artifact_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "$artifact_script_dir/../../lib/artifacts/require_root.sh"
# Verify shell-string defaults stay rejected and argv stays literal on VM/native.

set -euo pipefail

repo_root="$(cd "$(dirname "$0")/../../../" && pwd)"
cd "$repo_root"

smoke_root="$(mktemp -d "${TMPDIR:-/tmp}/vj-process-shell-rejection.XXXXXX")"
cleanup() { rm -rf "$smoke_root"; }
trap cleanup EXIT

# Public module must stay argv-only: no system/popen wrappers or shellExec APIs.
if rg -n '\b(system|popen|shellExec)\s*\(' \
    engine/vj/cpp/std/process.vj src/semantic/process_builtin_contracts.hpp \
    src/vm/vm_stdlib_process.cpp >/dev/null; then
    echo "ERROR: std.process surface mentions a shell-string default API" >&2
    exit 1
fi
if rg -n 'export func (system|popen|shell|shellExec)\b' engine/vj/cpp/std/process.vj >/dev/null; then
    echo "ERROR: std.process exports a shell-string default API" >&2
    exit 1
fi

fixture=tests/misc/testProcessShellRejection.vj
$VJ_ARTIFACT_ROOT/bin/vj run "$fixture" >"$smoke_root/vm.log"
$VJ_ARTIFACT_ROOT/bin/vj build "$fixture" --emit exe -o "$smoke_root/native" >"$smoke_root/build.log"
"$smoke_root/native" >"$smoke_root/native.log"

echo "VJ std.process shell-rejection VM-native matrix passed"
