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

BENCHMARK_VJBLOG_LANE=linked \
BENCHMARK_ROUNDS=1 \
BENCHMARK_REQUESTS=120 \
BENCHMARK_CONCURRENCIES=1 \
BENCHMARK_WORKLOAD_PATHS="${BENCHMARK_COMPONENT_WORKLOAD_PATHS:-/api/posts,/api/metadata,/health}" \
BENCHMARK_TIER_TRACE=1 \
BENCHMARK_PROMOTION_DRAIN_MS=1000 \
BENCHMARK_KEEP_RUN_ROOT=0 \
BENCHMARK_OUTPUT="$output_path" \
VJBLOG_LINKED_ARTIFACT="$checked_artifact" \
VJ_ARTIFACT_ROOT="$VJ_ARTIFACT_ROOT" \
node "$repo_root/scripts/benchmarks/run_vjblog_api_baseline.mjs" >"$stdout_path"

python3 - "$output_path" <<'PY'
import json
import sys

with open(sys.argv[1], encoding="utf-8") as handle:
    report = json.load(handle)
results = report.get("results", [])
if not results:
    raise SystemExit("expected at least one benchmark result")
for result in results:
    if result.get("statusCodes", {}).get("200") != 120:
        raise SystemExit(f"HTTP contract failed for {result.get('path')}: {result.get('statusCodes')}")
result = results[0]
observed_paths = {entry.get("path") for entry in result.get("responseContractEntries", [])}
required_paths = {"/api/posts", "/api/metadata", "/health"}
if not required_paths <= observed_paths:
    raise SystemExit(f"multi-route contract missing paths: {sorted(required_paths - observed_paths)}")
trace = result.get("baselineTierTrace")
if not isinstance(trace, dict):
    raise SystemExit("component tier trace is missing")
if len(trace.get("tracePids", [])) != 1:
    raise SystemExit(f"tier trace spans unexpected processes: {trace.get('tracePids')}")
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
    raise SystemExit(
        "component tier path did not publish required events: "
        f"{missing}; eventCounts={trace.get('eventCounts')}"
    )
handler_native = "cpp.component-tier.native-promotion.function.publicPostListRoutes::handlePosts"
handler_jit = "cpp.component-tier.jit-published.function.publicPostListRoutes::handlePosts"
if handler_native not in phases:
    raise SystemExit(
        "the /api/posts handler did not reach the native tier: "
        f"native={handler_native in phases}"
    )
if handler_jit not in phases and not any(
    phase.startswith("cpp.component-tier.jit-published.function.") for phase in phases
):
    raise SystemExit("the multi-route component workload did not reach the JIT tier")
if not any(
    phase.startswith("cpp.component-tier.trace-published.function.publicPostListRoutes::")
    for phase in phases
):
    raise SystemExit("the /api/posts route module did not publish a trace tier")
promotion_count = phases.count("cpp.component-tier.native-promotion")
if trace.get("deoptCount", 0) != 0:
    raise SystemExit(f"unexpected component tier deoptimization count: {trace.get('deoptCount')}")

print(
    "VJBlog component tier promotion PASS: "
    f"promotions={promotion_count} "
    f"eventCounts={trace.get('eventCounts')} "
    f"processDeopts={trace.get('deoptCount', 0)} "
    f"routes={len(observed_paths)} "
    f"validatedResponses={sum(result.get('statusCodes', {}).get('200', 0) for result in results)} "
    f"throughput={sum(result.get('throughputRequestsPerSecond', 0) for result in results):.1f} req/s"
)
PY

if [[ -n "$evidence_dir" ]]; then
    mkdir -p "$evidence_dir"
    cp "$output_path" "$evidence_dir/benchmark.json"
    cp "$stdout_path" "$evidence_dir/benchmark.stdout"
    cp "$checked_artifact" "$evidence_dir/api.vjp"
    cp "$check_root/build.stdout" "$evidence_dir/build.stdout"
fi
