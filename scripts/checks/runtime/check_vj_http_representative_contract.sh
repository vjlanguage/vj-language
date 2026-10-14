#!/usr/bin/env bash
set -euo pipefail

check_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "$check_script_dir/../../lib/artifacts/require_root.sh"

repo_root="$(cd "$check_script_dir/../../.." && pwd)"
fixture="$repo_root/benchmarks/http/vjExpressBenchmarkServer.vj"
check_root="$(mktemp -d "${TMPDIR:-/tmp}/vj-http-representative-contract.XXXXXX")"
run_root="$(mktemp -d "${TMPDIR:-/tmp}/vj-http-representative-run.XXXXXX")"
pack_root="$(mktemp -d "${TMPDIR:-/tmp}/vj-http-representative-pack.XXXXXX")"
port="${VJ_HTTP_REPRESENTATIVE_PORT:-39222}"
binary="$VJ_ARTIFACT_ROOT/bin/vj"
server_pid=""

cleanup() {
    trap - INT TERM EXIT
    if [[ -n "$server_pid" ]] && kill -0 "$server_pid" 2>/dev/null; then
        kill -TERM "$server_pid" 2>/dev/null || true
        wait "$server_pid" 2>/dev/null || true
    fi
    rm -rf "$check_root" "$run_root" "$pack_root"
}
trap cleanup INT TERM EXIT

run_lane() {
    local lane="$1"
    local log="$check_root/$lane.log"
    local stderr="$check_root/$lane.stderr"
    local -a command=("$binary" run "$fixture")
    local -a environment=(
        "VJ_ARTIFACT_ROOT=$VJ_ARTIFACT_ROOT"
        "VJ_STDLIB_PATH=$repo_root/engine/stdlib"
        "VJ_STDLIB_SEMANTIC_PACK=$pack_root/missing.vjsi"
        "VJ_STDLIB_MODULE_PACK_DIR=$pack_root/missing-pack"
        "VJ_RUN_CACHE_DIR=$run_root/$lane"
        "BENCHMARK_PORT=$port"
    )

    if [[ "$lane" == "program" || "$lane" == "aot" ]]; then
        local program="$check_root/representative.vjp"
        local -a build_flags=("$binary" build "$fixture")
        if [[ "$lane" == "aot" ]]; then
            build_flags+=(--aot)
        fi
        build_flags+=(--emit program -o "$program")
        env "${environment[@]}" "${build_flags[@]}" \
            >"$check_root/program-build.log" 2>"$check_root/program-build.stderr"
        command=("$binary" run "$program")
    else
        environment+=("VJ_NATIVE_INTEGRATED=0")
    fi

    env "${environment[@]}" "${command[@]}" >"$log" 2>"$stderr" &
    server_pid=$!
    local ready=0
    for _attempt in $(seq 1 200); do
        if curl --noproxy '*' --silent --show-error --fail --max-time 1 \
            "http://127.0.0.1:$port/health" >"$check_root/$lane-ready.body" 2>/dev/null; then
            ready=1
            break
        fi
        if ! kill -0 "$server_pid" 2>/dev/null; then
            echo "$lane representative HTTP server exited before readiness" >&2
            return 1
        fi
        sleep 0.05
    done
    if [[ "$ready" != 1 ]]; then
        echo "$lane representative HTTP server did not become ready" >&2
        return 1
    fi

    [[ "$(cat "$check_root/$lane-ready.body")" == '{"status":"ok"}' ]]

    local item_headers="$check_root/$lane-item.headers"
    local item_body="$check_root/$lane-item.body"
    local item_status
    item_status="$(curl --noproxy '*' --silent --show-error --max-time 2 \
        --dump-header "$item_headers" --output "$item_body" --write-out '%{http_code}' \
        "http://127.0.0.1:$port/api/items/42")"
    [[ "$item_status" == 200 ]]
    [[ "$(cat "$item_body")" == '{"id":"42","status":"ok"}' ]]
    rg -qi '^Content-Length: 25' "$item_headers"

    local echo_body="$check_root/$lane-echo.body"
    local echo_status
    echo_status="$(curl --noproxy '*' --silent --show-error --max-time 2 \
        --header 'content-type: application/json' --data '{"name":"vj"}' \
        --output "$echo_body" --write-out '%{http_code}' \
        "http://127.0.0.1:$port/api/echo")"
    [[ "$echo_status" == 200 ]]
    [[ "$(cat "$echo_body")" == '{"echo":"vj","status":"ok"}' ]]

    local invalid_body="$check_root/$lane-invalid.body"
    local invalid_status
    invalid_status="$(curl --noproxy '*' --silent --show-error --max-time 2 \
        --header 'content-type: application/json' --data '{"name":' \
        --output "$invalid_body" --write-out '%{http_code}' \
        "http://127.0.0.1:$port/api/echo")"
    [[ "$invalid_status" == 400 ]]
    [[ "$(cat "$invalid_body")" == '{"error":"invalid_request"}' ]]

    local unknown_body="$check_root/$lane-unknown.body"
    local unknown_status
    unknown_status="$(curl --noproxy '*' --silent --show-error --max-time 2 \
        --output "$unknown_body" --write-out '%{http_code}' \
        "http://127.0.0.1:$port/no-such")"
    [[ "$unknown_status" == 404 ]]
    [[ "$(cat "$unknown_body")" == "not found" ]]

    local method_body="$check_root/$lane-method.body"
    local method_status
    method_status="$(curl --noproxy '*' --silent --show-error --max-time 2 \
        --request POST --output "$method_body" --write-out '%{http_code}' \
        "http://127.0.0.1:$port/health")"
    [[ "$method_status" == 405 ]]
    [[ "$(cat "$method_body")" == "method not allowed" ]]

    kill -TERM "$server_pid" 2>/dev/null || true
    wait "$server_pid" 2>/dev/null || true
    server_pid=""
}

run_lane source
run_lane program
run_lane aot

echo "VJ representative HTTP contract: source/program/AOT JSON, invalid input, route errors and shutdown PASS"
