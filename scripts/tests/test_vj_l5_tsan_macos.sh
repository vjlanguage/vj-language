#!/usr/bin/env bash
# Evidence ID: test-fuzz-l5-tsan-macos
# Run the focused L5 fuzz target with a dyld-compatible macOS TSAN runtime.
set -euo pipefail

repo_root="$(cd "$(dirname "$0")/../../" && pwd)"

runtime="${VJ_L5_TSAN_RUNTIME:-/opt/homebrew/opt/llvm@22/lib/clang/22/lib/darwin/libclang_rt.tsan_osx_dynamic.dylib}"
if [[ ! -f "$runtime" ]]; then
    echo "ERROR: set VJ_L5_TSAN_RUNTIME to an LLVM 21/22 macOS TSAN runtime" >&2
    exit 1
fi

"$repo_root/scripts/maintenance/vj_build.sh" \
    -Dllvm=false \
    -Dtsan=true \
    -Dl5_sanitizer_minimal=true \
    "-Dtsan_runtime_path=$runtime" \
    test-fuzz-l5
