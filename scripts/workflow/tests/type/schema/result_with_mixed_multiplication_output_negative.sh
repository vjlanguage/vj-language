#!/usr/bin/env bash
set -euo pipefail
workflow_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
workflow_root_dir="$(cd "$workflow_script_dir" && while [[ "$PWD" != "/" && ! -f "$PWD/lib/artifacts/workflow_root.sh" ]]; do cd ..; done; pwd)"
source "$workflow_root_dir/lib/artifacts/workflow_root.sh"
repo_root="$(cd "$workflow_script_dir" && while [[ "$PWD" != "/" && ! -f "$PWD/AGENTS.md" ]]; do cd ..; done; pwd)"
vj_binary="${1:-$VJ_ARTIFACT_ROOT/bin/vj}"
source_file="${2:-$repo_root/tests/lsp/corpus/workflowSchemaResultWithMixedMultiplicationOutputInvalid.vj}"
temp_dir="$(mktemp -d "${TMPDIR:-/tmp}/vj-workflow-schema-result-with-mixed-multiplication-output-invalid.XXXXXX")"
trap 'rm -rf "$temp_dir"' EXIT
if "$vj_binary" build --workflow release --emit obj "$source_file" -o "$temp_dir/workflow.o" >"$temp_dir/stdout" 2>"$temp_dir/stderr"; then
    echo "expected mixed schema-result multiplication output fixture to be rejected" >&2
    exit 1
fi
if ! rg -q "float|numeric|type" "$temp_dir/stdout" "$temp_dir/stderr"; then
    echo "missing canonical type diagnostic for invalid mixed schema-result multiplication output" >&2
    exit 1
fi
echo "workflow schema-result mixed multiplication output negative: PASS"
