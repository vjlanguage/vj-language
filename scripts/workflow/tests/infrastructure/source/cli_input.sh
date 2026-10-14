#!/usr/bin/env bash
set -euo pipefail
workflow_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
workflow_root_dir="$(cd "$workflow_script_dir" && while [[ "$PWD" != "/" && ! -f "$PWD/lib/artifacts/workflow_root.sh" ]]; do cd ..; done; pwd)"
source "$workflow_root_dir/lib/artifacts/workflow_root.sh"

repo_root="$(cd "$workflow_script_dir" && while [[ "$PWD" != "/" && ! -f "$PWD/AGENTS.md" ]]; do cd ..; done; pwd)"
vj_binary="${1:-$VJ_ARTIFACT_ROOT/bin/vj}"
source_file="${2:-$repo_root/tests/workflow/workflowInputBinding.vj}"
array_source="${3:-$repo_root/tests/workflow/workflowNullArrayInput.vj}"

"$vj_binary" run --workflow release --input orderId=41 "$source_file" >/dev/null

if "$vj_binary" run --workflow release "$source_file" >/dev/null 2>&1; then
    echo "workflow CLI input missing-value check unexpectedly succeeded" >&2
    exit 1
fi

if "$vj_binary" run --workflow release --input orderId=not-an-int "$source_file" >/dev/null 2>&1; then
    echo "workflow CLI input invalid-value check unexpectedly succeeded" >&2
    exit 1
fi

if "$vj_binary" run --workflow release --input orderId=41 --input orderId=42 "$source_file" >/dev/null 2>&1; then
    echo "workflow CLI input duplicate-value check unexpectedly succeeded" >&2
    exit 1
fi

"$vj_binary" run --workflow release --input values='[null,null]' "$array_source" >/dev/null

if "$vj_binary" run --workflow release --input values='[1]' "$array_source" >/dev/null 2>&1; then
    echo "workflow CLI array input incompatible-element check unexpectedly succeeded" >&2
    exit 1
fi

if "$vj_binary" run --workflow release --input values='not-json' "$array_source" >/dev/null 2>&1; then
    echo "workflow CLI array input malformed-JSON check unexpectedly succeeded" >&2
    exit 1
fi

echo "workflow CLI input provisioning: PASS"
