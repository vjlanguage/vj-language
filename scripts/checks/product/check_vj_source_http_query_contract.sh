#!/usr/bin/env bash
set -euo pipefail

check_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "$check_script_dir/../../lib/artifacts/require_root.sh"

repo_root="$(cd "$check_script_dir/../../.." && pwd)"
fixture="$repo_root/tests/express/autoNativeRouteServer.vj"
check_root="$(mktemp -d "${TMPDIR:-/tmp}/vj-source-http-query.XXXXXX")"
http_port="${VJ_TEST_HTTP_PORT:-39227}"
server_pid=""

stop_server() {
    if [[ -n "$server_pid" ]] && kill -0 "$server_pid" 2>/dev/null; then
        kill "$server_pid" 2>/dev/null || true
        wait "$server_pid" 2>/dev/null || true
    fi
    server_pid=""
}

cleanup() {
    stop_server
    rm -rf "$check_root"
}
trap cleanup EXIT

if lsof -nP -iTCP:"$http_port" -sTCP:LISTEN >/dev/null; then
    echo "ERROR: source HTTP test port $http_port is already in use"
    exit 1
fi

VJ_TEST_HTTP_PORT="$http_port" "$VJ_ARTIFACT_ROOT/bin/vj" run --no-cache \
    "$fixture" >"$check_root/server.log" 2>&1 &
server_pid=$!

for _ in {1..200}; do
    if lsof -nP -iTCP:"$http_port" -sTCP:LISTEN >/dev/null; then
        break
    fi
    if ! kill -0 "$server_pid" 2>/dev/null; then
        echo "ERROR: source HTTP fixture exited before listening"
        sed -n '1,220p' "$check_root/server.log"
        exit 1
    fi
    sleep 0.05
done
if ! lsof -nP -iTCP:"$http_port" -sTCP:LISTEN >/dev/null; then
    echo "ERROR: source HTTP fixture did not become ready"
    sed -n '1,220p' "$check_root/server.log"
    exit 1
fi

base_url="http://127.0.0.1:$http_port"
curl --max-time 3 --fail --silent \
    "$base_url/query-json?q=first&q=Ada%20Q&limit=50" \
    >"$check_root/repeated-decoded.json"
curl --max-time 3 --fail --silent "$base_url/query-json?q=zero&limit=0" \
    >"$check_root/non-positive.json"
curl --max-time 3 --fail --silent "$base_url/query-json?q=bad&limit=oops" \
    >"$check_root/invalid.json"
curl --max-time 3 --fail --silent "$base_url/query-json?limit=8" \
    >"$check_root/missing-key.json"

[[ "$(<"$check_root/repeated-decoded.json")" == \
    '{"query":"Ada Q","directQuery":"Ada Q","genericQuery":"Ada Q","queryParamsType":"object","rawQuery":"q=first&q=Ada%20Q&limit=50","limit":50}' ]]
[[ "$(<"$check_root/non-positive.json")" == \
    '{"query":"zero","directQuery":"zero","genericQuery":"zero","queryParamsType":"object","rawQuery":"q=zero&limit=0","limit":10}' ]]
[[ "$(<"$check_root/invalid.json")" == \
    '{"query":"bad","directQuery":"bad","genericQuery":"bad","queryParamsType":"object","rawQuery":"q=bad&limit=oops","limit":10}' ]]
[[ "$(<"$check_root/missing-key.json")" == \
    '{"query":"","directQuery":"","genericQuery":"null","queryParamsType":"object","rawQuery":"limit=8","limit":8}' ]]

stop_server

if [[ "${VJ_SOURCE_HTTP_ONLY:-0}" == "1" ]]; then
    echo "PASS: source HTTP query contract (repeated, decoded, missing, invalid, non-positive)"
    exit 0
fi

"$VJ_ARTIFACT_ROOT/bin/vj" build "$fixture" --emit exe --opt 2 --no-cache \
    -o "$check_root/native-server"
VJ_TEST_HTTP_PORT="$http_port" VJ_NATIVE_INTEGRATED=1 \
    "$check_root/native-server" >"$check_root/native-server.log" 2>&1 &
server_pid=$!

for _ in {1..200}; do
    if lsof -nP -iTCP:"$http_port" -sTCP:LISTEN >/dev/null; then
        break
    fi
    if ! kill -0 "$server_pid" 2>/dev/null; then
        echo "ERROR: native HTTP fixture exited before listening"
        sed -n '1,220p' "$check_root/native-server.log"
        exit 1
    fi
    sleep 0.05
done
if ! lsof -nP -iTCP:"$http_port" -sTCP:LISTEN >/dev/null; then
    echo "ERROR: native HTTP fixture did not become ready"
    sed -n '1,220p' "$check_root/native-server.log"
    exit 1
fi

curl --max-time 3 --fail --silent \
    "$base_url/query-json?q=first&q=Ada%20Q&limit=50" \
    >"$check_root/native-repeated-decoded.json"
curl --max-time 3 --fail --silent "$base_url/query-json?q=zero&limit=0" \
    >"$check_root/native-non-positive.json"
curl --max-time 3 --fail --silent "$base_url/query-json?q=bad&limit=oops" \
    >"$check_root/native-invalid.json"
curl --max-time 3 --fail --silent "$base_url/query-json?limit=8" \
    >"$check_root/native-missing-key.json"

[[ "$(<"$check_root/native-repeated-decoded.json")" == \
    '{"query":"Ada Q","directQuery":"Ada Q","genericQuery":"Ada Q","queryParamsType":"object","rawQuery":"q=first&q=Ada%20Q&limit=50","limit":50}' ]]
[[ "$(<"$check_root/native-non-positive.json")" == \
    '{"query":"zero","directQuery":"zero","genericQuery":"zero","queryParamsType":"object","rawQuery":"q=zero&limit=0","limit":10}' ]]
[[ "$(<"$check_root/native-invalid.json")" == \
    '{"query":"bad","directQuery":"bad","genericQuery":"bad","queryParamsType":"object","rawQuery":"q=bad&limit=oops","limit":10}' ]]
[[ "$(<"$check_root/native-missing-key.json")" == \
    '{"query":"","directQuery":"","genericQuery":"null","queryParamsType":"object","rawQuery":"limit=8","limit":8}' ]]

stop_server
echo "PASS: source/native HTTP query parity (repeated, decoded, missing, invalid, non-positive)"
