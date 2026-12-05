#!/usr/bin/env bash
set -euo pipefail

check_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
repo_root="$(cd "$check_dir/../../.." && pwd)"
artifact_root="${VJ_ARTIFACT_ROOT:-$(cd "$repo_root" && scripts/lib/artifacts/resolve_root.sh)}"
binary="$artifact_root/bin/vj"
fixture="$repo_root/benchmarks/http/vjExpressMiddlewareBenchmarkServer.vj"
work_root="$(mktemp -d "${TMPDIR:-/tmp}/vj-http-middleware.XXXXXX")"

run_lane() (
    local lane="$1" port="$2"
    local command=("$binary" run "$fixture")
    local log="$work_root/$lane.log" err="$work_root/$lane.stderr"
    if [[ "$lane" == "program" ]]; then
        local program="$work_root/$lane.vjp"
        VJ_ARTIFACT_ROOT="$artifact_root" VJ_ENV=test BENCHMARK_PORT="$port" "$binary" build "$fixture" --emit program -o "$program" >"$log" 2>"$err"
        command=("$binary" run "$program")
    fi
    VJ_ARTIFACT_ROOT="$artifact_root" VJ_ENV=test BENCHMARK_PORT="$port" "${command[@]}" >>"$log" 2>>"$err" &
    local pid=$! ready=0
    trap 'kill -TERM "$pid" 2>/dev/null || true; wait "$pid" || true' EXIT
    for _ in $(seq 1 120); do
        if curl --noproxy '*' --silent --show-error --fail --max-time 1 "http://127.0.0.1:$port/health" >"$work_root/$lane-health" 2>/dev/null; then
            ready=1; break
        fi
        sleep 0.05
    done
    if [[ "$ready" != 1 ]]; then
        cat "$log" "$err" >&2 || true
        return 1
    fi
    [[ "$(cat "$work_root/$lane-health")" == '{"status":"ok"}' ]]
    local response="$work_root/$lane-response" http_status
    http_status="$(curl --noproxy '*' --silent --show-error --max-time 2 --output "$response" \
        --write-out '%{http_code}' -H 'content-type: application/json' \
        --data '{"name":"vj"}' "http://127.0.0.1:$port/api/echo")"
    [[ "$http_status" == 200 ]]
    grep -q '"echo":"vj"' "$response"
    local method_headers="$work_root/$lane-method-headers"
    http_status="$(curl --noproxy '*' --silent --show-error --max-time 2 --output /dev/null \
        --dump-header "$method_headers" --write-out '%{http_code}' -X PUT \
        "http://127.0.0.1:$port/api/echo")"
    [[ "$http_status" == 405 ]]
    tr -d '\r' <"$method_headers" | rg -qi '^allow: POST$'
)

run_lane source 39235
run_lane program 39236
printf '%s\n' 'VJ HTTP middleware contract: source/program captured middleware and response dispatch PASS'
