#!/usr/bin/env bash
set -euo pipefail
workflow_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
workflow_root_dir="$(cd "$workflow_script_dir" && while [[ "$PWD" != "/" && ! -f "$PWD/lib/artifacts/workflow_root.sh" ]]; do cd ..; done; pwd)"
source "$workflow_root_dir/lib/artifacts/workflow_root.sh"
repo_root="$(cd "$workflow_script_dir" && while [[ "$PWD" != "/" && ! -f "$PWD/AGENTS.md" ]]; do cd ..; done; pwd)"
vj_binary="${1:-$VJ_ARTIFACT_ROOT/bin/vj}"
source_file="${2:-$repo_root/tests/workflow/workflowCancelCurrentScopeInvalid.vj}"
output_file="$(mktemp "${TMPDIR:-/tmp}/vj-workflow-cancel-negative.XXXXXX")"
trap 'rm -f "$output_file"' EXIT
if "$vj_binary" build --workflow release --emit obj "$source_file" -o "$output_file"; then
    echo "expected invalid cancel source to be rejected" >&2
    exit 1
fi
echo "workflow source cancel target negative: PASS"
