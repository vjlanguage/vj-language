#!/usr/bin/env bash
set -euo pipefail
workflow_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
workflow_root_dir="$(cd "$workflow_script_dir" && while [[ "$PWD" != "/" && ! -f "$PWD/lib/artifacts/workflow_root.sh" ]]; do cd ..; done; pwd)"
source "$workflow_root_dir/lib/artifacts/workflow_root.sh"
repo_root="$(cd "$workflow_script_dir" && while [[ "$PWD" != "/" && ! -f "$PWD/AGENTS.md" ]]; do cd ..; done; pwd)"
vj_binary="${1:-$VJ_ARTIFACT_ROOT/bin/vj}"
source_file="${2:-$repo_root/tests/workflow/workflowImportedRecursiveNullableGenericSchemaResultSinksInvalid.vj}"
if output="$($vj_binary build --workflow release --emit obj "$source_file" -o "${TMPDIR:-/tmp}/vj-invalid-imported-recursive-nullable-generic-sinks.o" 2>&1)"; then
    printf '%s\n' "$output"
    echo "expected invalid imported recursive nullable generic result-sink source to be rejected" >&2
    exit 1
fi
printf '%s\n' "$output"
grep -q "Array index must be integer" <<<"$output"
echo "workflow imported recursive nullable generic result sinks rejection: PASS"
