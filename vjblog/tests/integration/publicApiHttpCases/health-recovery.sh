run_selected_case() {
    mv "$RUNTIME_ROOT/media/derived" "$RUNTIME_ROOT/media/derived.saved"
    request "$BASE/health"
    assert_status 500 "GET /health rejects a missing required directory"
    assert_body '"derived_dir_ready":false' "GET /health reports a missing required directory"
    mv "$RUNTIME_ROOT/media/derived.saved" "$RUNTIME_ROOT/media/derived"

    mv "$RUNTIME_ROOT/media/derived" "$RUNTIME_ROOT/media/derived.saved"
    : > "$RUNTIME_ROOT/media/derived"
    request "$BASE/health"
    assert_status 500 "GET /health rejects a file in place of a directory"
    assert_body '"derived_dir_ready":false' "GET /health reports a non-directory path"
    rm "$RUNTIME_ROOT/media/derived"
    mv "$RUNTIME_ROOT/media/derived.saved" "$RUNTIME_ROOT/media/derived"

    request "$BASE/health"
    assert_status 200 "GET /health recovers after directory restoration"
}
