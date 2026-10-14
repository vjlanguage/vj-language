#!/usr/bin/env bash
artifact_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "$artifact_script_dir/../lib/artifacts/require_root.sh"
set -euo pipefail

repo_root="$(cd "$(dirname "$0")/../../" && pwd)"
cd "$repo_root"

if [[ "$(uname -s)" != "Darwin" ]]; then
    echo "L5 libFuzzer target currently requires the Darwin LLVM toolchain" >&2
    exit 2
fi

llvm_cxx="${VJ_LLVM_CXX:-/opt/homebrew/opt/llvm/bin/clang++}"
if [[ ! -x "$llvm_cxx" ]]; then
    llvm_cxx="$(command -v clang++)"
fi

if [[ -z "$llvm_cxx" || ! -x "$llvm_cxx" ]]; then
    echo "L5 libFuzzer requires clang++" >&2
    exit 2
fi

run_count="${VJ_L5_LIBFUZZER_RUNS:-10000}"
rss_limit_mb="${VJ_L5_LIBFUZZER_RSS_LIMIT_MB:-1024}"
binary_path="${TMPDIR:-/tmp}/vj-l5-libfuzzer.$$"
corpus_path="${TMPDIR:-/tmp}/vj-l5-libusfuzzer-corpus.$$"
mkdir -p "$corpus_path"
cp tests/fuzz/corpus/l5/* "$corpus_path/"
trap 'rm -f "$binary_path"; rm -rf "$corpus_path"' EXIT

"$llvm_cxx" -std=c++20 -O1 -g -mmacosx-version-min=26.5 \
    -fsanitize=fuzzer,address,undefined \
    -Iinclude -L"$VJ_ARTIFACT_ROOT/lib" \
    -Wl,-ld_classic -Wl,-rpath,"$VJ_ARTIFACT_ROOT/lib" \
    tests/fuzz/fuzz_l5_libfuzzer.cpp -lvj_core -o "$binary_path"

"$binary_path" "$corpus_path" -runs="$run_count" -max_len=2048 \
    -rss_limit_mb="$rss_limit_mb" -timeout=5
