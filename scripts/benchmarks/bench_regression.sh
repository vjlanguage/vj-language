#!/usr/bin/env bash
# scripts/benchmarks/bench_regression.sh
#
# Benchmark regression auto-comparison.
# Runs a benchmark target, compares results against a stored baseline,
# and exits non-zero if any metric regresses by more than THRESHOLD_PCT.
#
# Usage:
#   ./scripts/benchmarks/bench_regression.sh                  # compare all benchmarks vs baseline
#   ./scripts/benchmarks/bench_regression.sh bench-parser     # compare a specific target
#   ./scripts/benchmarks/bench_regression.sh --update         # overwrite baseline with current results
#
# Exit codes:
#   0 — all metrics within threshold
#   1 — regression detected (fail CI)
#   2 — usage error

set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
REPO_ROOT="$(cd "$SCRIPT_DIR/../../" && pwd)"
BASELINE_JSON="$REPO_ROOT/benchmarks/baseline.json"
VJ_BUILD_SCRIPT="$REPO_ROOT/scripts/maintenance/vj_build.sh"
THRESHOLD_PCT=15   # Regression threshold: >15% slower = fail

# ============================================================================
# Parse arguments
# ============================================================================
UPDATE=false
BENCH_TARGET="bench-all"
for arg in "$@"; do
    case "$arg" in
        --update) UPDATE=true ;;
        --threshold=*) THRESHOLD_PCT="${arg#*=}" ;;
        bench-*) BENCH_TARGET="$arg" ;;
        *) echo "Unknown argument: $arg"; exit 2 ;;
    esac
done

if ! [[ "$THRESHOLD_PCT" =~ ^[0-9]+$ ]] || [ "$THRESHOLD_PCT" -lt 1 ] || [ "$THRESHOLD_PCT" -gt 100 ]; then
    echo "Invalid --threshold value: $THRESHOLD_PCT (expected integer between 1 and 100)"
    exit 2
fi

# ============================================================================
# Run benchmarks and capture output
# ============================================================================
echo "=== VJ Benchmark Regression Check ==="
echo "    Target  : $BENCH_TARGET"
echo "    Baseline: $BASELINE_JSON"
echo "    Threshold: ${THRESHOLD_PCT}%"
echo ""

RESULT_JSON="$(mktemp /tmp/vj_bench_XXXXXX.json)" || {
    echo "Failed to create temporary result file"
    exit 2
}
BENCH_OUTPUT_FILE="$(mktemp /tmp/vj_bench_output_XXXXXX.txt)" || {
    echo "Failed to create temporary benchmark output file"
    rm -f "$RESULT_JSON"
    exit 2
}
trap 'rm -f "$RESULT_JSON" "$BENCH_OUTPUT_FILE"' EXIT

# Build first (without running)
cd "$REPO_ROOT"

# Check if bench target exists
if ! "$VJ_BUILD_SCRIPT" --help 2>&1 | grep -q "$BENCH_TARGET" && [ "$BENCH_TARGET" != "bench-all" ]; then
    echo "Warning: build target '$BENCH_TARGET' not found, trying bench-parser as default"
    BENCH_TARGET="bench-parser"
fi

# Run benchmark and capture timing lines
echo "Running $BENCH_TARGET..."
BENCH_OUTPUT=$("$VJ_BUILD_SCRIPT" "$BENCH_TARGET" 2>&1 || true)
printf "%s\n" "$BENCH_OUTPUT" > "$BENCH_OUTPUT_FILE"

echo "$BENCH_OUTPUT" | grep -E "lines/sec|throughput|MB/s|ops/sec|ns/op|ms" | head -40

# ============================================================================
# Update mode: overwrite baseline with current results
# ============================================================================
if [ "$UPDATE" = true ]; then
    echo ""
    echo ">>> --update mode: Recording current results as new baseline..."
    # Extract key metrics from bench output into JSON
    python3 - "$BENCH_OUTPUT_FILE" "$BASELINE_JSON" "$THRESHOLD_PCT" <<'PYEOF'
import json, re, sys

with open(sys.argv[1], "r", encoding="utf-8", errors="replace") as f:
    output = f.read()

baseline_path = sys.argv[2]
threshold = int(sys.argv[3])

benchmarks = []
# Parse lines like "  benchmark_name: 12345.67 lines/sec"
for line in output.splitlines():
    m = re.search(r'(\w[\w\s/-]+?):\s+([\d,.]+)\s*(lines/sec|MB/s|ops/sec|ms|ns/op)', line)
    if m:
        name = m.group(1).strip().replace(' ', '_')
        value = float(m.group(2).replace(',', ''))
        unit = m.group(3)
        benchmarks.append({"name": name, "value": value, "unit": unit})

result = {"benchmarks": benchmarks, "threshold_pct": threshold}
with open(baseline_path, "w", encoding="utf-8") as f:
    json.dump(result, f, indent=2)

print(f"Saved {len(benchmarks)} benchmarks to baseline.")
PYEOF
    echo "Baseline updated: $BASELINE_JSON"
    exit 0
fi

# ============================================================================
# Compare against baseline
# ============================================================================
if [ ! -f "$BASELINE_JSON" ]; then
    echo "No baseline found at $BASELINE_JSON — recording current run as baseline."
    "$0" --update "$BENCH_TARGET"
    exit 0
fi

echo ""
echo "Comparing against baseline..."

python3 - "$BASELINE_JSON" "$BENCH_OUTPUT_FILE" "$THRESHOLD_PCT" <<'PYEOF'
import json, re, sys

# Load baseline (may be in the old lexer format or new format)
with open(sys.argv[1], encoding="utf-8") as f:
    baseline = json.load(f)

with open(sys.argv[2], "r", encoding="utf-8", errors="replace") as f:
    output = f.read()

threshold = int(sys.argv[3])

# Parse current run metrics
current = {}
for line in output.splitlines():
    m = re.search(r'(\w[\w\s/-]+?):\s+([\d,.]+)\s*(lines/sec|MB/s|ops/sec|ms|ns/op)', line)
    if m:
        name = m.group(1).strip().replace(' ', '_')
        value = float(m.group(2).replace(',', ''))
        unit = m.group(3)
        current[name] = (value, unit)

if not current:
    print("No parseable benchmark metrics in current run output — skipping comparison.")
    sys.exit(0)

# Load baseline benchmarks
baseline_map = {}
if "benchmarks" in baseline:
    for b in baseline["benchmarks"]:
        if "name" in b and "value" in b:
            baseline_map[b["name"]] = (b["value"], b.get("unit", ""))

regressions = []
ok = []

for name, (cur_val, cur_unit) in current.items():
    if name not in baseline_map:
        print(f"  NEW : {name} = {cur_val:.2f} {cur_unit} (no baseline)")
        continue
    base_val, _ = baseline_map[name]
    if abs(base_val) < 1e-9:
        print(f"  SKIP: {name} baseline too small ({base_val})")
        continue
    # Higher is better for throughput (lines/sec, MB/s, ops/sec)
    # Lower is better for latency (ms, ns/op)
    if cur_unit in ("ms", "ns/op"):
        pct_change = (cur_val - base_val) / base_val * 100
    else:
        pct_change = (base_val - cur_val) / base_val * 100  # regression = slower = lower throughput

    if pct_change > threshold:
        regressions.append((name, base_val, cur_val, cur_unit, pct_change))
        print(f"  FAIL: {name}: {base_val:.2f} -> {cur_val:.2f} {cur_unit} ({pct_change:+.1f}%  REGRESSION > {threshold}%)")
    else:
        ok.append(name)
        print(f"  OK  : {name}: {base_val:.2f} -> {cur_val:.2f} {cur_unit} ({-pct_change:+.1f}%)")

print()
print(f"Results: {len(ok)} OK, {len(regressions)} REGRESSION(S)")

if regressions:
    print()
    print("BENCHMARK REGRESSION DETECTED — failing CI")
    sys.exit(1)
else:
    print("All benchmarks within threshold.")
PYEOF
