#!/usr/bin/env bash
set -euo pipefail

script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
repo_root="$(cd "$script_dir/../../.." && pwd)"
cd "$repo_root"

mode="${1:-jwt}"
module="${2:-}"
if [[ "$mode" == "ga" && -z "$module" ]]; then
    echo "GA mode requires one module ID; list them with make check-vjblog-ga-list" >&2
    exit 2
fi
if [[ -z "${VJ_ARTIFACT_ROOT:-}" ]]; then
    if [[ "$mode" == "ga" ]]; then
        ./scripts/maintenance/vj_build.sh -Doptimize=ReleaseFast
    else
        "${ZIG:-zig}" build
    fi
fi
if [[ "$mode" == "ga" ]]; then
    artifact_root="$(VJ_ARTIFACT_CONFIGURATION=ReleaseFast "$repo_root/scripts/lib/artifacts/resolve_root.sh")"
else
    artifact_root="$("$repo_root/scripts/lib/artifacts/resolve_root.sh")"
fi
export VJ_ARTIFACT_ROOT="$artifact_root"

case "$mode" in
    jwt)
        bash scripts/checks/product/vjblog/check_vjblog_jwt_retirement.sh
        bash scripts/checks/product/vjblog/check_vjblog_jwt_security.sh
        ;;
    ga)
        bash scripts/checks/product/vjblog/check_vjblog_ga.sh --module "$module"
        ;;
    *)
        echo "Usage: $0 [jwt|ga MODULE]" >&2
        exit 2
        ;;
esac

echo "vjblog_local_check_artifact_root=$VJ_ARTIFACT_ROOT"
