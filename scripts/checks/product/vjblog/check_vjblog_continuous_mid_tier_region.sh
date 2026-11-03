#!/usr/bin/env bash
set -euo pipefail

check_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "$check_script_dir/../../../lib/artifacts/require_root.sh"

repo_root="$(cd "$check_script_dir/../../../.." && pwd)"
check_root="$(mktemp -d "${TMPDIR:-/tmp}/vjblog-continuous-component-tier.XXXXXX")"
output_path="$check_root/benchmark.json"
stdout_path="$check_root/benchmark.stdout"
checked_artifact="$check_root/api.vjp"
evidence_dir="${VJ_TIER_EVIDENCE_DIR:-}"

cleanup() {
    trap - INT TERM EXIT
    if [[ -n "$evidence_dir" && -f "$output_path" ]]; then
        mkdir -p "$evidence_dir"
        cp -f "$output_path" "$evidence_dir/benchmark.json"
        cp -f "$stdout_path" "$evidence_dir/benchmark.stdout" 2>/dev/null || true
        cp -f "$checked_artifact" "$evidence_dir/api.vjp" 2>/dev/null || true
        cp -f "$check_root/build.stdout" "$evidence_dir/build.stdout" 2>/dev/null || true
        python3 - "$output_path" "$evidence_dir" <<'PY'
import json, shutil, sys
from pathlib import Path
report = json.loads(Path(sys.argv[1]).read_text())
out = Path(sys.argv[2])
for row in report.get("results", []):
    profile = row.get("componentCostProfile") or {}
    source = Path(profile.get("path", ""))
    if source.is_file():
        label = f"component-cost-{row.get('lane', 'unknown')}-c{row.get('concurrency', 0)}-r{row.get('round', 0)}.json"
        shutil.copy2(source, out / label)
PY
    fi
    rm -rf "$check_root"
}
trap cleanup INT TERM EXIT

# The old gate passed retired --no-cache/--opt flags and inspected VM graph
# internals. The maintained product publishes one authenticated checked
# program and reports tier ownership through the component startup trace.
VJ_RUN_CACHE_DIR="$check_root/build-cache" \
VJ_RUN_USE_ADJACENT_ARTIFACT=0 \
"$VJ_ARTIFACT_ROOT/bin/vj" build \
    "$repo_root/vjblog/api.vj" --emit program -o "$checked_artifact" \
    >"$check_root/build.stdout"

BENCHMARK_MODE=correctness \
BENCHMARK_WORKLOAD_PROFILE=public-read \
BENCHMARK_ROUNDS=1 \
BENCHMARK_REQUESTS=120 \
BENCHMARK_CONCURRENCIES=1 \
BENCHMARK_OUTPUT="$output_path" \
BENCHMARK_RUN_ROOT_PARENT="${evidence_dir:-$repo_root/docs/plan/evidence}/runs" \
BENCHMARK_FIXTURE_MANIFEST="$repo_root/docs/plan/evidence/aarch64-vjblog-continuous-tier-20261029T194/fixtures/public-read.json" \
VJ_BINARY="$VJ_ARTIFACT_ROOT/bin/vj" \
VJ_ARTIFACT_ROOT="$VJ_ARTIFACT_ROOT" \
VJ_HTTP_PROFILE=1 \
VJBLOG_LINKED_ARTIFACT="$checked_artifact" \
node "$repo_root/scripts/benchmarks/run_vjblog_api_baseline.mjs" >"$stdout_path"

python3 - "$output_path" <<'PY'
import json
import sys

with open(sys.argv[1], encoding="utf-8") as handle:
    report = json.load(handle)
results = [row for row in report.get("results", []) if row.get("lane") in {"source", "program", "aot"}]
if len(results) != 3:
    raise SystemExit(f"expected source/program/aot results, got {len(results)}")
for result in results:
    if result.get("validatedResponseBodies") != 120 or result.get("validatedResponseHeaders") != 120:
        raise SystemExit(f"HTTP response validation failed for {result.get('lane')}")
    if result.get("equivalenceValidated") is not True:
        raise SystemExit(f"response equivalence failed for {result.get('lane')}")
profiles = []
for result in results:
    profile_ref = result.get("componentCostProfile")
    if not isinstance(profile_ref, dict) or not profile_ref.get("path"):
        raise SystemExit(f"component cost profile is missing for {result.get('lane')}")
    with open(profile_ref["path"], encoding="utf-8") as handle:
        profile = json.load(handle)
    execution = profile.get("execution", {})
    attempts = execution.get("rootedNativeEntryAttempts", {})
    if execution.get("nativeTraceAttempts", 0) <= 0:
        raise SystemExit(f"trace tier was not observed for {result.get('lane')}")
    if sum(attempts.values()) <= 0:
        raise SystemExit(f"native tier was not observed for {result.get('lane')}")
    if execution.get("deoptimization", 0) != 0:
        raise SystemExit(f"unexpected deoptimization count for {result.get('lane')}")
    profiles.append((result.get("lane"), execution))
promotion_count = sum(sum(p[1].get("rootedNativeEntryAttempts", {}).values()) for p in profiles)

print(
    "VJBlog component tier promotion PASS: "
    f"nativeEntries={promotion_count} lanes=source,program,aot "
    f"validatedResponses={sum(result.get('validatedResponseBodies', 0) for result in results)}"
)
PY

if [[ -n "$evidence_dir" ]]; then
    mkdir -p "$evidence_dir"
    cp "$output_path" "$evidence_dir/benchmark.json"
    cp "$stdout_path" "$evidence_dir/benchmark.stdout"
    cp "$checked_artifact" "$evidence_dir/api.vjp"
    cp "$check_root/build.stdout" "$evidence_dir/build.stdout"
fi
