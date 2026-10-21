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

BENCHMARK_VJBLOG_LANE=program \
BENCHMARK_WORKLOAD_PROFILE=post-edit \
BENCHMARK_ROUNDS=1 \
BENCHMARK_REQUESTS=120 \
BENCHMARK_CONCURRENCIES=1 \
BENCHMARK_TIER_TRACE=1 \
BENCHMARK_KEEP_RUN_ROOT=1 \
BENCHMARK_OUTPUT="$output_path" \
VJ_ARTIFACT_ROOT="$artifact_root" \
node "$repo_root/scripts/benchmarks/run_vjblog_api_baseline.mjs" >"$stdout_path"

python3 - "$output_path" <<'PY'
import json, sys
from pathlib import Path
report = json.loads(Path(sys.argv[1]).read_text())
results = report.get("results", [])
if len(results) != 1:
    raise SystemExit(f"expected one post-edit result, got {len(results)}")
result = results[0]
if result.get("statusCodes", {}).get("200") != 120:
    raise SystemExit(f"post-edit status contract failed: {result.get('statusCodes')}")
if result.get("mutationPersistenceValidated") is not True:
    raise SystemExit("database persistence was not validated")
if result.get("validatedResponseBodies") != 120 or result.get("validatedResponseHeaders") != 120:
    raise SystemExit("not all mutation responses were validated")
trace = result.get("baselineTierTrace")
if not isinstance(trace, dict):
    raise SystemExit("component tier trace is missing")
phases = [str(event.get("phase", "")) for event in trace.get("events", [])]
required = {
    "cpp.component-tier.promotion-enabled",
    "cpp.component-tier.native-baseline-published",
    "cpp.component-tier.jit-published",
    "cpp.component-tier.trace-published",
    "cpp.component-tier.native-promotion",
}
missing = sorted(required.difference(phases))
if missing:
    raise SystemExit(f"post-edit component tier path missing events: {missing}")
if trace.get("deoptCount", 0) != 0:
    raise SystemExit(f"unexpected mutation component deoptimization count: {trace.get('deoptCount')}")
print(
    "VJBlog component post-edit promotion PASS: "
    f"responses={result['validatedResponseBodies']} "
    f"nativePromotions={phases.count('cpp.component-tier.native-promotion')} "
    f"jitFallbacks={phases.count('cpp.component-tier.jit-failed')} "
    f"persistence={result['mutationPersistenceValidated']} "
    f"deopts={trace.get('deoptCount', 0)}"
)
PY
