run_selected_case() {
    request -X POST "$BASE/api/posts"
    assert_status 405 "API rejects unsupported methods"
    assert_body '"error":"method_not_allowed"' "unsupported method returns stable error"
}
