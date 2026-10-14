#!/usr/bin/env bash
set -euo pipefail
workflow_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
workflow_root_dir="$(cd "$workflow_script_dir" && while [[ "$PWD" != "/" && ! -f "$PWD/lib/artifacts/workflow_root.sh" ]]; do cd ..; done; pwd)"
source "$workflow_root_dir/lib/artifacts/workflow_root.sh"
repo_root="$(cd "$workflow_script_dir" && while [[ "$PWD" != "/" && ! -f "$PWD/AGENTS.md" ]]; do cd ..; done; pwd)"
vj_binary="${1:-$VJ_ARTIFACT_ROOT/bin/vj}"
temp_dir="$(mktemp -d "${TMPDIR:-/tmp}/vj-workflow-recursive-returning-artifact-negative.XXXXXX")"
trap 'rm -rf "$temp_dir"' EXIT
if "$vj_binary" build --workflow release --emit obj "$repo_root/tests/workflow/workflowRecursiveNullableGenericReturningActivityArtifactInvalid.vj" -o "$temp_dir/workflow.o"; then
    echo "expected recursive nullable returning Activity artifact mismatch" >&2
    exit 1
fi
echo "workflow recursive nullable generic returning Activity artifact negative: PASS"
