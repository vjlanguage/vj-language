#!/usr/bin/env bash
set -euo pipefail

if [[ $# -ne 4 ]]; then
    printf '%s\n' "Usage: $0 AMD64_BUILD_ROOT ARM64_BUILD_ROOT FRONTEND_DIST OUTPUT.tar.gz" >&2
    exit 2
fi

script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
repo_root="$(cd "$script_dir/../../.." && pwd)"
amd64_build="$(cd "$1" && pwd)"
arm64_build="$(cd "$2" && pwd)"
frontend="$(cd "$3" && pwd)"
output_dir="$(cd "$(dirname "$4")" && pwd)"
output="$output_dir/$(basename "$4")"
image="${VJBLOG_UBUNTU_IMAGE:-ubuntu:24.04}"

if [[ -e "$output" || ! -f "$frontend/index.html" || ! -d "$frontend/assets" ]]; then
    printf '%s\n' "Provide a built frontend and an unused output path." >&2
    exit 2
fi

scratch="$(mktemp -d "$output_dir/.vjblog-package.XXXXXX")"
trap 'rm -rf -- "$scratch"' EXIT
mkdir "$scratch/handoff"
cp "$script_dir/deployment/DEPLOYMENT.md" "$scratch/handoff/DEPLOYMENT.md"

package_target() {
    local architecture="$1" machine="$2" build_root="$3" stage
    local compiler_mount
    compiler_mount="$(python3 "$script_dir/../compiler_mount.py" "$build_root")" || return
    stage="$scratch/$architecture/vjblog"
    local programs="$scratch/$architecture/programs"
    mkdir -p "$programs" "$stage/runtime/bin" "$stage/.vjbuild" "$stage/client" "$stage/deploy" "$stage/config" || return
    install -m 0755 "$build_root/bin/vj-run" "$stage/runtime/bin/vj-run" || return
    cp -R "$frontend" "$stage/client/dist" || return
    cp "$script_dir/deployment/"*.service "$script_dir/deployment/"*.timer "$stage/deploy/" || return
    cp "$repo_root/vjblog/config/oss-image-styles.json" "$stage/config/" || return
    cp "$repo_root/LICENSE" "$stage/LICENSE" || return
    docker run --rm --platform "linux/$architecture" --network none \
        --user "$(id -u):$(id -g)" \
        -v "$repo_root:/workspace:ro" \
        -v "$build_root:$compiler_mount:ro" \
        -v "$programs:/programs" \
        -w /workspace \
        -e VJ_ARTIFACT_ROOT="$compiler_mount" \
        -e VJBLOG_PACKAGE_ROOT=/workspace/vjblog \
        "$image" sh -ec '
            test "$(uname -m)" = "$1"
            "$VJ_ARTIFACT_ROOT/bin/vj" run --no-env /workspace/vjblog/tests/integration/testOssSignature.vj
            "$VJ_ARTIFACT_ROOT/bin/vj" build --no-env /workspace/vjblog/api.vj --emit program -o /programs/api.vjp
            "$VJ_ARTIFACT_ROOT/bin/vj" build --no-env /workspace/vjblog/migrate.vj --emit program -o /programs/migrate.vjp
            "$VJ_ARTIFACT_ROOT/bin/vj" build --no-env /workspace/vjblog/worker.vj --emit program -o /programs/worker.vjp
        ' package-vjblog "$machine" || return

    # The checked programs are data files consumed by the bundled runtime.
    install -m 0644 "$programs/api.vjp" "$programs/migrate.vjp" "$programs/worker.vjp" "$stage/.vjbuild/" || return
    printf '%s\n' "$architecture" > "$stage/ARCHITECTURE" || return
    COPYFILE_DISABLE=1 tar -czf "$scratch/handoff/linux-$architecture.tar.gz" \
        -C "$scratch/$architecture" vjblog
}

failed=0
package_target amd64 x86_64 "$amd64_build" || failed=1
package_target arm64 aarch64 "$arm64_build" || failed=1
[[ "$failed" = 0 ]]

COPYFILE_DISABLE=1 tar -czf "$scratch/handoff.tar.gz" -C "$scratch/handoff" \
    DEPLOYMENT.md linux-amd64.tar.gz linux-arm64.tar.gz
python3 "$repo_root/vjblog/tests/integration/test_nodefree_deployment.py" \
    "$scratch/handoff.tar.gz" --image "$image"

# Publish the verified archive and fail if another build already published here.
ln "$scratch/handoff.tar.gz" "$output"
printf '%s\n' "$output"
