#!/usr/bin/env bash
set -euo pipefail

check_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "$check_script_dir/../../lib/artifacts/require_root.sh"

repo_root="$(cd "$check_script_dir/../../.." && pwd)"
fixture="$repo_root/tests/express/nativeErrorFrameServer.vj"
check_root="$(mktemp -d "${TMPDIR:-/tmp}/vj-native-error-frame.XXXXXX")"
server_pid=""

cleanup() {
    if [[ -n "$server_pid" ]] && kill -0 "$server_pid" 2>/dev/null; then
        kill "$server_pid" 2>/dev/null || true
        wait "$server_pid" 2>/dev/null || true
    fi
    rm -rf "$check_root"
}
trap cleanup EXIT

if lsof -nP -iTCP:39229 -sTCP:LISTEN >/dev/null; then
    echo "ERROR: port 39229 is already in use"
    exit 1
fi

"$VJ_ARTIFACT_ROOT/bin/vj" build --no-cache "$fixture" --emit exe --opt 2 \
    -o "$check_root/server"
VJ_NATIVE_INTEGRATED=1 VJ_NATIVE_ROUTE_PLAN=1 VJ_NATIVE_ROUTE_PLAN_DEBUG=1 VJ_HTTP_PROFILE=1 \
    "$check_root/server" >"$check_root/server.log" 2>&1 &
server_pid=$!

for _ in {1..120}; do
    if curl --noproxy '*' --max-time 2 --silent --show-error \
        -o /dev/null -w '%{http_code}' http://127.0.0.1:39229/hello | rg -q '^200$'; then
        break
    fi
    if ! kill -0 "$server_pid" 2>/dev/null; then
        echo "ERROR: native error-frame fixture exited before readiness"
        sed -n '1,240p' "$check_root/server.log"
        exit 1
    fi
    sleep 0.05
done

curl --noproxy '*' --max-time 2 --silent --show-error \
    -o "$check_root/hello.body" http://127.0.0.1:39229/hello
curl --noproxy '*' --max-time 2 --silent --show-error \
    -o "$check_root/missing.body" -w '%{http_code}' \
    http://127.0.0.1:39229/missing >"$check_root/missing.status"
curl --noproxy '*' --max-time 2 --silent --show-error -X POST \
    -o "$check_root/method.body" -w '%{http_code}' \
    http://127.0.0.1:39229/hello >"$check_root/method.status"
curl --noproxy '*' --max-time 2 --silent --show-error \
    -o "$check_root/failure.body" -w '%{http_code}' \
    http://127.0.0.1:39229/failure >"$check_root/failure.status"
curl --noproxy '*' --max-time 2 --silent --show-error \
    -o "$check_root/middleware-failure.body" -w '%{http_code}' \
    http://127.0.0.1:39229/middleware-failure >"$check_root/middleware-failure.status"

[[ "$(<"$check_root/hello.body")" == "hello" ]]
[[ "$(<"$check_root/missing.status")" == "404" ]]
[[ "$(<"$check_root/method.status")" == "405" ]]
[[ "$(<"$check_root/failure.status")" == "500" ]]
[[ "$(<"$check_root/middleware-failure.status")" == "500" ]]
rg -q '"code":"NOT_FOUND"' "$check_root/missing.body"
rg -q '"message":"Cannot find /missing"' "$check_root/missing.body"
rg -q '"code":"METHOD_NOT_ALLOWED"' "$check_root/method.body"
rg -q '"allowed_methods":\[' "$check_root/method.body"
rg -q '"GET"' "$check_root/method.body"
rg -q '"HEAD"' "$check_root/method.body"
rg -q '"OPTIONS"' "$check_root/method.body"
rg -q '"status":500' "$check_root/failure.body"
rg -q '"code":"INTERNAL_ERROR"' "$check_root/failure.body"
rg -q '"brokenErrorCalls":1' "$check_root/failure.body"
rg -q '"code":"INTERNAL_ERROR"' "$check_root/middleware-failure.body"

kill "$server_pid" 2>/dev/null || true
wait "$server_pid" 2>/dev/null || true
server_pid=""

rg -q 'request method=GET uri=/missing frame=1 entry=error_frame error_fast_path=1 status=404' \
    "$check_root/server.log"
rg -q 'request method=POST uri=/hello frame=1 entry=error_frame error_fast_path=1 status=405' \
    "$check_root/server.log"
rg -q 'managed_materializations=[1-9][0-9]*' "$check_root/server.log"
rg -q 'request method=GET uri=/middleware-failure frame=0 entry=managed_aggregate' \
    "$check_root/server.log"
rg -q 'middleware dispatch failure handled=1 sink_state=2' "$check_root/server.log"

echo "VJ native error-frame contract: PASS"
