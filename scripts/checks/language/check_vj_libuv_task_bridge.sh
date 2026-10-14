#!/usr/bin/env bash
artifact_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "$artifact_script_dir/../../lib/artifacts/require_root.sh"
# LIBUV-001/002: std.task.timer + poolResult via libuv submodule (VM + native).

set -euo pipefail

repo_root="$(cd "$(dirname "$0")/../../../" && pwd)"
cd "$repo_root"

if [[ ! -f third_party/vendor/libuv/include/uv.h ]]; then
    echo "ERROR: libuv submodule missing (third_party/vendor/libuv)"
    echo "Run: git submodule update --init --recursive third_party/vendor/libuv"
    exit 1
fi

python3 scripts/checks/stages/check_vj_stage_four_game_host_contracts_contract.py

smoke_root="$(mktemp -d "${TMPDIR:-/tmp}/vj-libuv-task.XXXXXX")"
cleanup() {
    rm -rf "$smoke_root"
}
trap cleanup EXIT

run_fixture() {
    local fixture="$1"
    local marker="$2"
    local name
    name="$(basename "$fixture" .vj)"

    $VJ_ARTIFACT_ROOT/bin/vj run "$fixture" | tee "$smoke_root/${name}-vm.log"
    grep -q "$marker" "$smoke_root/${name}-vm.log"

    $VJ_ARTIFACT_ROOT/bin/vj build "$fixture" --emit exe -o "$smoke_root/${name}-native" \
        >"$smoke_root/${name}-build.log"
    "$smoke_root/${name}-native" | tee "$smoke_root/${name}-native.log"
    grep -q "$marker" "$smoke_root/${name}-native.log"
}

run_fixture tests/misc/testLibuvTaskBridgeTimers.vj "LIBUV-001 task timer bridge ok"
run_fixture tests/misc/testLibuvTaskBridgePool.vj "LIBUV-002 task poolResult bridge ok"
run_fixture tests/misc/testLibuvTaskBridgeNet.vj "LIBUV-003 task tcp/udp loopback ok"

echo "VJ libuv std.task timer+pool+tcp/udp submodule bridge gate passed"
