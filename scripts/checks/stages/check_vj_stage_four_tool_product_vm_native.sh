#!/usr/bin/env bash
artifact_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "$artifact_script_dir/../../lib/artifacts/require_root.sh"
# LT-034.2–034.4: Stage Four tool product VM/native gate.

set -euo pipefail

repo_root="$(cd "$(dirname "$0")/../../../" && pwd)"
cd "$repo_root"

fixture=tests/misc/testStageFourToolProduct.vj
expected='STAGE4_TOOL completed=3 failed=1 cancelled=1 diags=1 exit=1'

if [[ ! -f "$fixture" ]]; then
    echo "ERROR: missing Stage Four tool fixture"
    exit 1
fi

for phrase in \
    "VJLANG-LT-034" \
    "034.3 unused scan cancels before wait" \
    "034.4 large-input scan succeeds" \
    "034.2 diagnostic code" \
    "TOOL-IO-001"
do
    if ! grep -Fq "$phrase" "$fixture"; then
        echo "ERROR: tool fixture missing: $phrase"
        exit 1
    fi
done

if [[ ! -x $VJ_ARTIFACT_ROOT/bin/vj ]]; then
    echo "ERROR: $VJ_ARTIFACT_ROOT/bin/vj missing"
    exit 1
fi

smoke_root="$(mktemp -d "${TMPDIR:-/tmp}/vj-stage4-tool.XXXXXX")"
cleanup() { rm -rf "$smoke_root"; }
trap cleanup EXIT

set +e
$VJ_ARTIFACT_ROOT/bin/vj run "$fixture" >"$smoke_root/vm.out"
vm_rc=$?
set -e
$VJ_ARTIFACT_ROOT/bin/vj build "$fixture" --emit exe -o "$smoke_root/native" >"$smoke_root/build.log"
set +e
"$smoke_root/native" >"$smoke_root/native.out"
native_rc=$?
set -e

if [[ "$vm_rc" -ne 0 || "$native_rc" -ne 0 || "$vm_rc" -ne "$native_rc" ]]; then
    echo "ERROR: exit mismatch vm=$vm_rc native=$native_rc"
    cat "$smoke_root/vm.out" || true
    cat "$smoke_root/build.log" || true
    cat "$smoke_root/native.out" || true
    exit 1
fi

vm_line="$(grep -E '^STAGE4_TOOL ' "$smoke_root/vm.out" | tail -n 1 || true)"
native_line="$(grep -E '^STAGE4_TOOL ' "$smoke_root/native.out" | tail -n 1 || true)"
if [[ "$vm_line" != "$expected" || "$native_line" != "$expected" ]]; then
    echo "ERROR: observable mismatch"
    echo "  expected: $expected"
    echo "  vm:       $vm_line"
    echo "  native:   $native_line"
    exit 1
fi

echo "VJ Stage Four tool product VM-native gate passed"
echo "VJ Stage Four tool: $expected"
