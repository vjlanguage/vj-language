#!/usr/bin/env bash
set -euo pipefail

repo_root="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../" && pwd)"
output_dir="${VJ_WORKFLOW_TEST_OUTPUT_DIR:-$repo_root/zig-out/tests}"
mkdir -p "$output_dir"
yyjson_obj="$(mktemp "${TMPDIR:-/tmp}/vj-yyjson.XXXXXX.o")"
trap 'rm -f "$yyjson_obj"' EXIT

zig cc -std=c11 -I"$repo_root/src" -I"$repo_root/src/vendor/yyjson/src" \
    -c "$repo_root/src/vendor/yyjson/src/yyjson.c" -o "$yyjson_obj"

zig c++ -std=c++20 -fno-exceptions -pthread \
    -I"$repo_root/include" \
    -I"$repo_root/src" \
    "$repo_root/src/workflow/ir/workflow_ir.cpp" \
    "$repo_root/src/workflow/compiler/workflow_artifact_runtime.cpp" \
    "$repo_root/src/stdlib/json.cpp" \
    "$yyjson_obj" \
    "$repo_root/src/workflow/runtime/structured_runtime.cpp" \
    "$repo_root/tests/workflow/test_structured_runtime.cpp" \
    -o "$output_dir/test_structured_workflow_runtime"
"$output_dir/test_structured_workflow_runtime"
