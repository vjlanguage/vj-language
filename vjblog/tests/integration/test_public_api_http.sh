#!/usr/bin/env bash
set -euo pipefail

selected_case="${VJBLOG_GA_CASE:-}"
case "$selected_case" in
    readiness|health-recovery|posts-collection|request-id-ascii-limit|request-id-oversized|request-id-invalid|unknown-route|search-query-required|method-rejected|cors-preflight) ;;
    *) echo "VJBLOG_GA_CASE must select one public API HTTP scenario" >&2; exit 2 ;;
esac

artifact_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "$artifact_script_dir/../../../scripts/lib/artifacts/require_root.sh"

# Real HTTP coverage for the separated vjblog API entrypoint.
# The in-process publicReadApiContract.vj test remains useful for payload
# detail; this script proves the actual listener, HTTP headers, status codes,
# readiness, and explicit CORS behavior.

REPO_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../.." && pwd)"
if [[ -n "${VJ_CANDIDATE_BIN:-}" ]]; then
    VJ_BIN="$VJ_CANDIDATE_BIN"
elif [[ "$VJ_ARTIFACT_ROOT" = /* ]]; then
    VJ_BIN="$VJ_ARTIFACT_ROOT/bin/vj"
else
    VJ_BIN="$REPO_ROOT/$VJ_ARTIFACT_ROOT/bin/vj"
fi
APP="$REPO_ROOT/vjblog/api.vj"
RUN_ROOT="$(mktemp -d "${TMPDIR:-/tmp}/vjblog-api-http.XXXXXX")"
RUNTIME_ROOT="$RUN_ROOT/runtime"
LOG="$RUN_ROOT/server.log"
MIGRATE_LOG="$RUN_ROOT/migrate.log"
HEADERS="$RUN_ROOT/headers"
BODY="$RUN_ROOT/body"
PORT="${VJBLOG_HTTP_PORT:-3317}"
BASE="http://127.0.0.1:${PORT}"
SERVER_PID=""

pass() { echo "[PASS] $1"; }
fail() {
    echo "[FAIL] $1" >&2
    if [[ -s "$HEADERS" ]]; then
        cat "$HEADERS" >&2
    fi
    cat "$LOG" >&2 || true
    exit 1
}

select_available_port() {
    local attempt candidate
    for attempt in $(seq 1 8); do
        candidate="$(python3 - <<'PY'
import socket
with socket.socket(socket.AF_INET, socket.SOCK_STREAM) as probe:
    probe.bind(("127.0.0.1", 0))
    print(probe.getsockname()[1])
PY
)"
        if ! lsof -ti:"$candidate" >/dev/null 2>&1; then
            PORT="$candidate"
            BASE="http://127.0.0.1:${PORT}"
            return 0
        fi
    done
    fail "could not select an unused HTTP port after 8 attempts"
}

assert_status() {
    local expected="$1" name="$2"
    grep -Eiq "^HTTP/[0-9.]+ ${expected}" "$HEADERS" || fail "$name — expected HTTP $expected"
    pass "$name (HTTP $expected)"
}

assert_header() {
    local pattern="$1" name="$2"
    grep -Eiq "^${pattern}" "$HEADERS" || fail "$name — missing header ${pattern}"
    pass "$name"
}

assert_no_header() {
    local pattern="$1" name="$2"
    if grep -Eiq "^${pattern}" "$HEADERS"; then
        fail "$name — unexpected header ${pattern}"
    fi
    pass "$name"
}

assert_body() {
    local needle="$1" name="$2"
    grep -qF "$needle" "$BODY" || fail "$name — body missing ${needle}"
    pass "$name"
}

stop_server() {
    if [[ -n "$SERVER_PID" ]] && kill -0 "$SERVER_PID" 2>/dev/null; then
        local server_pgid
        server_pgid="$(ps -p "$SERVER_PID" -o pgid= | tr -d ' ')"
        if [[ "$server_pgid" == "$SERVER_PID" ]]; then
            kill -TERM -- "-$server_pgid" 2>/dev/null || true
        else
            kill -TERM "$SERVER_PID" 2>/dev/null || true
        fi
        for _ in $(seq 1 20); do
            if ! kill -0 "$SERVER_PID" 2>/dev/null; then break; fi
            sleep 0.1
        done
        if kill -0 "$SERVER_PID" 2>/dev/null; then
            if [[ "$server_pgid" == "$SERVER_PID" ]]; then
                kill -KILL -- "-$server_pgid" 2>/dev/null || true
            else
                kill -KILL "$SERVER_PID" 2>/dev/null || true
            fi
        fi
        wait "$SERVER_PID" 2>/dev/null || true
    fi
    SERVER_PID=""
}

cleanup() {
    stop_server
    rm -rf "$RUN_ROOT"
}
trap cleanup EXIT INT TERM

start_server() {
    local cors_origin="$1"
    if lsof -ti:"$PORT" >/dev/null 2>&1; then
        select_available_port || return 1
    fi
    : > "$LOG"
    VJ_RUN_CACHE=0 VJ_RUN_CACHE_DIR="$RUN_ROOT/api-cache" VJ_RUN_USE_ADJACENT_ARTIFACT=0 \
        VJ_DISABLE_INSTALLED_PACKAGES=1 \
        VJ_ENV=development VJBLOG_JWT_ALGORITHM=EdDSA VJBLOG_JWT_ALLOW_EPHEMERAL=1 \
        VJBLOG_ROOT="$RUNTIME_ROOT" VJBLOG_PORT="$PORT" VJBLOG_CORS_ORIGIN="$cors_origin" \
        python3 - "$VJ_BIN" run "$APP" >"$LOG" 2>&1 <<'PY' &
import os
import sys
os.setsid()
os.execvpe(sys.argv[1], sys.argv[1:], os.environ)
PY
    SERVER_PID=$!
    # A clean-machine or cold-cache run may compile the full API dependency
    # graph before the listener starts. Keep readiness bounded, but do not
    # mistake that expected first-run work for an HTTP startup failure.
    local deadline=$((SECONDS + 120))
    while (( SECONDS < deadline )); do
        if curl --silent --show-error --noproxy '*' --connect-timeout 1 --max-time 2 \
            --dump-header "$HEADERS" --output "$BODY" "$BASE/health" 2>/dev/null; then
            if grep -Eiq '^HTTP/[0-9.]+ 200' "$HEADERS"; then
                return 0
            fi
        fi
        if ! kill -0 "$SERVER_PID" 2>/dev/null; then
            fail "API process exited before becoming ready"
        fi
        if grep -Fq 'Runtime error:' "$LOG"; then
            fail "API runtime failed before becoming ready"
        fi
        sleep 0.25
    done
    fail "API did not become ready within 120 seconds"
}

run_migration() {
    VJ_RUN_CACHE=0 VJ_RUN_CACHE_DIR="$RUN_ROOT/migrate-cache" VJ_RUN_USE_ADJACENT_ARTIFACT=0 \
        VJ_DISABLE_INSTALLED_PACKAGES=1 VJ_ENV=development VJBLOG_ROOT="$RUNTIME_ROOT" \
        VJBLOG_PACKAGE_ROOT="$REPO_ROOT/vjblog" "$VJ_BIN" run "$REPO_ROOT/vjblog/migrate.vj" \
        >"$MIGRATE_LOG" 2>&1 || fail "vjblog migration failed"
    grep -Fq 'VJBlog schema ready:' "$MIGRATE_LOG" || fail "vjblog migration did not report schema readiness"
}

request() {
    : > "$HEADERS"
    : > "$BODY"
    curl --silent --show-error --noproxy '*' --connect-timeout 2 --max-time 10 \
        --dump-header "$HEADERS" --output "$BODY" "$@" || fail "HTTP request failed: $*"
}

echo "=========================================="
echo " vjblog public API real HTTP integration ($selected_case)"
echo "=========================================="
run_migration
start_server ""

case_root="$REPO_ROOT/vjblog/tests/integration/publicApiHttpCases"
run_case() {
    local case_id="$1"
    # shellcheck source=/dev/null
    source "$case_root/$case_id.sh"
    run_selected_case
}

run_case "$selected_case"

echo "real HTTP API integration passed: $selected_case"
