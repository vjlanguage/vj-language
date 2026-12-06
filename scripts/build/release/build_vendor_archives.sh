#!/usr/bin/env bash
# Build target-matched static vendor archives for published VJ releases.
#
# Usage: scripts/build/release/build_vendor_archives.sh <macos-aarch64|macos-x86_64|linux-x86_64|linux-aarch64|linux-musl-x86_64|linux-musl-aarch64|windows-x86_64>

set -euo pipefail

source "$(cd "$(dirname "$0")" && pwd)/../../lib/artifacts/require_root.sh"

if [ "$#" -ne 1 ]; then
    echo "usage: $0 <macos-aarch64|macos-x86_64|linux-x86_64|linux-aarch64|linux-musl-x86_64|linux-musl-aarch64|windows-x86_64>" >&2
    exit 64
fi

repo_root="$(cd "$(dirname "$0")/../../.." && pwd)"
target_name="$1"
jobs="${VJ_NATIVE_PIPELINE_JOBS:-4}"

case "$target_name" in
    macos-aarch64)
        target_triple="aarch64-macos.11.0.0"
        macos_deployment_target="11.0"
        cmake_system="Darwin"
        cmake_processor="arm64"
        cmake_architecture="arm64"
        ;;
    macos-x86_64)
        target_triple="x86_64-macos.10.15.0"
        macos_deployment_target="10.15"
        cmake_system="Darwin"
        cmake_processor="x86_64"
        cmake_architecture="x86_64"
        ;;
    linux-x86_64)
        target_triple="x86_64-linux-gnu"
        macos_deployment_target=""
        cmake_system="Linux"
        cmake_processor="x86_64"
        cmake_architecture=""
        ;;
    linux-aarch64)
        target_triple="aarch64-linux-gnu"
        macos_deployment_target=""
        cmake_system="Linux"
        cmake_processor="aarch64"
        cmake_architecture=""
        ;;
    linux-musl-x86_64)
        target_triple="x86_64-linux-musl"
        macos_deployment_target=""
        cmake_system="Linux"
        cmake_processor="x86_64"
        cmake_architecture=""
        ;;
    linux-musl-aarch64)
        target_triple="aarch64-linux-musl"
        macos_deployment_target=""
        cmake_system="Linux"
        cmake_processor="aarch64"
        cmake_architecture=""
        ;;
    windows-x86_64)
        target_triple="x86_64-windows-gnu"
        macos_deployment_target=""
        cmake_system="Windows"
        cmake_processor="x86_64"
        cmake_architecture=""
        ;;
    *)
        echo "unsupported release vendor target: $target_name" >&2
        exit 64
        ;;
esac

command -v cmake >/dev/null
zig_bin="${VJ_ZIG:-zig}"
command -v "$zig_bin" >/dev/null

# Release-specific archives are build outputs, not third-party source. The
# caller must provide the complete isolated product namespace; inventing a
# shared cache path here would allow cross-target/configuration contamination.
artifact_root="$VJ_ARTIFACT_ROOT"
output_root="$artifact_root/vendor/$target_name"
vendor_contract_file="$output_root/.vj-release-target-contract"
vendor_contract="target=$target_triple"
if [ -n "$macos_deployment_target" ]; then
    vendor_contract="$vendor_contract
macos_deployment_target=$macos_deployment_target"
fi
if [ ! -f "$output_root/libsodium/lib/libsodium.a" ] && \
    [ -f "$output_root/libsodium/lib/libsodium-static.lib" ]; then
    cp "$output_root/libsodium/lib/libsodium-static.lib" \
        "$output_root/libsodium/lib/libsodium.a"
fi
if [ ! -f "$output_root/zstd/zstd_errors.h" ] && \
    [ -f "$repo_root/src/vendor/zstd/lib/zstd_errors.h" ]; then
    mkdir -p "$output_root/zstd"
    cp "$repo_root/src/vendor/zstd/lib/zstd_errors.h" "$output_root/zstd/zstd_errors.h"
fi
required_outputs=(
    "$output_root/libsodium/include/sodium.h"
    "$output_root/libsodium/lib/libsodium.a"
    "$output_root/zstd/zstd.h"
    "$output_root/zstd/zstd_errors.h"
    "$output_root/zstd/lib/libzstd.a"
    "$output_root/re2/libre2.a"
    "$output_root/re2/libabseil_vj.a"
    "$output_root/cmark/include/cmark-gfm.h"
    "$output_root/cmark/include/cmark-gfm_export.h"
    "$output_root/cmark/include/cmark-gfm-core-extensions.h"
    "$output_root/cmark/lib/libcmark-gfm.a"
    "$output_root/cmark/lib/libcmark-gfm-extensions.a"
)
all_outputs_present=true
for output in "${required_outputs[@]}"; do
    if [ ! -f "$output" ]; then
        all_outputs_present=false
        break
    fi
done
if [ ! -f "$vendor_contract_file" ] || [ "$(cat "$vendor_contract_file")" != "$vendor_contract" ]; then
    all_outputs_present=false
fi
if [ "$all_outputs_present" = true ]; then
    echo "==> [$target_name] reusing complete target-matched vendor archives"
    if [ "$cmake_system" = "Darwin" ]; then
        for archive in \
            "$output_root/libsodium/lib/libsodium.a" \
            "$output_root/zstd/lib/libzstd.a" \
            "$output_root/re2/libre2.a" \
            "$output_root/re2/libabseil_vj.a" \
            "$output_root/cmark/lib/libcmark-gfm.a" \
            "$output_root/cmark/lib/libcmark-gfm-extensions.a"; do
            bash "$repo_root/scripts/distribution/normalize_static_archive.sh" "$archive"
        done
    fi
    exit 0
fi

mkdir -p "$output_root/libsodium" "$output_root/zstd/lib" "$output_root/re2" "$output_root/cmark"

work_root="$(mktemp -d "${TMPDIR:-/tmp}/vj-release-vendors.${target_name}.XXXXXX")"
cleanup() {
    rm -rf "$work_root"
}
trap cleanup EXIT

tool_dir="$work_root/toolchain"
mkdir -p "$tool_dir"
if [ "$cmake_system" = "Darwin" ]; then
    macos_sdk_root="$(xcrun --sdk macosx --show-sdk-path)"
    macos_cc="$(xcrun --sdk macosx --find clang)"
    macos_cxx="$(xcrun --sdk macosx --find clang++)"
    cmake_macos_args=(-DCMAKE_OSX_DEPLOYMENT_TARGET="$macos_deployment_target" -DCMAKE_OSX_ARCHITECTURES="$cmake_architecture")
    cat > "$tool_dir/cc" <<EOF
#!/usr/bin/env bash
if [ "$target_name" = "macos-aarch64" ]; then
    filtered=()
    skip=0
    for arg in "\$@"; do
        if [ "\$skip" -eq 1 ]; then skip=0; continue; fi
        if [ "\$arg" = "-Xarch_x86_64" ]; then skip=1; continue; fi
        if [ "\$arg" = "-msse4.1" ]; then continue; fi
        filtered+=("\$arg")
    done
    set -- "\${filtered[@]}"
fi
exec env MACOSX_DEPLOYMENT_TARGET=$macos_deployment_target "$macos_cc" -arch $cmake_architecture -mmacosx-version-min=$macos_deployment_target -isysroot "$macos_sdk_root" -iframework "$macos_sdk_root/System/Library/Frameworks" "\$@"
EOF
    cat > "$tool_dir/cxx" <<EOF
#!/usr/bin/env bash
if [ "$target_name" = "macos-aarch64" ]; then
    filtered=()
    skip=0
    for arg in "\$@"; do
        if [ "\$skip" -eq 1 ]; then skip=0; continue; fi
        if [ "\$arg" = "-Xarch_x86_64" ]; then skip=1; continue; fi
        if [ "\$arg" = "-msse4.1" ]; then continue; fi
        filtered+=("\$arg")
    done
    set -- "\${filtered[@]}"
fi
exec env MACOSX_DEPLOYMENT_TARGET=$macos_deployment_target "$macos_cxx" -arch $cmake_architecture -mmacosx-version-min=$macos_deployment_target -isysroot "$macos_sdk_root" -iframework "$macos_sdk_root/System/Library/Frameworks" "\$@"
EOF
else
    cmake_macos_args=()
    cat > "$tool_dir/cc" <<EOF
#!/bin/sh
exec "$zig_bin" cc -target $target_triple "\$@"
EOF
    cat > "$tool_dir/cxx" <<EOF
#!/usr/bin/env bash
if [ "$target_name" = "linux-aarch64" ] || [ "$target_name" = "linux-musl-aarch64" ]; then
    filtered=()
    for arg in "\$@"; do
        case "\$arg" in
            -mcpu=armv8)
                filtered+=("-mcpu=generic")
                ;;
            -march=armv8-a+crypto|-march=armv8-a)
                filtered+=("-mcpu=generic+crypto")
                ;;
            *)
                filtered+=("\$arg")
                ;;
        esac
    done
    set -- "\${filtered[@]}"
fi
exec "$zig_bin" c++ -target $target_triple "\$@"
EOF
fi
cat > "$tool_dir/ar" <<EOF
#!/bin/sh
if [ "$cmake_system" = "Darwin" ]; then
    exec "$zig_bin" ar --format=darwin "\$@"
else
    exec "$zig_bin" ar "\$@"
fi
EOF
cat > "$tool_dir/ranlib" <<EOF
#!/bin/sh
exec "$zig_bin" ranlib "\$@"
EOF
chmod +x "$tool_dir/cc" "$tool_dir/cxx" "$tool_dir/ar" "$tool_dir/ranlib"

echo "==> [$target_name] libsodium"
(
    cd "$repo_root/src/vendor/libsodium"
    MACOSX_DEPLOYMENT_TARGET="$macos_deployment_target" "$zig_bin" build --prefix "$output_root/libsodium" \
        -Dtarget="$target_triple" \
        -Doptimize=ReleaseFast \
        -Dstatic=true \
        -Dshared=false \
        -Dtest=false
)
if [ ! -f "$output_root/libsodium/lib/libsodium.a" ] && \
    [ -f "$output_root/libsodium/lib/libsodium-static.lib" ]; then
    cp "$output_root/libsodium/lib/libsodium-static.lib" \
        "$output_root/libsodium/lib/libsodium.a"
fi
if [ "$cmake_system" = "Darwin" ]; then
    bash "$repo_root/scripts/distribution/normalize_static_archive.sh" \
        "$output_root/libsodium/lib/libsodium.a"
fi

echo "==> [$target_name] zstd"
zstd_build="$work_root/zstd"
cmake -S "$repo_root/src/vendor/zstd/build/cmake" -B "$zstd_build" \
    -DCMAKE_SYSTEM_NAME="$cmake_system" \
    -DCMAKE_SYSTEM_PROCESSOR="$cmake_processor" \
    -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_C_COMPILER="$tool_dir/cc" \
    -DCMAKE_AR="$tool_dir/ar" \
    -DCMAKE_RANLIB="$tool_dir/ranlib" \
    "${cmake_macos_args[@]}" \
    -DZSTD_BUILD_PROGRAMS=OFF \
    -DZSTD_BUILD_TESTS=OFF \
    -DZSTD_BUILD_SHARED=OFF \
    -DZSTD_BUILD_STATIC=ON
cmake --build "$zstd_build" --target libzstd_static -j"$jobs"
zstd_archive="$zstd_build/lib/libzstd.a"
if [ ! -f "$zstd_archive" ]; then
    zstd_archive="$zstd_build/lib/zstd.lib"
fi
cp "$zstd_archive" "$output_root/zstd/lib/libzstd.a"
cp "$repo_root/src/vendor/zstd/lib/zstd.h" "$output_root/zstd/zstd.h"
cp "$repo_root/src/vendor/zstd/lib/zstd_errors.h" "$output_root/zstd/zstd_errors.h"

echo "==> [$target_name] RE2 against VJ pinned Abseil"
abseil_build="$work_root/abseil"
abseil_install="$work_root/abseil-install"
cmake -S "$repo_root/third_party/vendor/abseil" -B "$abseil_build" \
    -DCMAKE_SYSTEM_NAME="$cmake_system" \
    -DCMAKE_SYSTEM_PROCESSOR="$cmake_processor" \
    -DCMAKE_BUILD_TYPE=Release \
    -DBUILD_SHARED_LIBS=OFF \
    -DCMAKE_C_COMPILER="$tool_dir/cc" \
    -DCMAKE_CXX_COMPILER="$tool_dir/cxx" \
    -DCMAKE_AR="$tool_dir/ar" \
    -DCMAKE_RANLIB="$tool_dir/ranlib" \
    -DCMAKE_CXX_STANDARD=20 \
    -DCMAKE_CXX_STANDARD_REQUIRED=ON \
    "${cmake_macos_args[@]}" \
    -DABSL_BUILD_TESTING=OFF \
    -DABSL_BUILD_TEST_HELPERS=OFF \
    -DABSL_BUILD_MONOLITHIC_SHARED_LIBS=OFF \
    -DCMAKE_INSTALL_PREFIX="$abseil_install"
cmake --build "$abseil_build" -j"$jobs"
cmake --install "$abseil_build"

re2_build="$work_root/re2"
cmake -S "$repo_root/src/vendor/re2" -B "$re2_build" \
    -DCMAKE_SYSTEM_NAME="$cmake_system" \
    -DCMAKE_SYSTEM_PROCESSOR="$cmake_processor" \
    -DCMAKE_BUILD_TYPE=Release \
    -DBUILD_SHARED_LIBS=OFF \
    -DCMAKE_C_COMPILER="$tool_dir/cc" \
    -DCMAKE_CXX_COMPILER="$tool_dir/cxx" \
    -DCMAKE_AR="$tool_dir/ar" \
    -DCMAKE_RANLIB="$tool_dir/ranlib" \
    -DCMAKE_CXX_STANDARD=20 \
    -DCMAKE_CXX_STANDARD_REQUIRED=ON \
    "${cmake_macos_args[@]}" \
    -DCMAKE_PREFIX_PATH="$abseil_install" \
    -DRE2_BUILD_TESTING=OFF \
    -Dabsl_DIR="$abseil_install/lib/cmake/absl"
cmake --build "$re2_build" --target re2 -j"$jobs"

cp "$re2_build/libre2.a" "$output_root/re2/libre2.a"
archive_script="$work_root/abseil-vj.mri"
{
    printf 'CREATE %s\n' "$output_root/re2/libabseil_vj.a"
    for archive in "$abseil_install"/lib/libabsl_*.a; do
        printf 'ADDLIB %s\n' "$archive"
    done
    printf 'SAVE\nEND\n'
} > "$archive_script"
"$tool_dir/ar" -M < "$archive_script"

echo "==> [$target_name] cmark-gfm"
cmark_build="$work_root/cmark-gfm"
cmake -S "$repo_root/third_party/vendor/cmark-gfm" -B "$cmark_build" \
    -DCMAKE_POLICY_VERSION_MINIMUM=3.5 \
    -DCMAKE_SYSTEM_NAME="$cmake_system" \
    -DCMAKE_SYSTEM_PROCESSOR="$cmake_processor" \
    -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_C_COMPILER="$tool_dir/cc" \
    -DCMAKE_AR="$tool_dir/ar" \
    -DCMAKE_RANLIB="$tool_dir/ranlib" \
    "${cmake_macos_args[@]}" \
    -DCMARK_TESTS=OFF \
    -DCMARK_SHARED=OFF \
    -DCMARK_STATIC=ON \
    -DCMAKE_INSTALL_PREFIX="$output_root/cmark"
# Release consumers link the two static libraries below; the cmark-gfm CLI is
# a development utility and is not part of the published VJ artifact. Avoid
# building it here so vendor preparation follows the actual release closure.
cmake --build "$cmark_build" --target libcmark-gfm_static libcmark-gfm-extensions_static -j"$jobs"
# The upstream install target also installs the cmark-gfm CLI, which is not
# part of VJ's release closure. Copy only the headers and archives consumed by
# the VJ build so release preparation cannot depend on that unrelated target.
mkdir -p "$output_root/cmark/include" "$output_root/cmark/lib"
cp "$repo_root/third_party/vendor/cmark-gfm/src/cmark-gfm.h" \
    "$output_root/cmark/include/cmark-gfm.h"
cp "$cmark_build/src/cmark-gfm_export.h" \
    "$output_root/cmark/include/cmark-gfm_export.h"
cp "$repo_root/third_party/vendor/cmark-gfm/extensions/cmark-gfm-core-extensions.h" \
    "$output_root/cmark/include/cmark-gfm-core-extensions.h"
for cmark_archive in libcmark-gfm libcmark-gfm-extensions; do
    if [ -f "$cmark_build/src/$cmark_archive.a" ]; then
        cp "$cmark_build/src/$cmark_archive.a" "$output_root/cmark/lib/$cmark_archive.a"
    elif [ -f "$cmark_build/src/$cmark_archive.lib" ]; then
        cp "$cmark_build/src/$cmark_archive.lib" "$output_root/cmark/lib/$cmark_archive.lib"
    fi
done
if [ ! -f "$output_root/cmark/lib/libcmark-gfm-extensions.a" ] && \
    [ -f "$cmark_build/extensions/libcmark-gfm-extensions.a" ]; then
    cp "$cmark_build/extensions/libcmark-gfm-extensions.a" \
        "$output_root/cmark/lib/libcmark-gfm-extensions.a"
fi
if [ ! -f "$output_root/cmark/lib/libcmark-gfm-extensions.lib" ] && \
    [ -f "$cmark_build/extensions/libcmark-gfm-extensions.lib" ]; then
    cp "$cmark_build/extensions/libcmark-gfm-extensions.lib" \
        "$output_root/cmark/lib/libcmark-gfm-extensions.lib"
fi
for cmark_archive in libcmark-gfm libcmark-gfm-extensions; do
    if [ ! -f "$output_root/cmark/lib/$cmark_archive.a" ] && \
        [ -f "$output_root/cmark/lib/$cmark_archive.lib" ]; then
        cp "$output_root/cmark/lib/$cmark_archive.lib" \
            "$output_root/cmark/lib/$cmark_archive.a"
    fi
    # MinGW/Clang CMake installs the same archives without the Unix `lib`
    # prefix. Normalize both names to the stable archive names consumed by
    # build.zig.
    if [ ! -f "$output_root/cmark/lib/$cmark_archive.a" ] && \
        [ -f "$output_root/cmark/lib/${cmark_archive#lib}.lib" ]; then
        cp "$output_root/cmark/lib/${cmark_archive#lib}.lib" \
            "$output_root/cmark/lib/$cmark_archive.a"
    fi
done

printf '%s\n' "$vendor_contract" > "$vendor_contract_file"

if [ "$cmake_system" = "Darwin" ]; then
    for archive in \
        "$output_root/zstd/lib/libzstd.a" \
        "$output_root/re2/libre2.a" \
        "$output_root/re2/libabseil_vj.a" \
        "$output_root/cmark/lib/libcmark-gfm.a" \
        "$output_root/cmark/lib/libcmark-gfm-extensions.a"; do
        bash "$repo_root/scripts/distribution/normalize_static_archive.sh" "$archive"
    done
fi

echo "==> [$target_name] vendor archives ready: $output_root"
