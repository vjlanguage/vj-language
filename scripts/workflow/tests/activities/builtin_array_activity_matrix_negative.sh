#!/usr/bin/env bash
set -euo pipefail
workflow_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
workflow_root_dir="$(cd "$workflow_script_dir" && while [[ "$PWD" != "/" && ! -f "$PWD/lib/artifacts/workflow_root.sh" ]]; do cd ..; done; pwd)"
source "$workflow_root_dir/lib/artifacts/workflow_root.sh"

repo_root="$(cd "$workflow_script_dir" && while [[ "$PWD" != "/" && ! -f "$PWD/AGENTS.md" ]]; do cd ..; done; pwd)"
vj_binary="${1:-$VJ_ARTIFACT_ROOT/bin/vj}"
source_file="${2:-$repo_root/tests/workflow/workflowBuiltinArrayActivityArgumentMatrixInvalid.vj}"
temp_dir="$(mktemp -d "${TMPDIR:-/tmp}/vj-workflow-builtin-array-activity-matrix-negative.XXXXXX")"
trap 'rm -rf "$temp_dir"' EXIT
output_file="$temp_dir/output.txt"
error_file="$temp_dir/error.txt"
if "$vj_binary" build --workflow release --emit obj "$source_file" -o "$temp_dir/workflow.o" >"$output_file" 2>"$error_file"; then
    echo "builtin array Activity matrix negative fixture unexpectedly compiled" >&2
    exit 1
fi
if ! rg -q "Array element type mismatch: expected float, got bool" "$output_file" "$error_file" ||
   ! rg -q "Array element type mismatch: expected int, got string" "$output_file" "$error_file"; then
    echo "builtin array Activity matrix negative fixture produced unexpected diagnostics" >&2
    sed -n '1,120p' "$output_file"
    sed -n '1,120p' "$error_file" >&2
    exit 1
fi
echo "workflow builtin array Activity matrix negative gate: PASS"
