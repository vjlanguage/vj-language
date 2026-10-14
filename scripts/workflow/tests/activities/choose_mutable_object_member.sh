#!/usr/bin/env bash
set -euo pipefail
workflow_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
workflow_root_dir="$(cd "$workflow_script_dir" && while [[ "$PWD" != "/" && ! -f "$PWD/lib/artifacts/workflow_root.sh" ]]; do cd ..; done; pwd)"
source "$workflow_root_dir/lib/artifacts/workflow_root.sh"
repo_root="$(cd "$workflow_script_dir" && while [[ "$PWD" != "/" && ! -f "$PWD/AGENTS.md" ]]; do cd ..; done; pwd)"
vj_binary="${1:-$VJ_ARTIFACT_ROOT/bin/vj}"
source_file="${2:-$repo_root/tests/workflow/workflowChooseMutableObjectMember.vj}"
vj_bin_dir="$(cd "$(dirname "$vj_binary")" && pwd)"
target_root="$(dirname "$vj_bin_dir")"
lib_root="${VJ_WORKFLOW_LIB_ROOT:-$VJ_ARTIFACT_ROOT/lib}"
core_library="$lib_root/libvj_core.a"
if [[ ! -f "$core_library" && -f "$lib_root/libvj_core.dylib" ]]; then
    core_library="$lib_root/libvj_core.dylib"
fi
temp_dir="$(mktemp -d "${TMPDIR:-/tmp}/vj-workflow-choose-mutable-object-member.XXXXXX")"
trap 'rm -rf "$temp_dir"' EXIT
native_object="$temp_dir/workflow.o"
native_binary="$temp_dir/workflow-native-choose-mutable-object-member"
echo "[1/3] native object emission"
"$vj_binary" build --workflow release --emit obj "$source_file" -o "$native_object"
link_args=("$native_object" "$lib_root/libvj_native_link.a" "$core_library" "$lib_root/libnet_backend.a" "$lib_root/libvj_libuv.a" "$VJ_ARTIFACT_ROOT/deps/libsodium/lib/libsodium.a" -lz -lsqlite3 -lpthread -ldl -lm)
if [[ "$(uname -s)" == "Darwin" ]]; then link_args+=( -framework CoreFoundation -framework Security ); fi
if [[ "$core_library" == *.dylib ]]; then link_args+=( "-Wl,-rpath,$lib_root" ); fi
echo "[2/3] native host link"
zig c++ -std=c++20 -I"$repo_root/include" "$repo_root/tests/workflow/test_workflow_native_choose_mutable_object_member.cpp" "${link_args[@]}" -o "$native_binary"
echo "[3/3] native host execution"
if [[ "$core_library" == *.dylib ]]; then
    DYLD_LIBRARY_PATH="$lib_root${DYLD_LIBRARY_PATH:+:$DYLD_LIBRARY_PATH}" "$native_binary"
else
    "$native_binary"
fi
echo "workflow choose mutable object member native gate: PASS"
