#!/usr/bin/env bash
set -euo pipefail
workflow_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
workflow_root_dir="$(cd "$workflow_script_dir" && while [[ "$PWD" != "/" && ! -f "$PWD/lib/artifacts/workflow_root.sh" ]]; do cd ..; done; pwd)"
source "$workflow_root_dir/lib/artifacts/workflow_root.sh"

repo_root="$(cd "$workflow_script_dir" && while [[ "$PWD" != "/" && ! -f "$PWD/AGENTS.md" ]]; do cd ..; done; pwd)"
vj_binary="${1:-$VJ_ARTIFACT_ROOT/bin/vj}"
source_file="${2:-$repo_root/tests/workflow/workflowRetrySource.vj}"
binary_dir="$(cd "$(dirname "$vj_binary")" && pwd)"
native_link_archive="$VJ_ARTIFACT_ROOT/lib/libvj_native_link.a"
target_native_lib_dir="$binary_dir/../lib"
if [[ -f "$target_native_lib_dir/libvj_native_link.a" ]]; then
    native_link_archive="$target_native_lib_dir/libvj_native_link.a"
fi
temp_dir="$(mktemp -d "${TMPDIR:-/tmp}/vj-workflow-retry-source.XXXXXX")"
trap 'rm -rf "$temp_dir"' EXIT

native_object="$temp_dir/workflow.o"
native_binary="$temp_dir/workflow-retry-host"
"$vj_binary" build --workflow release --emit obj "$source_file" -o "$native_object" >/dev/null

core_library="$VJ_ARTIFACT_ROOT/lib/libvj_core.a"
application_runtime_library="$VJ_ARTIFACT_ROOT/lib/libvj_application_runtime.a"
link_rpath_args=()
if [[ ! -f "$core_library" && -f "$VJ_ARTIFACT_ROOT/lib/libvj_core.dylib" ]]; then
    core_library="$VJ_ARTIFACT_ROOT/lib/libvj_core.dylib"
    application_runtime_library="$VJ_ARTIFACT_ROOT/lib/libvj_application_runtime.dylib"
    link_rpath_args+=( "-Wl,-rpath,$VJ_ARTIFACT_ROOT/lib" )
fi
if [[ ! -f "$core_library" || ! -f "$application_runtime_library" ]]; then
    echo "missing VJ core/application runtime libraries under $VJ_ARTIFACT_ROOT/lib" >&2
    exit 1
fi

link_args=(
    "$native_object"
    "$repo_root/src/workflow/persistence/workflow_state_store.cpp"
    "$native_link_archive"
    "$VJ_ARTIFACT_ROOT/lib/libvj_workflow.a"
    "$core_library"
    "$application_runtime_library"
    "$VJ_ARTIFACT_ROOT/lib/libnet_backend.a"
    "$VJ_ARTIFACT_ROOT/lib/libvj_libuv.a"
    "$VJ_ARTIFACT_ROOT/deps/libsodium/lib/libsodium.a"
    -lz -lsqlite3 -lpthread -ldl -lm
)
if [[ "$(uname -s)" == "Darwin" ]]; then
    link_args+=( -framework CoreFoundation -framework Security )
fi

zig c++ -std=c++20 -I"$repo_root/include" \
    "$repo_root/tests/workflow/test_workflow_native_retry_source_host.cpp" \
    "${link_args[@]}" "${link_rpath_args[@]}" -o "$native_binary"
"$native_binary"
echo "workflow source retry native host: PASS"
