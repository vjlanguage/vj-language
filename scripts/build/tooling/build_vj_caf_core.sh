#!/usr/bin/env bash
artifact_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "$artifact_script_dir/../../lib/artifacts/require_root.sh"
# Build libcaf_core from the actor-framework git submodule (source only; no Homebrew).
# Usage: build_vj_caf_core.sh <output.a> <gen_include_dir>
set -euo pipefail

repo_root="$(cd "$(dirname "$0")/../../../" && pwd)"
cd "$repo_root"

if [[ $# -lt 2 ]]; then
    echo "usage: $0 <output.a> <gen_include_dir>" >&2
    exit 2
fi

out_a="$1"
gen_inc="$2"
src_root="third_party/vendor/actor-framework"
host_os="$(uname -s | tr '[:upper:]' '[:lower:]')"
host_arch="$(uname -m)"
# CMake caches the compiler, platform, and ABI.  The repository may be
# mounted into a different POSIX host (for example, a Linux container on a
# macOS workstation), so a single shared cache can silently reuse archives
# with the wrong object format.  Keep the explicit override for dedicated
# callers, but isolate the default cache by host identity.
build_dir="${VJ_CAF_BUILD_DIR:-$repo_root/.cache/vj-caf-build-${host_os}-${host_arch}}"

if [[ ! -f "$src_root/CMakeLists.txt" ]]; then
    echo "ERROR: CAF submodule missing at $src_root" >&2
    echo "Run: git submodule update --init --recursive third_party/vendor/actor-framework" >&2
    exit 1
fi

if ! command -v cmake >/dev/null; then
    echo "ERROR: cmake is required to build libcaf_core from submodule sources" >&2
    exit 1
fi

jobs="$(sysctl -n hw.ncpu 2>/dev/null || nproc 2>/dev/null || echo 4)"

mkdir -p "$build_dir"
cmake_args=(
    -S "$src_root"
    -B "$build_dir"
    -DCMAKE_BUILD_TYPE=Release
    -DBUILD_SHARED_LIBS=OFF
    -DCAF_ENABLE_TESTING=OFF
    -DCAF_ENABLE_EXAMPLES=OFF
    -DCAF_ENABLE_IO_MODULE=OFF
    -DCAF_ENABLE_NET_MODULE=OFF
    -DCAF_ENABLE_OPENSSL_MODULE=OFF
    -DCAF_ENABLE_EXCEPTIONS=OFF
)

# VJ's Linux C++ path uses libc++. CAF must use the same ABI; GCC's
# libstdc++ build produces symbols such as std::__cxx11 that cannot satisfy
# VJ's libc++ std::__1 references. Keep the compiler selection explicit so a
# host cache cannot silently change the ABI of the generated archive.
if [[ "$(uname -s)" == "Linux" ]]; then
    cxx_compiler="${CXX:-}"
    if [[ -z "$cxx_compiler" ]] && command -v clang++-18 >/dev/null; then
        cxx_compiler="clang++-18"
    elif [[ -z "$cxx_compiler" ]] && command -v clang++ >/dev/null; then
        cxx_compiler="clang++"
    fi
    if [[ -z "$cxx_compiler" ]]; then
        echo "ERROR: clang++ is required to build Linux CAF with libc++" >&2
        exit 1
    fi
    cmake_args+=(
        -DCMAKE_CXX_COMPILER="$cxx_compiler"
        -DCMAKE_CXX_FLAGS="${CXXFLAGS:--stdlib=libc++}"
    )
fi

cmake "${cmake_args[@]}"

cmake --build "$build_dir" --target libcaf_core --parallel "$jobs"

src_a="$build_dir/libcaf_core/libcaf_core.a"
if [[ ! -f "$src_a" ]]; then
    echo "ERROR: expected archive missing: $src_a" >&2
    exit 1
fi

mkdir -p "$(dirname "$out_a")"
cp -f "$src_a" "$out_a"

# Generated headers required alongside submodule libcaf_core includes.
mkdir -p "$gen_inc/caf/detail" "$gen_inc/caf/log"
cp -f "$build_dir/libcaf_core/caf/detail/"*.hpp "$gen_inc/caf/detail/"
if [[ -d "$build_dir/libcaf_core/caf/log" ]]; then
    cp -f "$build_dir/libcaf_core/caf/log/"*.hpp "$gen_inc/caf/log/" 2>/dev/null || true
fi

# Publish only inside the caller-owned target/configuration namespace for
# native `vj build --emit exe` resolution.
if [[ -d "$VJ_ARTIFACT_ROOT/lib" ]]; then
    cp -f "$out_a" "$VJ_ARTIFACT_ROOT/lib/libcaf_core.a"
fi

echo "built $out_a"
