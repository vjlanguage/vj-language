#!/usr/bin/env bash
artifact_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "$artifact_script_dir/../../../scripts/lib/artifacts/require_root.sh"
set -euo pipefail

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
        fail "port $PORT is already in use"
    fi
    : > "$LOG"
    VJ_RUN_CACHE=0 VJ_RUN_CACHE_DIR="$RUN_ROOT/api-cache" VJ_RUN_USE_ADJACENT_ARTIFACT=0 \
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
    VJ_RUN_CACHE=0 VJ_RUN_CACHE_DIR="$RUN_ROOT/migrate-cache" VJ_RUN_USE_ADJACENT_ARTIFACT=0 VJ_ENV=development VJBLOG_ROOT="$RUNTIME_ROOT" \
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
echo " vjblog public API real HTTP integration"
echo "=========================================="

run_migration
start_server ""

request -H "X-Request-ID: live-health-001" "$BASE/health"
assert_status 200 "GET /health readiness"
assert_body '"status":"ok"' "GET /health reports readiness"
assert_header 'X-Request-ID: live-health-001' "GET /health echoes request id"
assert_header 'X-Content-Type-Options: nosniff' "GET /health sends nosniff"
assert_no_header 'Access-Control-Allow-Origin:' "same-origin API does not enable CORS by default"

mv "$RUNTIME_ROOT/media/derived" "$RUNTIME_ROOT/media/derived.saved"
request "$BASE/health"
assert_status 500 "GET /health rejects a missing required directory"
assert_body '"derived_dir_ready":false' "GET /health reports a missing required directory"
mv "$RUNTIME_ROOT/media/derived.saved" "$RUNTIME_ROOT/media/derived"

mv "$RUNTIME_ROOT/media/derived" "$RUNTIME_ROOT/media/derived.saved"
: > "$RUNTIME_ROOT/media/derived"
request "$BASE/health"
assert_status 500 "GET /health rejects a file in place of a directory"
assert_body '"derived_dir_ready":false' "GET /health reports a non-directory path"
rm "$RUNTIME_ROOT/media/derived"
mv "$RUNTIME_ROOT/media/derived.saved" "$RUNTIME_ROOT/media/derived"

request "$BASE/health"
assert_status 200 "GET /health recovers after directory restoration"

request -H "X-Request-ID: live-posts-001" "$BASE/api/posts"
assert_status 200 "GET /api/posts"
assert_body '"items":[' "GET /api/posts returns a collection"
assert_header 'X-Request-ID: live-posts-001' "GET /api/posts echoes request id"
assert_header 'Cache-Control: no-store, max-age=0, must-revalidate' "GET /api/posts disables session-sensitive caching"

request -H "X-Request-ID: live-error-001" "$BASE/api/does-not-exist"
assert_status 404 "unknown API route"
assert_body '"error":"not_found"' "unknown API route returns stable error"
assert_header 'X-Request-ID: live-error-001' "API error echoes request id"
assert_header 'Content-Type: application/json; charset=utf-8' "API error sends JSON content type"
assert_header 'Cache-Control: no-store, max-age=0, must-revalidate' "API error disables cached authentication failures"

request "$BASE/api/search"
assert_status 400 "GET /api/search rejects missing query"
assert_body '"error":"invalid_query"' "GET /api/search returns invalid_query"

request -X POST "$BASE/api/posts"
assert_status 405 "API rejects unsupported methods"
assert_body '"error":"method_not_allowed"' "unsupported method returns stable error"

stop_server
start_server "https://frontend.example.test"

request -X OPTIONS -H "Origin: https://frontend.example.test" "$BASE/api/posts"
assert_status 204 "CORS preflight"
assert_header 'Access-Control-Allow-Origin: https://frontend.example.test' "CORS allows only configured origin"
assert_no_header 'Access-Control-Allow-Credentials:' "CORS does not enable ambient cookie credentials"
assert_header 'Access-Control-Allow-Methods: GET, POST, PATCH, DELETE, OPTIONS' "CORS advertises API mutation methods"
assert_header 'Access-Control-Allow-Headers: Accept, Content-Type, Authorization, X-Request-ID' "CORS permits the Bearer Authorization header"

echo "real HTTP API integration passed"
