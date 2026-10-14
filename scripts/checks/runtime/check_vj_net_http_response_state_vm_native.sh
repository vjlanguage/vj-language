#!/usr/bin/env bash
set -euo pipefail

check_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "$check_script_dir/../../lib/artifacts/require_root.sh"

repo_root="$(cd "$check_script_dir/../../.." && pwd)"
check_root="$(mktemp -d "${TMPDIR:-/tmp}/vj-net-http-response-state.XXXXXX")"
run_root="$check_root/run"
mkdir -p "$run_root"

cleanup() {
    trap - INT TERM EXIT
    rm -rf "$check_root"
}
trap cleanup INT TERM EXIT

binary="$VJ_ARTIFACT_ROOT/bin/vj"
positive="$repo_root/tests/misc/testNetHttpResponseState.vj"
negative="$repo_root/tests/bugs/testNetHttpResponseStateStringAssignmentInvalid.vj"
positive_env=("VJ_STDLIB_PATH=$repo_root/stdlib")

VJ_RUN_CACHE_DIR="$run_root/positive-vm" env -u VJ_STDLIB_SEMANTIC_PACK \
    -u VJ_STDLIB_MODULE_PACK_DIR "${positive_env[@]}" "$binary" run "$positive" \
    >"$check_root/positive-vm.log" 2>"$check_root/positive-vm.stderr"

positive_native="$check_root/positive.native"
VJ_RUN_CACHE_DIR="$run_root/positive-native-build" env -u VJ_STDLIB_SEMANTIC_PACK \
    -u VJ_STDLIB_MODULE_PACK_DIR "${positive_env[@]}" "$binary" build "$positive" \
    --emit exe --opt 2 -o "$positive_native" >"$check_root/positive-native-build.log" \
    2>"$check_root/positive-native-build.stderr"
VJ_ARTIFACT_ROOT="$VJ_ARTIFACT_ROOT" env -u VJ_STDLIB_SEMANTIC_PACK \
    -u VJ_STDLIB_MODULE_PACK_DIR "${positive_env[@]}" "$positive_native" \
    >"$check_root/positive-native.log" 2>"$check_root/positive-native.stderr"

if VJ_RUN_CACHE_DIR="$run_root/negative-vm" env -u VJ_STDLIB_SEMANTIC_PACK \
    -u VJ_STDLIB_MODULE_PACK_DIR "${positive_env[@]}" "$binary" run "$negative" \
    >"$check_root/negative-vm.log" 2>"$check_root/negative-vm.stderr"; then
    echo "ERROR: VM accepted HTTP response state as string" >&2
    exit 1
fi
rg -q "Initializer type does not match declared type" \
    "$check_root/negative-vm.log" "$check_root/negative-vm.stderr"

if VJ_RUN_CACHE_DIR="$run_root/negative-native-build" env -u VJ_STDLIB_SEMANTIC_PACK \
    -u VJ_STDLIB_MODULE_PACK_DIR "${positive_env[@]}" "$binary" build "$negative" \
    --emit exe --opt 2 -o "$check_root/negative.native" \
    >"$check_root/negative-native-build.log" 2>"$check_root/negative-native-build.stderr"; then
    echo "ERROR: native compiler accepted HTTP response state as string" >&2
    exit 1
fi
rg -q "Initializer type does not match declared type" \
    "$check_root/negative-native-build.log" "$check_root/negative-native-build.stderr"

echo "VJ std.net HttpResponseState: VM/native positive and typed-string negative PASS"
