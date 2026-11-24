#!/usr/bin/env bash
set -euo pipefail
workflow_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
workflow_root_dir="$(cd "$workflow_script_dir" && while [[ "$PWD" != "/" && ! -f "$PWD/lib/artifacts/workflow_root.sh" ]]; do cd ..; done; pwd)"
source "$workflow_root_dir/lib/artifacts/workflow_root.sh"
repo_root="$(cd "$workflow_script_dir" && while [[ "$PWD" != "/" && ! -f "$PWD/AGENTS.md" ]]; do cd ..; done; pwd)"; vj_binary="${1:-$VJ_ARTIFACT_ROOT/bin/vj}"
source_file="${2:-$repo_root/tests/workflow/workflowAnyArrayStaticLiteralWithActivity.vj}"
temp_dir="$(mktemp -d "${TMPDIR:-/tmp}/vj-workflow-any-array-static-literal-with.XXXXXX")"; trap 'rm -rf "$temp_dir"' EXIT
native_object="$temp_dir/workflow.o"; native_binary="$temp_dir/workflow-native-any-array-static-literal-with"
"$vj_binary" build --workflow release --emit obj "$source_file" -o "$native_object"
link_args=("$native_object" "$VJ_ARTIFACT_ROOT/lib/libvj_native_link.a" "$VJ_ARTIFACT_ROOT/lib/libvj_core.a" "$VJ_ARTIFACT_ROOT/lib/libnet_backend.a" "$VJ_ARTIFACT_ROOT/lib/libvj_libuv.a" "$VJ_ARTIFACT_ROOT/deps/libsodium/lib/libsodium.a" -lz -lsqlite3 -lpthread -ldl -lm)
if [[ "$(uname -s)" == "Darwin" ]]; then link_args+=( -framework CoreFoundation -framework Security ); fi
zig c++ -std=c++20 -I"$repo_root/include" -isystem "$repo_root/third_party/vendor/doctest" \
    "$repo_root/tests/doctest/doctest_main.cpp" \
    "$repo_root/tests/doctest/workflow/test_workflow_native_any_array_static_literal_with_activity.cpp" "${link_args[@]}" -o "$native_binary"
"$native_binary"; echo "workflow [any] array static literal with Activity native host: PASS"
