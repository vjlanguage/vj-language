#!/usr/bin/env bash
set -euo pipefail
workflow_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
workflow_root_dir="$(cd "$workflow_script_dir" && while [[ "$PWD" != "/" && ! -f "$PWD/lib/artifacts/workflow_root.sh" ]]; do cd ..; done; pwd)"
source "$workflow_root_dir/lib/artifacts/workflow_root.sh"
repo_root="$(cd "$workflow_script_dir" && while [[ "$PWD" != "/" && ! -f "$PWD/AGENTS.md" ]]; do cd ..; done; pwd)"
artifact_prefix="${1:-${VJ_ARTIFACT_PREFIX:-}}"
if [[ -z "$artifact_prefix" ]]; then
    echo "error: pass the isolated artifact prefix as argv[1] or VJ_ARTIFACT_PREFIX" >&2
    exit 2
fi
vj_binary="${2:-$artifact_prefix/bin/vj}"
source_file="${3:-$repo_root/tests/workflow/workflowJoinAnyNative.vj}"
temp_dir="$(mktemp -d "${TMPDIR:-/tmp}/vj-workflow-join-any.XXXXXX")"
trap 'rm -rf "$temp_dir"' EXIT
native_object="$temp_dir/workflow.o"
native_binary="$temp_dir/workflow-join-any-native"
echo "[1/3] native object emission"
"$vj_binary" build --workflow release --emit obj "$source_file" -o "$native_object"
link_args=(
    "$native_object" "$artifact_prefix/lib/libvj_native_link.a"
    "$artifact_prefix/lib/libvj_core.a" "$artifact_prefix/lib/libnet_backend.a"
    "$artifact_prefix/lib/libvj_libuv.a" "$VJ_ARTIFACT_ROOT/deps/libsodium/lib/libsodium.a"
    -lz -lsqlite3 -lpthread -ldl -lm
)
if [[ "$(uname -s)" == "Darwin" ]]; then link_args+=( -framework CoreFoundation -framework Security ); fi
echo "[2/3] native host link"
zig c++ -std=c++20 -I"$repo_root/include" \
    "$repo_root/tests/workflow/test_workflow_native_join_any.cpp" \
    "${link_args[@]}" -o "$native_binary"
echo "[3/3] native host execution"
"$native_binary"
echo "workflow join any native gate: PASS"
