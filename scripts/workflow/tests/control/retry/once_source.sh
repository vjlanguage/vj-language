#!/usr/bin/env bash
set -euo pipefail
workflow_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
workflow_root_dir="$(cd "$workflow_script_dir" && while [[ "$PWD" != "/" && ! -f "$PWD/lib/artifacts/workflow_root.sh" ]]; do cd ..; done; pwd)"
source "$workflow_root_dir/lib/artifacts/workflow_root.sh"

repo_root="$(cd "$workflow_script_dir" && while [[ "$PWD" != "/" && ! -f "$PWD/AGENTS.md" ]]; do cd ..; done; pwd)"
vj_binary="${1:-$VJ_ARTIFACT_ROOT/bin/vj}"
source_file="${2:-$repo_root/tests/workflow/workflowRetryOnce.vj}"
binary_dir="$(cd "$(dirname "$vj_binary")" && pwd)"
native_link_archive="$VJ_ARTIFACT_ROOT/lib/libvj_native_link.a"
target_native_lib_dir="$binary_dir/../lib"
if [[ -f "$target_native_lib_dir/libvj_native_link.a" ]]; then
    target_symbols="$(nm -gU "$target_native_lib_dir/libvj_native_link.a")"
    if [[ "$target_symbols" != *"_vj_workflow_choice_snapshot_deserialize"* ||
          "$target_symbols" != *"_vj_workflow_race_snapshot_deserialize"* ]]; then
        echo "target native link archive is missing current Workflow snapshot symbols; rebuild install-vj-workflow-verify for $vj_binary" >&2
        exit 2
    fi
    native_link_archive="$target_native_lib_dir/libvj_native_link.a"
fi
temp_dir="$(mktemp -d "${TMPDIR:-/tmp}/vj-workflow-retry-once-source.XXXXXX")"
trap 'rm -rf "$temp_dir"' EXIT

native_object="$temp_dir/workflow.o"
native_binary="$temp_dir/workflow-retry-once-host"
"$vj_binary" build --workflow release --emit obj "$source_file" -o "$native_object" >/dev/null
link_args=(
    "$native_object"
    "$native_link_archive"
    "$repo_root/src/workflow/persistence/workflow_state_store.cpp"
    "$VJ_ARTIFACT_ROOT/lib/libvj_core.a"
    "$VJ_ARTIFACT_ROOT/lib/libnet_backend.a"
    "$VJ_ARTIFACT_ROOT/lib/libvj_libuv.a"
    "$VJ_ARTIFACT_ROOT/deps/libsodium/lib/libsodium.a"
    -lz -lsqlite3 -lpthread -ldl -lm
)
if [[ "$(uname -s)" == "Darwin" ]]; then
    link_args+=( -framework CoreFoundation -framework Security )
fi
zig c++ -std=c++20 -I"$repo_root/include" \
    "$repo_root/tests/workflow/test_workflow_native_retry_once_source_host.cpp" \
    "${link_args[@]}" -o "$native_binary"
"$native_binary"
echo "workflow source retry/once native host: PASS"
