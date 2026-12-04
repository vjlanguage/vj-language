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

    request "$BASE/api/posts?limit=2&page=1"
    assert_status 200 "GET /api/posts accepts limit and page together"
    assert_body '"page":"1"' "GET /api/posts preserves the requested page"
    assert_body '"page_size":"2"' "GET /api/posts preserves the requested page size"

    request "$BASE/api/posts?limit=2&limit=3&page=2&page=3"
    assert_status 200 "GET /api/posts handles duplicate pagination parameters"
    assert_body '"page":"1"' "GET /api/posts defaults duplicate page values"
    assert_body '"page_size":"10"' "GET /api/posts defaults duplicate limit values"
}
