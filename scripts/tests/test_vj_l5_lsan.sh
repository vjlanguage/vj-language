#!/usr/bin/env bash
artifact_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "$artifact_script_dir/../lib/artifacts/require_root.sh"
set -euo pipefail

repo_root="$(cd "$(dirname "$0")/../../" && pwd)"
cd "$repo_root"

llvm_cxx="${VJ_LLVM_CXX:-/opt/homebrew/opt/llvm/bin/clang++}"
if [[ ! -x "$llvm_cxx" ]]; then
    llvm_cxx="$(command -v clang++)"
fi
if [[ -z "$llvm_cxx" || ! -x "$llvm_cxx" ]]; then
    echo "L5 standalone LSan smoke requires clang++" >&2
    exit 2
fi

binary_path="${TMPDIR:-/tmp}/vj-l5-lsan-smoke.$$"
trap 'rm -f "$binary_path"' EXIT

"$llvm_cxx" -std=c++20 -O1 -g -mmacosx-version-min=26.5 \
    -fsanitize=address,undefined \
    -Iinclude -L"$VJ_ARTIFACT_ROOT/lib" \
    -Wl,-ld_classic -Wl,-rpath,"$VJ_ARTIFACT_ROOT/lib" \
    tests/fuzz/l5_lsan_smoke.cpp -lvj_core -o "$binary_path"

ASAN_OPTIONS="${ASAN_OPTIONS:-detect_leaks=1:leak_check_at_exit=1}" \
    "$binary_path"
