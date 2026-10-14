#!/usr/bin/env bash
set -euo pipefail
workflow_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
workflow_root_dir="$(cd "$workflow_script_dir" && while [[ "$PWD" != "/" && ! -f "$PWD/lib/artifacts/workflow_root.sh" ]]; do cd ..; done; pwd)"
source "$workflow_root_dir/lib/artifacts/workflow_root.sh"

repo_root="$(cd "$workflow_script_dir" && while [[ "$PWD" != "/" && ! -f "$PWD/AGENTS.md" ]]; do cd ..; done; pwd)"
vj_binary="${1:-$VJ_ARTIFACT_ROOT/bin/vj}"
source_file="${2:-$repo_root/tests/workflow/workflowCliInput.vj}"
temp_dir="$(mktemp -d "${TMPDIR:-/tmp}/vj-workflow-source-native.XXXXXX")"
trap 'rm -rf "$temp_dir"' EXIT

native_binary="$temp_dir/workflow-native"
"$vj_binary" build --workflow release "$source_file" -o "$native_binary" >/dev/null

vm_output="$temp_dir/vm-output.txt"
native_output="$temp_dir/native-output.txt"
"$vj_binary" run --workflow release "$source_file" >"$vm_output"
"$native_binary" >"$native_output"

for output in "$vm_output" "$native_output"; do
    rg -Fq 'workflow-task:prepare=7' "$output"
    rg -Fq 'workflow-task:publish' "$output"
done

echo "workflow source VM/native parity: PASS"

run_native_source() {
    local source="$1"
    local expected="$2"
    local label="$3"
    local binary="$temp_dir/$label-native"
    local vm_result="$temp_dir/$label-vm-output.txt"
    local native_result="$temp_dir/$label-native-output.txt"

    "$vj_binary" build --workflow release "$source" -o "$binary" >/dev/null
    "$vj_binary" run --workflow release "$source" >"$vm_result"
    "$binary" >"$native_result"
    for output in "$vm_result" "$native_result"; do
        rg -Fq "$expected" "$output"
    done
}

run_native_source "$repo_root/tests/lsp/corpus/workflowComposition.vj" "publish" composition
run_native_source "$repo_root/tests/lsp/corpus/workflowChoose.vj" "accepted" choose

scalar_binary="$temp_dir/map-reduce-scalars-native"
"$vj_binary" build --workflow release \
    "$repo_root/tests/workflow/workflowMapReduceScalars.vj" -o "$scalar_binary" >/dev/null
echo "workflow native map/reduce scalar emission: PASS"

echo "workflow source composition/choose VM/native parity: PASS"
