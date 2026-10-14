#!/usr/bin/env bash
set -euo pipefail

check_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "$check_script_dir/../../lib/artifacts/require_root.sh"

repo_root="$(cd "$check_script_dir/../../.." && pwd)"
check_root="$(mktemp -d "${TMPDIR:-/tmp}/vj-http-async-route-dispatch.XXXXXX")"
run_root="$(mktemp -d "${TMPDIR:-/tmp}/vj-http-async-route-dispatch-run.XXXXXX")"
pack_root="$(mktemp -d "${TMPDIR:-/tmp}/vj-http-async-route-dispatch-pack.XXXXXX")"
fixture="$repo_root/tests/express/asyncRouteDispatchServer.vj"

run_lane() {
    local lane="$1"
    local log="$check_root/$lane.log"
    local err="$check_root/$lane.stderr"
    local binary="$VJ_ARTIFACT_ROOT/bin/vj"
    local run_command=("$binary" run "$fixture")

    if [[ "$lane" == "program" ]]; then
        local checked_program="$check_root/async-route.vjp"
        VJ_STDLIB_PATH="$repo_root/stdlib" \
            VJ_STDLIB_SEMANTIC_PACK="$pack_root/missing.vjsi" \
            VJ_STDLIB_MODULE_PACK_DIR="$pack_root/missing-pack" \
            VJ_RUN_CACHE_DIR="$run_root" \
            "$binary" build "$fixture" --emit program -o "$checked_program" \
            >"$log" 2>"$err"
        run_command=("$binary" run "$checked_program")
    fi

    local -a lane_env=(
        "VJ_ARTIFACT_ROOT=$VJ_ARTIFACT_ROOT"
        "VJ_STDLIB_PATH=$repo_root/stdlib"
        "VJ_STDLIB_SEMANTIC_PACK=$pack_root/missing.vjsi"
        "VJ_STDLIB_MODULE_PACK_DIR=$pack_root/missing-pack"
        "VJ_RUN_CACHE_DIR=$run_root"
    )
    if [[ "$lane" == "vm" ]]; then
        lane_env+=("VJ_NATIVE_INTEGRATED=0")
    fi
    env "${lane_env[@]}" "${run_command[@]}" >>"$log" 2>>"$err" &
    local server_pid=$!
    cleanup_lane() {
        kill -TERM "$server_pid" 2>/dev/null || true
        wait "$server_pid" 2>/dev/null || true
    }
    trap cleanup_lane RETURN

    local ready=0
    local readiness_deadline=$((SECONDS + 60))
    while (( SECONDS < readiness_deadline )); do
        if curl --noproxy '*' --silent --show-error --fail --max-time 1 \
            http://127.0.0.1:39234/async >"$check_root/$lane-ready.body" 2>/dev/null; then
            ready=1
            break
        fi
        sleep 0.05
    done
    if [[ "$ready" != 1 ]]; then
        echo "ERROR: $lane async route server did not become ready"
        return 1
    fi

    local success_body
    success_body="$(curl --noproxy '*' --silent --show-error --fail --max-time 2 \
        http://127.0.0.1:39234/async)"
    [[ "$success_body" == "ASYNC_OK" ]]

    local param_body="$check_root/$lane-param.body"
    local param_headers="$check_root/$lane-param.headers"
    local param_status_file="$check_root/$lane-param.status"
    curl --noproxy '*' --silent --show-error --max-time 2 \
        --dump-header "$param_headers" --output "$param_body" \
        --write-out "%{http_code}" -H 'X-Request-ID: continuation-gc-42' \
        http://127.0.0.1:39234/params/route-42 >"$param_status_file" &
    local param_pid=$!
    sleep 0.03
    local pressure_body
    pressure_body="$(curl --noproxy '*' --silent --show-error --fail --max-time 2 \
        http://127.0.0.1:39234/pressure)"
    [[ "$pressure_body" =~ ^([0-9]+):512$ ]]
    wait "$param_pid"
    local param_status
    param_status="$(cat "$param_status_file")"
    [[ "$param_status" == "201" ]]
    [[ "$(cat "$param_body")" == "route-42" ]]
    rg -iq '^X-Async-Param: route-42' "$param_headers"
    rg -iq '^X-Before-Await: continuation-gc-42' "$param_headers"
    rg -iq '^X-After-Await: continuation-gc-42' "$param_headers"

    local reject_body="$check_root/$lane-reject.body"
    local reject_status
    reject_status="$(curl --noproxy '*' --silent --show-error --max-time 2 \
        --output "$reject_body" --write-out "%{http_code}" \
        http://127.0.0.1:39234/reject)"
    [[ "$reject_status" == "500" ]]
    # The maintained std.http boundary deliberately exposes the product-level
    # error envelope. The legacy Express error code is not part of this
    # replacement fixture's contract.
    rg -q '^\{"error":"internal_error"\}$' "$reject_body"
}

run_lane vm
run_lane program

echo "VJ HTTP async route dispatch: source/program settlement, allocation pressure, continuation headers and rejection PASS"
