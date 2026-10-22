#!/usr/bin/env bash
# Canonical, checked-in content contract for every formal VJ release stage.

# All targets which the formal production release supports.
release_targets=(linux-x86_64 linux-aarch64 macos-x86_64 macos-aarch64)

# Candidate delivery follows the active migration acceptance scope: Linux and
# macOS arm64. The package channel selects this explicit set; never infer a
# target set from whichever stage directories happen to exist on the host.
release_candidate_targets=(linux-x86_64 linux-aarch64 macos-aarch64)
release_production_targets=(linux-x86_64 linux-aarch64 macos-x86_64 macos-aarch64)
# Formal release bundles expose the one supported product entrypoint. Auxiliary
# tools remain on their explicit maintainer/developer install lanes and must not
# become hidden release dependencies.
release_tools=(vj)
# Public lib/ contains only native build inputs still required by vj build.
# libnet_backend.a is private to libexec/vj-linker/sysroot/lib and is never a
# release runtime library after MOD-004.
release_static_libraries=(
    libvj_core.a
    libvj_application_runtime.a
    libvj_native_link.a
    libvj_stdlib_native.o
    libvj_raylib.a
    libvj_libuv.a
    libcaf_core.a
)
release_private_link_archives=(libnet_backend.a)
release_network_backend_library_for_target() {
    case "$1" in
        macos-*) printf '%s\n' 'libvj_network_backend.dylib' ;;
        linux-*) printf '%s\n' 'libvj_network_backend.so' ;;
        *) printf '%s\n' 'vj_network_backend.dll' ;;
    esac
}
release_workflow_backend_library_for_target() {
    case "$1" in
    esac
}
release_debug_backend_library_for_target() {
    case "$1" in
        macos-*) printf '%s\n' 'libvj_debug_backend.dylib' ;;
        linux-*) printf '%s\n' 'libvj_debug_backend.so' ;;
        *) printf '%s\n' 'vj_debug_backend.dll' ;;
    esac
}
release_profiler_backend_library_for_target() {
    case "$1" in
        macos-*) printf '%s\n' 'libvj_profiler_backend.dylib' ;;
        linux-*) printf '%s\n' 'libvj_profiler_backend.so' ;;
        *) printf '%s\n' 'vj_profiler_backend.dll' ;;
    esac
}
release_host_raylib_backend_library_for_target() {
    case "$1" in
        macos-*) printf '%s\n' 'libvj_host_raylib_backend.dylib' ;;
        linux-*) printf '%s\n' 'libvj_host_raylib_backend.so' ;;
        *) printf '%s\n' 'vj_host_raylib_backend.dll' ;;
    esac
}
release_optional_backend_libraries_for_target() {
    release_debug_backend_library_for_target "$1"
    release_profiler_backend_library_for_target "$1"
    release_network_backend_library_for_target "$1"
    release_host_raylib_backend_library_for_target "$1"
    release_workflow_backend_library_for_target "$1"
}
release_core_library_for_target() {
    # Formal release builds use the statically linked compiler core. It is an
    # archive consumed by the self-contained CLI, not a
    # runtime dylib/so that every `vj run` process must map before execution.
    case "$1" in
        linux-*|macos-*) printf '%s\n' 'libvj_core.a' ;;
        *)
            echo "unsupported release target for VJ core library: $1" >&2
            return 2
            ;;
    esac
}
release_llvm_backend_library_for_target() {
    case "$1" in
        macos-*) printf '%s\n' 'libvj_llvm_backend.dylib' ;;
        linux-*) printf '%s\n' 'libvj_llvm_backend.so' ;;
        *)
            echo "unsupported release target for VJ LLVM backend library: $1" >&2
            return 2
            ;;
    esac
}
release_private_linker=(libexec/vj-linker/bin)
# Target-matched dependencies referenced by libvj_native_link.a. Formal
# bundles place these only in the private linker sysroot.
release_vendor_link_archives=(
    libsodium/lib/libsodium.a:libsodium.a
    cmark/lib/libcmark-gfm-extensions.a:libcmark-gfm-extensions.a
    cmark/lib/libcmark-gfm.a:libcmark-gfm.a
    zstd/lib/libzstd.a:libzstd.a
)
# Public VJ modules are an explicit file-level contract. Do not copy an
# entire source directory into a release: test fixtures and internal helpers
# must remain available to repository tests without becoming public stdlib.
release_public_stdlib=(std)
release_public_stdlib_files=(
    std/bytes.vj
    std/clock.vj
    std/crypto.vj
    std/cryptoTypes.vj
    std/datetime.vj
    std/db.vj
    std/dbTypes.vj
    std/env.vj
    std/fs.vj
    std/fsTypes.vj
    std/gc.vj
    std/http.vj
    std/httpRouter.vj
    std/httpRouterTypes.vj
    std/httpTypes.vj
    std/io.vj
    std/json.vj
    std/jsonValue.vj
    std/markdown.vj
    std/result.vj
    std/string.vj
    std/task.vj
    std/url.vj
)
release_documentation=(reference guides)
release_metadata=(README.md LICENSE CHANGELOG.md VERSION VERSION-NOTES.md)
