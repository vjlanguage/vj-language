#!/usr/bin/env bash
artifact_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "$artifact_script_dir/../../lib/artifacts/require_root.sh"
# LT-017.5: deterministic time/id fixtures + contract gates (VM and native).

set -euo pipefail

repo_root="$(cd "$(dirname "$0")/../../../" && pwd)"
cd "$repo_root"

smoke_root="$(mktemp -d "${TMPDIR:-/tmp}/vj-time-random-id.XXXXXX")"
cleanup() { rm -rf "$smoke_root"; }
trap cleanup EXIT

run_fixture() {
    local fixture="$1"
    local name
    name="$(basename "$fixture" .vj)"
    $VJ_ARTIFACT_ROOT/bin/vj run "$fixture" --no-cache >"$smoke_root/$name.vm.log"
    $VJ_ARTIFACT_ROOT/bin/vj build "$fixture" --emit exe -o "$smoke_root/$name.native" \
        >"$smoke_root/$name.build.log"
    "$smoke_root/$name.native" >"$smoke_root/$name.native.log"
}

python3 scripts/checks/language/check_vj_time_wall_monotonic_contract.py
python3 scripts/checks/language/check_vj_time_timezone_formatting_contract.py
python3 scripts/checks/language/check_vj_randomness_boundaries_contract.py
python3 scripts/checks/language/check_vj_identifier_serialization_contract.py

run_fixture tests/misc/testTimeDeterministicPlatform.vj
run_fixture tests/misc/testIdentifierShapeContract.vj
run_fixture tests/stdlib/testFsTimeUtcContract.vj

# Platform parse ownership: Unix hosts must parse local dates; Windows fails closed.
uname_s="$(uname -s 2>/dev/null || echo unknown)"
case "$uname_s" in
    Darwin|Linux)
        $VJ_ARTIFACT_ROOT/bin/vj run tests/bugs/testCppTime.vj --no-cache \
            >"$smoke_root/cpp-time.vm.log"
        ;;
    MINGW*|MSYS*|CYGWIN*|Windows*)
        echo "VJ time platform: Windows parse remains fail-closed (-1); skipping Unix parse fixture"
        ;;
    *)
        echo "VJ time platform: unrecognized host ${uname_s}; Unix parse fixture skipped"
        ;;
esac

echo "VJ time/random/id deterministic platform matrix passed"
