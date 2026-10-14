#!/usr/bin/env bash
set -euo pipefail

check_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "$check_script_dir/../../lib/artifacts/require_root.sh"

repo_root="$(cd "$check_script_dir/../../.." && pwd)"
fixture="$repo_root/tests/express/nativeErrorNextServer.vj"
check_root="$(mktemp -d "${TMPDIR:-/tmp}/vj-native-error-next.XXXXXX")"
server_pid=""
ready="0"

cleanup() {
    if [[ -n "$server_pid" ]] && kill -0 "$server_pid" 2>/dev/null; then
        kill "$server_pid" 2>/dev/null || true
        wait "$server_pid" 2>/dev/null || true
    fi
    rm -rf "$check_root"
}
trap cleanup EXIT

if lsof -nP -iTCP:39230 -sTCP:LISTEN >/dev/null; then
    echo "ERROR: port 39230 is already in use"
    exit 1
fi

"$VJ_ARTIFACT_ROOT/bin/vj" build --no-cache "$fixture" --emit exe --opt 2 \
    -o "$check_root/server"
VJ_NATIVE_INTEGRATED=1 VJ_NATIVE_ROUTE_PLAN=1 VJ_NATIVE_ROUTE_PLAN_DEBUG=1 \
    "$check_root/server" >"$check_root/server.log" 2>&1 &
server_pid=$!

for _ in {1..120}; do
    if lsof -nP -a -p "$server_pid" -iTCP:39230 -sTCP:LISTEN >/dev/null; then
        ready="1"
        break
    fi
    if ! kill -0 "$server_pid" 2>/dev/null; then
        echo "ERROR: native error-next fixture exited before readiness"
        sed -n '1,240p' "$check_root/server.log"
        exit 1
    fi
    sleep 0.05
done

if [[ "$ready" != "1" ]]; then
    echo "ERROR: native error-next fixture did not become ready with HTTP 429"
    sed -n '1,240p' "$check_root/server.log"
    exit 1
fi

curl --noproxy '*' --max-time 2 --silent --show-error \
    -o "$check_root/body" -w '%{http_code}' \
    http://127.0.0.1:39230/reject >"$check_root/status"

[[ "$(<"$check_root/status")" == "429" ]]
rg -q '"status":429' "$check_root/body"
rg -q '"code":"RATE_LIMITED"' "$check_root/body"
rg -q '"errorNextCalls":1' "$check_root/body"
if rg -q '^hello$' "$check_root/body"; then
    echo "ERROR: error-next middleware fell through to the route handler"
    sed -n '1,120p' "$check_root/body"
    exit 1
fi

kill "$server_pid" 2>/dev/null || true
wait "$server_pid" 2>/dev/null || true
server_pid=""

rg -q 'app middleware end decision=2' "$check_root/server.log"
rg -q 'managed_middleware' "$check_root/server.log"

echo "VJ native error-next contract: PASS"
