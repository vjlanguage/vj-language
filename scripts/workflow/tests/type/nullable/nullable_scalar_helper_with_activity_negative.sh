#!/usr/bin/env bash
set -euo pipefail
workflow_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
workflow_root_dir="$(cd "$workflow_script_dir" && while [[ "$PWD" != "/" && ! -f "$PWD/lib/artifacts/workflow_root.sh" ]]; do cd ..; done; pwd)"
source "$workflow_root_dir/lib/artifacts/workflow_root.sh"
repo_root="$(cd "$workflow_script_dir" && while [[ "$PWD" != "/" && ! -f "$PWD/AGENTS.md" ]]; do cd ..; done; pwd)"
vj_binary="${1:-$VJ_ARTIFACT_ROOT/bin/vj}"
source_file="${2:-$repo_root/tests/workflow/workflowNullableScalarHelperWithActivityInvalid.vj}"
temp_dir="$(mktemp -d "${TMPDIR:-/tmp}/vj-workflow-nullable-scalar-helper-negative.XXXXXX")"
trap 'rm -rf "$temp_dir"' EXIT
set +e
output="$($vj_binary build --workflow release --emit obj "$source_file" -o "$temp_dir/workflow.o" 2>&1)"
status=$?
set -e
printf '%s\n' "$output"
if [[ $status -eq 0 ]] || ! grep -q 'expected string, got int' <<<"$output"; then
    echo "workflow nullable scalar helper with Activity negative: FAIL" >&2
    exit 1
fi
echo "workflow nullable scalar helper with Activity negative: PASS"
