run_selected_case() {
    request -H "X-Request-ID: live-error-001" "$BASE/api/does-not-exist"
    assert_status 404 "unknown API route"
    assert_body '"error":"not_found"' "unknown API route returns stable error"
    assert_header 'X-Request-ID: live-error-001' "API error echoes request id"
    assert_header 'Content-Type: application/json; charset=utf-8' "API error sends JSON content type"
    assert_header 'Cache-Control: no-store, max-age=0, must-revalidate' "API error disables cached authentication failures"
    assert_header 'Referrer-Policy: strict-origin-when-cross-origin[[:space:]]*$' "API error sends standard referrer policy"

    request "$BASE/media/does-not-exist"
    assert_status 404 "unknown media path"
    assert_header 'Referrer-Policy: no-referrer[[:space:]]*$' "media error sends media referrer policy"
}
