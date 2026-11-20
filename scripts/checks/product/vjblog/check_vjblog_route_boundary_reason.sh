#!/usr/bin/env bash
set -euo pipefail

repo_root="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../../.." && pwd)"
package_root="${VJBLOG_PACKAGE_ROOT:-$repo_root/vjblog}"
artifact_root="${VJ_ARTIFACT_ROOT:-}"
if [[ -z "$artifact_root" ]]; then
    echo "VJ_ARTIFACT_ROOT is required" >&2
    exit 1
fi

api_binary="${VJBLOG_API_BINARY:-$repo_root/vjblog/.vjbuild/api}"
migration_binary="${VJBLOG_MIGRATE_BINARY:-$repo_root/vjblog/.vjbuild/migrate}"
vj_binary="$artifact_root/bin/vj"
if [[ ! -f "$api_binary" || ! -f "$migration_binary" || ! -x "$vj_binary" ]]; then
    echo "VJBlog native API and migration artifacts are required" >&2
    echo "Run: VJ_ARTIFACT_ROOT=$artifact_root npm --prefix vjblog run build:api" >&2
    exit 1
fi

check_root="$(mktemp -d "${TMPDIR:-/tmp}/vjblog-route-boundary-check.XXXXXX")"
log_file="$check_root/server.log"
body_file="$check_root/posts.json"
missing_body_file="$check_root/missing.json"
method_body_file="$check_root/method.json"
missing_status_file="$check_root/missing.status"
method_status_file="$check_root/method.status"
port="${VJBLOG_BOUNDARY_CHECK_PORT:-3197}"
cleanup() {
    if [[ -n "${api_pid:-}" ]] && kill -0 "$api_pid" 2>/dev/null; then
        kill "$api_pid" 2>/dev/null || true
    fi
    wait "${api_pid:-}" 2>/dev/null || true
    rm -rf "$check_root"
}
trap cleanup EXIT

VJBLOG_PACKAGE_ROOT="$package_root" VJBLOG_ROOT="$check_root/root" VJBLOG_PORT="$port" VJ_ENV=development \
    VJ_NATIVE_ROUTE_PLAN_DEBUG=1 "$vj_binary" run "$migration_binary"
VJBLOG_PACKAGE_ROOT="$package_root" VJBLOG_ROOT="$check_root/root" VJBLOG_PORT="$port" VJ_ENV=development \
    VJ_NATIVE_ROUTE_PLAN_DEBUG=1 VJ_HTTP_PROFILE=1 VJ_NATIVE_ASYNC_TRACE=1 \
    "$vj_binary" run "$api_binary" >"$log_file" 2>&1 &
api_pid=$!

ready=false
for _ in $(seq 1 300); do
    status="$(curl --silent --show-error --noproxy '*' --connect-timeout 0.1 \
        --max-time 0.2 -o /dev/null -w '%{http_code}' \
        "http://127.0.0.1:$port/health" || true)"
    if [[ "$status" == "200" ]]; then
        ready=true
        break
    fi
    if ! kill -0 "$api_pid" 2>/dev/null; then
        break
    fi
    sleep 0.1
done
if [[ "$ready" != true ]]; then
    sed -n '1,220p' "$log_file"
    exit 1
fi

curl --silent --show-error --noproxy '*' \
    "http://127.0.0.1:$port/api/posts?page=1&pageSize=3" >"$body_file"
curl --silent --show-error --noproxy '*' \
    -o "$missing_body_file" -w '%{http_code}' \
    "http://127.0.0.1:$port/api/does-not-exist" >"$missing_status_file"
curl --silent --show-error --noproxy '*' -X POST \
    -o "$method_body_file" -w '%{http_code}' \
    "http://127.0.0.1:$port/api/posts" >"$method_status_file"

# The profile aggregate is emitted by the server-stop path. Stop the live
# process before checking the counters so this gate observes the complete
# request sample rather than a partial log.
kill "$api_pid" 2>/dev/null || true
wait "$api_pid" 2>/dev/null || true
api_pid=""

if rg -n 'Phase 1:|Semantic analysis|Compiling to native|Module bytecode cache' "$log_file"; then
    echo "checked-package launch unexpectedly re-entered compilation" >&2
    exit 1
fi

if ! rg -q '"items":\[' "$body_file" ||
   ! rg -q '"page":"1"' "$body_file" ||
   ! rg -q '"total_items":"1"' "$body_file"; then
    sed -n '1,120p' "$body_file"
    exit 1
fi

if [[ "$(<"$missing_status_file")" != "404" ]] ||
   ! rg -q '"error":"not_found"' "$missing_body_file" ||
   [[ "$(<"$method_status_file")" != "405" ]] ||
   ! rg -q '"error":"method_not_allowed"' "$method_body_file"; then
    sed -n '1,120p' "$missing_body_file"
    sed -n '1,120p' "$method_body_file"
    exit 1
fi

echo "VJBlog route boundary: PASS (checked-package success, 404, and 405 responses)"
