#!/usr/bin/env bash
set -euo pipefail

if [[ $# -ne 1 ]]; then
    echo "usage: $0 <staged-macos-bundle>" >&2
    exit 2
fi

bundle="$1"
if [[ "$(uname -s)" != "Darwin" ]]; then
    echo "error: macOS backend diagnostics require a native macOS host" >&2
    exit 2
fi
if [[ ! -x "$bundle/bin/vj" || ! -x "$bundle/bin/vjc" ]]; then
    echo "error: expected staged VJ tools under $bundle/bin" >&2
    exit 2
fi

work_dir="$(mktemp -d "${TMPDIR:-/tmp}/vj-macos-backend-diagnostics.XXXXXX")"
trap 'rm -rf "$work_dir"' EXIT
printf 'fn main() { return 0; }\n' > "$work_dir/app.vj"

expect_failure() {
    local label="$1"
    local expected="$2"
    shift 2
    local output="$work_dir/$label.log"
    if PATH=/nonexistent VJ_CACHE="$work_dir/$label-cache" VJ_ZIG=/nonexistent/zig "$@" >"$output" 2>&1; then
        echo "error: $label unexpectedly succeeded" >&2
        exit 1
    fi
    if ! rg -Fq "$expected" "$output"; then
        echo "error: $label did not report expected diagnostic: $expected" >&2
        cat "$output" >&2
        exit 1
    fi
}

copy_probe_bundle() {
    local label="$1"
    cp -R "$bundle" "$work_dir/$label"
}

copy_probe_bundle missing
rm "$work_dir/missing/lib/libvj_llvm_backend.dylib"
expect_failure missing-vj "VJ native backend is missing: expected" \
    "$work_dir/missing/bin/vj" build "$work_dir/app.vj" -o "$work_dir/missing-app"
expect_failure missing-vjc "VJ native backend is missing: expected" \
    "$work_dir/missing/bin/vjc" --emit-asm "$work_dir/app.vj" -o "$work_dir/missing-app.s"

copy_probe_bundle missing-symbol
cat > "$work_dir/no_symbol.cpp" <<'EOF'
extern "C" int unrelated_backend_symbol() { return 0; }
EOF
clang++ -dynamiclib -Wl,-install_name,@rpath/libvj_llvm_backend.dylib "$work_dir/no_symbol.cpp" \
    -o "$work_dir/missing-symbol/lib/libvj_llvm_backend.dylib"
codesign -s - --force "$work_dir/missing-symbol/lib/libvj_llvm_backend.dylib" >/dev/null
expect_failure missing-symbol "VJ native backend is missing required API symbol: vj_llvm_backend_get_api" \
    "$work_dir/missing-symbol/bin/vj" build "$work_dir/app.vj" -o "$work_dir/missing-symbol-app"

copy_probe_bundle abi-mismatch
cat > "$work_dir/abi_mismatch.cpp" <<'EOF'
#include "vj/vj_llvm_backend_abi.hpp"
extern "C" const VjLlvmBackendApi* vj_llvm_backend_get_api(unsigned int) {
    static VjLlvmBackendApi api = {};
    api.abi_version = 2;
    return &api;
}
EOF
repo_root="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../../" && pwd)"
clang++ -dynamiclib -Wl,-install_name,@rpath/libvj_llvm_backend.dylib -I"$repo_root/include" \
    "$work_dir/abi_mismatch.cpp" -o "$work_dir/abi-mismatch/lib/libvj_llvm_backend.dylib"
codesign -s - --force "$work_dir/abi-mismatch/lib/libvj_llvm_backend.dylib" >/dev/null
expect_failure abi-mismatch "VJ native backend ABI mismatch: expected 1, got 2" \
    "$work_dir/abi-mismatch/bin/vj" build "$work_dir/app.vj" -o "$work_dir/abi-mismatch-app"

echo "PASS: macOS staged LLVM backend failure diagnostics"
