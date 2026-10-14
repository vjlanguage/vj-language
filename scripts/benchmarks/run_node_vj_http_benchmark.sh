#!/usr/bin/env bash
set -euo pipefail

script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
repo_root="$(cd "$script_dir/../.." && pwd)"
cd "$repo_root"

if [[ -z "${VJ_ARTIFACT_ROOT:-}" ]]; then
    VJ_ARTIFACT_ROOT="$(VJ_ARTIFACT_CONFIGURATION=ReleaseFast scripts/lib/artifacts/resolve_root.sh)"
    export VJ_ARTIFACT_ROOT
fi

exec node scripts/benchmarks/run_node_vj_http_benchmark.mjs "$@"
