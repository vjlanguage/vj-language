run_selected_case() {
    request_id_129="$(printf '%129s' '' | tr ' ' a)"
    request -H "X-Request-ID: $request_id_129" "$BASE/health"
    assert_status 200 "GET /health handles an oversized request id"
    assert_header 'X-Request-ID: [0-9a-f-]{36}' "oversized request id falls back to a generated UUID"
}
