#!/usr/bin/env bash
# scripts/build/tooling/vendor_phase92.sh
#
# GitHub-source-only vendor/bootstrap for Phase 9.2 dependencies.
# Run once on a new machine BEFORE the first successful `zig build`.
#
#   ./scripts/build/tooling/vendor_phase92.sh
#
# If the re2 step fails (Abseil headers missing), run:
#   bash scripts/build/tooling/vendor_re2_fat.sh    # requires cmake
#
# See: docs/guides/first-time-setup.md
#
# This script MUST NOT use Homebrew/system package managers.
#
# Managed GitHub sources:
#   - yyjson:    https://github.com/ibireme/yyjson
#   - re2:       https://github.com/google/re2
#   - utf8proc:  https://github.com/JuliaStrings/utf8proc
#   - libsodium: https://github.com/jedisct1/libsodium
#   - zstd:      https://github.com/facebook/zstd

set -euo pipefail

ROOT_DIR="$(cd "$(dirname "$0")/../../../" && pwd)"
VENDOR_DIR="$ROOT_DIR/src/vendor"
mkdir -p "$VENDOR_DIR"
FORCE="${1:-}"

require_cmd() {
    local cmd="$1"
    if ! command -v "$cmd" >/dev/null; then
        echo "ERROR: required command not found: $cmd" >&2
        exit 1
    fi
}

require_cmd curl
require_cmd tar
require_cmd make
require_cmd ar
require_cmd ranlib

find_libtoolize() {
    if command -v libtoolize >/dev/null 2>&1; then
        command -v libtoolize
        return
    fi
    if command -v glibtoolize >/dev/null 2>&1; then
        command -v glibtoolize
        return
    fi
    return 1
}

cpu_count() {
    if command -v nproc >/dev/null; then
        nproc
        return
    fi
    if command -v sysctl >/dev/null; then
        sysctl -n hw.ncpu
        return
    fi
    echo 4
}

fetch_and_unpack() {
    local url="$1"
    local out_dir="$2"
    local strip_components="${3:-1}"

    local tmp
    tmp="$(mktemp -d)"
    if ! curl -fsSL "$url" -o "$tmp/src.tar.gz"; then
        echo "ERROR: failed to download $url" >&2
        rm -rf "$tmp"
        return 1
    fi
    rm -rf "$out_dir"
    mkdir -p "$out_dir"
    if ! tar -xf "$tmp/src.tar.gz" -C "$out_dir" --strip-components="$strip_components"; then
        echo "ERROR: failed to extract archive from $url" >&2
        rm -rf "$tmp"
        return 1
    fi
    rm -rf "$tmp"
}

JOBS="$(cpu_count)"
HOST_OS="$(uname -s)"
SDKROOT_MACOS=""
if [ "$HOST_OS" = "Darwin" ]; then
    SDKROOT_MACOS="${SDKROOT:-$(xcrun --sdk macosx --show-sdk-path)}"
fi

build_libsodium_macos_universal() {
    local libsodium_dir="$1"
    local install_root="$libsodium_dir/build/install"
    local work_root="$libsodium_dir/build/macos-universal"
    local headers_root="$install_root/include"
    local lib_root="$install_root/lib"
    local libtoolize_bin
    libtoolize_bin="$(find_libtoolize)" || {
        echo "ERROR: libsodium macOS universal build requires libtoolize or glibtoolize" >&2
        exit 1
    }
    mkdir -p "$work_root"
    (
        cd "$libsodium_dir"
        LIBTOOLIZE="$libtoolize_bin" ./autogen.sh
    )
    local arch
    for arch in arm64 x86_64; do
        local build_dir="$work_root/$arch"
        local install_dir="$build_dir/install"
        rm -rf "$build_dir"
        mkdir -p "$build_dir"
        (
            cd "$build_dir"
            CC="clang -arch $arch -isysroot $SDKROOT_MACOS" \
            CFLAGS="-arch $arch -isysroot $SDKROOT_MACOS" \
            LDFLAGS="-arch $arch -isysroot $SDKROOT_MACOS" \
            "$libsodium_dir/configure" \
                --disable-shared \
                --enable-static \
                --host="$arch-apple-darwin" \
                --prefix="$install_dir"
            make -j"$JOBS"
            make install
        )
    done
    mkdir -p "$headers_root" "$lib_root"
    rm -rf "$headers_root"
    cp -R "$work_root/arm64/install/include" "$headers_root"
    lipo -create \
        "$work_root/arm64/install/lib/libsodium.a" \
        "$work_root/x86_64/install/lib/libsodium.a" \
        -output "$lib_root/libsodium.a"
}

build_zstd_macos_universal() {
    local zstd_dir="$1"
    local lib_dir="$zstd_dir/lib"
    local build_root="$zstd_dir/build/macos-universal"
    mkdir -p "$build_root"
    local arch
    for arch in arm64 x86_64; do
        make -C "$lib_dir" clean
        make -C "$lib_dir" -j"$JOBS" \
            CC="clang -arch $arch -isysroot $SDKROOT_MACOS" \
            CFLAGS="-arch $arch -isysroot $SDKROOT_MACOS" \
            libzstd.a
        cp "$lib_dir/libzstd.a" "$build_root/libzstd.$arch.a"
    done
    lipo -create \
        "$build_root/libzstd.arm64.a" \
        "$build_root/libzstd.x86_64.a" \
        -output "$lib_dir/libzstd.a"
}

echo ">>> Vendoring yyjson from GitHub..."
YYJSON_VERSION="0.12.0"
YYJSON_DIR="$VENDOR_DIR/yyjson"
if [ "$FORCE" = "--force" ] || [ ! -f "$YYJSON_DIR/yyjson.h" ] || [ ! -f "$YYJSON_DIR/yyjson.c" ]; then
    fetch_and_unpack "https://github.com/ibireme/yyjson/archive/refs/tags/${YYJSON_VERSION}.tar.gz" "$YYJSON_DIR-src"
    mkdir -p "$YYJSON_DIR"
    cp "$YYJSON_DIR-src/src/yyjson.h" "$YYJSON_DIR/"
    cp "$YYJSON_DIR-src/src/yyjson.c" "$YYJSON_DIR/"
    rm -rf "$YYJSON_DIR-src"
    echo "    OK: $YYJSON_DIR"
else
    echo "    SKIP: $YYJSON_DIR already present (use --force to refresh)"
fi

echo ">>> Vendoring utf8proc from GitHub..."
UTF8PROC_VERSION="2.11.3"
UTF8PROC_DIR="$VENDOR_DIR/utf8proc"
if [ "$FORCE" = "--force" ] || [ ! -f "$UTF8PROC_DIR/utf8proc.h" ] || [ ! -f "$UTF8PROC_DIR/utf8proc.c" ]; then
    fetch_and_unpack "https://github.com/JuliaStrings/utf8proc/archive/refs/tags/v${UTF8PROC_VERSION}.tar.gz" "$UTF8PROC_DIR-src"
    mkdir -p "$UTF8PROC_DIR"
    cp "$UTF8PROC_DIR-src/utf8proc.h" "$UTF8PROC_DIR/"
    cp "$UTF8PROC_DIR-src/utf8proc.c" "$UTF8PROC_DIR/"
    cp "$UTF8PROC_DIR-src/utf8proc_data.c" "$UTF8PROC_DIR/"
    rm -rf "$UTF8PROC_DIR-src"
    echo "    OK: $UTF8PROC_DIR"
else
    echo "    SKIP: $UTF8PROC_DIR already present (use --force to refresh)"
fi

echo ">>> Vendoring and building re2 from GitHub..."
RE2_VERSION="2025-11-05"
RE2_DIR="$VENDOR_DIR/re2"
if [ "$FORCE" = "--force" ] || [ ! -f "$RE2_DIR/obj/libre2.a" ]; then
    fetch_and_unpack "https://github.com/google/re2/archive/refs/tags/${RE2_VERSION}.tar.gz" "$RE2_DIR"
    make -C "$RE2_DIR" -j"$JOBS" obj/libre2.a
    echo "    OK: $RE2_DIR (obj/libre2.a)"
else
    echo "    SKIP: $RE2_DIR/obj/libre2.a already present (use --force to rebuild)"
fi

echo ">>> Vendoring and building libsodium from GitHub..."
LIBSODIUM_VERSION="1.0.22-RELEASE"
LIBSODIUM_DIR="$VENDOR_DIR/libsodium"
if [ "$FORCE" = "--force" ] || [ ! -f "$LIBSODIUM_DIR/build/install/lib/libsodium.a" ]; then
    fetch_and_unpack "https://github.com/jedisct1/libsodium/archive/refs/tags/${LIBSODIUM_VERSION}.tar.gz" "$LIBSODIUM_DIR"
    mkdir -p "$LIBSODIUM_DIR/build"
    require_cmd autoconf
    require_cmd automake
    if [ "$HOST_OS" = "Darwin" ]; then
        build_libsodium_macos_universal "$LIBSODIUM_DIR"
    else
        find_libtoolize >/dev/null || {
            echo "ERROR: libsodium build requires libtoolize or glibtoolize" >&2
            exit 1
        }
        (
            cd "$LIBSODIUM_DIR"
            LIBTOOLIZE="$(find_libtoolize)" ./autogen.sh
            ./configure --disable-shared --enable-static --prefix="$LIBSODIUM_DIR/build/install"
            make -j"$JOBS"
            make install
        )
    fi
    echo "    OK: $LIBSODIUM_DIR (build/install/lib/libsodium.a)"
else
    echo "    SKIP: $LIBSODIUM_DIR/build/install/lib/libsodium.a already present (use --force to rebuild)"
fi

echo ">>> Vendoring mbedTLS from GitHub..."
MBEDTLS_VERSION="3.6.2"
MBEDTLS_DIR="$VENDOR_DIR/mbedtls"
if [ "$FORCE" = "--force" ] || [ ! -f "$MBEDTLS_DIR/include/mbedtls/md.h" ]; then
    fetch_and_unpack "https://github.com/Mbed-TLS/mbedtls/archive/refs/tags/v${MBEDTLS_VERSION}.tar.gz" "$MBEDTLS_DIR"
    echo "    OK: $MBEDTLS_DIR (compiled by zig build with vj_mbedtls_config.hpp)"
else
    echo "    SKIP: $MBEDTLS_DIR already present (use --force to refresh)"
fi

echo ">>> Vendoring and building zstd from GitHub..."
ZSTD_VERSION="1.5.7"
ZSTD_DIR="$VENDOR_DIR/zstd"
if [ "$FORCE" = "--force" ] || [ ! -f "$ZSTD_DIR/lib/libzstd.a" ]; then
    fetch_and_unpack "https://github.com/facebook/zstd/archive/refs/tags/v${ZSTD_VERSION}.tar.gz" "$ZSTD_DIR"
    if [ "$HOST_OS" = "Darwin" ]; then
        build_zstd_macos_universal "$ZSTD_DIR"
    else
        make -C "$ZSTD_DIR/lib" -j"$JOBS" libzstd.a
    fi
    echo "    OK: $ZSTD_DIR (lib/libzstd.a)"
else
    echo "    SKIP: $ZSTD_DIR/lib/libzstd.a already present (use --force to rebuild)"
fi

echo ""
echo "=== Phase 9.2 GitHub source vendor/bootstrap complete ==="
echo "Artifacts:"
echo "  - $VENDOR_DIR/yyjson/yyjson.c"
echo "  - $VENDOR_DIR/utf8proc/utf8proc.c"
echo "  - $VENDOR_DIR/re2/obj/libre2.a"
echo "  - $VENDOR_DIR/libsodium/build/install/lib/libsodium.a"
echo "  - $VENDOR_DIR/mbedtls/include/mbedtls/md.h"
echo "  - $VENDOR_DIR/zstd/lib/libzstd.a"
