#!/usr/bin/env bash
set -euo pipefail

check_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "$check_script_dir/../../../lib/artifacts/require_root.sh"

repo_root="$(cd "$check_script_dir/../../../.." && pwd)"
fixture="$repo_root/vjblog/tests/integration/testAsyncRouteHttpServer.vj"
check_root="$(mktemp -d "${TMPDIR:-/tmp}/vjblog-async-route-http.XXXXXX")"
runtime_root="$check_root/runtime"
pack_root="$check_root/pack"
run_root="$check_root/run"
mkdir -p "$pack_root" "$run_root"
port="${VJBLOG_ASYNC_HTTP_PORT:-39428}"

cleanup_pid=""
cleanup() {
    trap - INT TERM EXIT
    if [[ -n "$cleanup_pid" ]] && kill -0 "$cleanup_pid" 2>/dev/null; then
        kill -TERM "$cleanup_pid" 2>/dev/null || true
        wait "$cleanup_pid" 2>/dev/null || true
    fi
    rm -rf "$check_root"
}
trap cleanup INT TERM EXIT

binary="$VJ_ARTIFACT_ROOT/bin/vj"

run_migration() {
    VJ_STDLIB_PATH="$repo_root/engine/stdlib" \
        VJ_STDLIB_SEMANTIC_PACK="$pack_root/missing.vjsi" \
        VJ_STDLIB_MODULE_PACK_DIR="$pack_root/missing-pack" \
        VJBLOG_PACKAGE_ROOT="$repo_root/vjblog" \
        VJBLOG_ROOT="$runtime_root" \
        VJBLOG_JWT_ALLOW_EPHEMERAL=1 \
        VJ_RUN_CACHE_DIR="$run_root/migrate" \
        "$binary" run "$repo_root/vjblog/migrate.vj" >"$check_root/migrate.log" 2>"$check_root/migrate.stderr"
}

run_lane() {
    local lane="$1"
    local log="$check_root/$lane.log"
    local stderr="$check_root/$lane.stderr"
    local -a lane_env=(
        "VJ_ARTIFACT_ROOT=$VJ_ARTIFACT_ROOT"
        "VJ_STDLIB_PATH=$repo_root/engine/stdlib"
        "VJ_STDLIB_SEMANTIC_PACK=$pack_root/missing.vjsi"
        "VJ_STDLIB_MODULE_PACK_DIR=$pack_root/missing-pack"
        "VJBLOG_PACKAGE_ROOT=$repo_root/vjblog"
        "VJBLOG_ROOT=$runtime_root"
        "VJBLOG_JWT_ALLOW_EPHEMERAL=1"
        "VJBLOG_PORT=$port"
        "VJ_RUN_CACHE_DIR=$run_root/$lane"
    )
    if [[ "$lane" == "vm" ]]; then
        lane_env+=("VJ_NATIVE_INTEGRATED=0")
    else
        # The maintained product emits a checked program artifact.  There is no
        # separate native executable lane in the component-runtime CLI; execute
        # the artifact through the same product owner used by `vj run`.
        local checked_artifact="$check_root/vjblog-async.vjp"
        local -a build_args=("$binary" build "$fixture" --emit program)
        if [[ "$lane" == "aot" ]]; then
            build_args+=(--aot)
        fi
        build_args+=(-o "$checked_artifact")
        env "${lane_env[@]}" "${build_args[@]}" \
            >"$check_root/program-build.log" 2>"$check_root/program-build.stderr"
        lane_env+=("VJ_NATIVE_INTEGRATED=1")
        env "${lane_env[@]}" "$binary" run "$checked_artifact" >"$log" 2>"$stderr" &
        cleanup_pid=$!
    fi
    if [[ "$lane" == "vm" ]]; then
        env "${lane_env[@]}" "$binary" run "$fixture" >"$log" 2>"$stderr" &
        cleanup_pid=$!
    fi

    local ready=0
    for _attempt in $(seq 1 480); do
        if curl --silent --show-error --noproxy '*' --connect-timeout 1 --max-time 2 \
            -o /dev/null -w '%{http_code}' "http://127.0.0.1:$port/health" | rg -q '^200$'; then
            ready=1
            break
        fi
        if ! kill -0 "$cleanup_pid" 2>/dev/null; then
            echo "$lane server exited before readiness" >&2
            return 1
        fi
        sleep 0.25
    done
    if [[ "$ready" != 1 ]]; then
        echo "$lane VJBlog async server did not become ready" >&2
        return 1
    fi

    local success_body="$check_root/$lane-success.body"
    curl --silent --show-error --noproxy '*' --fail --max-time 5 \
        -o "$success_body" "http://127.0.0.1:$port/api/runtime/async"
    rg -q '"route":"vjblog_async_success"' "$success_body"
    rg -q '"path":"/api/runtime/async"' "$success_body"

    local params_body="$check_root/$lane-params.body"
    curl --silent --show-error --noproxy '*' --fail --max-time 5 \
        -o "$params_body" "http://127.0.0.1:$port/api/runtime/params/alpha%2Fbeta/gamma%20delta"
    [[ "$(cat "$params_body")" == 'alpha/beta|gamma delta' ]]

    local malformed_status
    malformed_status="$(curl --silent --show-error --noproxy '*' --max-time 5 \
        -o "$check_root/$lane-malformed.body" -w '%{http_code}' \
        "http://127.0.0.1:$port/api/runtime/params/alpha%ZZ/beta")"
    [[ "$malformed_status" == "400" ]]

    local rejection_body="$check_root/$lane-rejection.body"
    local rejection_status
    rejection_status="$(curl --silent --show-error --noproxy '*' --max-time 5 \
        -o "$rejection_body" -w '%{http_code}' \
        "http://127.0.0.1:$port/api/runtime/async-reject")"
    [[ "$rejection_status" == "500" ]]
    rg -q '^\{"error":"internal_error"\}$' "$rejection_body"

    python3 - "$port" <<'PY'
import socket
import sys

port = int(sys.argv[1])
with socket.create_connection(("127.0.0.1", port), timeout=2) as client:
    client.sendall(
        b"GET /api/runtime/async-abort HTTP/1.1\r\n"
        b"Host: 127.0.0.1\r\n"
        b"Connection: close\r\n\r\n"
    )
PY
    local abort_health_body="$check_root/$lane-abort-health.body"
    curl --silent --show-error --noproxy '*' --fail --max-time 5 \
        -o "$abort_health_body" "http://127.0.0.1:$port/health"

    if rg -q 'VJBLOG_ASYNC_ABORT_LATE_COMMIT' "$log" "$stderr"; then
        echo "$lane aborted request continued to late commit" >&2
        return 1
    fi

    kill -TERM "$cleanup_pid" 2>/dev/null || true
    wait "$cleanup_pid" 2>/dev/null || true
    cleanup_pid=""
}

run_migration
run_lane vm
run_lane program
run_lane aot

echo "VJBlog async route HTTP: source/program/AOT parameter decoding, malformed path, rejection and abort cleanup PASS"
