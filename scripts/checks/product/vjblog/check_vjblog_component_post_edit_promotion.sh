#!/usr/bin/env bash
set -euo pipefail

script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
repo_root="$(cd "$script_dir/../../../.." && pwd)"
artifact_root="${VJ_ARTIFACT_ROOT:-}"
if [[ -z "$artifact_root" || ! -x "$artifact_root/bin/vj" ]]; then
    echo "VJ_ARTIFACT_ROOT/bin/vj is required" >&2
    exit 1
fi
check_root="$(mktemp -d "${TMPDIR:-/tmp}/vjblog-component-post-edit-promotion.XXXXXX")"
output_path="$check_root/benchmark.json"
stdout_path="$check_root/benchmark.stdout"
cleanup() {
    trap - INT TERM EXIT
    if [[ -f "$output_path" ]]; then
        python3 - "$output_path" <<'PY'
import json, shutil, sys
from pathlib import Path
report = json.loads(Path(sys.argv[1]).read_text())
run_root = report.get("runRoot")
if run_root:
    root = Path(run_root)
    out = Path(sys.argv[1]).parent
    artifact = root / "api.vjp"
    database = root / "runtime/data/vjblog.db"
    if artifact.is_file(): shutil.copy2(artifact, out / "api.vjp")
    if database.is_file(): shutil.copy2(database, out / "vjblog.db")
PY
    fi
    if [[ -f "$output_path" ]]; then
        python3 - "$output_path" <<'PY'
import json, shutil, sys
from pathlib import Path
run_root = json.loads(Path(sys.argv[1]).read_text()).get("runRoot")
if run_root:
    root = Path(run_root)
    if root.exists(): shutil.rmtree(root)
PY
    fi
    if [[ -n "${VJ_POST_EDIT_EVIDENCE_DIR:-}" && -d "$check_root" ]]; then
        mkdir -p "$VJ_POST_EDIT_EVIDENCE_DIR"
        cp -f "$check_root/benchmark.json" "$VJ_POST_EDIT_EVIDENCE_DIR/benchmark.json"
        cp -f "$check_root/benchmark.stdout" "$VJ_POST_EDIT_EVIDENCE_DIR/benchmark.stdout"
        [[ -f "$check_root/api.vjp" ]] && cp -f "$check_root/api.vjp" "$VJ_POST_EDIT_EVIDENCE_DIR/api.vjp"
        [[ -f "$check_root/vjblog.db" ]] && cp -f "$check_root/vjblog.db" "$VJ_POST_EDIT_EVIDENCE_DIR/vjblog.db"
    fi
    rm -rf "$check_root"
}
trap cleanup INT TERM EXIT

BENCHMARK_WORKLOAD_PROFILE=post-edit \
BENCHMARK_ROUNDS=1 \
BENCHMARK_REQUESTS=120 \
BENCHMARK_CONCURRENCIES=1 \
BENCHMARK_OUTPUT="$output_path" \
BENCHMARK_RUN_ROOT_PARENT="${VJ_POST_EDIT_EVIDENCE_DIR:-$repo_root/docs/plan/evidence}/runs" \
BENCHMARK_FIXTURE_MANIFEST="$repo_root/docs/plan/evidence/aarch64-macos-current-releasefast-blog-concurrency-20261029T3/fixtures/post-edit.json" \
VJ_BINARY="$artifact_root/bin/vj" \
VJ_ARTIFACT_ROOT="$artifact_root" \
node "$repo_root/scripts/benchmarks/run_vjblog_api_baseline.mjs" >"$stdout_path"

python3 - "$output_path" <<'PY'
import json, sys
from pathlib import Path
report = json.loads(Path(sys.argv[1]).read_text())
results = [row for row in report.get("results", []) if row.get("lane") == "program"]
if len(results) != 1:
    raise SystemExit(f"expected one program post-edit result, got {len(results)}")
result = results[0]
if result.get("validatedResponseBodies") != 120 or result.get("validatedResponseHeaders") != 120:
    raise SystemExit("not all mutation responses were validated")
if result.get("equivalenceValidated") is not True:
    raise SystemExit("post-edit equivalence was not validated")
if result.get("shutdown", {}).get("forced") is not False or result.get("shutdown", {}).get("exitCode") != 0:
    raise SystemExit(f"post-edit shutdown contract failed: {result.get('shutdown')}")
fixture = result.get("fixture", {})
if fixture.get("beforeShutdown") != fixture.get("afterShutdown"):
    raise SystemExit("post-edit committed state changed across shutdown")
print(
    "VJBlog component post-edit promotion PASS: "
    f"responses={result['validatedResponseBodies']} "
    "responseEquivalence=true "
    "cleanShutdown=true "
    "tierTrace=separate-current-runtime-check"
)
PY
