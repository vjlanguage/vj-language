#!/usr/bin/env bash
set -euo pipefail

script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
repo_root="$(cd "$script_dir/../.." && pwd)"
duration_seconds="${VJ_NETWORK_SOAK_SECONDS:-1800}"
output_dir="${VJ_NETWORK_SOAK_OUTPUT:-$repo_root/docs/plan/evidence/vj-network-libhv-libuv-b08-03}"

if [[ ! "$duration_seconds" =~ ^[1-9][0-9]*$ ]]; then
    printf 'VJ_NETWORK_SOAK_SECONDS must be a positive integer\n' >&2
    exit 2
fi
if [[ -z "${VJ_ARTIFACT_ROOT:-}" || ! -x "$VJ_ARTIFACT_ROOT/bin/vj" ]]; then
    printf 'VJ_ARTIFACT_ROOT must point to an executable VJ artifact\n' >&2
    exit 2
fi

mkdir -p "$output_dir"
summary_path="$output_dir/rounds.jsonl"
: > "$summary_path"
start_seconds="$(date +%s)"
deadline=$((start_seconds + duration_seconds))
iteration=0
report_path=""

cleanup() {
    if [[ -n "$report_path" ]]; then
        rm -f "$report_path"
    fi
}
trap cleanup EXIT INT TERM

while (( $(date +%s) < deadline )); do
    iteration=$((iteration + 1))
    # Own the report inside this soak's evidence directory.  A system-temp
    # report can be reclaimed during a long macOS run before the checker reads
    # it; the suffix-free template is portable across macOS and Linux.
    report_path="$(mktemp "$output_dir/report.XXXXXX")"
    round_started="$(date +%s)"
    if ! (
        cd "$repo_root"
        BENCHMARK_ROUNDS=1 \
        BENCHMARK_REQUESTS=400 \
        BENCHMARK_CONCURRENCIES=1,4,16,64 \
        BENCHMARK_REQUIRE_GRACEFUL_SHUTDOWN=1 \
        BENCHMARK_OUTPUT="$report_path" \
        BENCHMARK_NATIVE_BUILD_PARENT="$output_dir/native-build" \
        ./scripts/benchmarks/run_node_vj_http_benchmark.sh >/dev/null
    ); then
        printf 'soak iteration %d benchmark FAILED; report=%s\n' "$iteration" "$report_path" >&2
        exit 1
    fi
    if [[ ! -s "$report_path" ]]; then
        printf 'soak iteration %d benchmark produced no report: %s\n' "$iteration" "$report_path" >&2
        exit 1
    fi
    python3 "$repo_root/scripts/checks/runtime/check_vj_network_b08_benchmark_contract.py" "$report_path" >/dev/null
    python3 - "$report_path" "$summary_path" "$iteration" "$round_started" <<'PY'
import json
import sys
from pathlib import Path

report_path, summary_path, iteration, started = sys.argv[1:]
report = json.loads(Path(report_path).read_text(encoding="utf-8"))
results = report["results"]
record = {
    "iteration": int(iteration),
    "startedUnixSeconds": int(started),
    "results": len(results),
    "forcedShutdowns": sum(bool(item["shutdownForced"]) for item in results),
    "keepAliveReuseMin": min(item["keepAliveReuseCount"] for item in results),
    "rssSamplesMissing": sum(
        not isinstance(item.get("rssBytes"), (int, float)) or
        not isinstance(item.get("rssEndBytes"), (int, float))
        for item in results
    ),
    "childExitFailures": sum(item.get("childExitCode") != 0 for item in results),
}
if record["results"] != 20 or record["forcedShutdowns"] or record["keepAliveReuseMin"] < 1 or record["rssSamplesMissing"] or record["childExitFailures"]:
    raise SystemExit(f"invalid soak record: {record}")
with Path(summary_path).open("a", encoding="utf-8") as stream:
    stream.write(json.dumps(record, sort_keys=True) + "\n")
print(json.dumps(record, sort_keys=True))
PY
    rm -f "$report_path"
    report_path=""
done

elapsed=$(( $(date +%s) - start_seconds ))
if (( elapsed < duration_seconds )); then
    printf 'soak ended before requested duration: elapsed=%d requested=%d\n' "$elapsed" "$duration_seconds" >&2
    exit 1
fi
printf 'VJ network soak PASS: seconds=%d iterations=%d summary=%s\n' "$elapsed" "$iteration" "$summary_path"
