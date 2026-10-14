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

require_macos_sdk() {
    if [ "$(uname -s)" != "Darwin" ]; then
        return
    fi
    if [ -d /Library/Developer/CommandLineTools/SDKs/MacOSX.sdk ] || \
       [ -d /Applications/Xcode.app/Contents/Developer/Platforms/MacOSX.platform/Developer/SDKs/MacOSX.sdk ]; then
        return
    fi
    echo "macOS native-build smoke requires an installed Apple Command Line Tools SDK" >&2
    exit 1
}

for tool in vj vjc vjbuild vjfmt vjdoc; do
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

cat > "$smoke_root/network-app.vj" <<'EOF'
import net from "std.net";

func main() {
    println(net.lastError());
}
EOF

cat > "$smoke_root/workflow-app.vj" <<'EOF'
func isApproved() -> bool {
    return true;
}

activity prepare() effect local {
    println("portable-workflow:prepare");
}

activity accepted() effect local {
    println("portable-workflow:accepted");
}

activity rejected() effect local {
    println("portable-workflow:rejected");
}

func release() {
    prepare
    choose:
        when isApproved():
            accepted
        else:
            rejected
}
EOF

# A portable bundle must never discover a checkout-relative native archive,
# even when invoked from a directory that happens to contain that path.
mkdir -p "$smoke_root/fixture-target/deps/libsodium/lib"
printf 'not a valid archive\n' > "$smoke_root/fixture-target/deps/libsodium/lib/libsodium.a"

(
    cd "$smoke_root"
    workflow_trace="$smoke_root/workflow-loader.trace"
    VJ_WORKFLOW_BACKEND_TRACE_FILE="$workflow_trace" run_release_tool "$stage_root/bin/vj" run app.vj >/dev/null
    [ ! -e "$workflow_trace" ]
    network_trace="$smoke_root/network-loader.trace"
    [ ! -e "$network_trace" ]
    VJ_NETWORK_BACKEND_TRACE_FILE="$network_trace" run_release_tool "$stage_root/bin/vj" run network-app.vj >/dev/null
    grep -F 'backend.load.complete:' "$network_trace" >/dev/null
    run_release_tool "$stage_root/bin/vjc" --check app.vj >/dev/null
    run_release_tool "$stage_root/bin/vjbuild" version >/dev/null
    run_release_tool "$stage_root/bin/vjfmt" app.vj >/dev/null
    run_release_tool "$stage_root/bin/vjfmt" --check app.vj >/dev/null
    run_release_tool "$stage_root/bin/vjdoc" --format json --output generated-docs app.vj >/dev/null
    workflow_vm_output="$(VJ_WORKFLOW_BACKEND_TRACE_FILE="$workflow_trace" run_release_tool "$stage_root/bin/vj" run --workflow release workflow-app.vj)"
    grep -F 'backend.load.complete:' "$workflow_trace" >/dev/null
    case "$workflow_vm_output" in
        *"portable-workflow:prepare"*"portable-workflow:accepted"*)
            ;;
        *)
            echo "portable VM workflow smoke did not preserve the selected task trace" >&2
            printf '%s\n' "$workflow_vm_output" >&2
            exit 1
            ;;
    esac
    workflow_database="$smoke_root/workflow-standalone.sqlite"
    [ "$(run_release_tool "$stage_root/bin/vj" workflow "$workflow_database" 100 health)" = "healthy executorTasks=0 leaseTasks=0 timers=0" ]
    [ "$(run_release_tool "$stage_root/bin/vj" workflow "$workflow_database" 100 publish portable-release 1)" = "published" ]
    [ "$(run_release_tool "$stage_root/bin/vj" workflow "$workflow_database" 100 start portable-run portable-release 1)" = "started" ]
    [ "$(run_release_tool "$stage_root/bin/vj" workflow "$workflow_database" 100 observe portable-run)" = "definitionVersion=1 generation=1 state=1 events=1 activeLeases=0" ]
    [ "$(run_release_tool "$stage_root/bin/vj" workflow "$workflow_database" 100 cancel portable-run)" = "cancelled" ]
    [ "$(run_release_tool "$stage_root/bin/vj" workflow "$workflow_database" 100 observe portable-run)" = "definitionVersion=1 generation=2 state=3 events=2 activeLeases=0" ]
    require_macos_sdk
    run_release_tool "$stage_root/bin/vj" build app.vj -o native-app >/dev/null
    run_release_tool "$smoke_root/native-app" >/dev/null
    run_release_tool "$stage_root/bin/vj" build --workflow release workflow-app.vj -o workflow-native >/dev/null
    workflow_native_output="$(run_release_tool "$smoke_root/workflow-native")"
    case "$workflow_native_output" in
        *"portable-workflow:prepare"*"portable-workflow:accepted"*)
            ;;
        *)
            echo "portable native workflow smoke did not preserve the selected task trace" >&2
            printf '%s\n' "$workflow_native_output" >&2
            exit 1
            ;;
    esac
)

test -d "$smoke_root/generated-docs"
echo "release stage stable-tool smoke passed: $stage_root"
