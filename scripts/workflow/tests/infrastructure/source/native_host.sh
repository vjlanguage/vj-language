#!/usr/bin/env bash
set -euo pipefail
workflow_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
workflow_root_dir="$(cd "$workflow_script_dir" && while [[ "$PWD" != "/" && ! -f "$PWD/lib/artifacts/workflow_root.sh" ]]; do cd ..; done; pwd)"
source "$workflow_root_dir/lib/artifacts/workflow_root.sh"

repo_root="$(cd "$workflow_script_dir" && while [[ "$PWD" != "/" && ! -f "$PWD/AGENTS.md" ]]; do cd ..; done; pwd)"
vj_binary="${1:-$VJ_ARTIFACT_ROOT/bin/vj}"
source_file="${2:-$repo_root/tests/workflow/workflowMapReduceInput.vj}"
temp_dir="$(mktemp -d "${TMPDIR:-/tmp}/vj-workflow-native-host.XXXXXX")"
trap 'rm -rf "$temp_dir"' EXIT

native_object="$temp_dir/workflow.o"
native_binary="$temp_dir/workflow-native-host"
repeat_count="${VJ_WORKFLOW_NATIVE_HOST_REPEAT:-1}"
timeout_seconds="${VJ_WORKFLOW_NATIVE_HOST_TIMEOUT_SEC:-60}"
if [[ ! "$repeat_count" =~ ^[1-9][0-9]*$ ]]; then
    echo "VJ_WORKFLOW_NATIVE_HOST_REPEAT must be a positive integer" >&2
    exit 2
fi
if [[ ! "$timeout_seconds" =~ ^[1-9][0-9]*$ ]]; then
    echo "VJ_WORKFLOW_NATIVE_HOST_TIMEOUT_SEC must be a positive integer" >&2
    exit 2
fi

native_pid=0
cleanup() {
    local status=$?
    trap - EXIT INT TERM
    if (( native_pid > 0 )); then
        kill -TERM "$native_pid" 2>/dev/null || true
        wait "$native_pid" 2>/dev/null || true
    fi
    rm -rf "$temp_dir"
    exit "$status"
}
trap cleanup EXIT
trap 'exit 143' INT TERM

# Object emission is the embedding boundary: the generated object contains
# the canonical VJ functions and immutable Workflow program, but no main.
"$vj_binary" build --workflow release --emit obj "$source_file" -o "$native_object" >/dev/null

link_args=(
    "$native_object"
    "$VJ_ARTIFACT_ROOT/lib/libvj_native_link.a"
    "$VJ_ARTIFACT_ROOT/lib/libvj_core.a"
    "$VJ_ARTIFACT_ROOT/lib/libvj_workflow.a"
    "$VJ_ARTIFACT_ROOT/lib/libnet_backend.a"
    "$VJ_ARTIFACT_ROOT/lib/libvj_libuv.a"
    "$VJ_ARTIFACT_ROOT/deps/libsodium/lib/libsodium.a"
    -lz -lsqlite3 -lpthread -ldl -lm
)
if [[ "$(uname -s)" == "Darwin" ]]; then
    link_args+=(
        -framework CoreFoundation
        -framework Security
    )
fi

zig c++ -std=c++20 -I"$repo_root/include" \
    "$repo_root/tests/workflow/test_workflow_native_source_host.cpp" \
    "${link_args[@]}" -o "$native_binary"
for ((run_index = 0; run_index < repeat_count; ++run_index)); do
    run_status=0
    "$native_binary" &
    native_pid=$!
    deadline=$((SECONDS + timeout_seconds))
    while kill -0 "$native_pid" 2>/dev/null; do
        if (( SECONDS >= deadline )); then
            echo "workflow native host timed out after ${timeout_seconds}s (pid=${native_pid})" >&2
            kill -TERM "$native_pid" 2>/dev/null || true
            sleep 1
            kill -KILL "$native_pid" 2>/dev/null || true
            wait "$native_pid" 2>/dev/null || true
            native_pid=0
            exit 124
        fi
        sleep 0.1
    done
    wait "$native_pid" || run_status=$?
    native_pid=0
    if (( run_status != 0 )); then
        exit "$run_status"
    fi
done

echo "workflow source native host execution: PASS ($repeat_count run(s))"
