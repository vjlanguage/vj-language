#!/usr/bin/env bash
artifact_script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
source "$artifact_script_dir/../../../scripts/lib/artifacts/require_root.sh"
set -euo pipefail

# Real-listener JWT coverage. The VJ contract test proves dispatch behavior;
# this script proves the actual HTTP transport and token-manager envelope.

REPO_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../.." && pwd)"
if [[ -n "${VJ_CANDIDATE_BIN:-}" ]]; then
    VJ_BIN="$VJ_CANDIDATE_BIN"
elif [[ "$VJ_ARTIFACT_ROOT" = /* ]]; then
    VJ_BIN="$VJ_ARTIFACT_ROOT/bin/vj"
else
    VJ_BIN="$REPO_ROOT/$VJ_ARTIFACT_ROOT/bin/vj"
fi
APP="$REPO_ROOT/vjblog/api.vj"
MIGRATION_APP="$REPO_ROOT/vjblog/migrate.vj"
VJBLOG_API_BINARY="${VJBLOG_API_BINARY:-}"
VJBLOG_MIGRATE_BINARY="${VJBLOG_MIGRATE_BINARY:-}"
RUN_ROOT="$(mktemp -d "${TMPDIR:-/tmp}/vjblog-jwt-http.XXXXXX")"
RUNTIME_ROOT="$RUN_ROOT/runtime"
LOG="$RUN_ROOT/server.log"
HEADERS="$RUN_ROOT/headers"
BODY="$RUN_ROOT/body"
PORT="${VJBLOG_JWT_HTTP_PORT:-3327}"
BASE="http://127.0.0.1:${PORT}"
SERVER_PID=""

pass() { echo "[PASS] $1"; }
fail() {
    echo "[FAIL] $1" >&2
    cat "$LOG" >&2 || true
    exit 1
}

assert_code() {
    local actual="$1" expected="$2" name="$3"
    [[ "$actual" = "$expected" ]] || fail "$name — expected HTTP $expected, got $actual"
    pass "$name (HTTP $expected)"
}

assert_body() {
    local needle="$1" name="$2"
    grep -qF "$needle" "$BODY" || fail "$name — body missing $needle"
    pass "$name"
}

assert_no_header() {
    local pattern="$1" name="$2"
    if grep -Eiq "^${pattern}" "$HEADERS"; then
        fail "$name — unexpected header ${pattern}"
    fi
    pass "$name"
}

json_field() {
    local field="$1"
    python3 - "$BODY" "$field" <<'PY'
import json
import sys

with open(sys.argv[1], encoding="utf-8") as handle:
    value = json.load(handle).get(sys.argv[2], "")
print(value)
PY
}

json_nested_field() {
    local parent="$1" field="$2"
    python3 - "$BODY" "$parent" "$field" <<'PY'
import json
import sys

with open(sys.argv[1], encoding="utf-8") as handle:
    value = json.load(handle).get(sys.argv[2], {})
print(value.get(sys.argv[3], "") if isinstance(value, dict) else "")
PY
}

forge_access_token() {
    python3 - "$access_token" "$1" <<'PY'
import base64
import json
import sys

token, mode = sys.argv[1:]
parts = token.split(".")
if len(parts) != 3:
    raise SystemExit("access token does not have three JWT segments")

def decode(segment):
    return json.loads(base64.urlsafe_b64decode(segment + "=" * (-len(segment) % 4)))

def encode(value):
    raw = json.dumps(value, separators=(",", ":"), ensure_ascii=False).encode()
    return base64.urlsafe_b64encode(raw).decode().rstrip("=")

header = decode(parts[0])
payload = decode(parts[1])
if mode == "unknown-kid":
    header["kid"] = "unknown-security-gate-key"
elif mode == "none-algorithm":
    header["alg"] = "none"
elif mode == "tampered-claims":
    payload["sub"] = "999999999"
elif mode == "tampered-signature":
    signature = parts[2]
    parts[2] = (signature[:-1] + ("A" if signature[-1:] != "A" else "B"))
elif mode == "malformed-header-json":
    parts[0] = base64.urlsafe_b64encode(b'{"alg":,').decode().rstrip("=")
    print(".".join(parts))
    raise SystemExit(0)
else:
    raise SystemExit(f"unknown token mutation: {mode}")

if mode != "tampered-signature":
    parts[0] = encode(header)
    parts[1] = encode(payload)
print(".".join(parts))
PY
}

request() {
    : > "$HEADERS"
    : > "$BODY"
    curl --silent --show-error --noproxy '*' --connect-timeout 2 --max-time 10 \
        --dump-header "$HEADERS" --output "$BODY" -w '%{http_code}' "$@"
}

start_owned_server() {
    python3 - "$@" >"$LOG" 2>&1 <<'PY' &
import os
import sys

os.setsid()
os.execvpe(sys.argv[1], sys.argv[1:], os.environ)
PY
    SERVER_PID=$!
}

stop_server() {
    if [[ -n "$SERVER_PID" ]] && kill -0 "$SERVER_PID" 2>/dev/null; then
        server_pgid="$(ps -p "$SERVER_PID" -o pgid= | tr -d ' ')"
        if [[ "$server_pgid" == "$SERVER_PID" ]]; then
            kill -TERM -- "-$server_pgid" 2>/dev/null || true
        else
            kill -TERM "$SERVER_PID" 2>/dev/null || true
        fi
        for _ in $(seq 1 20); do
            if ! kill -0 "$SERVER_PID" 2>/dev/null; then
                break
            fi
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
}
trap cleanup EXIT INT TERM

provision_runtime() {
    if [[ -n "$VJBLOG_API_BINARY" ]]; then
        local migration_binary="$VJBLOG_MIGRATE_BINARY"
        if [[ -z "$migration_binary" ]]; then
            migration_binary="$(dirname "$VJBLOG_API_BINARY")/migrate"
        fi
        [[ -f "$migration_binary" ]] || fail "checked migration package is missing: $migration_binary"
        VJ_ENV=development VJBLOG_ROOT="$RUNTIME_ROOT" VJBLOG_PORT="$PORT" \
            VJBLOG_PACKAGE_ROOT="$REPO_ROOT/vjblog" "$VJ_BIN" run "$migration_binary"
        return
    fi
    VJ_RUN_USE_ADJACENT_ARTIFACT=0 VJ_ENV=development VJBLOG_ROOT="$RUNTIME_ROOT" VJBLOG_PORT="$PORT" \
        VJBLOG_PACKAGE_ROOT="$REPO_ROOT/vjblog" "$VJ_BIN" run "$MIGRATION_APP"
}

if lsof -ti:"$PORT" >/dev/null 2>&1; then
    fail "port $PORT is already in use"
fi
provision_runtime
if [[ -n "$VJBLOG_API_BINARY" ]]; then
    start_owned_server env \
        VJ_ENV=development VJBLOG_ROOT="$RUNTIME_ROOT" VJBLOG_PORT="$PORT" \
        VJBLOG_PACKAGE_ROOT="$REPO_ROOT/vjblog" \
        VJBLOG_JWT_ALLOW_EPHEMERAL=1 \
        VJBLOG_JWT_ALGORITHM=EdDSA \
        VJBLOG_CORS_ORIGIN="https://frontend.example.test" \
        VJBLOG_RATE_LIMIT_ENABLED=0 \
        VJBLOG_RATE_LIMIT_MAX_REQUESTS=0 \
        VJBLOG_COMMENT_RATE_LIMIT_MAX_REQUESTS=0 \
        VJ_HTTP_ACCESS_LOG=1 \
        "$VJ_BIN" run "$VJBLOG_API_BINARY" --
else
    start_owned_server env \
        VJ_RUN_USE_ADJACENT_ARTIFACT=0 VJ_ENV=development VJBLOG_ROOT="$RUNTIME_ROOT" VJBLOG_PORT="$PORT" \
        VJBLOG_JWT_ALLOW_EPHEMERAL=1 VJBLOG_JWT_ALGORITHM=EdDSA \
        VJBLOG_CORS_ORIGIN="https://frontend.example.test" \
        VJBLOG_RATE_LIMIT_ENABLED=0 \
        VJBLOG_RATE_LIMIT_MAX_REQUESTS=0 VJBLOG_COMMENT_RATE_LIMIT_MAX_REQUESTS=0 \
        VJ_HTTP_ACCESS_LOG=1 "$VJ_BIN" run "$APP"
fi

for _ in $(seq 1 480); do
    if curl --silent --show-error --noproxy '*' --connect-timeout 1 --max-time 2 \
        --output "$BODY" --dump-header "$HEADERS" "$BASE/health" 2>/dev/null; then
        if grep -Eiq '^HTTP/[0-9.]+ 200' "$HEADERS"; then
            break
        fi
    fi
    if ! kill -0 "$SERVER_PID" 2>/dev/null; then
        fail "API process exited before becoming ready"
    fi
    sleep 0.25
done
grep -Eiq '^HTTP/[0-9.]+ 200' "$HEADERS" || fail "API did not become ready within 120 seconds"
pass "real API listener is ready"

code="$(request -H 'Content-Type: application/json' -X POST --data '{}' "$BASE/api/engagement/session")"
assert_code "$code" 201 "public engagement visitor session"
visitor_token="$(json_field visitor_token)"
[[ ${#visitor_token} -ge 32 ]] || fail "visitor session token is too short"
pass "engagement session issues an opaque visitor token"

code="$(request "$BASE/api/posts/hello-vjblog")"
assert_code "$code" 200 "published article detail includes engagement counts"
assert_body '"views":"0"' "new article starts with zero views"
assert_body '"likes":"0"' "new article starts with zero likes"

engagement_request() {
    local action="$1" slug="${2:-hello-vjblog}"
    request -H 'Content-Type: application/json' -X POST \
        --data "{\"action\":\"$action\",\"visitor_token\":\"$visitor_token\"}" \
        "$BASE/api/posts/$slug/engagement"
}

code="$(engagement_request view)"
assert_code "$code" 200 "first article view is recorded"
assert_body '"views":"1"' "first article view increments its aggregate"
code="$(engagement_request view)"
assert_code "$code" 200 "repeated article view is accepted"
assert_body '"views":"1"' "repeat view inside 24 hours is deduplicated"

python3 - "$RUNTIME_ROOT/data/vjblog.db" <<'PY'
import sqlite3, sys
with sqlite3.connect(sys.argv[1]) as db:
    db.execute("UPDATE post_view_visitors SET last_viewed_at=unixepoch()-86401 WHERE post_id=(SELECT id FROM posts WHERE slug='hello-vjblog')")
PY
code="$(engagement_request view)"
assert_code "$code" 200 "view after the 24-hour window is recorded"
assert_body '"views":"2"' "expired view window increments the aggregate"

code="$(engagement_request like)"
assert_code "$code" 200 "article can be liked"
assert_body '"likes":"1"' "first like increments the aggregate"
assert_body '"liked_by_visitor":true' "like response marks the visitor as liking the article"
code="$(engagement_request like)"
assert_code "$code" 200 "repeated like is accepted"
assert_body '"likes":"1"' "repeated like remains idempotent"
code="$(engagement_request unlike)"
assert_code "$code" 200 "article can be unliked"
assert_body '"likes":"0"' "unlike decrements the aggregate once"
code="$(engagement_request like)"
assert_code "$code" 200 "article can be liked after unlike"

python3 - "$RUNTIME_ROOT/data/vjblog.db" <<'PY'
import sqlite3, sys
with sqlite3.connect(sys.argv[1]) as db:
    db.execute("INSERT INTO posts(title,slug,status,is_private) VALUES('Draft social fixture','draft-social-fixture','draft',0)")
    db.execute("INSERT INTO posts(title,slug,status,is_private) VALUES('Private social fixture','private-social-fixture','published',1)")
PY
for hidden_slug in draft-social-fixture private-social-fixture; do
    code="$(engagement_request view "$hidden_slug")"
    assert_code "$code" 404 "$hidden_slug cannot receive a public view"
    code="$(engagement_request like "$hidden_slug")"
    assert_code "$code" 404 "$hidden_slug cannot receive a public like"
done
code="$(request "$BASE/api/posts?page=1")"
assert_code "$code" 200 "article list returns engagement totals"
assert_body '"views":"2"' "article list reflects the updated view aggregate"
assert_body '"likes":"1"' "article list reflects the updated like aggregate"
archive_year="$(date +%Y)"
for list_path in "/api/feed" "/api/search?q=Hello" "/api/archive/$archive_year" "/api/categories/general" "/api/tags/foundation"; do
    code="$(request "$BASE$list_path")"
    assert_code "$code" 200 "$list_path exposes public article engagement counts"
    assert_body '"views":"2"' "$list_path includes article views"
    assert_body '"likes":"1"' "$list_path includes article likes"
done
pass "engagement HTTP behavior covers view expiry, retries, likes, and visibility"

for _ in $(seq 1 101); do
    code="$(request "$BASE/health")"
    [[ "$code" = 200 ]] || fail "API gateway limited a request without a configured threshold"
done
pass "API gateway leaves the default rate limit disabled after 101 requests"

code="$(request -H 'Content-Type: application/json' -H 'X-Request-ID: jwt-live-login' \
    -X POST --data '{"username":"admin","password":"admin"}' "$BASE/api/auth/login")"
assert_code "$code" 200 "Bearer login over the real listener"
assert_body '"access_token":' "login returns an access token"
assert_body '"refresh_token":' "login returns a refresh token"
assert_no_header 'Set-Cookie:' "Bearer login does not mint cookies"
access_token="$(json_field access_token)"
refresh_token="$(json_field refresh_token)"
[[ -n "$access_token" && -n "$refresh_token" ]] || fail "login token manager fields are empty"
pass "login token manager fields are non-empty"

for mutation in unknown-kid none-algorithm tampered-claims tampered-signature malformed-header-json; do
    forged_token="$(forge_access_token "$mutation")"
    code="$(request -H "Authorization: Bearer $forged_token" "$BASE/api/auth/session")"
    assert_code "$code" 401 "JWT $mutation is rejected by the real listener"
    assert_body '"error":"unauthorized"' "JWT $mutation has a stable error"
done

code="$(request -H "Authorization: Bearer ${access_token} trailing" "$BASE/api/auth/session")"
assert_code "$code" 401 "Authorization header injection is rejected by the real listener"
assert_body '"error":"unauthorized"' "Authorization header injection has a stable error"

code="$(request -H "Authorization: Bearer $access_token" -H 'Origin: https://attacker.example' "$BASE/api/auth/session")"
assert_code "$code" 403 "attacker origin is rejected by the real listener"
assert_body '"error":"origin_not_allowed"' "attacker origin has a stable error"

code="$(request -H "Authorization: Bearer $access_token" -H 'X-Request-ID: jwt-live-session' \
    "$BASE/api/auth/session")"
assert_code "$code" 200 "Bearer session over the real listener"
assert_body '"username":"admin"' "session returns the authenticated user"

code="$(request -H "Authorization: Bearer $access_token" "$BASE/api/v1/admin/posts")"
assert_code "$code" 200 "authenticated admin post list over the real listener"
assert_body '"items":' "admin post list returns a JSON collection"

for admin_read in pages categories tags media; do
    code="$(request -H "Authorization: Bearer $access_token" "$BASE/api/v1/admin/$admin_read")"
    assert_code "$code" 200 "authenticated admin $admin_read list over the real listener"
    assert_body '"items":' "admin $admin_read list returns a JSON collection"
done
code="$(request -H "Authorization: Bearer $access_token" "$BASE/api/v1/admin/settings")"
assert_code "$code" 200 "authenticated admin settings over the real listener"
assert_body '"settings":' "admin settings returns a JSON object"
code="$(request -H "Authorization: Bearer $access_token" "$BASE/api/v1/admin/pages/999999")"
assert_code "$code" 404 "admin page detail returns not found over the real listener"
assert_body '"not_found"' "admin page detail has a stable missing error"

post_body='{"title":"Live route post","slug":"live-route-post","excerpt":"listener route","body_source":"# Live route","status":"draft","category_ids":[],"tag_ids":[]}'
code="$(request -H "Authorization: Bearer $access_token" -H 'Content-Type: application/json' \
    -X POST --data '{' "$BASE/api/v1/admin/posts")"
assert_code "$code" 400 "admin post create rejects malformed JSON"
assert_body '"invalid_request"' "malformed post create has a stable error"
code="$(request -H "Authorization: Bearer $access_token" -H 'Content-Type: application/json' \
    -X POST --data '[]' "$BASE/api/v1/admin/posts")"
assert_code "$code" 400 "admin post create rejects a non-object JSON value"
assert_body '"invalid_request"' "non-object post create has a stable error"
code="$(request -H "Authorization: Bearer $access_token" -H 'Content-Type: application/json' \
    -X POST --data "$post_body" "$BASE/api/v1/admin/posts")"
assert_code "$code" 201 "admin post create over the real listener"
post_id="$(json_nested_field post id)"
[[ -n "$post_id" ]] || fail "admin post create did not return an id"
pass "admin post create returns a persisted id"

post_update='{"title":"Live route post updated","slug":"live-route-post","excerpt":"updated listener route","body_source":"# Updated route","status":"published","category_ids":[],"tag_ids":[]}'
code="$(request -H "Authorization: Bearer $access_token" -H 'Content-Type: application/json' \
    -X PATCH --data '{' "$BASE/api/v1/admin/posts/$post_id")"
assert_code "$code" 400 "admin post update rejects malformed JSON"
assert_body '"invalid_request"' "malformed post update has a stable error"
code="$(request -H "Authorization: Bearer $access_token" -H 'Content-Type: application/json' \
    -X PATCH --data '[]' "$BASE/api/v1/admin/posts/$post_id")"
assert_code "$code" 400 "admin post update rejects a non-object JSON value"
assert_body '"invalid_request"' "non-object post update has a stable error"
code="$(request -H "Authorization: Bearer $access_token" -H 'Content-Type: application/json' \
    -X PATCH --data "$post_update" "$BASE/api/v1/admin/posts/$post_id")"
assert_code "$code" 200 "admin post update over the real listener"
assert_body '"published"' "admin post update persists the published state"

post_version="$(json_nested_field post updated_at)"
[[ -n "$post_version" ]] || fail "admin post did not return a version"
code="$(request -H "Authorization: Bearer $access_token" -H 'Content-Type: application/json' \
    -X POST --data "{\"expected_updated_at\":\"$post_version\"}" "$BASE/api/v1/admin/posts/$post_id/trash")"
assert_code "$code" 200 "admin post moves to Trash over the real listener"
post_version="$(json_nested_field post updated_at)"
[[ -n "$post_version" ]] || fail "trashed post did not return a version"
code="$(request -H "Authorization: Bearer $access_token" -H 'Content-Type: application/json' \
    -X DELETE --data "{\"expected_updated_at\":\"$post_version\"}" "$BASE/api/v1/admin/posts/$post_id")"
assert_code "$code" 200 "admin post delete over the real listener"

page_body='{"title":"Live route page","slug":"live-route-page","excerpt":"listener page","body_source":"# Live page","status":"draft","show_in_nav":"1","nav_order":"1","nav_label":"Live page","cover_media_id":"0","seo_title":"","seo_description":""}'
code="$(request -H "Authorization: Bearer $access_token" -H 'Content-Type: application/json' \
    -X POST --data "$page_body" "$BASE/api/v1/admin/pages")"
assert_code "$code" 201 "admin page create over the real listener"
page_id="$(json_nested_field page id)"
[[ -n "$page_id" ]] || fail "admin page create did not return an id"
pass "admin page create returns a persisted id"

page_version="$(json_nested_field page updated_at)"
[[ -n "$page_version" ]] || fail "admin page did not return a version"
code="$(request -H "Authorization: Bearer $access_token" -H 'Content-Type: application/json' \
    -X POST --data "{\"expected_updated_at\":\"$page_version\"}" "$BASE/api/v1/admin/pages/$page_id/trash")"
assert_code "$code" 200 "admin page moves to Trash over the real listener"
code="$(request -H "Authorization: Bearer $access_token" \
    "$BASE/api/v1/admin/pages?status=trash&q=live-route-page")"
assert_code "$code" 200 "admin page Trash lists the current version"
page_version="$(python3 -c 'import json, sys; print(next(item["updated_at"] for item in json.load(sys.stdin)["items"] if str(item["id"]) == sys.argv[1]))' "$page_id" < "$BODY")"
[[ -n "$page_version" ]] || fail "trashed page did not return a version"
code="$(request -H "Authorization: Bearer $access_token" -H 'Content-Type: application/json' \
    -X DELETE --data "{\"expected_updated_at\":\"$page_version\"}" "$BASE/api/v1/admin/pages/$page_id")"
assert_code "$code" 200 "admin page delete over the real listener"

taxonomy_body='{"name":"Live route category","slug":"live-route-category","description":"listener taxonomy"}'
code="$(request -H "Authorization: Bearer $access_token" -H 'Content-Type: application/json' \
    -X POST --data "$taxonomy_body" "$BASE/api/v1/admin/categories")"
assert_code "$code" 201 "admin category create over the real listener"
category_id="$(json_nested_field item id)"
[[ -n "$category_id" ]] || fail "admin category create did not return an id"
code="$(request -H "Authorization: Bearer $access_token" -X DELETE \
    "$BASE/api/v1/admin/categories/$category_id")"
assert_code "$code" 200 "admin category delete over the real listener"

settings_body='{"site_title":"Live route site","site_tagline":"Listener","site_description":"Listener settings","site_footer_text":"","site_about_url":"/about","site_github_url":"","site_x_url":"","site_logo_media_id":"0","site_favicon_media_id":"0","public_theme":"default","author_display_name":"Admin","author_bio":"","author_avatar_media_id":"0","author_website_url":"","author_github_url":"","author_x_url":""}'
code="$(request -H "Authorization: Bearer $access_token" -H 'Content-Type: application/json' \
    -X PATCH --data "$settings_body" "$BASE/api/v1/admin/settings")"
assert_code "$code" 200 "admin settings update over the real listener"
assert_body '"Live route site"' "admin settings update persists the site title"

code="$(request -H "Authorization: Bearer $access_token" \
    "$BASE/api/v1/admin/media/999999/preview")"
assert_code "$code" 404 "admin media preview route over the real listener"
assert_body '"not_found"' "admin media preview returns a stable missing-media error"

code="$(request -H 'Content-Type: application/json' -H 'Origin: https://frontend.example.test' \
    -X POST --data "{\"refresh_token\":\"$refresh_token\"}" "$BASE/api/auth/refresh")"
assert_code "$code" 200 "refresh rotation over the real listener"
replacement_access="$(json_field access_token)"
replacement_refresh="$(json_field refresh_token)"
[[ -n "$replacement_access" && -n "$replacement_refresh" && "$replacement_refresh" != "$refresh_token" ]] || fail "refresh rotation did not return a replacement pair"
pass "refresh rotation returns a replacement pair"

code="$(request -H 'Content-Type: application/json' -X POST \
    --data "{\"refresh_token\":\"$refresh_token\"}" "$BASE/api/auth/refresh")"
assert_code "$code" 401 "refresh replay is rejected by the real listener"
assert_body '"error":"refresh_invalid"' "refresh replay has a stable error"

code="$(request -H 'Content-Type: application/json' -X POST \
    --data "{\"refresh_token\":\"$replacement_refresh\"}" "$BASE/api/auth/logout")"
assert_code "$code" 200 "logout over the real listener"
assert_body '"ok":true' "logout returns the stable response"

code="$(request -H 'Content-Type: application/json' -H 'X-VJBlog-Auth: browser' -H "Origin: $BASE" \
    -X POST --data '{"username":"admin","password":"admin"}' "$BASE/api/auth/login")"
assert_code "$code" 200 "same-origin browser login"
browser_cookie="$(awk 'tolower($1) == "set-cookie:" { split($2, fields, ";"); print fields[1] }' "$HEADERS")"
[[ "$browser_cookie" == vjblog_refresh=* ]] || fail "browser login did not issue a session cookie"

for restore_attempt in 1 2; do
    code="$(request -H 'Content-Type: application/json' -H 'X-VJBlog-Auth: browser' -H "Origin: $BASE" \
        -H "Cookie: $browser_cookie" -X POST --data '{}' "$BASE/api/auth/restore")"
    assert_code "$code" 200 "browser restore preserves the session on attempt $restore_attempt"
    assert_body '"access_token":' "browser restore issues an access token"
    assert_no_header 'Set-Cookie:' "browser restore leaves the existing cookie in place"
done
code="$(request -H 'Content-Type: application/json' -H 'X-VJBlog-Auth: browser' \
    -H 'Origin: https://frontend.example.test' -H "Cookie: $browser_cookie" \
    -X POST --data '{}' "$BASE/api/auth/restore")"
assert_code "$code" 403 "browser restore rejects even an allowed cross-origin client"
code="$(request -H 'Content-Type: application/json' -H 'X-VJBlog-Auth: browser' -H "Origin: $BASE" \
    -H "Cookie: $browser_cookie" -X POST --data '{}' "$BASE/api/auth/logout")"
assert_code "$code" 200 "browser logout succeeds"
code="$(request -H 'Content-Type: application/json' -H 'X-VJBlog-Auth: browser' -H "Origin: $BASE" \
    -H "Cookie: $browser_cookie" -X POST --data '{}' "$BASE/api/auth/restore")"
assert_code "$code" 401 "browser restore rejects a signed-out session cookie"

code="$(request -H 'X-Request-ID: jwt-live-missing-bearer' "$BASE/api/auth/session")"
assert_code "$code" 401 "session without Bearer is rejected by the real listener"
assert_body '"error":"unauthorized"' "missing Bearer has a stable error"

code="$(request -H 'Content-Type: application/json' -H 'Cookie: vjblog_session=legacy-only' \
    -X POST --data '{}' "$BASE/api/v1/admin/posts")"
assert_code "$code" 401 "cookie-only mutation is rejected by the real listener"
assert_body '"error":"unauthorized"' "cookie-only mutation has a stable error"
grep -qF '[AUTH_FAILURE] req=' "$LOG" || fail "real listener does not emit authentication failure telemetry"
grep -qF 'reason=missing_bearer' "$LOG" || fail "real listener telemetry has no stable reason class"
grep -qF 'GET /api/auth/session 401 req=jwt-live-missing-bearer' "$LOG" || fail "access log does not record the committed authentication status"
if grep -qF 'legacy-only' "$LOG"; then
    fail "real listener telemetry leaked cookie material"
fi
pass "real listener authentication telemetry has request id, reason class, and no token material"

code="$(request -X OPTIONS -H 'Origin: https://frontend.example.test' \
    -H 'Access-Control-Request-Method: POST' \
    -H 'Access-Control-Request-Headers: Authorization, Content-Type' "$BASE/api/auth/refresh")"
assert_code "$code" 204 "Bearer CORS preflight over the real listener"
grep -Eiq '^Access-Control-Allow-Origin: https://frontend\.example\.test' "$HEADERS" || fail "CORS origin is not exact"
grep -Eiq '^Access-Control-Allow-Headers: .*Authorization' "$HEADERS" || fail "CORS does not allow Authorization"
pass "real listener exposes exact origin and Authorization CORS policy"

# Re-enter the same ordinary API product in production mode to prove the
# transport boundary is enforced by the real listener, not only an in-process
# contract fixture. Use a generated Ed25519 pair solely to satisfy the normal
# production configuration requirement; no test-only request path is used.
readarray -t production_keypair < <(python3 - <<'PY'
from cryptography.hazmat.primitives import serialization
from cryptography.hazmat.primitives.asymmetric.ed25519 import Ed25519PrivateKey

private_key = Ed25519PrivateKey.generate()
public_key = private_key.public_key()
public = public_key.public_bytes(serialization.Encoding.Raw, serialization.PublicFormat.Raw)
seed = private_key.private_bytes(serialization.Encoding.Raw, serialization.PrivateFormat.Raw, serialization.NoEncryption())
print(public.hex())
print((seed + public).hex())
PY
)
production_port=$((PORT + 1))
PORT="$production_port"
BASE="http://127.0.0.1:${PORT}"
stop_server
if [[ -n "$VJBLOG_API_BINARY" ]]; then
    start_owned_server env \
        VJ_ENV=production VJBLOG_ROOT="$RUNTIME_ROOT" VJBLOG_PORT="$PORT" \
        VJBLOG_PACKAGE_ROOT="$REPO_ROOT/vjblog" \
        VJBLOG_CORS_ORIGIN="https://frontend.example.test" \
        VJBLOG_JWT_ACTIVE_KID=security-gate \
        VJBLOG_PUBLIC_ORIGIN="https://blog.example" \
        VJBLOG_RATE_LIMIT_ENABLED=1 \
        VJBLOG_RATE_LIMIT_MAX_REQUESTS=8 \
        VJBLOG_JWT_PUBLIC_KEY_HEX="${production_keypair[0]}" \
        VJBLOG_JWT_PRIVATE_KEY_HEX="${production_keypair[1]}" \
        "$VJ_BIN" run "$VJBLOG_API_BINARY" --
else
    start_owned_server env \
        VJ_ENV=production VJBLOG_ROOT="$RUNTIME_ROOT" VJBLOG_PORT="$PORT" \
        VJBLOG_PACKAGE_ROOT="$REPO_ROOT/vjblog" \
        VJBLOG_CORS_ORIGIN="https://frontend.example.test" \
        VJBLOG_JWT_ACTIVE_KID=security-gate \
        VJBLOG_PUBLIC_ORIGIN="https://blog.example" \
        VJBLOG_RATE_LIMIT_ENABLED=1 \
        VJBLOG_RATE_LIMIT_MAX_REQUESTS=8 \
        VJBLOG_JWT_PUBLIC_KEY_HEX="${production_keypair[0]}" \
        VJBLOG_JWT_PRIVATE_KEY_HEX="${production_keypair[1]}" \
        "$VJ_BIN" run "$APP"
fi
for _ in $(seq 1 480); do
    if health_status="$(curl --silent --show-error --noproxy '*' --connect-timeout 1 --max-time 2 \
        -H 'Host: localhost' -o "$BODY" -w '%{http_code}' "$BASE/health")" &&
        [[ "$health_status" == 200 ]]; then
        break
    fi
    if ! kill -0 "$SERVER_PID" 2>/dev/null; then
        fail "production API process exited before becoming ready"
    fi
    sleep 0.25
done
code="$(request -H 'Host: blog.example' "$BASE/health")"
assert_code "$code" 400 "production non-localhost HTTP is rejected by the real listener"
assert_body '"error":"https_required"' "production non-localhost HTTP has a stable error"
code="$(request -H 'Host: blog.example' -H 'X-Forwarded-Proto: https' "$BASE/health")"
assert_code "$code" 200 "production accepts HTTPS forwarded by loopback for the configured public host"
code="$(request -H 'Host: other.example' -H 'X-Forwarded-Proto: https' "$BASE/health")"
assert_code "$code" 400 "production rejects HTTPS forwarding for a different host"
code="$(request -H 'Host: localhost' "$BASE/health")"
assert_code "$code" 200 "production localhost HTTP remains allowed by the real listener"
for _ in $(seq 1 8); do
    code="$(request -H 'Host: blog.example' -H 'X-Forwarded-Proto: https' -H 'X-Real-IP: 192.0.2.1' "$BASE/health")"
    assert_code "$code" 200 "one proxied client can use its own request budget"
done
code="$(request -H 'Host: blog.example' -H 'X-Forwarded-Proto: https' -H 'X-Real-IP: 192.0.2.1' "$BASE/health")"
assert_code "$code" 429 "the first proxied client exhausts its budget"
code="$(request -H 'Host: blog.example' -H 'X-Forwarded-Proto: https' -H 'X-Real-IP: 192.0.2.2' "$BASE/health")"
assert_code "$code" 200 "a second proxied client keeps an independent budget"

echo "real HTTP JWT auth integration passed"
