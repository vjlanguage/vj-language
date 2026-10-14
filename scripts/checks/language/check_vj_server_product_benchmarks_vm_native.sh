#!/usr/bin/env bash
artifact_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "$artifact_script_dir/../../lib/artifacts/require_root.sh"
# Verify LT-022.2 server request/connection/database benchmarks on VM and native.

set -euo pipefail

repo_root="$(cd "$(dirname "$0")/../../../" && pwd)"
cd "$repo_root"

contract=docs/plan/vj-language-server-product-benchmarks-2026-07-30.md
bench=benchmarks/product/serverRequestConnectionDbBench.vj
fixture=tests/misc/testServerProductFixture.vj

if [[ ! -f "$contract" ]]; then
    echo "ERROR: missing $contract" >&2
    exit 1
fi
if [[ ! -f "$bench" ]]; then
    echo "ERROR: missing $bench" >&2
    exit 1
fi
if [[ ! -f "$fixture" ]]; then
    echo "ERROR: missing canonical server product fixture $fixture" >&2
    exit 1
fi

for phrase in \
    "VJLANG-LT-022.2" \
    "SERVER_BENCH_CONNECTIONS" \
    "SERVER_BENCH_DATABASE" \
    "SERVER_BENCH_REQUESTS" \
    "Throughput/QPS" \
    "/usr/bin/time -p" \
    "testServerProductFixture.vj"
do
    if ! grep -Fq "$phrase" "$contract"; then
        echo "ERROR: contract missing: $phrase" >&2
        exit 1
    fi
done

smoke_root="$(mktemp -d "${TMPDIR:-/tmp}/vj-server-bench.XXXXXX")"
cleanup() { rm -rf "$smoke_root"; }
trap cleanup EXIT

# Private memory DBs must stay unpooled so sequential connect/close lanes
# do not leak schema into later server benchmark phases.
iso=tests/misc/testDbMemoryConnectIsolation.vj
$VJ_ARTIFACT_ROOT/bin/vj run "$iso" >"$smoke_root/iso-vm.log"
$VJ_ARTIFACT_ROOT/bin/vj build "$iso" --emit exe \
    -o "$smoke_root/iso-native" >"$smoke_root/iso-build.log"
"$smoke_root/iso-native" >"$smoke_root/iso-native.log"

$VJ_ARTIFACT_ROOT/bin/vj run "$bench" >"$smoke_root/vm.log"
for marker in \
    "SERVER_BENCH_CONNECTIONS=32" \
    "SERVER_BENCH_DATABASE=64" \
    "SERVER_BENCH_REQUESTS=24" \
    "SERVER_BENCH_OK"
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
    "SERVER_BENCH_CONNECTIONS=32" \
    "SERVER_BENCH_DATABASE=64" \
    "SERVER_BENCH_REQUESTS=24" \
    "SERVER_BENCH_OK"
do
    if ! grep -Fq "$marker" "$smoke_root/native.log"; then
        echo "ERROR: native missing marker: $marker" >&2
        cat "$smoke_root/native.log" >&2
        exit 1
    fi
done

echo "VJ server product benchmarks VM-native gate passed"
