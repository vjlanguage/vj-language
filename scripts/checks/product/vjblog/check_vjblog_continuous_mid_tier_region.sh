#!/usr/bin/env bash
set -euo pipefail

check_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "$check_script_dir/../../../lib/artifacts/require_root.sh"

repo_root="$(cd "$check_script_dir/../../../.." && pwd)"
check_root="$(mktemp -d "${TMPDIR:-/tmp}/vjblog-continuous-component-tier.XXXXXX")"
output_path="$check_root/benchmark.json"
stdout_path="$check_root/benchmark.stdout"
checked_artifact="$check_root/api.vjp"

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
BENCHMARK_WORKLOAD_PATHS=/api/posts \
BENCHMARK_TIER_TRACE=1 \
BENCHMARK_PROMOTION_DRAIN_MS=1000 \
BENCHMARK_KEEP_RUN_ROOT=0 \
BENCHMARK_OUTPUT="$output_path" \
VJBLOG_LINKED_ARTIFACT="$checked_artifact" \
VJ_ARTIFACT_ROOT="$VJ_ARTIFACT_ROOT" \
node "$repo_root/scripts/benchmarks/run_vjblog_api_baseline.mjs" >"$stdout_path"

python3 - "$output_path" <<'PY'
import json
import os
import sys

with open(sys.argv[1], encoding="utf-8") as handle:
    report = json.load(handle)
results = report.get("results", [])
if len(results) != 1:
    raise SystemExit(f"expected one benchmark result, got {len(results)}")
result = results[0]
if result.get("statusCodes", {}).get("200") != 120:
    raise SystemExit(f"HTTP contract failed: {result.get('statusCodes')}")
trace = result.get("baselineTierTrace")
if not isinstance(trace, dict):
    raise SystemExit("component tier trace is missing")
policy = os.environ.get("VJ_COMPONENT_TIER_POLICY", "full")
expected_trace_pids = 0 if policy == "typed-slot" else 1
if len(trace.get("tracePids", [])) != expected_trace_pids:
    raise SystemExit(f"tier trace spans unexpected processes: {trace.get('tracePids')}")
phases = [str(event.get("phase", "")) for event in trace.get("events", [])]
required = set()
if policy != "typed-slot":
    required.add("cpp.component-tier.promotion-enabled")
    required.add("cpp.component-tier.native-baseline-published")
if policy in {"full", "tiered-jit", "trace"}:
    required.add("cpp.component-tier.jit-published")
if policy in {"full", "trace"}:
    required.add("cpp.component-tier.trace-published")
if policy in {"full", "tiered-jit", "trace"}:
    required.add("cpp.component-tier.native-promotion")
missing = sorted(required.difference(phases))
if missing:
    raise SystemExit(
        "component tier path did not publish required events: "
        f"{missing}; eventCounts={trace.get('eventCounts')}"
    )
handler_native = "cpp.component-tier.native-promotion.function.publicPostListRoutes::handlePosts"
handler_jit = "cpp.component-tier.jit-published.function.publicPostListRoutes::handlePosts"
if policy in {"full", "tiered-jit", "trace"} and handler_native not in phases:
    raise SystemExit(
        "the /api/posts handler did not reach the native tier: "
        f"native={handler_native in phases}"
    )
if policy in {"full", "tiered-jit", "trace"} and handler_jit not in phases:
    raise SystemExit("the /api/posts handler did not reach the JIT tier")
if policy in {"full", "trace"} and not any(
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
    f"throughput={result['throughputRequestsPerSecond']:.1f} req/s"
)
PY
