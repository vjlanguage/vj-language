#!/usr/bin/env bash
artifact_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "$artifact_script_dir/../../lib/artifacts/require_root.sh"
# LT-028.4: Stage Four server fixture VM/native + native clean-environment checks.

set -euo pipefail

repo_root="$(cd "$(dirname "$0")/../../../" && pwd)"
cd "$repo_root"

contract=docs/plan/vj-language-stage-four-server-vm-native-clean-env-2026-07-30.md
fixture=tests/misc/testStageFourServerProduct.vj

if [[ ! -f "$contract" ]]; then
    echo "ERROR: missing 028.4 clean-env contract"
    exit 1
fi
for phrase in \
    "VJLANG-LT-028.4" \
    "028.3" \
    "check_vj_stage_four_server_product_vm_native.sh" \
    "env -i" \
    "PATH=/nonexistent" \
    "testStageFourServerProduct.vj" \
    "Forbidden"
do
    if ! grep -Fq "$phrase" "$contract"; then
        echo "ERROR: 028.4 contract missing: $phrase"
        exit 1
    fi
done

# Correctness on VM + native (builds under the developer tree).
./scripts/checks/stages/check_vj_stage_four_server_product_vm_native.sh

smoke_root="$(mktemp -d "${TMPDIR:-/tmp}/vj-stage4-server-clean.XXXXXX")"
cleanup() { rm -rf "$smoke_root"; }
trap cleanup EXIT

mkdir -p "$smoke_root/home" "$smoke_root/cache" "$smoke_root/bin"

$VJ_ARTIFACT_ROOT/bin/vj build "$fixture" --emit exe \
    -o "$smoke_root/bin/stage4-server" >"$smoke_root/build.log"

# Execute the already-built native binary without developer PATH / zig / cache.
/usr/bin/env -i \
    HOME="$smoke_root/home" \
    PATH=/nonexistent \
    VJ_CACHE="$smoke_root/cache" \
    VJ_ZIG=/nonexistent/zig \
    ZIG_GLOBAL_CACHE_DIR=/nonexistent/zig-cache \
    "$smoke_root/bin/stage4-server" >"$smoke_root/clean.log"

echo "VJ Stage Four server VM/native + clean-environment checks passed"
