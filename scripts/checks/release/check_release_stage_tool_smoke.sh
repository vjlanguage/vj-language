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
        VJ_ZIG=/nonexistent/zig \
        ZIG_GLOBAL_CACHE_DIR=/nonexistent/zig-cache \
        VJ_NETWORK_BACKEND_TRACE_FILE="${VJ_NETWORK_BACKEND_TRACE_FILE:-}" \
        VJ_WORKFLOW_BACKEND_TRACE_FILE="${VJ_WORKFLOW_BACKEND_TRACE_FILE:-}" "$@"
}

if [ ! -x "$stage_root/bin/vj" ] || [ ! -x "$stage_root/bin/vjpm" ] || [ ! -f "$stage_root/VERSION" ]; then
    echo "release stage is missing bin/vj, bin/vjpm, or VERSION" >&2
    exit 1
fi
if [ ! -x "$stage_root/bin/vj-run" ]; then
    echo "release stage is missing private runtime bin/vj-run" >&2
    exit 1
fi
release_identity="$(tr -d '\r\n' < "$stage_root/VERSION")"
reported_version="$(run_release_tool "$stage_root/bin/vj" --version)"
if [ -z "$release_identity" ] || [ "${reported_version%%$'\n'*}" != "vjlanguage $release_identity" ]; then
    echo "release stage CLI version does not match VERSION ($release_identity)" >&2
    exit 1
fi
test "$(run_release_tool "$stage_root/bin/vjpm" --version)" = "vjpm $release_identity"
run_release_tool "$stage_root/bin/vjpm" --help >/dev/null
if [ -e "$stage_root/libexec/vj-toolchain" ]; then
    echo "release stage must not include a Zig toolchain" >&2
    exit 1
fi
if grep -Fxq 'capability llvm-backend disabled' "$stage_root/RUNTIME-DEPENDENCIES.txt"; then
    test ! -e "$stage_root/libexec/vj-linker"
elif [ "$(uname -s)" = "Darwin" ]; then
    test -x "$stage_root/libexec/vj-linker/bin/ld64.lld"
else
    test -x "$stage_root/libexec/vj-linker/bin/ld.lld"
fi

cat > "$smoke_root/app.vj" <<'EOF'
import io from "std.io"
func main() -> int {
    io.print("binary-stdlib-ok")
    return 0
}
EOF

# A portable bundle must never discover a checkout-relative native archive,
# even when invoked from a directory that happens to contain that path.
mkdir -p "$smoke_root/fixture-target/deps/libsodium/lib"
printf 'not a valid archive\n' > "$smoke_root/fixture-target/deps/libsodium/lib/libsodium.a"

(
    cd "$smoke_root"
    output=$(run_release_tool "$stage_root/bin/vj" run app.vj)
    test "$output" = binary-stdlib-ok
    run_release_tool "$stage_root/bin/vj" build app.vj -o native-app >/dev/null
    test -f native-app
    output=$(run_release_tool "$stage_root/bin/vj" run native-app)
    test "$output" = binary-stdlib-ok
    run_release_tool "$stage_root/bin/vj" build app.vj --emit executable -o native-executable >/dev/null
    test -x native-executable
    output=$(run_release_tool ./native-executable)
    test "$output" = binary-stdlib-ok
    run_release_tool "$stage_root/bin/vj" build app.vj --emit executable --aot -o native-aot-executable >/dev/null
    test -x native-aot-executable
    output=$(run_release_tool ./native-aot-executable)
    test "$output" = binary-stdlib-ok
)

bash "$artifact_script_dir/check_release_vjpm_workspace_smoke.sh" "$stage_root"
echo "release stage stable-tool smoke passed: $stage_root"
