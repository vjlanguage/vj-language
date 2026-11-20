run_selected_case() {
    stop_server
    start_server "https://frontend.example.test"
    request -X OPTIONS -H "Origin: https://frontend.example.test" "$BASE/api/posts"
    assert_status 204 "CORS preflight"
    assert_header 'Access-Control-Allow-Origin: https://frontend.example.test' "CORS allows only configured origin"
    assert_no_header 'Access-Control-Allow-Credentials:' "CORS does not enable ambient cookie credentials"
    assert_header 'Access-Control-Allow-Methods: GET, POST, PATCH, DELETE, OPTIONS' "CORS advertises API mutation methods"
    assert_header 'Access-Control-Allow-Headers: Accept, Content-Type, Authorization, X-Request-ID' "CORS permits the Bearer Authorization header"
}
