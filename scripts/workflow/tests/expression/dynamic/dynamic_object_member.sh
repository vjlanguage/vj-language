#!/usr/bin/env bash
set -euo pipefail
workflow_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
workflow_root_dir="$(cd "$workflow_script_dir" && while [[ "$PWD" != "/" && ! -f "$PWD/lib/artifacts/workflow_root.sh" ]]; do cd ..; done; pwd)"
source "$workflow_root_dir/lib/artifacts/workflow_root.sh"

repo_root="$(cd "$workflow_script_dir" && while [[ "$PWD" != "/" && ! -f "$PWD/AGENTS.md" ]]; do cd ..; done; pwd)"
vj_binary="${1:-$VJ_ARTIFACT_ROOT/bin/vj}"
source_file="${2:-$repo_root/tests/workflow/workflowDynamicObjectMember.vj}"
binary_root="$(cd "$(dirname "$vj_binary")/.." && pwd)"
lib_root="$binary_root/lib"
temp_dir="$(mktemp -d "${TMPDIR:-/tmp}/vj-workflow-dynamic-object.XXXXXX")"
trap 'rm -rf "$temp_dir"' EXIT

native_object="$temp_dir/workflow.o"
native_binary="$temp_dir/workflow-native-dynamic-object"
"$vj_binary" build --workflow release --emit obj "$source_file" -o "$native_object"

link_args=(
    "$native_object"
    "$lib_root/libvj_native_link.a"
    "$lib_root/libnet_backend.a"
    "$lib_root/libvj_libuv.a"
    "$VJ_ARTIFACT_ROOT/deps/libsodium/lib/libsodium.a"
    -lz -lsqlite3 -lpthread -ldl -lm
)
if [[ "$(uname -s)" == "Darwin" ]]; then
    link_args+=( "$lib_root/libvj_core.dylib" -Wl,-rpath,"$lib_root"
        -framework CoreFoundation -framework Security )
else
    link_args+=( "$lib_root/libvj_core.a" )
fi

zig c++ -std=c++20 -I"$repo_root/include" \
    "$repo_root/tests/workflow/test_workflow_native_dynamic_object_member.cpp" \
    "${link_args[@]}" -o "$native_binary"
"$native_binary"
echo "workflow dynamic object member native host: PASS"
