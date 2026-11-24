#!/usr/bin/env bash
set -euo pipefail
workflow_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
workflow_root_dir="$(cd "$workflow_script_dir" && while [[ "$PWD" != "/" && ! -f "$PWD/lib/artifacts/workflow_root.sh" ]]; do cd ..; done; pwd)"
source "$workflow_root_dir/lib/artifacts/workflow_root.sh"
repo_root="$(cd "$workflow_script_dir" && while [[ "$PWD" != "/" && ! -f "$PWD/AGENTS.md" ]]; do cd ..; done; pwd)"
vj_binary="${1:-$VJ_ARTIFACT_ROOT/bin/vj}"
temp_dir="$(mktemp -d "${TMPDIR:-/tmp}/vj-workflow-recursive-static-output.XXXXXX")"
trap 'rm -rf "$temp_dir"' EXIT
native_object="$temp_dir/workflow.o"
native_binary="$temp_dir/workflow-native"
"$vj_binary" build --workflow release --emit obj "$repo_root/tests/workflow/workflowRecursiveNullableGenericStaticOutput.vj" -o "$native_object" >/dev/null
link_args=("$native_object" "$VJ_ARTIFACT_ROOT/lib/libvj_native_link.a" "$VJ_ARTIFACT_ROOT/lib/libvj_core.a" "$VJ_ARTIFACT_ROOT/lib/libnet_backend.a" "$VJ_ARTIFACT_ROOT/lib/libvj_libuv.a" "$VJ_ARTIFACT_ROOT/deps/libsodium/lib/libsodium.a" -lz -lsqlite3 -lpthread -ldl -lm)
if [[ "$(uname -s)" == "Darwin" ]]; then link_args+=( -framework CoreFoundation -framework Security ); fi
zig c++ -std=c++20 -I"$repo_root/include" -I"$repo_root/third_party/vendor/doctest" -I"$repo_root/tests/doctest/engine" -I"$repo_root/engine/cpp/tests" "$repo_root/tests/doctest/isolated_main.cpp" "$repo_root/tests/doctest/engine/isolated_doctest.cpp" "$repo_root/tests/doctest/workflow/recursive_nullable_generic_static_output_test.cpp" "${link_args[@]}" -o "$native_binary"
"$native_binary"
echo "workflow recursive nullable generic static output native gate: PASS"
