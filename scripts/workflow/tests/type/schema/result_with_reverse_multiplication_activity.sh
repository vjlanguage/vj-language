#!/usr/bin/env bash
set -euo pipefail
workflow_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
workflow_root_dir="$(cd "$workflow_script_dir" && while [[ "$PWD" != "/" && ! -f "$PWD/lib/artifacts/workflow_root.sh" ]]; do cd ..; done; pwd)"
source "$workflow_root_dir/lib/artifacts/workflow_root.sh"
repo_root="$(cd "$workflow_script_dir" && while [[ "$PWD" != "/" && ! -f "$PWD/AGENTS.md" ]]; do cd ..; done; pwd)"
vj_binary="${1:-$VJ_ARTIFACT_ROOT/bin/vj}"
source_file="${2:-$repo_root/tests/workflow/workflowSchemaResultWithReverseMultiplicationActivityExternal.vj}"
temp_dir="$(mktemp -d "${TMPDIR:-/tmp}/vj-workflow-schema-result-with-reverse-multiplication.XXXXXX")"
trap 'rm -rf "$temp_dir"' EXIT
native_object="$temp_dir/workflow.o"; native_binary="$temp_dir/workflow-native-schema-result-with-reverse-multiplication"
echo "[1/3] native object emission"; "$vj_binary" build --workflow release --emit obj "$source_file" -o "$native_object"
link_args=("$native_object" "$VJ_ARTIFACT_ROOT/lib/libvj_native_link.a" "$VJ_ARTIFACT_ROOT/lib/libvj_core.a" "$VJ_ARTIFACT_ROOT/lib/libnet_backend.a" "$VJ_ARTIFACT_ROOT/lib/libvj_libuv.a" "$VJ_ARTIFACT_ROOT/deps/libsodium/lib/libsodium.a" -lz -lsqlite3 -lpthread -ldl -lm)
if [[ "$(uname -s)" == "Darwin" ]]; then link_args+=( -framework CoreFoundation -framework Security ); fi
echo "[2/3] native host link"; zig c++ -std=c++20 -I"$repo_root/include" "$repo_root/tests/workflow/test_workflow_native_schema_result_with_reverse_multiplication_activity.cpp" "${link_args[@]}" -o "$native_binary"
echo "[3/3] native host execution"; "$native_binary"
echo "workflow schema-result reverse multiplication with Activity native gate: PASS"
