#!/usr/bin/env bash
artifact_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "$artifact_script_dir/../../lib/artifacts/require_root.sh"
# LT-030.1–030.4: Stage Four server concurrency/resource/GC VM+native gate.

set -euo pipefail

repo_root="$(cd "$(dirname "$0")/../../../" && pwd)"
cd "$repo_root"

contract=docs/plan/vj-language-stage-four-server-concurrency-gc-2026-07-30.md
limits=docs/plan/vj-language-stage-four-server-concurrency-gc-limits-2026-07-30.md
fixture=tests/misc/testStageFourServerConcurrencyGc.vj
expected='STAGE4_SERVER_030 concurrent=3 cancelled=1 gcObserve=1 processRestart=1 partialFail=1 exit=0'

if [[ ! -f "$contract" || ! -f "$limits" || ! -f "$fixture" ]]; then
    echo "ERROR: missing 030 inputs"
    exit 1
fi

for phrase in "VJLANG-LT-030.1" "030.2" "030.3" "030.4" "030.5" "STAGE4_SERVER_030" "Forbidden"; do
    if ! grep -Fq "$phrase" "$contract"; then
        echo "ERROR: 030 contract missing: $phrase"
        exit 1
    fi
done

if [[ ! -x $VJ_ARTIFACT_ROOT/bin/vj ]]; then
    echo "ERROR: $VJ_ARTIFACT_ROOT/bin/vj missing"
    exit 1
fi

smoke_root="$(mktemp -d "${TMPDIR:-/tmp}/vj-stage4-030.XXXXXX")"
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

vm_line="$(grep -E '^STAGE4_SERVER_030 ' "$smoke_root/vm.out" | tail -n 1 || true)"
native_line="$(grep -E '^STAGE4_SERVER_030 ' "$smoke_root/native.out" | tail -n 1 || true)"
if [[ "$vm_line" != "$expected" || "$native_line" != "$expected" ]]; then
    echo "ERROR: observable mismatch"
    echo "  expected: $expected"
    echo "  vm:       $vm_line"
    echo "  native:   $native_line"
    exit 1
fi

echo "VJ Stage Four 030: concurrency/resource/GC VM/native passed"
echo "VJ Stage Four 030: $expected"
