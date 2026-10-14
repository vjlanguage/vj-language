#!/usr/bin/env bash
set -euo pipefail

check_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "$check_script_dir/../../lib/artifacts/require_root.sh"

repo_root="$(cd "$check_script_dir/../../.." && pwd)"
fixture="$repo_root/tests/express/nativeMiddlewarePlanServer.vj"
check_root="$(mktemp -d "${TMPDIR:-/tmp}/vj-http-middleware-plan.XXXXXX")"
server_pid=""

cleanup() {
    if [[ -n "$server_pid" ]] && kill -0 "$server_pid" 2>/dev/null; then
        kill "$server_pid" 2>/dev/null || true
        for _ in {1..20}; do
            if ! kill -0 "$server_pid" 2>/dev/null; then break; fi
            sleep 0.05
        done
        if kill -0 "$server_pid" 2>/dev/null; then kill -9 "$server_pid" 2>/dev/null || true; fi
        wait "$server_pid" 2>/dev/null || true
    fi
    rm -rf "$check_root"
}
trap cleanup EXIT

if lsof -nP -iTCP:39227 -sTCP:LISTEN >/dev/null; then
    echo "ERROR: port 39227 is already in use"
    exit 1
fi

"$VJ_ARTIFACT_ROOT/bin/vj" build --no-cache "$fixture" --emit exe --opt 2 -o "$check_root/server"
VJ_NATIVE_INTEGRATED=1 VJ_NATIVE_ROUTE_PLAN=1 VJ_NATIVE_ROUTE_PLAN_DEBUG=1 \
    "$check_root/server" >"$check_root/server.log" 2>&1 &
server_pid=$!

for _ in {1..80}; do
    if lsof -nP -iTCP:39227 -sTCP:LISTEN >/dev/null; then break; fi
    sleep 0.05
done
if ! lsof -nP -iTCP:39227 -sTCP:LISTEN >/dev/null; then
    echo "ERROR: native middleware-plan fixture did not become ready"
    exit 1
fi

curl --noproxy '*' --max-time 2 --fail --silent http://127.0.0.1:39227/fast >"$check_root/fast.json"
curl --noproxy '*' --max-time 2 --fail --silent http://127.0.0.1:39227/guarded >"$check_root/guarded-1.txt"
curl --noproxy '*' --max-time 2 --fail --silent http://127.0.0.1:39227/guarded >"$check_root/guarded-2.txt"
curl --noproxy '*' --max-time 2 --fail --silent http://127.0.0.1:39227/mixed >"$check_root/mixed.txt"
curl --noproxy '*' --max-time 2 --fail --silent http://127.0.0.1:39227/stopped >"$check_root/stopped.txt"
curl --noproxy '*' --max-time 2 --silent --output "$check_root/failed.json" \
    --write-out '%{http_code}' http://127.0.0.1:39227/failed >"$check_root/failed.status"
curl --noproxy '*' --max-time 2 --fail --silent -H 'X-Block: yes' \
    http://127.0.0.1:39227/header-gate >"$check_root/header-gate-blocked.txt"
curl --noproxy '*' --max-time 2 --fail --silent \
    http://127.0.0.1:39227/header-gate >"$check_root/header-gate-passed.txt"
curl --noproxy '*' --max-time 2 --fail --silent -H 'X-First-Block: yes' \
    -X POST http://127.0.0.1:39227/compound-frame-gate >"$check_root/compound-first-blocked.txt"
curl --noproxy '*' --max-time 2 --fail --silent -X POST -H 'X-Forwarded-Proto: https' \
    http://127.0.0.1:39227/compound-frame-gate >"$check_root/compound-passed.txt"
curl --noproxy '*' --max-time 2 --fail --silent -X POST \
    http://127.0.0.1:39227/compound-frame-gate >"$check_root/compound-insecure-blocked.txt"
curl --noproxy '*' --max-time 2 --fail --silent -X POST -H 'X-Forwarded-Proto: https' \
    -H 'Host: evil.example' \
    http://127.0.0.1:39227/compound-frame-gate >"$check_root/compound-hostname-blocked.txt"
curl --noproxy '*' --max-time 2 --fail --silent --data '12345' \
    http://127.0.0.1:39227/compound-frame-gate >"$check_root/compound-body-blocked.txt"
curl --noproxy '*' --max-time 2 --fail --silent -H 'X-Alias-Block: yes' \
    -X POST http://127.0.0.1:39227/compound-alias-gate >"$check_root/compound-alias-blocked.txt"
curl --noproxy '*' --max-time 2 --fail --silent --data '12345' \
    http://127.0.0.1:39227/compound-alias-gate >"$check_root/compound-alias-body-blocked.txt"
curl --noproxy '*' --max-time 2 --fail --silent -X POST \
    http://127.0.0.1:39227/compound-alias-gate >"$check_root/compound-alias-passed.txt"
curl --noproxy '*' --max-time 2 --fail --silent -X POST -H 'X-Forwarded-Proto: https' \
    http://127.0.0.1:39227/compound-alias-gate >"$check_root/compound-alias-secure-blocked.txt"
curl --noproxy '*' --max-time 2 --fail --silent --data '12345' \
    http://127.0.0.1:39227/body-probe >"$check_root/body-probe.txt"

[[ "$(<"$check_root/fast.json")" == '{"status":"ok"}' ]]
[[ "$(<"$check_root/guarded-1.txt")" == '1' ]]
[[ "$(<"$check_root/guarded-2.txt")" == '2' ]]
[[ "$(<"$check_root/stopped.txt")" == 'stopped' ]]
[[ "$(<"$check_root/failed.status")" == '418' ]]
[[ "$(<"$check_root/failed.json")" == '{"error":{"status":418,"message":"middleware rejected request","details":{}}}' ]]
[[ "$(<"$check_root/header-gate-blocked.txt")" == 'blocked' ]]
[[ "$(<"$check_root/header-gate-passed.txt")" == 'passed' ]]
[[ "$(<"$check_root/compound-first-blocked.txt")" == 'first blocked' ]]
[[ "$(<"$check_root/compound-passed.txt")" == 'passed' ]]
[[ "$(<"$check_root/compound-insecure-blocked.txt")" == 'insecure blocked' ]]
[[ "$(<"$check_root/compound-hostname-blocked.txt")" == 'hostname blocked' ]]
[[ "$(<"$check_root/compound-body-blocked.txt")" == 'body blocked' ]]
[[ "$(<"$check_root/compound-alias-blocked.txt")" == 'alias blocked' ]]
[[ "$(<"$check_root/compound-alias-body-blocked.txt")" == 'alias body blocked' ]]
[[ "$(<"$check_root/compound-alias-passed.txt")" == 'passed' ]]
[[ "$(<"$check_root/compound-alias-secure-blocked.txt")" == 'alias secure blocked' ]]
[[ "$(<"$check_root/body-probe.txt")" == '5' ]]

if ! rg -q 'route method=GET path=/fast .* frame=1' "$check_root/server.log"; then
    echo "ERROR: next-only global middleware did not preserve the fast route plan"
    exit 1
fi
if [[ "$(<"$check_root/mixed.txt")" != 'passed' ]] ||
   ! rg -q 'route method=GET path=/mixed .* frame=1' "$check_root/server.log" ||
   ! rg -q 'request method=GET uri=/mixed frame=1 entry=borrowed_frame' "$check_root/server.log"; then
    echo "ERROR: mixed managed-middleware/frame-handler route did not use the route plan"
    exit 1
fi
if ! rg -q 'route method=GET path=/stopped .* frame=1' "$check_root/server.log"; then
    echo "ERROR: response middleware did not enter the frame decision plan"
    exit 1
fi
if ! rg -q 'route method=GET path=/failed .* frame=1' "$check_root/server.log"; then
    echo "ERROR: error middleware did not enter the frame decision plan"
    exit 1
fi
if ! rg -q 'route method=GET path=/header-gate .* frame=1' "$check_root/server.log"; then
    echo "ERROR: conditional header middleware did not enter the frame decision plan"
    exit 1
fi
if ! rg -q 'route method=POST path=/compound-frame-gate .* frame=1' "$check_root/server.log"; then
    echo "ERROR: compound frame middleware did not enter the frame decision plan"
    exit 1
fi
if ! rg -q 'route method=POST path=/compound-alias-gate .* frame=1' "$check_root/server.log"; then
    echo "ERROR: aliased compound frame middleware did not enter the frame decision plan"
    exit 1
fi

echo "VJ native HTTP middleware plan: PASS"
