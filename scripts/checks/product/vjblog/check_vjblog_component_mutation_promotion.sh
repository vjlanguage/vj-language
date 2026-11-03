#!/usr/bin/env bash
set -euo pipefail

script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
repo_root="$(cd "$script_dir/../../../.." && pwd)"
artifact_root="${VJ_ARTIFACT_ROOT:-}"
if [[ -z "$artifact_root" || ! -x "$artifact_root/bin/vj" ]]; then
    echo "VJ_ARTIFACT_ROOT/bin/vj is required" >&2
    exit 1
fi
evidence_root="${VJ_MUTATION_EVIDENCE_DIR:-$repo_root/docs/plan/evidence/vjblog-component-mutation-promotion-current}"
mkdir -p "$evidence_root/products"
output_path="$evidence_root/report.json"
stdout_path="$evidence_root/benchmark.stdout"
cleanup() {
    trap - INT TERM EXIT
}
trap cleanup INT TERM EXIT

BENCHMARK_WORKLOAD_PROFILE=category-edit \
BENCHMARK_ROUNDS=1 \
BENCHMARK_REQUESTS=120 \
BENCHMARK_CONCURRENCIES=1 \
BENCHMARK_MODE=correctness \
VJ_HTTP_PROFILE=1 \
BENCHMARK_OUTPUT="$output_path" \
BENCHMARK_RUN_ROOT_PARENT="$evidence_root/products" \
BENCHMARK_FIXTURE_MANIFEST="$repo_root/docs/plan/evidence/aarch64-macos-current-releasefast-owner-copy-memcpy-full-correctness-20261029T72/fixtures/category-edit.json" \
VJ_BINARY="$artifact_root/bin/vj" \
VJ_ARTIFACT_ROOT="$artifact_root" \
node "$repo_root/scripts/benchmarks/run_vjblog_api_baseline.mjs" >"$stdout_path"

python3 - "$output_path" <<'PY'
import json, sys
from pathlib import Path
report = json.loads(Path(sys.argv[1]).read_text())
results = report.get("results", [])
expected_lanes = {"node-equivalent", "source", "program", "aot"}
if len(results) != 4 or {result.get("lane") for result in results} != expected_lanes:
    raise SystemExit(f"expected one result for each ordinary lane, got {[result.get('lane') for result in results]}")
for result in results:
    lane = result.get("lane")
    if result.get("validatedResponseBodies") != 120 or result.get("validatedResponseHeaders") != 120:
        raise SystemExit(f"not all mutation responses were validated for {lane}")
    if result.get("equivalenceValidated") is not True:
        raise SystemExit(f"response equivalence was not validated for {lane}")
    archive = result.get("fixture", {}).get("databaseArchive", {})
    if archive.get("readbackVerified") is not True:
        raise SystemExit(f"database persistence archive was not verified for {lane}")
    if lane == "node-equivalent":
        continue
    profile_path = result.get("componentCostProfile", {}).get("path")
    if not profile_path:
        raise SystemExit(f"component tier profile is missing for {lane}")
    profile = json.loads(Path(profile_path).read_text())
    execution = profile.get("execution", {})
    attempts = int(execution.get("nativeTraceAttempts", 0))
    exits = int(execution.get("nativeTraceExits", 0))
    if attempts <= 0 or exits != attempts:
        raise SystemExit(f"trace accounting failed for {lane}: attempts={attempts} exits={exits}")
    if int(execution.get("nativeTraceOrphanExits", 0)) != 0 or int(execution.get("nativeTraceOrphanCompletions", 0)) != 0:
        raise SystemExit(f"orphan trace accounting failed for {lane}")
    if int(execution.get("deoptimization", 0)) != 0:
        raise SystemExit(f"unexpected deoptimization for {lane}")
print("VJBlog component mutation promotion/accounting PASS: lanes=4 responses=480 trace exits=attempts deopts=0")
PY
