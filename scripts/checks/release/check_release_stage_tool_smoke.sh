#!/usr/bin/env bash
artifact_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "$artifact_script_dir/../../lib/artifacts/require_root.sh"
# Exercise the stable tool suite from an extracted target release stage.

set -euo pipefail

if [ "$#" -ne 1 ]; then
    echo "usage: $0 <release-stage-root>" >&2
    exit 2
fi

stage_root="$(cd "$1" && pwd)"
smoke_root="$(mktemp -d "${TMPDIR:-/tmp}/vj-release-tool-smoke.XXXXXX")"
smoke_home="$smoke_root/home"
mkdir -p "$smoke_home"
cleanup() {
    rm -rf "$smoke_root"
}
trap cleanup EXIT

run_release_tool() {
    /usr/bin/env -i HOME="$smoke_home" PATH=/nonexistent VJ_CACHE="$smoke_root/cache" \
        VJ_USE_SYSTEM_LINKER=1 VJ_ZIG=/nonexistent/zig \
        ZIG_GLOBAL_CACHE_DIR=/nonexistent/zig-cache \
        VJ_NETWORK_BACKEND_TRACE_FILE="${VJ_NETWORK_BACKEND_TRACE_FILE:-}" \
        VJ_WORKFLOW_BACKEND_TRACE_FILE="${VJ_WORKFLOW_BACKEND_TRACE_FILE:-}" "$@"
}

for tool in vj; do
    if [ ! -x "$stage_root/bin/$tool" ]; then
        echo "release stage is missing executable $stage_root/bin/$tool" >&2
        exit 1
    fi
    run_release_tool "$stage_root/bin/$tool" --version >/dev/null
done
if [ -e "$stage_root/bin/vjpm" ]; then
    echo "release stage must not include developer-only vjpm" >&2
    exit 1
fi
if [ -e "$stage_root/libexec/vj-toolchain" ]; then
    echo "release stage must not include a Zig toolchain" >&2
    exit 1
fi
if [ "$(uname -s)" = "Darwin" ]; then
    test -x "$stage_root/libexec/vj-linker/bin/ld64.lld"
else
    test -x "$stage_root/libexec/vj-linker/bin/ld.lld"
fi

cat > "$smoke_root/app.vj" <<'EOF'
func main() -> int {
    return 0;
}
EOF

# A portable bundle must never discover a checkout-relative native archive,
# even when invoked from a directory that happens to contain that path.
mkdir -p "$smoke_root/fixture-target/deps/libsodium/lib"
printf 'not a valid archive\n' > "$smoke_root/fixture-target/deps/libsodium/lib/libsodium.a"

(
    cd "$smoke_root"
    run_release_tool "$stage_root/bin/vj" run app.vj >/dev/null
    run_release_tool "$stage_root/bin/vj" build app.vj -o native-app >/dev/null
    test -f native-app
    run_release_tool "$stage_root/bin/vj" run native-app >/dev/null
)

echo "release stage stable-tool smoke passed: $stage_root"
