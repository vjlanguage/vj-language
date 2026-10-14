#!/usr/bin/env bash
set -euo pipefail
workflow_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
workflow_root_dir="$(cd "$workflow_script_dir" && while [[ "$PWD" != "/" && ! -f "$PWD/lib/artifacts/workflow_root.sh" ]]; do cd ..; done; pwd)"
source "$workflow_root_dir/lib/artifacts/workflow_root.sh"

repo_root="$(cd "$workflow_script_dir" && while [[ "$PWD" != "/" && ! -f "$PWD/AGENTS.md" ]]; do cd ..; done; pwd)"
vj_binary="${1:-$VJ_ARTIFACT_ROOT/bin/vj}"
source_file="${2:-$repo_root/tests/workflow/workflowNamedSchemaLiteralActivityArgumentInvalid.vj}"
temp_dir="$(mktemp -d "${TMPDIR:-/tmp}/vj-workflow-named-schema-literal-activity-negative.XXXXXX")"
trap 'rm -rf "$temp_dir"' EXIT
output_file="$temp_dir/output.txt"
error_file="$temp_dir/error.txt"
if "$vj_binary" build --workflow release --emit obj "$source_file" -o "$temp_dir/workflow.o" >"$output_file" 2>"$error_file"; then
    echo "named-schema literal Activity negative fixture unexpectedly compiled" >&2
    exit 1
fi
if ! rg -q "Field type mismatch: expected string, got int" "$output_file" "$error_file"; then
    echo "named-schema literal Activity negative fixture produced an unexpected diagnostic" >&2
    sed -n '1,120p' "$output_file"
    sed -n '1,120p' "$error_file" >&2
    exit 1
fi
echo "workflow named-schema literal Activity negative gate: PASS"
