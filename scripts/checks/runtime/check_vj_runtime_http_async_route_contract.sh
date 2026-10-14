#!/usr/bin/env bash
set -euo pipefail

check_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "$check_script_dir/../../lib/artifacts/require_root.sh"

repo_root="$(cd "$check_script_dir/../../.." && pwd)"
check_root="$(mktemp -d "${TMPDIR:-/tmp}/vj-http-async-route-contract.XXXXXX")"
run_root="$(mktemp -d "${TMPDIR:-/tmp}/vj-http-async-route-run.XXXXXX")"
pack_root="$(mktemp -d "${TMPDIR:-/tmp}/vj-http-async-route-pack.XXXXXX")"
fixture="$repo_root/tests/express/asyncRouteHandlerContractInvalid.vj"

for lane in program vm; do
    log="$check_root/$lane.log"
    err="$check_root/$lane.stderr"
    if [[ "$lane" == program ]]; then
        if VJ_STDLIB_PATH="$repo_root/stdlib" \
            VJ_STDLIB_SEMANTIC_PACK="$pack_root/missing.vjsi" \
            VJ_STDLIB_MODULE_PACK_DIR="$pack_root/missing-pack" \
            VJ_RUN_CACHE_DIR="$run_root" \
            "$VJ_ARTIFACT_ROOT/bin/vj" build "$fixture" --emit program \
            -o "$check_root/async-route.vjp" >"$log" 2>"$err"; then
            echo "ERROR: checked-program compiler accepted async route handler contract"
            exit 1
        fi
    else
        if VJ_STDLIB_PATH="$repo_root/stdlib" \
            VJ_STDLIB_SEMANTIC_PACK="$pack_root/missing.vjsi" \
            VJ_STDLIB_MODULE_PACK_DIR="$pack_root/missing-pack" \
            VJ_RUN_CACHE_DIR="$run_root" \
            "$VJ_ARTIFACT_ROOT/bin/vj" run "$fixture" >"$log" 2>"$err"; then
            echo "ERROR: VM accepted async route handler contract"
            exit 1
        fi
    fi
    rg -q "Task<Response>" "$log" "$err"
done

echo "VJ HTTP async route handler contract: source/program negatives PASS"
