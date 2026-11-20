run_selected_case() {
    request_id_128="$(printf '%128s' '' | tr ' ' a)"
    request -H "X-Request-ID: $request_id_128" "$BASE/health"
    assert_status 200 "GET /health accepts a 128-byte ASCII request id"
    assert_header "X-Request-ID: $request_id_128" "128-byte ASCII request id is preserved"
}
