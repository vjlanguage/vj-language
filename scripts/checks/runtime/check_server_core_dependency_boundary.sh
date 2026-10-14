#!/usr/bin/env bash
# Verify that the linked-application runtime and server backend do not eagerly
# load desktop stacks or flow back into the compiler core.

set -euo pipefail

repo_root="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../.." && pwd)"
artifact_root="${VJ_ARTIFACT_ROOT:-$($repo_root/scripts/product/vjblog/resolve_local_artifact.sh)}"

fail() {
    echo "server core dependency boundary failed: $1" >&2
    exit 1
}

if [[ "$(uname -s)" == "Darwin" ]]; then
    core="$artifact_root/lib/libvj_core.dylib"
    application_runtime="$artifact_root/lib/libvj_application_runtime.dylib"
    network_backend="$artifact_root/lib/vj/libvj_network_backend.dylib"
    backend="$artifact_root/lib/vj/libvj_host_raylib_backend.dylib"
    server="$artifact_root/bin/vj-server"
    test -f "$server" || fail "missing server: $server"
    static_layout=0
    if [[ -f "$artifact_root/lib/libvj_core.a" && -f "$artifact_root/lib/libvj_application_runtime.a" ]] &&
        ! otool -L "$server" | grep -F 'libvj_core.dylib' >/dev/null &&
        ! otool -L "$server" | grep -F 'libvj_application_runtime.dylib' >/dev/null; then
        static_layout=1
        core="$artifact_root/lib/libvj_core.a"
        application_runtime="$artifact_root/lib/libvj_application_runtime.a"
    fi
    test -f "$core" || fail "missing core: $core"
    test -f "$application_runtime" || fail "missing application runtime: $application_runtime"
    test -f "$network_backend" || fail "missing network backend: $network_backend"
    test -f "$backend" || fail "missing desktop backend: $backend"
    core_dependencies="$(otool -L "$core")"
    for framework in Cocoa AppKit OpenGL CoreAudio AudioToolbox CoreVideo IOKit CoreGraphics Foundation; do
        if grep -F "/$framework.framework/" <<<"$core_dependencies" >/dev/null; then
            fail "core eagerly links $framework"
        fi
    done
    application_symbols="$(nm -gU "$application_runtime")"
    grep -F 'vj_network_backend_get_api' <<<"$application_symbols" >/dev/null || \
        fail "application runtime does not contain the built-in network ABI"
    network_dependencies="$(otool -L "$network_backend")"
    if [[ "$static_layout" -eq 0 ]]; then
        grep -F 'libvj_application_runtime.dylib' <<<"$network_dependencies" >/dev/null || \
            fail "network backend does not link the application runtime"
    else
        if grep -E 'libvj_(core|application_runtime)\.(dylib|so)' <<<"$network_dependencies" >/dev/null; then
            fail "static network backend unexpectedly links a VJ shared runtime"
        fi
        server_dependencies="$(otool -L "$server")"
        if grep -E 'libvj_(core|application_runtime)\.(dylib|so)' <<<"$server_dependencies" >/dev/null; then
            fail "static server unexpectedly links a VJ shared runtime"
        fi
    fi
    backend_dependencies="$(otool -L "$backend")"
    grep -F '/Cocoa.framework/' <<<"$backend_dependencies" >/dev/null || \
        fail "desktop backend no longer carries Cocoa"
else
    core="$artifact_root/lib/libvj_core.so"
    application_runtime="$artifact_root/lib/libvj_application_runtime.so"
    network_backend="$artifact_root/lib/vj/libvj_network_backend.so"
    backend="$artifact_root/lib/vj/libvj_host_raylib_backend.so"
    test -f "$core" || fail "missing core: $core"
    test -f "$application_runtime" || fail "missing application runtime: $application_runtime"
    test -f "$network_backend" || fail "missing network backend: $network_backend"
    test -f "$backend" || fail "missing desktop backend: $backend"
    core_dependencies="$(readelf -d "$core")"
    for library in libGL libX11 libasound; do
        if grep -F "$library" <<<"$core_dependencies" >/dev/null; then
            fail "core eagerly links $library"
        fi
    done
    application_symbols="$(nm -D "$application_runtime")"
    grep -F 'vj_network_backend_get_api' <<<"$application_symbols" >/dev/null || \
        fail "application runtime does not contain the built-in network ABI"
    network_dependencies="$(readelf -d "$network_backend")"
    grep -F 'libvj_application_runtime.so' <<<"$network_dependencies" >/dev/null || \
        fail "network backend does not link the application runtime"
fi

manifest="$artifact_root/MODULES.sha256"
test -f "$manifest" || fail "missing optional module manifest"
grep -F 'lib/vj/libvj_host_raylib_backend' "$manifest" >/dev/null || \
    fail "desktop backend is absent from MODULES.sha256"

echo "server core dependency boundary passed: $artifact_root"
