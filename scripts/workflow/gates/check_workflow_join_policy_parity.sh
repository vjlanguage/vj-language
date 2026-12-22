#!/usr/bin/env bash
set -euo pipefail

repo_root="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../.." && pwd)"
prefix_root="${1:-}"
if [[ -z "$prefix_root" ]]; then
    echo "error: pass the --prefix root used for vj, vjfmt, vjls, and vj-ast" >&2
    exit 2
fi

artifact_bin="$(find "$prefix_root/targets" -mindepth 1 -maxdepth 3 -type d -name bin -print -quit)"
if [[ -z "$artifact_bin" ]]; then
    echo "error: no isolated target artifact directory under $prefix_root" >&2
    exit 2
fi
artifact_prefix="${artifact_bin%/bin}"
vj="$artifact_bin/vj"
vjfmt="$artifact_bin/vjfmt"
vjls="$artifact_bin/vjls"
vj_ast="$artifact_bin/vj-ast"
for required in "$vj" "$vjfmt" "$vjls" "$vj_ast"; do
    [[ -x "$required" ]] || { echo "error: missing executable $required" >&2; exit 2; }
done

echo "[1/7] source lowering, runtime, and durable snapshot"
"$repo_root/scripts/maintenance/vj_build.sh" test-workflow-source-lowering test-workflow-join-any-runtime \
    test-workflow-join-any-snapshot --summary all

echo "[2/7] positive VM source"
"$vj" run --workflow release "$repo_root/tests/workflow/workflowJoinAny.vj"

echo "[3/7] negative VM source"
negative_output="$(mktemp -d "${TMPDIR:-/tmp}/vj-workflow-join-policy-negative.XXXXXX")"
trap 'rm -rf "$negative_output"' EXIT
if "$vj" run --workflow release "$repo_root/tests/workflow/workflowJoinAnyInvalid.vj" \
    >"$negative_output/stdout" 2>"$negative_output/stderr"; then
    echo "error: invalid join-any fixture was accepted" >&2
    exit 1
fi
if ! grep -q "require at least two child scopes" "$negative_output/stdout" &&
   ! grep -q "require at least two child scopes" "$negative_output/stderr"; then
    echo "error: invalid join-any diagnostic was not emitted" >&2
    exit 1
fi
echo "negative join-any source: PASS"

echo "[4/7] formatter combinations"
python3 "$repo_root/scripts/checks/language/check_vjfmt_grammar_combinations.py" "$vj_ast" "$vjfmt"

echo "[5/7] native vjls positive/negative corpus"
python3 "$repo_root/scripts/tests/editor/test_vjls_lsp_corpus.py" "$vjls" \
    "$repo_root/tests/lsp/corpus/workflowJoinAny.vj" \
    "$repo_root/tests/lsp/corpus/workflowJoinAnyInvalid.vj" \
    "$repo_root/tests/lsp/corpus/workflowJoinAnyNative.vj"

echo "[6/7] fixture ownership"
python3 "$repo_root/scripts/workflow/gates/check_workflow_fixture_ownership.py"

echo "[7/7] generated native execution"
"$repo_root/scripts/workflow/tests/control/join/any.sh" "$artifact_prefix" "$vj" \
    "$repo_root/tests/workflow/workflowJoinAnyNative.vj"

echo "workflow join-policy parity: PASS (7 focused gates)"
