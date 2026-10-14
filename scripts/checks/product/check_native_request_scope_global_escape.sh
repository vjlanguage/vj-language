#!/usr/bin/env bash
set -euo pipefail

check_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "$check_script_dir/../../lib/artifacts/require_root.sh"

repo_root="$(cd "$check_script_dir/../../.." && pwd)"
fixture="$repo_root/tests/express/requestScopeGlobalEscapeServer.vj"
check_root="$(mktemp -d "${TMPDIR:-/tmp}/vj-request-scope-global-escape.XXXXXX")"
server_pid=""

cleanup() {
    if [[ -n "$server_pid" ]] && kill -0 "$server_pid" 2>/dev/null; then
        kill "$server_pid" 2>/dev/null || true
        wait "$server_pid" 2>/dev/null || true
    fi
    rm -rf "$check_root"
}
trap cleanup EXIT

if lsof -nP -iTCP:39223 -sTCP:LISTEN >/dev/null; then
    echo "ERROR: port 39223 is already in use"
    exit 1
fi

"$VJ_ARTIFACT_ROOT/bin/vj" build "$fixture" --emit exe --opt 2 -o "$check_root/server"
VJ_NATIVE_INTEGRATED=1 VJ_NATIVE_ROUTE_PLAN=0 VJ_HTTP_PROFILE=1 \
    "$check_root/server" >"$check_root/server.log" 2>&1 &
server_pid=$!

for _ in {1..80}; do
    if lsof -nP -iTCP:39223 -sTCP:LISTEN >/dev/null; then
        break
    fi
    sleep 0.05
done

curl --max-time 2 --fail --silent http://127.0.0.1:39223/retain >"$check_root/retain.json"
curl --max-time 2 --fail --silent http://127.0.0.1:39223/local >"$check_root/local.json"
curl --max-time 2 --fail --silent http://127.0.0.1:39223/inspect >"$check_root/inspect.json"
curl --max-time 2 --fail --silent http://127.0.0.1:39223/retain-array >"$check_root/retain-array.json"
curl --max-time 2 --fail --silent http://127.0.0.1:39223/local >"$check_root/local-after-array.json"
curl --max-time 2 --fail --silent http://127.0.0.1:39223/inspect-array >"$check_root/inspect-array.json"

[[ "$(<"$check_root/retain.json")" == '{"status":"retained"}' ]]
[[ "$(<"$check_root/inspect.json")" == '{"status":"retained"}' ]]
[[ "$(<"$check_root/retain-array.json")" == '["first","second"]' ]]
[[ "$(<"$check_root/inspect-array.json")" == '["first","second"]' ]]

kill "$server_pid"
wait "$server_pid" || true
server_pid=""

if ! rg -q 'scope_promoted_boxed=[1-9][0-9]*' "$check_root/server.log"; then
    echo "ERROR: boxed global aggregate was not promoted"
    exit 1
fi
if ! rg -q 'scope_escaped_arrays=[1-9][0-9]*' "$check_root/server.log"; then
    echo "ERROR: array global aggregate was not marked escaped"
    exit 1
fi

echo "VJ native request-scope global escape: PASS"
