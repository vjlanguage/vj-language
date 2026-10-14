#!/usr/bin/env bash
artifact_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "$artifact_script_dir/../../lib/artifacts/require_root.sh"
# CAF-001: std.mailbox Phase B — CAF-backed API (VM + native).

set -euo pipefail

repo_root="$(cd "$(dirname "$0")/../../../" && pwd)"
cd "$repo_root"

if [[ ! -d third_party/vendor/actor-framework/libcaf_core ]]; then
    echo "ERROR: CAF submodule missing (third_party/vendor/actor-framework)"
    echo "Run: git submodule update --init --recursive third_party/vendor/actor-framework"
    exit 1
fi

python3 scripts/checks/stages/check_vj_stage_four_game_host_contracts_contract.py

smoke_root="$(mktemp -d "${TMPDIR:-/tmp}/vj-mailbox.XXXXXX")"
cleanup() {
    rm -rf "$smoke_root"
}
trap cleanup EXIT

fixture="tests/misc/testCafActorMailboxPingPong.vj"
marker="CAF-001 mailbox API shape ping/pong ok"
name="$(basename "$fixture" .vj)"

$VJ_ARTIFACT_ROOT/bin/vj run "$fixture" | tee "$smoke_root/${name}-vm.log"
grep -q "$marker" "$smoke_root/${name}-vm.log"

$VJ_ARTIFACT_ROOT/bin/vj build "$fixture" --emit exe -o "$smoke_root/${name}-native" \
    >"$smoke_root/${name}-build.log"
"$smoke_root/${name}-native" | tee "$smoke_root/${name}-native.log"
grep -q "$marker" "$smoke_root/${name}-native.log"

if [[ ! -f $VJ_ARTIFACT_ROOT/lib/libcaf_core.a ]]; then
    echo "ERROR: $VJ_ARTIFACT_ROOT/lib/libcaf_core.a missing (CAF Phase B archive not installed)"
    exit 1
fi

echo "VJ CAF Phase B mailbox gate passed"
