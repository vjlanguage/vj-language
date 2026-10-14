#!/usr/bin/env bash
set -euo pipefail
workflow_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
workflow_root_dir="$(cd "$workflow_script_dir" && while [[ "$PWD" != "/" && ! -f "$PWD/lib/artifacts/workflow_root.sh" ]]; do cd ..; done; pwd)"
source "$workflow_root_dir/lib/artifacts/workflow_root.sh"

repo_root="$(cd "$workflow_script_dir" && while [[ "$PWD" != "/" && ! -f "$PWD/AGENTS.md" ]]; do cd ..; done; pwd)"
vj_binary="${1:-$VJ_ARTIFACT_ROOT/bin/vj}"
source_file="${2:-$repo_root/tests/workflow/workflowRetryMutationSource.vj}"
binary_dir="$(cd "$(dirname "$vj_binary")" && pwd)"
native_link_archive="$VJ_ARTIFACT_ROOT/lib/libvj_native_link.a"
target_native_lib_dir="$binary_dir/../lib"
if [[ -f "$target_native_lib_dir/libvj_native_link.a" ]]; then
    native_link_archive="$target_native_lib_dir/libvj_native_link.a"
fi
temp_dir="$(mktemp -d "${TMPDIR:-/tmp}/vj-workflow-retry-mutation.XXXXXX")"
trap 'rm -rf "$temp_dir"' EXIT

native_object="$temp_dir/workflow.o"
native_binary="$temp_dir/workflow-retry-mutation-host"
"$vj_binary" build --workflow release --emit obj "$source_file" -o "$native_object" >/dev/null

zig c++ -std=c++20 -I"$repo_root/include" \
    "$repo_root/tests/workflow/test_workflow_native_retry_mutation_source_host.cpp" \
    "$native_object" "$native_link_archive" "$VJ_ARTIFACT_ROOT/lib/libvj_core.a" \
    "$VJ_ARTIFACT_ROOT/lib/libnet_backend.a" "$VJ_ARTIFACT_ROOT/lib/libvj_libuv.a" \
    "$VJ_ARTIFACT_ROOT/deps/libsodium/lib/libsodium.a" \
    -lz -lsqlite3 -lpthread -ldl -lm \
    $( [[ "$(uname -s)" == "Darwin" ]] && printf '%s ' -framework CoreFoundation -framework Security ) \
    -o "$native_binary"
"$native_binary"
echo "workflow retry mutation native host: PASS"
