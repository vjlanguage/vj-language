#!/usr/bin/env bash
artifact_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "$artifact_script_dir/../../scripts/lib/artifacts/require_root.sh"
set -euo pipefail

port=39221
server_log=$(mktemp)
get_headers=$(mktemp)
get_body=$(mktemp)
head_headers=$(mktemp)
options_headers=$(mktemp)
options_body=$(mktemp)
post_headers=$(mktemp)
post_body=$(mktemp)
server_pid=""

cleanup() {
    if [[ -n "$server_pid" ]] && kill -0 "$server_pid" 2>/dev/null; then
        kill "$server_pid" 2>/dev/null || true
        for _ in $(seq 1 20); do
            if ! kill -0 "$server_pid" 2>/dev/null; then
                break
            fi
            sleep 0.1
        done
        if kill -0 "$server_pid" 2>/dev/null; then
            kill -KILL "$server_pid" 2>/dev/null || true
        fi
        wait "$server_pid" 2>/dev/null || true
    fi
    rm -f "$server_log" "$get_headers" "$get_body" "$head_headers" "$options_headers" "$options_body" "$post_headers" "$post_body"
}
trap cleanup EXIT INT TERM

if [[ -n "${VJ_HTTP_TRANSPORT_SERVER:-}" ]]; then
    server_command=("$VJ_HTTP_TRANSPORT_SERVER")
else
    server_command=("$VJ_ARTIFACT_ROOT/bin/vj" run tests/express/httpTransportContractFixture.vj)
fi
"${server_command[@]}" >"$server_log" &
server_pid=$!

for _ in $(seq 1 50); do
    if curl --silent --noproxy '*' --connect-timeout 1 --max-time 2 \
        --dump-header "$get_headers" --output "$get_body" \
        "http://127.0.0.1:${port}/docs"; then
        break
    fi
    if ! kill -0 "$server_pid" 2>/dev/null; then
        cat "$server_log"
        exit 1
    fi
    sleep 0.1
done

if ! rg -qi '^HTTP/[0-9.]+ 200' "$get_headers"; then
    cat "$get_headers"
    cat "$get_body"
    cat "$server_log"
    exit 1
fi
rg -qi '^X-Transport-Test: docs-get' "$get_headers"
rg -q '"docs":true' "$get_body"

if ! curl --silent --show-error --noproxy '*' --connect-timeout 1 --max-time 5 --head \
    --dump-header "$head_headers" --output /dev/null \
    "http://127.0.0.1:${port}/docs"; then
    cat "$head_headers"
    cat "$server_log"
    exit 1
fi
rg -qi '^HTTP/[0-9.]+ 200' "$head_headers"
rg -qi '^X-Transport-Test: docs-head' "$head_headers"
rg -qi '^Content-Length: 13' "$head_headers"

curl --silent --show-error --noproxy '*' --connect-timeout 1 --max-time 5 \
    --request POST --header 'Content-Type: application/json' \
    --data '{"transport":true}' \
    --dump-header "$post_headers" --output "$post_body" \
    "http://127.0.0.1:${port}/docs"
rg -qi '^HTTP/[0-9.]+ 200' "$post_headers"
rg -q '"contentType":"application/json"' "$post_body"
rg -q '\\"transport\\":true' "$post_body"
rg -q '"marker":"direct"' "$post_body"

curl --silent --show-error --noproxy '*' --connect-timeout 1 --max-time 5 -X OPTIONS \
    --dump-header "$options_headers" --output "$options_body" \
    "http://127.0.0.1:${port}/docs"
rg -qi '^HTTP/[0-9.]+ 204' "$options_headers"
rg -qi '^Allow: .*GET.*HEAD.*OPTIONS' "$options_headers"
test ! -s "$options_body"

printf 'live HTTP transport contract passed\n'
