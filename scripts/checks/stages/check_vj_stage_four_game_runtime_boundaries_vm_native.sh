#!/usr/bin/env bash
artifact_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "$artifact_script_dir/../../lib/artifacts/require_root.sh"
# LT-032.1–032.4: Stage Four game runtime boundaries VM/native gate.

set -euo pipefail

repo_root="$(cd "$(dirname "$0")/../../../" && pwd)"
cd "$repo_root"

contract=docs/plan/vj-language-stage-four-game-runtime-boundaries-2026-07-30.md
fixture=tests/misc/testStageFourGameRuntimeBoundaries.vj
expected_prefix='STAGE4_GAME_032 frames=4 score=36 allocBytes='
expected_suffix=' gcObserve=1 shutdown=1 exit=0'

if [[ ! -f "$contract" || ! -f "$fixture" ]]; then
    echo "ERROR: missing 032 inputs"
    exit 1
fi

for phrase in "VJLANG-LT-032.1" "032.2" "032.3" "032.4" "032.5" "Forbidden" "diagnostic-only"; do
    if ! grep -Fq "$phrase" "$contract"; then
        echo "ERROR: 032 contract missing: $phrase"
        exit 1
    fi
done

if [[ ! -x $VJ_ARTIFACT_ROOT/bin/vj ]]; then
    echo "ERROR: $VJ_ARTIFACT_ROOT/bin/vj missing"
    exit 1
fi

smoke_root="$(mktemp -d "${TMPDIR:-/tmp}/vj-stage4-game-032.XXXXXX")"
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

vm_line="$(grep -E '^STAGE4_GAME_032 ' "$smoke_root/vm.out" | tail -n 1 || true)"
native_line="$(grep -E '^STAGE4_GAME_032 ' "$smoke_root/native.out" | tail -n 1 || true)"

check_line() {
    local line="$1"
    local label="$2"
    case "$line" in
        "${expected_prefix}"*"${expected_suffix}") ;;
        *)
            echo "ERROR: $label observable mismatch: $line"
            exit 1
            ;;
    esac
}

check_line "$vm_line" "vm"
check_line "$native_line" "native"
if [[ "$vm_line" != "$native_line" ]]; then
    echo "ERROR: VM/native lines differ"
    exit 1
fi

echo "VJ Stage Four 032: game runtime boundaries VM/native passed"
echo "VJ Stage Four 032: $vm_line"
