#!/usr/bin/env bash
set -euo pipefail
workflow_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
workflow_root_dir="$(cd "$workflow_script_dir" && while [[ "$PWD" != "/" && ! -f "$PWD/lib/artifacts/workflow_root.sh" ]]; do cd ..; done; pwd)"
source "$workflow_root_dir/lib/artifacts/workflow_root.sh"

repo_root="$(cd "$workflow_script_dir" && while [[ "$PWD" != "/" && ! -f "$PWD/AGENTS.md" ]]; do cd ..; done; pwd)"
vj_binary="${1:-$VJ_ARTIFACT_ROOT/bin/vj}"
source_file="${2:-$repo_root/tests/workflow/workflowImportedObjectAliasReduceResultProjectionActivityArguments.vj}"
native_dir="$(mktemp -d "${TMPDIR:-/tmp}/vj-workflow-imported-object-alias-reduce.XXXXXX")"
trap 'rm -rf "$native_dir"' EXIT
native_object="$native_dir/workflow.o"
native_binary="$native_dir/workflow-native-imported-object-alias-reduce"

"$vj_binary" build --workflow release --emit obj "$source_file" -o "$native_object"

link_args=(
    "$native_object" "$VJ_ARTIFACT_ROOT/lib/libvj_native_link.a"
    "$VJ_ARTIFACT_ROOT/lib/libvj_core.a" "$VJ_ARTIFACT_ROOT/lib/libnet_backend.a"
    "$VJ_ARTIFACT_ROOT/lib/libvj_libuv.a"
    "$VJ_ARTIFACT_ROOT/deps/libsodium/lib/libsodium.a"
    -lz -lsqlite3 -lpthread -ldl -lm
)
if [[ "$(uname -s)" == "Darwin" ]]; then
    link_args+=( -framework CoreFoundation -framework Security )
fi

zig c++ -std=c++20 -I"$repo_root/include" \
    "$repo_root/tests/workflow/test_workflow_native_imported_object_alias_reduce_projection_activity_arguments.cpp" \
    "${link_args[@]}" -o "$native_binary"
"$native_binary"
echo "workflow imported object/alias reduce projection Activity arguments native host: PASS"
