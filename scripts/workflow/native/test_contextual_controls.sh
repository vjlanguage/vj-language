#!/usr/bin/env bash
set -euo pipefail

repo_root="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../.." && pwd)"
source "$repo_root/scripts/lib/artifacts/require_root.sh"
artifact_root="$VJ_ARTIFACT_ROOT"

vj_binary="${VJ_VJ_BINARY:-$artifact_root/bin/vj}"
if [[ ! -x "$vj_binary" ]]; then
    echo "missing isolated vj binary: $vj_binary" >&2
    exit 1
fi

temp_dir="$(mktemp -d "${TMPDIR:-/tmp}/vj-workflow-contextual-native.XXXXXX")"
trap 'rm -rf "$temp_dir"' EXIT
native_object="$temp_dir/workflow.o"
native_binary="$temp_dir/workflow-contextual-controls-native"

core_library="$artifact_root/lib/libvj_core.a"
runtime_link_args=()
if [[ ! -f "$core_library" ]]; then
    case "$(uname -s)" in
        Darwin) core_library="$artifact_root/lib/libvj_core.dylib" ;;
        Linux) core_library="$artifact_root/lib/libvj_core.so" ;;
        *)
            echo "unsupported host for isolated vj_core linkage: $(uname -s)" >&2
            exit 1
            ;;
    esac
    if [[ ! -f "$core_library" ]]; then
        echo "missing isolated vj_core archive or shared library under $artifact_root/lib" >&2
        exit 1
    fi
    runtime_link_args+=( "-Wl,-rpath,$artifact_root/lib" )
fi

"$vj_binary" build --workflow release --emit obj \
    "$repo_root/tests/workflow/workflowContextualControls.vj" \
    -o "$native_object"

link_args=(
    "$native_object"
    "$artifact_root/lib/libvj_native_link.a"
    "$core_library"
    "$artifact_root/lib/libnet_backend.a"
    "$artifact_root/lib/libvj_libuv.a"
    -lz -lsqlite3 -lpthread -ldl -lm
)
link_args+=( "${runtime_link_args[@]}" )
if [[ "$(uname -s)" == "Darwin" ]]; then
    link_args+=( -framework CoreFoundation -framework Security )
fi

zig c++ -std=c++20 -I"$repo_root/include" \
    "$repo_root/tests/workflow/test_workflow_native_contextual_controls.cpp" \
    "${link_args[@]}" -o "$native_binary"
"$native_binary"
echo "workflow contextual controls generated native gate: PASS"
