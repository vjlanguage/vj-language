#!/usr/bin/env bash
set -euo pipefail
workflow_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
workflow_root_dir="$(cd "$workflow_script_dir" && while [[ "$PWD" != "/" && ! -f "$PWD/lib/artifacts/workflow_root.sh" ]]; do cd ..; done; pwd)"
source "$workflow_root_dir/lib/artifacts/workflow_root.sh"

repo_root="$(cd "$workflow_script_dir" && while [[ "$PWD" != "/" && ! -f "$PWD/AGENTS.md" ]]; do cd ..; done; pwd)"
output_dir="${VJ_WORKFLOW_TEST_OUTPUT_DIR:-$repo_root/zig-out/tests}"
mkdir -p "$output_dir"

zig c++ -std=c++20 -fno-exceptions \
    -I"$repo_root/include" \
    "$repo_root/src/workflow/ir/workflow_ir.cpp" \
    "$repo_root/tests/workflow/test_workflow_ir.cpp" \
    -o "$output_dir/test_workflow_ir"
"$output_dir/test_workflow_ir"
