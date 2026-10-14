#!/usr/bin/env bash
# scripts/build/tooling/vendor_re2_fat.sh
#
# Builds a fully self-contained libre2_fat.a that embeds all required abseil
# symbols.  Run once; commit the resulting archive.
#
# Usage:
#   bash scripts/build/tooling/vendor_re2_fat.sh
#
# Requirements: cmake, c++ toolchain (clang or g++).
# Tested on macOS (Apple Silicon + Intel) and Linux x86_64.

set -euo pipefail

# Ensure cmake is findable even if not in standard PATH
for _cmake_path in \
    "/usr/local/Cellar/cmake/4.3.2/bin" \
    "/usr/local/bin" \
    "/opt/homebrew/bin" \
    "/Applications/CMake.app/Contents/bin"; do
    if [[ -x "$_cmake_path/cmake" ]]; then
        export PATH="$_cmake_path:$PATH"
        break
    fi
done

REPO_ROOT="$(cd "$(dirname "$0")/../../../" && pwd)"
RE2_SRC="$REPO_ROOT/src/vendor/re2"
OUT="$RE2_SRC/obj/libre2_fat.a"
BUILD_DIR="$RE2_SRC/obj/_build"
HOST_OS="$(uname -s)"
SDKROOT_MACOS="${SDKROOT:-}"
if [ "$HOST_OS" = "Darwin" ] && [ -z "$SDKROOT_MACOS" ]; then
    SDKROOT_MACOS="$(xcrun --sdk macosx --show-sdk-path)"
fi

ABSEIL_DIR="$REPO_ROOT/third_party/vendor/abseil"

echo "==> Building self-contained libre2_fat.a"
echo "    re2 source  : $RE2_SRC"
echo "    abseil source: pinned GitHub submodule"
echo "    output      : $OUT"
echo ""

if [ ! -f "$ABSEIL_DIR/CMakeLists.txt" ]; then
    echo "ERROR: initialize the pinned third_party/vendor/abseil GitHub submodule first." >&2
    exit 1
fi
echo "[1/4] using pinned abseil-cpp submodule"

# ── 2. Build abseil (static) ─────────────────────────────────────────────────
ABSEIL_BUILD="$BUILD_DIR/abseil"

# Detect C++ compiler
CXX_COMPILER="${CXX:-}"
if [[ -z "$CXX_COMPILER" ]]; then
    for _c in clang++ g++ c++; do
        if command -v "$_c" >/dev/null 2>&1; then
            CXX_COMPILER="$(command -v "$_c")"
            break
        fi
    done
fi
[[ -z "$CXX_COMPILER" ]] && { echo "ERROR: no C++ compiler found"; exit 1; }

# Detect make program (prefer make over ninja to avoid dependency)
MAKE_PROG="$(command -v make 2>/dev/null || true)"
[[ -z "$MAKE_PROG" ]] && { echo "ERROR: make not found"; exit 1; }

BASE_CMAKE_COMMON_ARGS=(
    -DCMAKE_BUILD_TYPE=Release
    -DBUILD_SHARED_LIBS=OFF
    -DCMAKE_CXX_STANDARD=17
    -DCMAKE_POSITION_INDEPENDENT_CODE=ON
    -DCMAKE_CXX_FLAGS="-O2"
    -DCMAKE_CXX_COMPILER="$CXX_COMPILER"
    -DCMAKE_MAKE_PROGRAM="$MAKE_PROG"
    -G"Unix Makefiles"
)

JOBS="$(nproc 2>/dev/null || sysctl -n hw.ncpu 2>/dev/null || echo 4)"

if [ ! -d "$ABSEIL_BUILD/install/lib/cmake/absl" ]; then
    echo "[2/4] Building abseil as static libraries ..."
    rm -rf "$ABSEIL_BUILD"
    mkdir -p "$ABSEIL_BUILD"
    cmake -S "$ABSEIL_DIR" -B "$ABSEIL_BUILD" \
        "${BASE_CMAKE_COMMON_ARGS[@]}" \
        -DABSL_PROPAGATE_CXX_STD=ON \
        -DABSL_BUILD_TESTING=OFF \
        -DABSL_BUILD_TEST_HELPERS=OFF \
        -DABSL_BUILD_MONOLITHIC_SHARED_LIBS=OFF \
        -DCMAKE_INSTALL_PREFIX="$ABSEIL_BUILD/install"
    cmake --build "$ABSEIL_BUILD" --config Release -j"$JOBS"
    cmake --install "$ABSEIL_BUILD"
else
    echo "[2/4] abseil already built, skipping."
fi

# ── 3. Build re2 (static) ────────────────────────────────────────────────────
RE2_BUILD="$BUILD_DIR/re2"
if [ ! -f "$RE2_BUILD/libre2.a" ]; then
    echo "[3/4] Building re2 linked against static abseil ..."
    rm -rf "$RE2_BUILD"
    mkdir -p "$RE2_BUILD"
    # Use CMAKE_PREFIX_PATH + disable system search so re2 uses OUR vendored
    # abseil headers/libs, not /usr/local/include/absl (system version)
    cmake -S "$RE2_SRC" -B "$RE2_BUILD" \
        "${BASE_CMAKE_COMMON_ARGS[@]}" \
        -DCMAKE_PREFIX_PATH="$ABSEIL_BUILD/install" \
        -DCMAKE_FIND_USE_SYSTEM_ENVIRONMENT_PATH=FALSE \
        -DCMAKE_FIND_USE_CMAKE_SYSTEM_PATH=FALSE \
        -DRE2_BUILD_TESTING=OFF \
        -Dabsl_DIR="$ABSEIL_BUILD/install/lib/cmake/absl" \
        -DCMAKE_INSTALL_PREFIX="$RE2_BUILD/install"
    cmake --build "$RE2_BUILD" --config Release -j"$JOBS"
else
    echo "[3/4] re2 already built, skipping."
fi

# ── 4. Merge into fat archive ────────────────────────────────────────────────
echo "[4/4] Merging into fat archive: $OUT"

merge_archives() {
    local output="$1"
    shift
    if [ "$HOST_OS" = "Darwin" ]; then
        libtool -static -o "$output" "$@"
    else
        {
            echo "CREATE $output"
            for f in "$@"; do
                echo "ADDLIB $f"
            done
            echo "SAVE"
            echo "END"
        } | ar -M
    fi
}

build_single_arch_fat() {
    local arch="$1"
    local arch_build_root="$BUILD_DIR/$arch"
    local arch_abseil_build="$arch_build_root/abseil"
    local arch_re2_build="$arch_build_root/re2"
    local arch_out="$BUILD_DIR/libre2_fat.$arch.a"
    local cmake_arch_args=("${BASE_CMAKE_COMMON_ARGS[@]}")
    if [ "$HOST_OS" = "Darwin" ]; then
        cmake_arch_args+=(
            -DCMAKE_OSX_ARCHITECTURES="$arch"
            -DCMAKE_OSX_SYSROOT="$SDKROOT_MACOS"
        )
    fi
    rm -rf "$arch_abseil_build" "$arch_re2_build" "$arch_out"
    mkdir -p "$arch_abseil_build" "$arch_re2_build"
    cmake -S "$ABSEIL_DIR" -B "$arch_abseil_build" \
        "${cmake_arch_args[@]}" \
        -DABSL_PROPAGATE_CXX_STD=ON \
        -DABSL_BUILD_TESTING=OFF \
        -DABSL_BUILD_TEST_HELPERS=OFF \
        -DABSL_BUILD_MONOLITHIC_SHARED_LIBS=OFF \
        -DCMAKE_INSTALL_PREFIX="$arch_abseil_build/install"
    cmake --build "$arch_abseil_build" --config Release -j"$JOBS"
    cmake --install "$arch_abseil_build"
    cmake -S "$RE2_SRC" -B "$arch_re2_build" \
        "${cmake_arch_args[@]}" \
        -DCMAKE_PREFIX_PATH="$arch_abseil_build/install" \
        -DCMAKE_FIND_USE_SYSTEM_ENVIRONMENT_PATH=FALSE \
        -DCMAKE_FIND_USE_CMAKE_SYSTEM_PATH=FALSE \
        -DRE2_BUILD_TESTING=OFF \
        -Dabsl_DIR="$arch_abseil_build/install/lib/cmake/absl" \
        -DCMAKE_INSTALL_PREFIX="$arch_re2_build/install"
    cmake --build "$arch_re2_build" --config Release -j"$JOBS"
    local abseil_install_libs
    abseil_install_libs=$(find "$arch_abseil_build/install/lib" -name "libabsl_*.a" | sort)
    local re2_lib="$arch_re2_build/libre2.a"
    if [ ! -f "$re2_lib" ]; then
        echo "ERROR: $re2_lib not found after build"
        exit 1
    fi
    merge_archives "$arch_out" "$re2_lib" $abseil_install_libs
}

if [ "$HOST_OS" = "Darwin" ]; then
    build_single_arch_fat arm64
    build_single_arch_fat x86_64
    lipo -create \
        "$BUILD_DIR/libre2_fat.arm64.a" \
        "$BUILD_DIR/libre2_fat.x86_64.a" \
        -output "$OUT"
else
    # Use installed abseil libs (clean, no duplicates) + re2 build lib
    ABSEIL_INSTALL_LIBS=$(find "$ABSEIL_BUILD/install/lib" -name "libabsl_*.a" | sort)
    RE2_LIB="$RE2_BUILD/libre2.a"
    if [ ! -f "$RE2_LIB" ]; then
        echo "ERROR: $RE2_LIB not found after build"
        exit 1
    fi
    merge_archives "$OUT" "$RE2_LIB" $ABSEIL_INSTALL_LIBS
fi

echo ""
echo "Done!  Undefined abseil symbols remaining:"
nm "$OUT" 2>/dev/null | grep " U .*absl" | wc -l

echo ""
echo "Archive size: $(du -sh "$OUT" | cut -f1)"
echo ""
echo "✓  Commit $OUT to the repository."
echo "   Update build.zig to use 'libre2_fat.a' instead of 'libre2.a'."
