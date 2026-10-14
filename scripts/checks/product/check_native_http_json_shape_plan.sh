#!/usr/bin/env bash
set -euo pipefail

check_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "$check_script_dir/../../lib/artifacts/require_root.sh"

repo_root="$(cd "$check_script_dir/../../.." && pwd)"
fixture="$repo_root/tests/express/autoNativeRouteServer.vj"
check_root="$(mktemp -d "${TMPDIR:-/tmp}/vj-http-json-shape-plan.XXXXXX")"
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

feedback_tier_enabled="${VJ_NATIVE_HTTP_FEEDBACK_TIER:-0}"
# Compiler-authenticated sidecars are baseline entries on their first call.
# Feedback promotion remains observable, but it must not force a managed
# Request/Response aggregate before the optimizing threshold is reached.
frame_entry_pattern='frame=1'

if lsof -nP -iTCP:39226 -sTCP:LISTEN >/dev/null; then
    echo "ERROR: port 39226 is already in use"
    exit 1
fi

"$VJ_ARTIFACT_ROOT/bin/vj" build "$fixture" --emit exe --opt 2 --no-cache \
    -o "$check_root/server"
VJ_NATIVE_INTEGRATED=1 VJ_NATIVE_ROUTE_PLAN=1 VJ_NATIVE_ROUTE_PLAN_DEBUG=1 \
    VJ_HTTP_PROFILE=1 VJ_JSON_PROFILE=1 \
    "$check_root/server" >"$check_root/server.log" 2>&1 &
server_pid=$!

for _ in {1..80}; do
    if lsof -nP -iTCP:39226 -sTCP:LISTEN >/dev/null; then
        break
    fi
    sleep 0.05
done
if ! lsof -nP -iTCP:39226 -sTCP:LISTEN >/dev/null; then
    echo "ERROR: native JSON shape-plan fixture did not become ready"
    if [[ -f "$check_root/server.log" ]]; then
        sed -n '1,220p' "$check_root/server.log"
    fi
    exit 1
fi

curl --max-time 2 --fail --silent -X POST \
    -H 'Content-Type: application/json' -H 'X-Trace-Id: trace-42' \
    --data '{"name":"Ada"}' http://127.0.0.1:39226/combined/42 \
    >"$check_root/combined.json"
curl --max-time 2 --fail --silent -X POST \
    -H 'Content-Type: application/json' -H 'X-Trace-Id: trace-42' \
    --data '{"name":"Ada\\\"Q"}' http://127.0.0.1:39226/combined/42 \
    >"$check_root/escaped.json"
if [[ "${VJ_NATIVE_HTTP_FEEDBACK_TIER:-0}" != "0" ]]; then
    feedback_threshold="${VJ_NATIVE_HTTP_FEEDBACK_THRESHOLD:-32}"
    for _ in $(seq 1 "$feedback_threshold"); do
        curl --max-time 2 --fail --silent http://127.0.0.1:39226/automatic-get \
            >"$check_root/static-text.txt"
    done
    static_text_body="$(<"$check_root/static-text.txt")"
else
    curl --max-time 2 --fail --silent http://127.0.0.1:39226/automatic-get \
        >"$check_root/static-text.txt"
    static_text_body="$(<"$check_root/static-text.txt")"
fi
curl --max-time 2 --fail --silent -X POST \
    -H 'Content-Type: text/plain' -H 'X-Trace-Id: trace-42' \
    --data '{"name":"Ada"}' http://127.0.0.1:39226/combined/42 \
    >"$check_root/text-body.json"
curl --max-time 2 --fail --silent -X POST \
    -H 'Content-Type: application/json' -H 'X-Trace-Id: trace-42' \
    --data '{"name":7}' http://127.0.0.1:39226/combined/42 \
    >"$check_root/numeric-body.json"
curl --max-time 2 --fail --silent -X POST \
    -H 'Content-Type: application/json' --data '{"name":"Ada"}' \
    http://127.0.0.1:39226/combined/42 >"$check_root/missing-header.json"
curl --max-time 2 --fail --silent http://127.0.0.1:39226/mismatch/42 \
    >"$check_root/mismatch.json"
curl --max-time 2 --fail --silent -X POST http://127.0.0.1:39226/automatic-json-created \
    -D "$check_root/created.headers" >"$check_root/created.json"
curl --max-time 2 --fail --silent http://127.0.0.1:39226/automatic-json-literal \
    >"$check_root/literal.json"
curl --max-time 2 --fail --silent -X POST \
    -H 'Content-Type: application/json' --data '{"name":"Ada"}' \
    -D "$check_root/body-created.headers" http://127.0.0.1:39226/body-created \
    >"$check_root/body-created.json"
curl --max-time 2 --fail --silent \
    -D "$check_root/tail-created.headers" http://127.0.0.1:39226/tail-created/42 \
    >"$check_root/tail-created.json"
curl --max-time 2 --fail --silent \
    'http://127.0.0.1:39226/query-json?q=first&q=Ada%20Q&limit=50' \
    >"$check_root/query.json"
curl --max-time 2 --fail --silent \
    -H 'X-Request-ID: request-42' http://127.0.0.1:39226/request-id-json \
    >"$check_root/request-id.json"
curl --max-time 2 --fail --silent -X POST \
    --data 'raw body with spaces' http://127.0.0.1:39226/body-json \
    >"$check_root/body.json"
curl --max-time 2 --fail --silent \
    -H 'Cookie: theme=dark; session=first%20token; session=last+token' \
    http://127.0.0.1:39226/cookie-json >"$check_root/cookie.json"
curl --max-time 2 --fail --silent \
    http://127.0.0.1:39226/method-json >"$check_root/method.json"
curl --max-time 2 --fail --silent \
    http://127.0.0.1:39226/scalar-json >"$check_root/scalar.json"
curl --max-time 2 --fail --silent -X POST \
    -H 'Content-Type: application/json' --data '{"count":42,"enabled":true}' \
    http://127.0.0.1:39226/typed-body-json >"$check_root/typed-body.json"
curl --max-time 2 --fail --silent -X POST \
    -H 'Content-Type: application/json' --data '{"count":"bad","enabled":1}' \
    http://127.0.0.1:39226/typed-body-json >"$check_root/typed-body-defaults.json"
curl --max-time 2 --fail --silent \
    -H 'X-Request-ID: api-request-42' -D "$check_root/api-headers.headers" \
    http://127.0.0.1:39226/api-headers-json >"$check_root/api-headers.json"
curl --max-time 2 --fail --silent \
    http://127.0.0.1:39226/forwarded-json >"$check_root/forwarded.json"
curl --max-time 2 --fail --silent \
    http://127.0.0.1:39226/forwarded-json-deep >"$check_root/forwarded-deep.json"
curl --max-time 2 --fail --silent \
    http://127.0.0.1:39226/forwarded-json-extra >"$check_root/forwarded-extra.json"
curl --max-time 2 --fail --silent \
    http://127.0.0.1:39226/forwarded-json-aliases >"$check_root/forwarded-aliases.json"
curl --max-time 2 --fail --silent \
    http://127.0.0.1:39226/api/mounted >"$check_root/mounted-context.json"

[[ "$(<"$check_root/combined.json")" == \
    '{"status":"ok","name":"Ada","id":"42","path":"/combined/42","trace":"trace-42"}' ]]
[[ "$(<"$check_root/escaped.json")" == \
    '{"status":"ok","name":"Ada\\\"Q","id":"42","path":"/combined/42","trace":"trace-42"}' ]]
[[ "$static_text_body" == 'automatic native route' ]]
[[ "$(<"$check_root/text-body.json")" == \
    '{"status":"ok","name":"","id":"42","path":"/combined/42","trace":"trace-42"}' ]]
[[ "$(<"$check_root/numeric-body.json")" == \
    '{"status":"ok","name":"","id":"42","path":"/combined/42","trace":"trace-42"}' ]]
[[ "$(<"$check_root/missing-header.json")" == \
    '{"status":"ok","name":"Ada","id":"42","path":"/combined/42","trace":""}' ]]
[[ "$(<"$check_root/mismatch.json")" == '{"value":""}' ]]
[[ "$(<"$check_root/created.json")" == '{"status":"created"}' ]]
[[ "$(<"$check_root/literal.json")" == '{"status":"literal","path":"/automatic-json-literal"}' ]]
[[ "$(<"$check_root/body-created.json")" == '{"name":"Ada"}' ]]
[[ "$(<"$check_root/tail-created.json")" == '{"id":"42"}' ]]
[[ "$(<"$check_root/query.json")" == '{"query":"Ada Q","directQuery":"Ada Q","genericQuery":"Ada Q","queryParamsType":"object","rawQuery":"q=first&q=Ada%20Q&limit=50","limit":50}' ]]
[[ "$(<"$check_root/request-id.json")" == '{"requestId":"request-42"}' ]]
[[ "$(<"$check_root/body.json")" == '{"body":"raw body with spaces"}' ]]
[[ "$(<"$check_root/cookie.json")" == '{"session":"last token"}' ]]
[[ "$(<"$check_root/method.json")" == '{"method":"GET"}' ]]
[[ "$(<"$check_root/scalar.json")" == '{"count":42,"enabled":true,"disabled":false}' ]]
[[ "$(<"$check_root/typed-body.json")" == '{"count":42,"enabled":true}' ]]
[[ "$(<"$check_root/typed-body-defaults.json")" == '{"count":0,"enabled":false}' ]]
[[ "$(<"$check_root/api-headers.json")" == '{"status":"api-headers","path":"/api-headers-json"}' ]]
[[ "$(<"$check_root/forwarded.json")" == '{"status":"forwarded","path":"/forwarded-json"}' ]]
[[ "$(<"$check_root/forwarded-deep.json")" == '{"status":"forwarded","path":"/forwarded-json-deep"}' ]]
[[ "$(<"$check_root/forwarded-extra.json")" == '{"status":"forwarded","path":"/forwarded-json-extra"}' ]]
[[ "$(<"$check_root/forwarded-aliases.json")" == '{"status":"forwarded","path":"/forwarded-json-aliases"}' ]]
[[ "$(<"$check_root/mounted-context.json")" == \
    '{"baseUrl":"/api","routePath":"/api/mounted"}' ]]

stop_server

if ! rg -q '^HTTP/.* 202 ' "$check_root/body-created.headers"; then
    echo "ERROR: body-field JSON handler lost its response status"
    exit 1
fi
if ! rg -q '^HTTP/.* 203 ' "$check_root/tail-created.headers"; then
    echo "ERROR: tail-parameter JSON handler lost its response status"
    exit 1
fi
if ! rg -qi '^X-Shape-Plan: status-and-header' "$check_root/created.headers"; then
    echo "ERROR: status-wrapped JSON handler lost its static response header"
    exit 1
fi

if ! rg -q 'route method=POST path=/combined/:id .* frame=1' "$check_root/server.log"; then
    echo "ERROR: combined JSON handler did not enter the frame/sink shape-plan path"
    exit 1
fi
if ! rg -q "request method=GET uri=/automatic-get frame=1" "$check_root/server.log"; then
    echo "ERROR: trusted sendText handler did not enter the frame/sink shape-plan path"
    exit 1
fi
if ! rg -q 'auto-handler lookup .* found=1' "$check_root/server.log"; then
    echo "ERROR: native executable did not register its generated HTTP sidecars"
    exit 1
fi
if ! rg -q "request method=POST uri=/automatic-json-created $frame_entry_pattern" "$check_root/server.log"; then
    echo "ERROR: status-wrapped JSON handler did not enter the frame/sink shape-plan path"
    exit 1
fi
if ! rg -q "request method=GET uri=/automatic-json-literal $frame_entry_pattern" "$check_root/server.log"; then
    echo "ERROR: object-literal JSON handler did not enter the frame/sink shape-plan path"
    exit 1
fi
if ! rg -q "request method=POST uri=/body-created $frame_entry_pattern" "$check_root/server.log"; then
    echo "ERROR: status-bearing body-field JSON handler did not enter the frame/sink shape-plan path"
    exit 1
fi
if ! rg -q "request method=GET uri=/tail-created/42 $frame_entry_pattern" "$check_root/server.log"; then
    echo "ERROR: status-bearing tail-parameter JSON handler did not enter the frame/sink shape-plan path"
    exit 1
fi
if [[ "$feedback_tier_enabled" == "0" ]] &&
   ! rg -q 'frame_handler route=/combined/:id ok=1 sink_state=2' "$check_root/server.log"; then
    echo "ERROR: combined parameter route did not execute its verified frame handler"
    exit 1
fi
if [[ "$feedback_tier_enabled" == "0" ]] &&
   ! rg -q 'frame_handler route=/tail-created/:id ok=1 sink_state=2' "$check_root/server.log"; then
    echo "ERROR: tail-parameter route did not execute its verified frame handler"
    exit 1
fi
if rg -q 'deopt=managed_reconstruct' "$check_root/server.log"; then
    echo "ERROR: verified frame routes unexpectedly deoptimized to managed reconstruction"
    exit 1
fi
if ! rg -q '^\[VJ_JSON_PROFILE\] ' "$check_root/server.log"; then
    echo "ERROR: direct JSON writer did not register its profile reporter"
    exit 1
fi
if ! rg -q "request method=GET uri=/query-json $frame_entry_pattern" "$check_root/server.log"; then
    echo "ERROR: query-backed JSON handler did not enter the frame/sink shape-plan path"
    exit 1
fi
if ! rg -q "request method=GET uri=/request-id-json $frame_entry_pattern" "$check_root/server.log"; then
    echo "ERROR: request-id JSON handler did not enter the frame/sink shape-plan path"
    exit 1
fi
if ! rg -q "request method=POST uri=/body-json $frame_entry_pattern" "$check_root/server.log"; then
    echo "ERROR: raw-body JSON handler did not enter the frame/sink shape-plan path"
    exit 1
fi
if ! rg -q "request method=GET uri=/cookie-json $frame_entry_pattern" "$check_root/server.log"; then
    echo "ERROR: cookie JSON handler did not enter the frame/sink shape-plan path"
    exit 1
fi
if ! rg -q "request method=GET uri=/method-json $frame_entry_pattern" "$check_root/server.log"; then
    echo "ERROR: method JSON handler did not enter the frame/sink shape-plan path"
    exit 1
fi
if ! rg -q "request method=GET uri=/scalar-json $frame_entry_pattern" "$check_root/server.log"; then
    echo "ERROR: scalar JSON handler did not enter the frame/sink shape-plan path"
    exit 1
fi
if ! rg -q "request method=POST uri=/typed-body-json $frame_entry_pattern" "$check_root/server.log"; then
    echo "ERROR: typed body JSON handler did not enter the frame/sink shape-plan path"
    exit 1
fi
if ! rg -q "request method=GET uri=/api-headers-json $frame_entry_pattern" "$check_root/server.log"; then
    echo "ERROR: API-header JSON handler did not enter the frame/sink shape-plan path"
    exit 1
fi
if ! rg -q 'route method=GET path=/api/mounted .* frame=0' "$check_root/server.log"; then
    echo "ERROR: mounted route was not admitted to the native route plan"
    exit 1
fi
if ! rg -q 'request method=GET uri=/api/mounted frame=0 entry=managed_aggregate' "$check_root/server.log"; then
    echo "ERROR: mounted route did not enter its managed owner path"
    exit 1
fi
if ! rg -qi '^X-Request-ID: api-request-42' "$check_root/api-headers.headers"; then
    echo "ERROR: frame JSON handler lost the API request ID header"
    exit 1
fi
if ! rg -qi '^Cache-Control: no-store, max-age=0, must-revalidate' "$check_root/api-headers.headers"; then
    echo "ERROR: frame JSON handler lost the API cache policy header"
    exit 1
fi
if ! rg -q "request method=GET uri=/forwarded-json $frame_entry_pattern" "$check_root/server.log"; then
    echo "ERROR: forwarding handler did not inherit the verified frame/sink shape-plan path"
    exit 1
fi
if ! rg -q "request method=GET uri=/forwarded-json-deep $frame_entry_pattern" "$check_root/server.log"; then
    echo "ERROR: deep forwarding handler did not inherit the verified frame/sink shape-plan path"
    exit 1
fi
if ! rg -q 'request method=GET uri=/forwarded-json-extra frame=0' "$check_root/server.log"; then
    echo "ERROR: extra-argument forwarding handler bypassed the managed fallback"
    exit 1
fi
if ! rg -q "request method=GET uri=/forwarded-json-aliases $frame_entry_pattern" "$check_root/server.log"; then
    echo "ERROR: alias forwarding handler did not inherit the verified frame/sink shape-plan path"
    exit 1
fi
if [[ "$feedback_tier_enabled" != "0" ]]; then
    if rg -q 'request method=GET uri=/automatic-get frame=0' "$check_root/server.log"; then
        echo "ERROR: feedback tier test forced a managed aggregate before promotion"
        exit 1
    fi
    if ! rg -q 'feedback tier-up method=GET path=/automatic-get ' "$check_root/server.log"; then
        echo "ERROR: feedback tier test did not observe the route promotion event"
        exit 1
    fi
    if ! rg -q 'route_feedback_samples=[1-9][0-9]*' "$check_root/server.log" ||
       ! rg -q 'route_feedback_promotions=[1-9][0-9]*' "$check_root/server.log"; then
        echo "ERROR: HTTP profile did not record feedback samples and promotions"
        exit 1
    fi
fi
if rg -q 'route method=GET path=/mismatch/:id .* frame=1' "$check_root/server.log"; then
    echo "ERROR: mismatched parameter handler bypassed the aggregate fallback"
    exit 1
fi
if ! rg -q 'request method=GET uri=/mismatch/42 frame=0 entry=managed_aggregate fallback=unplanned_route' "$check_root/server.log"; then
    echo "ERROR: unsupported route did not record its managed aggregate fallback"
    exit 1
fi

echo "VJ native HTTP JSON shape plan: PASS"
