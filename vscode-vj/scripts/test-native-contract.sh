#!/usr/bin/env bash
set -euo pipefail

cd "$(dirname "$0")/../.."
artifact_root="${1:-${VJ_ARTIFACT_ROOT:-}}"
if [[ -z "$artifact_root" ]]; then
  build_log=$(mktemp)
  trap 'rm -f "$build_log"' EXIT
  scripts/maintenance/vj_build.sh -Doptimize=ReleaseFast -Dllvm=false \
    install-vj-release vjls vjfmt vj-ast | tee "$build_log"
  artifact_root=$(sed -n 's/^Artifact root: //p' "$build_log" | tail -n 1)
  test -n "$artifact_root"
fi

export VJ_ARTIFACT_ROOT="$(cd "$artifact_root" && pwd)"
bin="$VJ_ARTIFACT_ROOT/bin"
export VJ_VJFMT_PATH="$bin/vjfmt"
python3 scripts/tests/editor/test_vjls_lsp_corpus.py "$bin/vjls" --compiler "$bin/vj"
python3 scripts/tests/editor/test_vjls_analysis.py "$bin/vjls"
python3 scripts/tests/editor/test_vjls_restart.py "$bin/vjls"
python3 scripts/checks/editor/check_vjls_version_closure.py "$bin/vjls"
npm --prefix vscode-vj run test:grammar-contract -- "$VJ_ARTIFACT_ROOT"
python3 scripts/checks/editor/check_vjls_capability_closure.py "$bin/vjls" "$bin/vjfmt"
