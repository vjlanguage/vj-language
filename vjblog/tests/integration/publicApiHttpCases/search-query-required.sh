run_selected_case() {
    request "$BASE/api/search"
    assert_status 400 "GET /api/search rejects missing query"
    assert_body '"error":"invalid_query"' "GET /api/search returns invalid_query"
}
