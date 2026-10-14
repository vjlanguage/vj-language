#!/usr/bin/env bash
# Verify LT-022.3 game frame/resource/state benchmarks on VM and native.

set -euo pipefail

artifact_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "$artifact_script_dir/../../lib/artifacts/require_root.sh"

repo_root="$(cd "$(dirname "$0")/../../../" && pwd)"
cd "$repo_root"

contract=docs/plan/vj-language-game-product-benchmarks-2026-07-30.md
bench=benchmarks/product/gameFrameResourceStateBench.vj
fixture=tests/misc/testGameProductFixture.vj

if [[ ! -f "$contract" ]]; then
    echo "ERROR: missing $contract" >&2
    exit 1
fi
if [[ ! -f "$bench" ]]; then
    echo "ERROR: missing $bench" >&2
    exit 1
fi
if [[ ! -f "$fixture" ]]; then
    echo "ERROR: missing canonical game product fixture $fixture" >&2
    exit 1
fi

for phrase in \
    "VJLANG-LT-022.3" \
    "GAME_BENCH_FRAMES" \
    "GAME_BENCH_RESOURCES" \
    "GAME_BENCH_STATE" \
    "FPS" \
    "/usr/bin/time -p" \
    "testGameProductFixture.vj"
do
    if ! grep -Fq "$phrase" "$contract"; then
        echo "ERROR: contract missing: $phrase" >&2
        exit 1
    fi
done

smoke_root="$(mktemp -d "${TMPDIR:-/tmp}/vj-game-bench.XXXXXX")"
cleanup() { rm -rf "$smoke_root"; }
trap cleanup EXIT

$VJ_ARTIFACT_ROOT/bin/vj run "$bench" >"$smoke_root/vm.log"
for marker in \
    "GAME_BENCH_FRAMES=96" \
    "GAME_BENCH_RESOURCES=32" \
    "GAME_BENCH_OK"
do
    if ! grep -Fq "$marker" "$smoke_root/vm.log"; then
        echo "ERROR: VM missing marker: $marker" >&2
        cat "$smoke_root/vm.log" >&2
        exit 1
    fi
done
if ! grep -Eq 'GAME_BENCH_STATE=[1-9][0-9]*' "$smoke_root/vm.log"; then
    echo "ERROR: VM missing GAME_BENCH_STATE count" >&2
    cat "$smoke_root/vm.log" >&2
    exit 1
fi

$VJ_ARTIFACT_ROOT/bin/vj build "$bench" --emit exe \
    -o "$smoke_root/native" >"$smoke_root/build.log"
"$smoke_root/native" >"$smoke_root/native.log"
for marker in \
    "GAME_BENCH_FRAMES=96" \
    "GAME_BENCH_RESOURCES=32" \
    "GAME_BENCH_OK"
do
    if ! grep -Fq "$marker" "$smoke_root/native.log"; then
        echo "ERROR: native missing marker: $marker" >&2
        cat "$smoke_root/native.log" >&2
        exit 1
    fi
done
if ! grep -Eq 'GAME_BENCH_STATE=[1-9][0-9]*' "$smoke_root/native.log"; then
    echo "ERROR: native missing GAME_BENCH_STATE count" >&2
    cat "$smoke_root/native.log" >&2
    exit 1
fi

# VM and native state update counts must match for this deterministic lane.
vm_state="$(grep -E '^GAME_BENCH_STATE=' "$smoke_root/vm.log")"
native_state="$(grep -E '^GAME_BENCH_STATE=' "$smoke_root/native.log")"
if [[ "$vm_state" != "$native_state" ]]; then
    echo "ERROR: VM/native GAME_BENCH_STATE mismatch: $vm_state vs $native_state" >&2
    exit 1
fi

echo "VJ game product benchmarks VM-native gate passed"
