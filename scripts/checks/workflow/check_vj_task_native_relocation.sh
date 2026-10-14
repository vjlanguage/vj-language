#!/usr/bin/env bash
# Verify that a relocated native release stage can compile and run VJ tasks
# without checkout-relative inputs, developer PATH, or build-cache state.

set -euo pipefail

artifact_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "$artifact_script_dir/../../lib/artifacts/require_root.sh"

if [ "$#" -ne 1 ]; then
    echo "usage: $0 <release-stage-root>" >&2
    exit 2
fi

stage_root="$(cd "$1" && pwd)"
repo_root="$(cd "$(dirname "$0")/../../../" && pwd)"
test -x "$stage_root/bin/vj"
test -f "$stage_root/VERSION"

smoke_root="$(mktemp -d "${TMPDIR:-/tmp}/vj-task-relocation.XXXXXX")"
cleanup() {
    rm -rf "$smoke_root"
}
trap cleanup EXIT

relocated_root="$smoke_root/relocated"
cp -R "$stage_root" "$relocated_root"
mkdir -p "$smoke_root/work/fixture-target/deps/libsodium/lib"
printf 'not a valid archive\n' > \
    "$smoke_root/work/fixture-target/deps/libsodium/lib/libsodium.a"
mkdir -p "$smoke_root/work/fixture-target/lib"
printf 'not a valid native object\n' > "$smoke_root/work/fixture-target/lib/libvj_stdlib_native.o"
cp "$repo_root/tests/misc/testTaskOwnerBridge.vj" "$smoke_root/work/"
cp "$repo_root/tests/misc/testTaskLifecycleParity.vj" "$smoke_root/work/"
mkdir -p "$smoke_root/home" "$smoke_root/cache"

run_clean() {
    /usr/bin/env -i \
        HOME="$smoke_root/home" \
        PATH=/nonexistent \
        VJ_CACHE="$smoke_root/cache" \
        VJ_ZIG=/nonexistent/zig \
        ZIG_GLOBAL_CACHE_DIR=/nonexistent/zig-cache \
        "$@"
}

owner_output="$smoke_root/task-owner"
lifecycle_output="$smoke_root/task-lifecycle"
(
    cd "$smoke_root/work"
    run_clean "$relocated_root/bin/vj" --version >/dev/null
    run_clean "$relocated_root/bin/vj" build testTaskOwnerBridge.vj \
        --emit exe -o "$owner_output" >/dev/null
    run_clean "$owner_output" >/dev/null
    run_clean "$relocated_root/bin/vj" build testTaskLifecycleParity.vj \
        --emit exe -o "$lifecycle_output" >/dev/null
    run_clean "$lifecycle_output" >/dev/null
)

echo "VJ task native relocation smoke passed: $stage_root"
