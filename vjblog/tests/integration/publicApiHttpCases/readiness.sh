run_selected_case() {
    request -H "X-Request-ID: live-health-001" "$BASE/health"
    assert_status 200 "GET /health readiness"
    assert_body '"status":"ok"' "GET /health reports readiness"
    assert_header 'X-Request-ID: live-health-001' "GET /health echoes request id"
    assert_header 'X-Content-Type-Options: nosniff' "GET /health sends nosniff"
    assert_no_header 'Access-Control-Allow-Origin:' "same-origin API does not enable CORS by default"
}
