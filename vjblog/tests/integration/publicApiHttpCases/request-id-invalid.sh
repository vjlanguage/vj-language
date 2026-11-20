run_selected_case() {
    request -H 'X-Request-ID: invalid/request' "$BASE/health"
    assert_status 200 "GET /health handles an invalid request id"
    assert_header 'X-Request-ID: [0-9a-f-]{36}' "invalid request id falls back to a generated UUID"
}
