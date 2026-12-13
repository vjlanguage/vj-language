#!/usr/bin/env bash
set -euo pipefail

if [[ $# -ne 3 ]]; then
    printf 'Usage: %s AMD64_BUILD_ROOT FRONTEND_DIST OUTPUT.tar.gz\n' "$0" >&2
    exit 2
fi

script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
repo_root="$(cd "$script_dir/../../.." && pwd)"
compiler="$(cd "$1" && pwd)"
compiler_mount="$(python3 "$script_dir/../compiler_mount.py" "$compiler")"
frontend="$(cd "$2" && pwd)"
output_dir="$(cd "$(dirname "$3")" && pwd)"
output="$output_dir/$(basename "$3")"
image="${VJBLOG_UBUNTU_IMAGE:-ubuntu:24.04}"

test ! -e "$output"
test -f "$frontend/index.html"
test -d "$frontend/assets"
scratch="$(mktemp -d "$output_dir/.vjblog-single.XXXXXX")"
trap 'rm -rf -- "$scratch"' EXIT
stage="$scratch/handoff/vjblog"
mkdir -p "$stage/deploy" "$scratch/programs"
cp "$script_dir/deployment/single/DEPLOYMENT.md" "$scratch/handoff/DEPLOYMENT.md"
cp "$script_dir/deployment/single/"*.service "$script_dir/deployment/vjblog-publish.timer" "$stage/deploy/"
cp "$repo_root/LICENSE" "$stage/LICENSE"
printf 'amd64\n' > "$stage/ARCHITECTURE"

docker run --rm --platform linux/amd64 --network none --user "$(id -u):$(id -g)" \
    -v "$repo_root:/workspace:ro" -v "$compiler:$compiler_mount:ro" -v "$scratch/programs:/programs" \
    -w /workspace -e VJ_ARTIFACT_ROOT="$compiler_mount" -e VJBLOG_PACKAGE_ROOT=/workspace/vjblog \
    "$image" sh -ec '
        test "$(uname -m)" = x86_64
        "$VJ_ARTIFACT_ROOT/bin/vj" run --no-env /workspace/vjblog/tests/integration/testOssSignature.vj
        for entry in api migrate worker; do
            "$VJ_ARTIFACT_ROOT/bin/vj" build --no-env "/workspace/vjblog/$entry.vj" --emit program -o "/programs/$entry.vjp"
        done
    '
python3 "$script_dir/embed_release.py" "$compiler/bin/vj-run" "$scratch/programs" "$frontend" \
    "$repo_root/vjblog/config/oss-image-styles.json" "$stage/vjblog"
COPYFILE_DISABLE=1 tar -czf "$scratch/handoff.tar.gz" -C "$scratch/handoff" DEPLOYMENT.md vjblog
python3 "$repo_root/vjblog/tests/integration/test_nodefree_deployment.py" \
    "$scratch/handoff.tar.gz" --image "$image" --embedded-frontend "$frontend"
ln "$scratch/handoff.tar.gz" "$output"
printf '%s\n' "$output"
