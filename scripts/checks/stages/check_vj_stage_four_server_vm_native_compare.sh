#!/usr/bin/env bash
artifact_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "$artifact_script_dir/../../lib/artifacts/require_root.sh"
# LT-029.2: compare Stage Four server VM vs native observables and exit behavior.

set -euo pipefail

repo_root="$(cd "$(dirname "$0")/../../../" && pwd)"
cd "$repo_root"

contract=docs/plan/vj-language-stage-four-server-vm-native-compare-2026-07-30.md
observables=docs/plan/vj-language-stage-four-server-observables-2026-07-30.md
fixture=tests/misc/testStageFourServerProduct.vj
expected='STAGE4_SERVER tcpSuccess=OK 201 tcpError=ERR 500 taskOk=201 taskMissing=404 taskError=500 exit=0'

if [[ ! -f "$contract" || ! -f "$observables" || ! -f "$fixture" ]]; then
    echo "ERROR: missing 029.2 compare inputs"
    exit 1
fi

for phrase in \
    "VJLANG-LT-029.2" \
    "029.1" \
    "STAGE4_SERVER" \
    "OK 201" \
    "ERR 500" \
    "exit code" \
    "Forbidden"
do
    if ! grep -Fq "$phrase" "$contract"; then
        echo "ERROR: 029.2 contract missing: $phrase"
        exit 1
    fi
done

if [[ ! -x $VJ_ARTIFACT_ROOT/bin/vj ]]; then
    echo "ERROR: $VJ_ARTIFACT_ROOT/bin/vj missing; run zig build first"
    exit 1
fi

smoke_root="$(mktemp -d "${TMPDIR:-/tmp}/vj-stage4-server-compare.XXXXXX")"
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

if [[ "$vm_rc" -ne 0 ]]; then
    echo "ERROR: VM exit=$vm_rc"
    exit 1
fi
if [[ "$native_rc" -ne 0 ]]; then
    echo "ERROR: native exit=$native_rc"
    exit 1
fi
if [[ "$vm_rc" -ne "$native_rc" ]]; then
    echo "ERROR: exit code mismatch vm=$vm_rc native=$native_rc"
    exit 1
fi

vm_line="$(grep -E '^STAGE4_SERVER ' "$smoke_root/vm.out" | tail -n 1 || true)"
native_line="$(grep -E '^STAGE4_SERVER ' "$smoke_root/native.out" | tail -n 1 || true)"

if [[ "$vm_line" != "$expected" ]]; then
    echo "ERROR: VM observable line mismatch"
    echo "  expected: $expected"
    echo "  actual:   $vm_line"
    exit 1
fi
if [[ "$native_line" != "$expected" ]]; then
    echo "ERROR: native observable line mismatch"
    echo "  expected: $expected"
    echo "  actual:   $native_line"
    exit 1
fi
if [[ "$vm_line" != "$native_line" ]]; then
    echo "ERROR: VM/native observable lines differ"
    exit 1
fi

# Error-path coverage remains asserted inside the fixture (028.3); require markers.
for phrase in "ERR 500" "request failed" "accept timeout observation returns null"; do
    if ! grep -Fq "$phrase" "$fixture"; then
        echo "ERROR: fixture missing error-path marker: $phrase"
        exit 1
    fi
done

echo "VJ Stage Four 029.2: VM/native exit=$vm_rc observables identical"
echo "VJ Stage Four 029.2: $expected"
