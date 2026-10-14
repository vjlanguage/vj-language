#!/usr/bin/env bash
artifact_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "$artifact_script_dir/../../lib/artifacts/require_root.sh"
# LT-027.4: run foundation product fixtures under measured VM/native conditions.

set -euo pipefail

repo_root="$(cd "$(dirname "$0")/../../../" && pwd)"
cd "$repo_root"

contract="docs/plan/vj-language-stage-three-product-fixtures-measured-2026-07-30.md"
if [[ ! -f "$contract" ]]; then
    echo "ERROR: missing 027.4 measured-fixture contract"
    exit 1
fi

for phrase in \
    "VJLANG-LT-027.4" \
    "022.1" \
    "026.5" \
    "027.3" \
    "testServerProductFixture.vj" \
    "testGameProductFixture.vj" \
    "testToolProductFixture.vj" \
    "Non-claim" \
    "/usr/bin/time" \
    "hostOs" \
    "Forbidden"
do
    if ! grep -Fq "$phrase" "$contract"; then
        echo "ERROR: 027.4 contract missing: $phrase"
        exit 1
    fi
done

if [[ ! -x $VJ_ARTIFACT_ROOT/bin/vj ]]; then
    echo "ERROR: $VJ_ARTIFACT_ROOT/bin/vj missing; run zig build first"
    exit 1
fi

host_os="$(uname -s)"
host_arch="$(uname -m)"
date_utc="$(date -u +%Y-%m-%dT%H:%M:%SZ)"
build_mode="debug"

tmp="$(mktemp -d "${TMPDIR:-/tmp}/vj-0274-measured.XXXXXX")"
cleanup() { rm -rf "$tmp"; }
trap cleanup EXIT

measure_real() {
    # Prints only the real seconds from /usr/bin/time -p on stderr.
    local label="$1"
    shift
    local time_file="$tmp/${label}.time"
    /usr/bin/time -p -o "$time_file" "$@" >/dev/null
    awk '/^real / { print $2; exit }' "$time_file"
}

echo "MEASURE 027.4 dateUtc=$date_utc hostOs=$host_os hostArch=$host_arch buildMode=$build_mode"

declare -a rows=()
for lane in server game tool; do
    case "$lane" in
        server) fixture=tests/misc/testServerProductFixture.vj ;;
        game) fixture=tests/misc/testGameProductFixture.vj ;;
        tool) fixture=tests/misc/testToolProductFixture.vj ;;
    esac
    if [[ ! -f "$fixture" ]]; then
        echo "ERROR: missing fixture $fixture"
        exit 1
    fi

    vm_real="$(measure_real "${lane}_vm" $VJ_ARTIFACT_ROOT/bin/vj run "$fixture")"
    build_real="$(measure_real "${lane}_build" $VJ_ARTIFACT_ROOT/bin/vj build "$fixture" --emit exe -o "$tmp/${lane}_native")"
    native_real="$(measure_real "${lane}_native" "$tmp/${lane}_native")"

    echo "LANE $lane fixture=$fixture vm_run_real_s=$vm_real native_build_real_s=$build_real native_run_real_s=$native_real"
    rows+=("$lane|$fixture|$vm_real|$build_real|$native_real")
done

# Correctness gate (unmeasured pass/fail) still required.
./scripts/checks/language/check_vj_product_fixtures_vm_native.sh

echo "Observation: product fixtures measured under 027.4 on hostOs=$host_os hostArch=$host_arch buildMode=$build_mode"
echo "Non-claim: not a portability, hard-real-time, QPS/FPS, or release guarantee."
echo "VJ Stage Three 027.4: measured product fixtures passed"
