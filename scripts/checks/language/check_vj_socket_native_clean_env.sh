#!/usr/bin/env bash
artifact_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "$artifact_script_dir/../../lib/artifacts/require_root.sh"
# Verify native std.socket fixtures run under a clean environment without a
# developer PATH or checkout-relative build inputs at execution time.

set -euo pipefail

repo_root="$(cd "$(dirname "$0")/../../../" && pwd)"
cd "$repo_root"

smoke_root="$(mktemp -d "${TMPDIR:-/tmp}/vj-socket-clean-env.XXXXXX")"
cleanup() { rm -rf "$smoke_root"; }
trap cleanup EXIT

mkdir -p "$smoke_root/home" "$smoke_root/cache" "$smoke_root/bin"

run_clean() {
    /usr/bin/env -i \
        HOME="$smoke_root/home" \
        PATH=/nonexistent \
        VJ_CACHE="$smoke_root/cache" \
        VJ_ZIG=/nonexistent/zig \
        ZIG_GLOBAL_CACHE_DIR=/nonexistent/zig-cache \
        "$@"
}

for fixture in tests/misc/testSocketLoopback.vj tests/misc/testSocketFailure.vj; do
    name="$(basename "$fixture" .vj)"
    $VJ_ARTIFACT_ROOT/bin/vj build "$fixture" --emit exe -o "$smoke_root/bin/$name" \
        >"$smoke_root/${name}.build.log"
    run_clean "$smoke_root/bin/$name" >"$smoke_root/${name}.clean.log"
done

echo "VJ std.socket native clean-environment smoke passed"
