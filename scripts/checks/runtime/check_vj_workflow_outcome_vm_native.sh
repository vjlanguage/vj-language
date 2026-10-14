#!/usr/bin/env bash
set -euo pipefail

script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
repo_root="$(cd "$script_dir" && while [[ "$PWD" != "/" && ! -f "$PWD/AGENTS.md" ]]; do cd ..; done; pwd)"
vj_binary="${1:-$VJ_ARTIFACT_ROOT/bin/vj}"
positive_source="$repo_root/tests/workflow/workflowOutputLiteral.vj"
negative_source="$repo_root/tests/workflow/workflowRuntimeOutcomeInvalid.vj"
temp_dir="$(mktemp -d "${TMPDIR:-/tmp}/vj-workflow-outcome-enum.XXXXXX")"

vm_output="$temp_dir/positive-vm.txt"
native_binary="$temp_dir/positive-native"
native_output="$temp_dir/positive-native.txt"
"$vj_binary" run --workflow release "$positive_source" >"$vm_output"
rg -Fq 'Run Succeeded' "$vm_output"
rg -Fq 'output result=7' "$vm_output"

native_object="$temp_dir/positive.o"
"$vj_binary" build --workflow release --emit obj "$positive_source" -o "$native_object" >/dev/null
core_library="$VJ_ARTIFACT_ROOT/lib/libvj_core.a"
application_runtime_library="$VJ_ARTIFACT_ROOT/lib/libvj_application_runtime.a"
link_rpath_args=()
if [[ ! -f "$core_library" && -f "$VJ_ARTIFACT_ROOT/lib/libvj_core.dylib" ]]; then
    core_library="$VJ_ARTIFACT_ROOT/lib/libvj_core.dylib"
    application_runtime_library="$VJ_ARTIFACT_ROOT/lib/libvj_application_runtime.dylib"
    link_rpath_args+=("-Wl,-rpath,$VJ_ARTIFACT_ROOT/lib")
fi
zig c++ -std=c++20 -I"$repo_root/include" \
    "$repo_root/tests/workflow/test_workflow_native_output_literal.cpp" \
    "$native_object" "$VJ_ARTIFACT_ROOT/lib/libvj_native_link.a" \
    "$core_library" "$application_runtime_library" \
    "$VJ_ARTIFACT_ROOT/lib/libnet_backend.a" "$VJ_ARTIFACT_ROOT/lib/libvj_libuv.a" \
    "$VJ_ARTIFACT_ROOT/deps/libsodium/lib/libsodium.a" \
    -lz -lsqlite3 -lpthread -ldl -lm "${link_rpath_args[@]}" \
    -framework CoreFoundation -framework Security -o "$native_binary"
"$native_binary" >"$native_output"

negative_object="$temp_dir/negative.o"
if "$vj_binary" build --workflow release --emit obj "$negative_source" -o "$negative_object"; then
    echo "workflow outcome invalid source was accepted by native compiler" >&2
    exit 1
fi
negative_vm_output="$temp_dir/negative-vm.txt"
if "$vj_binary" run --workflow release "$negative_source" >"$negative_vm_output"; then
    echo "workflow outcome invalid source was accepted by VM compiler" >&2
    exit 1
fi

echo "workflow runtime outcome VM/native positive and negative: PASS"
