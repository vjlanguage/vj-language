#!/usr/bin/env bash
# Run the L5 deterministic fuzz target under ThreadSanitizer in the pinned
# Linux/aarch64 validation image. The image is external to the source tree;
# this script records the exact acceptance command reproducibly.
# Evidence ID: test-fuzz-l5-tsan-linux
set -euo pipefail

repo_root="$(cd "$(dirname "$0")/../../" && pwd)"
image="${VJ_L5_TSAN_IMAGE:-vj-workflow-connectors-test}"

if ! command -v docker >/dev/null 2>&1; then
    echo "ERROR: docker is required for the Linux L5 TSAN gate" >&2
    exit 1
fi
if ! docker image inspect "$image" >/dev/null 2>&1; then
    echo "ERROR: required TSAN validation image is unavailable: $image" >&2
    exit 1
fi

docker run --rm \
    -v "$repo_root:/workspace" \
    -w /workspace \
    "$image" \
    bash -lc '
        set -euo pipefail
        export PATH=/opt/zig:$PATH
        export VJ_CAF_BUILD_DIR=/tmp/vj-caf-build
        rm -rf /tmp/vj-zig-cache /tmp/vj-zig-global /tmp/vj-caf-build
        /workspace/scripts/maintenance/vj_build.sh \
            --cache-dir /tmp/vj-zig-cache \
            --global-cache-dir /tmp/vj-zig-global \
            -Dtarget=aarch64-linux-gnu \
            -Dllvm=false \
            -Dtsan=true \
            -Dl5_sanitizer_minimal=true \
            test-fuzz-l5
    '
