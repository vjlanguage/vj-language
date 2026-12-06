#!/usr/bin/env bash
# Stage the target-native LLD executable used by portable `vj build`.
# Zig is intentionally not part of the release payload.

set -euo pipefail

source "$(cd "$(dirname "$0")" && pwd)/../../lib/artifacts/require_root.sh"

if [ "$#" -ne 1 ]; then
    echo "usage: $0 <release-target>" >&2
    exit 64
fi

repo_root="$(cd "$(dirname "$0")/../../.." && pwd)"
target="$1"
llvm_bindir="${VJ_LLVM_BINDIR:-}"

artifact_root="$VJ_ARTIFACT_ROOT"

if [ -z "$llvm_bindir" ]; then
    echo "VJ_LLVM_BINDIR must name the LLVM bindir used to build this release" >&2
    exit 1
fi

case "$target" in
    linux-x86_64) expected_os=Linux; expected_arch=x86_64; target_triple=x86_64-linux-gnu; linker_name=ld.lld ;;
    linux-aarch64) expected_os=Linux; expected_arch=aarch64; target_triple=aarch64-linux-gnu; linker_name=ld.lld ;;
    linux-musl-x86_64) expected_os=Linux; expected_arch=x86_64; target_triple=x86_64-linux-musl; linker_name=ld.lld ;;
    linux-musl-aarch64) expected_os=Linux; expected_arch=aarch64; target_triple=aarch64-linux-musl; linker_name=ld.lld ;;
    macos-x86_64) expected_os=Darwin; expected_arch=x86_64; target_triple=x86_64-macos; linker_name=ld64.lld ;;
    macos-aarch64) expected_os=Darwin; expected_arch=arm64; target_triple=aarch64-macos; linker_name=ld64.lld ;;
    *) echo "unsupported release target: $target" >&2; exit 64 ;;
esac

if [ "$(uname -s)" != "$expected_os" ] || [ "$(uname -m)" != "$expected_arch" ]; then
    echo "bundled linker for $target must be staged on a matching native runner" >&2
    exit 1
fi
if [[ "$target" == linux-musl-* ]] && [ ! -e "/lib/ld-musl-$expected_arch.so.1" ]; then
    echo "bundled linker for $target must be staged on a musl Linux runner" >&2
    exit 1
fi

linker_source="$llvm_bindir/$linker_name"
if [ ! -x "$linker_source" ]; then
    echo "LLVM bindir does not provide $linker_name: $linker_source" >&2
    exit 1
fi

linker_root="$artifact_root/$target/libexec/vj-linker"
rm -rf "$linker_root"
mkdir -p "$linker_root/bin" "$linker_root/lib"
stage_linux_linker_sysroot() {
    local sysroot_lib="$1/sysroot/lib"
    local cc_bin="${CC:-cc}"
    local cxx_bin="${CXX:-c++}"
    mkdir -p "$sysroot_lib"
    command -v "$cc_bin" >/dev/null
    command -v "$cxx_bin" >/dev/null
    if [[ "$target" != linux-musl-* ]]; then command -v ldconfig >/dev/null; fi

    stage_compiler_file() {
        local tool="$1"
        local file_name="$2"
        local source_path
        source_path="$("$tool" -print-file-name="$file_name")"
        if [ "$source_path" = "$file_name" ] || [ ! -f "$source_path" ]; then
            echo "missing native Linux link input $file_name from $tool" >&2
            exit 1
        fi
        cp -L "$source_path" "$sysroot_lib/$file_name"
    }

    stage_runtime_library() {
        local soname="$1"
        local staged_name="$2"
        local source_path
        source_path="$(ldconfig -p | awk -v name="$soname" '$1 == name && path == "" { path = $NF } END { print path }')"
        if [ -z "$source_path" ] || [ ! -f "$source_path" ]; then
            echo "missing native Linux runtime input $soname" >&2
            exit 1
        fi
        cp -L "$source_path" "$sysroot_lib/$staged_name"
    }

    for object in crt1.o Scrt1.o crti.o crtbegin.o crtbeginS.o crtend.o crtendS.o crtn.o; do
        stage_compiler_file "$cc_bin" "$object"
    done
    # VJ native runtime objects are compiled by Zig. Export the exact C++ ABI
    # archives used by that Zig version, but never ship Zig or its cache.
    local zig_bin="${VJ_ZIG:-${ZIG:-zig}}"
    command -v "$zig_bin" >/dev/null
    local zig_runtime_root
    zig_runtime_root="$(mktemp -d "${TMPDIR:-/tmp}/vj-zig-runtime.${target}.XXXXXX")"
    printf '%s\n' '#include <mutex>' 'int main() { std::mutex m; m.lock(); m.unlock(); }' \
        > "$zig_runtime_root/probe.cpp"
    ZIG_GLOBAL_CACHE_DIR="$zig_runtime_root/cache" "$zig_bin" c++ -Wno-nullability-completeness -target "$target_triple" \
        "$zig_runtime_root/probe.cpp" -o "$zig_runtime_root/probe"
    for archive in libc++.a libc++abi.a libunwind.a; do
        local source_path
        source_path="$(find "$zig_runtime_root/cache" -type f -name "$archive" -print -quit)"
        if [ -z "$source_path" ]; then
            echo "Zig did not produce required C++ runtime archive $archive for $target_triple" >&2
            rm -rf "$zig_runtime_root"
            exit 1
        fi
        cp -L "$source_path" "$sysroot_lib/$archive"
    done
    rm -rf "$zig_runtime_root"
    stage_compiler_file "$cc_bin" libgcc.a
    stage_compiler_file "$cc_bin" libgcc_eh.a
    if [[ "$target" == linux-musl-* ]]; then
        for library in libc.so libc.a libm.a libdl.a libpthread.a librt.a libutil.a libresolv.a libz.so; do
            stage_compiler_file "$cc_bin" "$library"
        done
        for library in libm libdl libpthread librt libutil libresolv; do
            ln -sf libc.so "$sysroot_lib/$library.so"
        done
    else
        stage_compiler_file "$cc_bin" libc_nonshared.a
    fi

    local vendor_root="${VJ_ARTIFACT_ROOT:?VJ_ARTIFACT_ROOT must name the isolated product namespace}/vendor/$target"
    for vendor_archive in \
        "libsodium/lib/libsodium.a:libsodium.a" \
        "cmark/lib/libcmark-gfm-extensions.a:libcmark-gfm-extensions.a" \
        "cmark/lib/libcmark-gfm.a:libcmark-gfm.a" \
        "zstd/lib/libzstd.a:libzstd.a"; do
        local source_rel="${vendor_archive%%:*}"
        local staged_name="${vendor_archive##*:}"
        if [ ! -f "$vendor_root/$source_rel" ]; then
            echo "missing target-matched release vendor archive $vendor_root/$source_rel" >&2
            exit 1
        fi
        cp -L "$vendor_root/$source_rel" "$sysroot_lib/$staged_name"
    done

    if [[ "$target" != linux-musl-* ]]; then
        stage_runtime_library libc.so.6 libc.so
        stage_runtime_library libm.so.6 libm.so
        stage_runtime_library libdl.so.2 libdl.so
        stage_runtime_library libpthread.so.0 libpthread.so
        stage_runtime_library librt.so.1 librt.so
        stage_runtime_library libz.so.1 libz.so
    fi
}

if [ "$expected_os" = "Linux" ]; then
    cp -L "$linker_source" "$linker_root/bin/$linker_name"
    chmod 755 "$linker_root/bin/$linker_name"
    stage_linux_linker_sysroot "$linker_root"
else
    python3 "$repo_root/scripts/build/release/stage_cpp_runtime.py" stage-macos-linker \
        --source "$linker_source" --destination "$linker_root"
fi

echo "==> staged target-native bundled LLD: $target"
