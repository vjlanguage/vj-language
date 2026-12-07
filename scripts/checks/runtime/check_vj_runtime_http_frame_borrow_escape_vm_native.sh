#!/usr/bin/env bash
set -euo pipefail

check_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "$check_script_dir/../../lib/artifacts/require_root.sh"

repo_root="$(cd "$check_script_dir/../../.." && pwd)"
check_root="$(mktemp -d "${TMPDIR:-/tmp}/vj-http-frame-borrow-escape.XXXXXX")"
pack_root="$(mktemp -d "${TMPDIR:-/tmp}/vj-http-frame-borrow-pack.XXXXXX")"
run_root="$(mktemp -d "${TMPDIR:-/tmp}/vj-http-frame-borrow-run.XXXXXX")"
stdlib_path="$repo_root/engine/vj/cpp/std"

fixtures=(
    "$repo_root/tests/express/nativeFrameGlobalEscapeInvalid.vj"
    "$repo_root/tests/express/nativeFrameClosureEscapeInvalid.vj"
    "$repo_root/tests/express/nativeFrameUnknownCallInvalid.vj"
    "$repo_root/tests/express/nativeFrameAwaitEscapeInvalid.vj"
)

for fixture in "${fixtures[@]}"; do
    name="$(basename "$fixture")"
    native_log="$check_root/$name.native.log"
    native_stderr="$check_root/$name.native.stderr"
    vm_log="$check_root/$name.vm.log"
    vm_stderr="$check_root/$name.vm.stderr"

    if VJ_STDLIB_PATH="$stdlib_path" \
        VJ_STDLIB_SEMANTIC_PACK="$pack_root/missing.vjsi" \
        VJ_STDLIB_MODULE_PACK_DIR="$pack_root/missing-pack" \
        VJ_RUN_CACHE_DIR="$run_root" \
        "$VJ_ARTIFACT_ROOT/bin/vj" build "$fixture" --emit exe --opt 2 \
        -o "$check_root/$name.native" >"$native_log" 2>"$native_stderr"; then
        echo "ERROR: native compiler accepted $name"
        exit 1
    fi
    rg -q "Borrowed pointer parameter cannot escape" "$native_log" "$native_stderr"

    if VJ_STDLIB_PATH="$stdlib_path" \
        VJ_STDLIB_SEMANTIC_PACK="$pack_root/missing.vjsi" \
        VJ_STDLIB_MODULE_PACK_DIR="$pack_root/missing-pack" \
        VJ_RUN_CACHE_DIR="$run_root" \
        "$VJ_ARTIFACT_ROOT/bin/vj" run "$fixture" >"$vm_log" 2>"$vm_stderr"; then
        echo "ERROR: VM compiler accepted $name"
        exit 1
    fi
    rg -q "Borrowed pointer parameter cannot escape" "$vm_log" "$vm_stderr"
done

echo "VJ HTTP frame/sink borrow escape: VM/native negatives PASS"
