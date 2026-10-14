#!/usr/bin/env bash
# HOST-001..004: raylib host window/gfx/input/audio + combined product fixture
# via submodule sources (VM + native).

set -euo pipefail

artifact_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "$artifact_script_dir/../../lib/artifacts/require_root.sh"

repo_root="$(cd "$(dirname "$0")/../../../" && pwd)"
cd "$repo_root"

if [[ ! -f third_party/vendor/raylib/src/raylib.h ]]; then
    echo "ERROR: raylib submodule missing (third_party/vendor/raylib)"
    echo "Run: git submodule update --init --recursive third_party/vendor/raylib"
    exit 1
fi

python3 scripts/checks/stages/check_vj_stage_four_game_host_contracts_contract.py
python3 scripts/checks/language/check_vj_host_release_promotion_decision.py

smoke_root="$(mktemp -d "${TMPDIR:-/tmp}/vj-raylib-host.XXXXXX")"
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

run_fixture tests/misc/testRaylibHostWindow.vj "HOST-001 raylib window/gfx ok"
run_fixture tests/misc/testRaylibHostInput.vj "HOST-002 raylib input ok"
run_fixture tests/misc/testRaylibHostAudio.vj "HOST-003 raylib audio ok"
run_fixture tests/misc/testRaylibHostProduct.vj "HOST-004 raylib host product ok"

echo "VJ raylib HOST-001..004 submodule host gate passed"
