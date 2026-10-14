#!/usr/bin/env bash
artifact_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "$artifact_script_dir/../../lib/artifacts/require_root.sh"
# LT-036.3: Stage Four tool VM/native + native clean-environment checks.

set -euo pipefail

repo_root="$(cd "$(dirname "$0")/../../../" && pwd)"
cd "$repo_root"

contract=docs/plan/vj-language-stage-four-tool-clean-env-relocation-2026-07-30.md
fixture=tests/misc/testStageFourToolProduct.vj
expected='STAGE4_TOOL completed=3 failed=1 cancelled=1 diags=1 exit=1'

if [[ ! -f "$contract" ]]; then
    echo "ERROR: missing 036.3 clean-env contract"
    exit 1
fi

for phrase in \
    "VJLANG-LT-036.3" \
    "env -i" \
    "PATH=/nonexistent" \
    "testStageFourToolProduct.vj" \
    "Forbidden"
do
    if ! grep -Fq "$phrase" "$contract"; then
        echo "ERROR: 036.3 contract missing: $phrase"
        exit 1
    fi
done

./scripts/checks/stages/check_vj_stage_four_tool_product_vm_native.sh
./scripts/checks/stages/check_vj_stage_four_tool_cli_vm_native.sh

smoke_root="$(mktemp -d "${TMPDIR:-/tmp}/vj-stage4-tool-clean.XXXXXX")"
cleanup() { rm -rf "$smoke_root"; }
trap cleanup EXIT

mkdir -p "$smoke_root/home" "$smoke_root/cache" "$smoke_root/bin"

$VJ_ARTIFACT_ROOT/bin/vj build "$fixture" --emit exe \
    -o "$smoke_root/bin/stage4-tool" >"$smoke_root/build.log"

/usr/bin/env -i \
    HOME="$smoke_root/home" \
    PATH=/nonexistent \
    VJ_CACHE="$smoke_root/cache" \
    VJ_ZIG=/nonexistent/zig \
    ZIG_GLOBAL_CACHE_DIR=/nonexistent/zig-cache \
    "$smoke_root/bin/stage4-tool" >"$smoke_root/clean.log"

clean_line="$(grep -E '^STAGE4_TOOL ' "$smoke_root/clean.log" | tail -n 1 || true)"
if [[ "$clean_line" != "$expected" ]]; then
    echo "ERROR: clean-env observable mismatch"
    echo "  expected: $expected"
    echo "  actual:   $clean_line"
    exit 1
fi

if [[ -n "${VJ_RELEASE_STAGE_ROOT:-}" ]]; then
    echo "RUN optional relocation against VJ_RELEASE_STAGE_ROOT"
    # Copy tool fixtures beside a relocated work dir and build with stage vj.
    reloc_work="$(mktemp -d "${TMPDIR:-/tmp}/vj-stage4-tool-reloc.XXXXXX")"
    cp "$fixture" tests/misc/stageFourToolScan.vj "$reloc_work/"
    mkdir -p "$reloc_work/home" "$reloc_work/cache"
    stage_root="$(cd "$VJ_RELEASE_STAGE_ROOT" && pwd)"
    /usr/bin/env -i \
        HOME="$reloc_work/home" \
        PATH=/nonexistent \
        VJ_CACHE="$reloc_work/cache" \
        VJ_ZIG=/nonexistent/zig \
        ZIG_GLOBAL_CACHE_DIR=/nonexistent/zig-cache \
        "$stage_root/bin/vj" build "$reloc_work/testStageFourToolProduct.vj" \
        --emit exe -o "$reloc_work/stage4-tool" >"$reloc_work/build.log"
    /usr/bin/env -i \
        HOME="$reloc_work/home" \
        PATH=/nonexistent \
        VJ_CACHE="$reloc_work/cache" \
        "$reloc_work/stage4-tool" >"$reloc_work/out.log"
    reloc_line="$(grep -E '^STAGE4_TOOL ' "$reloc_work/out.log" | tail -n 1 || true)"
    if [[ "$reloc_line" != "$expected" ]]; then
        echo "ERROR: relocation observable mismatch: $reloc_line"
        exit 1
    fi
    rm -rf "$reloc_work"
    echo "VJ Stage Four tool relocation check passed"
else
    echo "VJ Stage Four tool relocation deferred (no VJ_RELEASE_STAGE_ROOT)"
fi

echo "VJ Stage Four tool VM/native + clean-environment checks passed"
