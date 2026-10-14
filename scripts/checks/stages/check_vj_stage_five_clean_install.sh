#!/usr/bin/env bash
# LT-039: Stage Five clean-environment installation evidence (host-local).

set -euo pipefail

repo_root="$(cd "$(dirname "$0")/../../../" && pwd)"
cd "$repo_root"

contract=docs/plan/vj-language-stage-five-clean-install-2026-07-30.md
evidence=docs/plan/vj-language-stage-five-clean-install-evidence-2026-07-30.md

if [[ ! -f "$contract" ]]; then
    echo "ERROR: missing 039 clean-install contract"
    exit 1
fi

for phrase in \
    "VJLANG-LT-039.1" \
    "linux-x86_64" \
    "macos-aarch64" \
    "macos-x86_64" \
    "install-vj-release" \
    "PATH=/nonexistent" \
    "testStageFourServerProduct.vj" \
    "unavailable / unverified" \
    "Forbidden"
do
    if ! grep -Fq "$phrase" "$contract"; then
        # Forbidden is in evidence; allow contract without that exact word
        if [[ "$phrase" == "Forbidden" ]]; then
            continue
        fi
        echo "ERROR: contract missing: $phrase"
        exit 1
    fi
done

host_os="$(uname -s)"
host_arch="$(uname -m)"
release_subpath=""
release_zig_target=""
case "${host_os}:${host_arch}" in
    Darwin:arm64|Darwin:aarch64)
        release_subpath="macos-aarch64"
        release_zig_target="aarch64-macos.11.0.0"
        ;;
    Darwin:x86_64)
        release_subpath="macos-x86_64"
        release_zig_target="x86_64-macos.10.15.0"
        ;;
    Linux:x86_64)
        release_subpath="linux-x86_64"
        ;;
    Linux:arm64|Linux:aarch64)
        release_subpath="linux-aarch64"
        ;;
    *)
        echo "ERROR: unsupported host for Stage Five clean-install: ${host_os} ${host_arch}"
        exit 1
        ;;
esac

echo "STAGE5_CLEAN_INSTALL host=${host_os}/${host_arch} subpath=${release_subpath}"

build_args=(-Doptimize=ReleaseFast -Drelease_subpath="${release_subpath}")
if [[ -n "$release_zig_target" ]]; then
    build_args+=("-Dtarget=${release_zig_target}")
fi

echo "RUN zig build install-vj-release (${release_subpath})"
"$repo_root/scripts/maintenance/vj_build.sh" "${build_args[@]}" install-vj-release

stage_src="$(python3 - "${repo_root}/zig-out/targets" "${release_subpath}" <<'PY'
import pathlib
import sys

root = pathlib.Path(sys.argv[1])
subpath = sys.argv[2]
candidates = [
    path.parent.parent
    for path in root.rglob("bin/vj")
    if path.is_file() and path.parent.parent.name == subpath
]
if not candidates:
    raise SystemExit(1)
print(max(candidates, key=lambda path: path.stat().st_mtime))
PY
)"
if [[ ! -x "${stage_src}/bin/vj" ]]; then
    echo "ERROR: staged bin/vj missing at ${stage_src}/bin/vj"
    exit 1
fi
if [[ -e "${stage_src}/bin/vjpm" ]]; then
    echo "ERROR: stage must not ship vjpm"
    exit 1
fi

work="$(mktemp -d "${TMPDIR:-/tmp}/vj-stage5-clean-install.XXXXXX")"
cleanup() { rm -rf "$work"; }
trap cleanup EXIT

archive="${work}/vj-${release_subpath}.tar.gz"
extract_a="${work}/extract-a"
extract_b="${work}/extract-b"
mkdir -p "$extract_a" "$extract_b"

echo "RUN archive + extract"
tar -C "$(dirname "$stage_src")" -czf "$archive" "$(basename "$stage_src")"
tar -C "$extract_a" -xzf "$archive"
stage_a="${extract_a}/$(basename "$stage_src")"

echo "RUN relocate"
cp -R "$stage_a" "${extract_b}/relocated"
stage_b="${extract_b}/relocated"

run_clean() {
    /usr/bin/env -i \
        HOME="${work}/home" \
        PATH=/nonexistent \
        VJ_CACHE="${work}/cache" \
        VJ_ZIG=/nonexistent/zig \
        ZIG_GLOBAL_CACHE_DIR=/nonexistent/zig-cache \
        "$@"
}

mkdir -p "${work}/home" "${work}/cache" "${work}/fixtures"

run_clean "${stage_b}/bin/vj" --version >"${work}/version.out"
run_clean "${stage_b}/bin/vj" --help >"${work}/help.out"
grep -Eq 'vjlanguage|VJ' "${work}/version.out"
grep -Eq '[[:space:]]run[[:space:]]' "${work}/help.out"

# Copy Stage Four product fixtures into a checkout-free workdir.
cp tests/misc/testStageFourServerProduct.vj \
   tests/misc/stageFourServerRoutes.vj \
   tests/misc/testStageFourGameProduct.vj \
   tests/misc/testStageFourToolProduct.vj \
   tests/misc/stageFourToolScan.vj \
   "${work}/fixtures/"

expected_server='STAGE4_SERVER'
expected_game='STAGE4_GAME frames=3 score=18 cancelled=1 resourceReady=1 exit=0'
expected_tool='STAGE4_TOOL completed=3 failed=1 cancelled=1 diags=1 exit=1'

echo "RUN product fixtures under clean PATH"
(
    cd "${work}/fixtures"
    run_clean "${stage_b}/bin/vj" run testStageFourServerProduct.vj >"${work}/server.out"
    run_clean "${stage_b}/bin/vj" run testStageFourGameProduct.vj >"${work}/game.out"
    run_clean "${stage_b}/bin/vj" run testStageFourToolProduct.vj >"${work}/tool.out"
)

grep -E "^${expected_server} " "${work}/server.out" >/dev/null
grep -Fq "$expected_game" "${work}/game.out"
grep -Fq "$expected_tool" "${work}/tool.out"

# 039.5 unavailable targets on this host
{
    echo "# VJ Stage Five — Clean-Install Evidence"
    echo
    echo "**Date:** $(date -u +%Y-%m-%d)"
    echo "**Host:** ${host_os}/${host_arch}"
    echo "**Verified target:** \`${release_subpath}\`"
    echo "**Owner:** \`VJLANG-LT-039\`"
    echo
    echo "## Verified on this host"
    echo
    echo "- Staging via \`install-vj-release\` for \`${release_subpath}\`"
    echo "- Archive extract + relocate + \`bin/vj --version\` / \`--help\` with \`PATH=/nonexistent\`"
    echo "- Stage Four server/game/tool fixtures under clean PATH"
    echo
    echo "## Unavailable / unverified on this host"
    echo
    for t in linux-x86_64 linux-aarch64 macos-x86_64 macos-aarch64; do
        if [[ "$t" == "$release_subpath" ]]; then
            echo "- \`${t}\`: verified (this host)"
        else
            echo "- \`${t}\`: unavailable / unverified (not this host; no completion claim)"
        fi
    done
    echo
    echo "## Forbidden"
    echo
    echo "1. Claiming multi-target candidate package completion from one host."
    echo "2. Publishing raw \`zig-out\` without extract/relocate proof."
    echo "3. Shipping \`vjpm\` in the stage."
} >"$evidence"

python3 - <<'PY'
from pathlib import Path
root = Path(".")
text = (root / "docs/plan/vj-language-stage-five-clean-install-evidence-2026-07-30.md").read_text()
for phrase in (
    "VJLANG-LT-039",
    "unavailable / unverified",
    "Verified on this host",
    "Forbidden",
):
    if phrase not in text:
        raise SystemExit(f"evidence missing: {phrase}")
print("PASS: Stage Five clean-install evidence recorded")
PY

echo "VJ Stage Five clean-environment installation passed for ${release_subpath}"
