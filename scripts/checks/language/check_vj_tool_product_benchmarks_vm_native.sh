#!/usr/bin/env bash
# Verify LT-022.4 tool scan/parse/parallel benchmarks on VM and native.

set -euo pipefail

artifact_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "$artifact_script_dir/../../lib/artifacts/require_root.sh"

repo_root="$(cd "$(dirname "$0")/../../../" && pwd)"
cd "$repo_root"

contract=docs/plan/vj-language-tool-product-benchmarks-2026-07-30.md
bench=benchmarks/product/toolScanParseParallelBench.vj
fixture=tests/misc/testToolProductFixture.vj

if [[ ! -f "$contract" ]]; then
    echo "ERROR: missing $contract" >&2
    exit 1
fi
if [[ ! -f "$bench" ]]; then
    echo "ERROR: missing $bench" >&2
    exit 1
fi
if [[ ! -f "$fixture" ]]; then
    echo "ERROR: missing canonical tool product fixture $fixture" >&2
    exit 1
fi

for phrase in \
    "VJLANG-LT-022.4" \
    "TOOL_BENCH_SCAN" \
    "TOOL_BENCH_PARSE" \
    "TOOL_BENCH_PARALLEL" \
    "Throughput/QPS" \
    "/usr/bin/time -p" \
    "testToolProductFixture.vj" \
    "parse-shaped"
do
    if ! grep -Fq "$phrase" "$contract"; then
        echo "ERROR: contract missing: $phrase" >&2
        exit 1
    fi
done

smoke_root="$(mktemp -d "${TMPDIR:-/tmp}/vj-tool-bench.XXXXXX")"
cleanup() { rm -rf "$smoke_root"; }
trap cleanup EXIT

$VJ_ARTIFACT_ROOT/bin/vj run "$bench" >"$smoke_root/vm.log"
for marker in \
    "TOOL_BENCH_SCAN=48" \
    "TOOL_BENCH_PARSE=32" \
    "TOOL_BENCH_PARALLEL=24" \
    "TOOL_BENCH_OK"
do
    if ! grep -Fq "$marker" "$smoke_root/vm.log"; then
        echo "ERROR: VM missing marker: $marker" >&2
        cat "$smoke_root/vm.log" >&2
        exit 1
    fi
done

$VJ_ARTIFACT_ROOT/bin/vj build "$bench" --emit exe \
    -o "$smoke_root/native" >"$smoke_root/build.log"
"$smoke_root/native" >"$smoke_root/native.log"
for marker in \
    "TOOL_BENCH_SCAN=48" \
    "TOOL_BENCH_PARSE=32" \
    "TOOL_BENCH_PARALLEL=24" \
    "TOOL_BENCH_OK"
do
    if ! grep -Fq "$marker" "$smoke_root/native.log"; then
        echo "ERROR: native missing marker: $marker" >&2
        cat "$smoke_root/native.log" >&2
        exit 1
    fi
done

echo "VJ tool product benchmarks VM-native gate passed"
