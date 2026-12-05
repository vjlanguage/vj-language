run_selected_case() {
    request -H "X-Request-ID: live-posts-001" "$BASE/api/posts"
    assert_status 200 "GET /api/posts"
    assert_body '"items":[' "GET /api/posts returns a collection"
    assert_header 'X-Request-ID: live-posts-001' "GET /api/posts echoes request id"
    assert_header 'X-Content-Type-Options: nosniff' "GET /api/posts sends nosniff"
    assert_header 'Cache-Control: no-store, max-age=0, must-revalidate' "GET /api/posts disables session-sensitive caching"

    cp "$BODY" "$RUN_ROOT/default-posts.json"
    request "$BASE/api/posts?page=1&limit=invalid"
    assert_status 200 "GET /api/posts normalizes default pagination"
    cmp "$BODY" "$RUN_ROOT/default-posts.json" || fail "default-equivalent pagination changed the response"

    python3 - "$RUNTIME_ROOT/data/vjblog.db" <<'PY'
import sqlite3
import sys

with sqlite3.connect(sys.argv[1]) as database:
    database.execute(
        "INSERT INTO posts(title,slug,status,is_private,published_at) "
        "VALUES(?,?,'published',0,CURRENT_TIMESTAMP)",
        ("Cache invalidation", "cache-invalidation-check"),
    )
PY
    request "$BASE/api/posts"
    assert_body '"slug":"cache-invalidation-check"' "GET /api/posts observes an external SQLite commit"

    python3 - "$RUNTIME_ROOT/data/vjblog.db" <<'PY'
import sqlite3
import sys

with sqlite3.connect(sys.argv[1]) as database:
    database.execute(
        "INSERT INTO posts(title,slug,status,is_private,published_at) "
        "VALUES(?,?,'scheduled',0,datetime('now','+5 seconds'))",
        ("Scheduled cache invalidation", "scheduled-cache-invalidation-check"),
    )
PY
    request "$BASE/api/posts"
    if grep -qF '"slug":"scheduled-cache-invalidation-check"' "$BODY"; then
        fail "scheduled post became visible before its publication time"
    fi
    scheduled_visible=false
    for _ in $(seq 1 32); do
        sleep 0.25
        request "$BASE/api/posts"
        if grep -qF '"slug":"scheduled-cache-invalidation-check"' "$BODY"; then
            scheduled_visible=true
            break
        fi
    done
    [[ "$scheduled_visible" == true ]] || fail "scheduled post stayed hidden after its publication time"
    pass "GET /api/posts invalidates its snapshot at a scheduled visibility boundary"

    request "$BASE/api/posts?limit=2&page=1"
    assert_status 200 "GET /api/posts accepts limit and page together"
    assert_body '"page":"1"' "GET /api/posts preserves the requested page"
    assert_body '"page_size":"2"' "GET /api/posts preserves the requested page size"

    request "$BASE/api/posts?limit=2&limit=3&page=2&page=3"
    assert_status 200 "GET /api/posts handles duplicate pagination parameters"
    assert_body '"page":"1"' "GET /api/posts defaults duplicate page values"
    assert_body '"page_size":"10"' "GET /api/posts defaults duplicate limit values"
}
