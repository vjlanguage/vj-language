#!/usr/bin/env bash
set -euo pipefail
workflow_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
workflow_root_dir="$(cd "$workflow_script_dir" && while [[ "$PWD" != "/" && ! -f "$PWD/lib/artifacts/workflow_root.sh" ]]; do cd ..; done; pwd)"
source "$workflow_root_dir/lib/artifacts/workflow_root.sh"

repo_root="$(cd "$workflow_script_dir" && while [[ "$PWD" != "/" && ! -f "$PWD/AGENTS.md" ]]; do cd ..; done; pwd)"
vj_binary="${1:-$VJ_ARTIFACT_ROOT/bin/vj}"
source_file="${2:-$repo_root/tests/workflow/workflowFloatDivisionByZeroOutputInvalid.vj}"
temp_dir="$(mktemp -d "${TMPDIR:-/tmp}/vj-workflow-float-division-by-zero-output.XXXXXX")"
trap 'rm -rf "$temp_dir"' EXIT

if ! "$vj_binary" build --workflow release --emit obj "$source_file" \
    -o "$temp_dir/workflow.o" >"$temp_dir/build.stdout" 2>"$temp_dir/build.stderr"; then
    echo "expected runtime divide-by-zero fixture to build successfully" >&2
    exit 1
fi

set +e
"$vj_binary" run --workflow release "$source_file" >"$temp_dir/run.stdout" 2>"$temp_dir/run.stderr"
run_status=$?
set -e
if [[ "$run_status" -eq 0 ]]; then
    echo "expected runtime divide-by-zero fixture to fail" >&2
    exit 1
fi
if ! rg -q "VM result 10|VJ_RESULT_DIVIDE_BY_ZERO|Runtime error" \
    "$temp_dir/run.stdout" "$temp_dir/run.stderr"; then
    echo "missing canonical runtime divide-by-zero diagnostic" >&2
    exit 1
fi

echo "workflow float division by zero output runtime negative: PASS"
