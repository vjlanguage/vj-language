#!/usr/bin/env bash
set -euo pipefail
workflow_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
workflow_root_dir="$(cd "$workflow_script_dir" && while [[ "$PWD" != "/" && ! -f "$PWD/lib/artifacts/workflow_root.sh" ]]; do cd ..; done; pwd)"
source "$workflow_root_dir/lib/artifacts/workflow_root.sh"

repo_root="$(cd "$workflow_script_dir" && while [[ "$PWD" != "/" && ! -f "$PWD/AGENTS.md" ]]; do cd ..; done; pwd)"
vj_binary="${1:-$VJ_ARTIFACT_ROOT/bin/vj}"
source_file="${2:-$repo_root/tests/workflow/workflowNamedSchemaEvaluatorSinks.vj}"
temp_dir="$(mktemp -d "${TMPDIR:-/tmp}/vj-workflow-named-schema-evaluator.XXXXXX")"
trap 'rm -rf "$temp_dir"' EXIT

native_object="$temp_dir/workflow.o"
native_binary="$temp_dir/workflow-native-named-schema-evaluator"
"$vj_binary" build --workflow release --emit obj "$source_file" -o "$native_object"

libsodium_archive="${VJ_LIBSODIUM_A:-$VJ_ARTIFACT_ROOT/deps/libsodium/lib/libsodium.a}"
if [[ ! -f "$libsodium_archive" ]]; then
    case "$(uname -s)-$(uname -m)" in
        Darwin-arm64)
            libsodium_archive="$VJ_ARTIFACT_ROOT/deps/libsodium/lib/libsodium.a"
            ;;
        Linux-aarch64)
            libsodium_archive="$VJ_ARTIFACT_ROOT/deps/libsodium/lib/libsodium.a"
            ;;
        Linux-x86_64)
            libsodium_archive="$VJ_ARTIFACT_ROOT/deps/libsodium/lib/libsodium.a"
            ;;
    esac
fi
if [[ ! -f "$libsodium_archive" ]]; then
    echo "libsodium archive not found: $libsodium_archive" >&2
    exit 1
fi

link_args=(
    "$native_object"
    "$VJ_ARTIFACT_ROOT/lib/libvj_native_link.a"
    "$VJ_ARTIFACT_ROOT/lib/libvj_core.a"
    "$VJ_ARTIFACT_ROOT/lib/libnet_backend.a"
    "$VJ_ARTIFACT_ROOT/lib/libvj_libuv.a"
    "$libsodium_archive"
    -lz -lsqlite3 -lpthread -ldl -lm
)
if [[ "$(uname -s)" == "Darwin" ]]; then
    link_args+=( -framework CoreFoundation -framework Security )
fi

zig c++ -std=c++20 -I"$repo_root/include" \
    "$repo_root/tests/workflow/test_workflow_native_named_schema_evaluator_sinks.cpp" \
    "${link_args[@]}" -o "$native_binary"
"$native_binary"
echo "workflow named-schema evaluator sinks native host: PASS"
