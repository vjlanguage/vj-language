#!/usr/bin/env bash
# LT-031.2–031.4: Stage Four game product VM/native gate.

set -euo pipefail

artifact_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "$artifact_script_dir/../../lib/artifacts/require_root.sh"

repo_root="$(cd "$(dirname "$0")/../../../" && pwd)"
cd "$repo_root"

fixture=tests/misc/testStageFourGameProduct.vj
expected='STAGE4_GAME frames=3 score=18 cancelled=1 resourceReady=1 exit=0'

if [[ ! -f "$fixture" ]]; then
    echo "ERROR: missing Stage Four game fixture"
    exit 1
fi

for phrase in \
    "VJLANG-LT-031" \
    "031.3 cancels unused background load" \
    "031.4 deterministic score" \
    "031.4 shutdown closes resource load" \
    "readInput"
do
    if ! grep -Fq "$phrase" "$fixture"; then
        echo "ERROR: game fixture missing: $phrase"
        exit 1
    fi
done

if [[ ! -x $VJ_ARTIFACT_ROOT/bin/vj ]]; then
    echo "ERROR: $VJ_ARTIFACT_ROOT/bin/vj missing"
    exit 1
fi

smoke_root="$(mktemp -d "${TMPDIR:-/tmp}/vj-stage4-game.XXXXXX")"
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
    exit 1
fi

vm_line="$(grep -E '^STAGE4_GAME ' "$smoke_root/vm.out" | tail -n 1 || true)"
native_line="$(grep -E '^STAGE4_GAME ' "$smoke_root/native.out" | tail -n 1 || true)"
if [[ "$vm_line" != "$expected" || "$native_line" != "$expected" ]]; then
    echo "ERROR: observable mismatch"
    echo "  expected: $expected"
    echo "  vm:       $vm_line"
    echo "  native:   $native_line"
    exit 1
fi

echo "VJ Stage Four game product VM-native gate passed"
echo "VJ Stage Four game: $expected"
