#!/usr/bin/env bash
set -euo pipefail
workflow_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
workflow_root_dir="$(cd "$workflow_script_dir" && while [[ "$PWD" != "/" && ! -f "$PWD/lib/artifacts/workflow_root.sh" ]]; do cd ..; done; pwd)"
source "$workflow_root_dir/lib/artifacts/workflow_root.sh"

repo_root="$(cd "$workflow_script_dir" && while [[ "$PWD" != "/" && ! -f "$PWD/AGENTS.md" ]]; do cd ..; done; pwd)"
vj_binary="${1:-$VJ_ARTIFACT_ROOT/bin/vj}"
source_file="${2:-$repo_root/tests/workflow/workflowDynamicAggregateEqualityActivityArgument.vj}"
mode="${3:-equality}"
temp_dir="$(mktemp -d "${TMPDIR:-/tmp}/vj-workflow-dynamic-aggregate-equality.XXXXXX")"
trap 'rm -rf "$temp_dir"' EXIT

cxx_flags=()
case "$mode" in
    equality) ;;
    inequality) cxx_flags+=( -DVJ_EXPECT_DYNAMIC_AGGREGATE_INEQUALITY=1 ) ;;
    *) echo "unsupported aggregate equality mode: $mode" >&2; exit 2 ;;
esac

native_object="$temp_dir/workflow.o"
native_binary="$temp_dir/workflow-native-dynamic-aggregate-equality"

echo "[1/3] native object emission"
"$vj_binary" build --workflow release --emit obj "$source_file" -o "$native_object"

link_args=(
    "$native_object"
    "$VJ_ARTIFACT_ROOT/lib/libvj_native_link.a"
    "$VJ_ARTIFACT_ROOT/lib/libvj_core.a"
    "$VJ_ARTIFACT_ROOT/lib/libnet_backend.a"
    "$VJ_ARTIFACT_ROOT/lib/libvj_libuv.a"
    "$VJ_ARTIFACT_ROOT/deps/libsodium/lib/libsodium.a"
    -lz -lsqlite3 -lpthread -ldl -lm
)
if [[ "$(uname -s)" == "Darwin" ]]; then
    link_args+=( -framework CoreFoundation -framework Security )
fi

echo "[2/3] native host link"
zig c++ -std=c++20 -I"$repo_root/include" \
    "${cxx_flags[@]}" \
    "$repo_root/tests/workflow/test_workflow_native_dynamic_aggregate_equality_activity_argument.cpp" \
    "${link_args[@]}" -o "$native_binary"
echo "[3/3] native host execution"
"$native_binary"
echo "workflow dynamic aggregate equality Activity argument native gate: PASS"
