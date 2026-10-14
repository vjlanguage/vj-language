#!/usr/bin/env python3
"""Verify the B05 project-owned HTTP client response head/body slice."""

from pathlib import Path
import sys


ROOT = Path(__file__).resolve().parents[3]
SOURCE = ROOT / "src/vm/net_backend_libuv_http_client.cpp"
HEADER = ROOT / "include/vj/net_backend_libuv_http_client_impl.hpp"
TEST = ROOT / "tests/unit/test_cpp20_runtime.cpp"
BUILD = ROOT / "build/tests/cpp20.zig"


def require(text: str, snippet: str, label: str) -> None:
    if snippet not in text:
        raise AssertionError(f"missing {label}: {snippet}")


def main() -> int:
    source = SOURCE.read_text(encoding="utf-8")
    header = HEADER.read_text(encoding="utf-8")
    test = TEST.read_text(encoding="utf-8")
    build = BUILD.read_text(encoding="utf-8")
    start = test.index("static void test_libuv_http_client_response_head_lifecycle")
    focused = test[start:test.index(
        "static void test_network_http_request_head_protocol", start)]

    for forbidden, label in (
        ("libhv", "libhv dependency"),
        ("requests::", "vendor HTTP client"),
        ("curl", "external process fallback"),
        ("uv_loop_t", "second loop ownership"),
        ("uv_run(", "nested event loop"),
    ):
        if forbidden in source or forbidden in header:
            raise AssertionError(f"forbidden {label}: {forbidden}")

    for snippet, label in (
        ("VjHttpResponseHeadParser response_parser", "B03 response parser"),
        ("std::optional<VjHttpBodyDecoder> response_body_decoder", "B03 body decoder"),
        ("net_libuv_transport_start_read_impl", "B02 read admission"),
        ("net_libuv_transport_read_available_impl", "B02 read availability"),
        ("net_libuv_transport_read_copy_impl", "bounded read copy"),
        ("VjNetLibuvHttpClientConnectState::Reading", "reading state"),
        ("VjNetLibuvHttpClientConnectState::ResponseHeadComplete", "head complete state"),
        ("VjNetLibuvHttpClientConnectState::ReadingBody", "body reading state"),
        ("VjNetLibuvHttpClientConnectState::ResponseBodyComplete", "body complete state"),
        ("VjNetLibuvHttpClientError::ResponseMalformed", "malformed response mapping"),
        ("VjNetLibuvHttpClientError::ResponseEof", "response EOF mapping"),
        ("VjNetLibuvHttpClientError::ReadFailed", "read failure mapping"),
        ("VjNetLibuvHttpClientError::ResponseBodyMalformed", "malformed body mapping"),
        ("VjNetLibuvHttpClientError::ResponseBodyTooLarge", "body limit mapping"),
        ("VjNetLibuvHttpClientError::ResponseBodyEof", "body EOF mapping"),
        ("response_remainder", "copied response remainder"),
        ("response_body_remainder", "copied body remainder"),
    ):
        require(source, snippet, label)

    for snippet, label in (
        ("redirect head fields are copied exactly", "response head positive"),
        ("binary remainder is preserved", "binary remainder positive"),
        ("malformed head fails closed", "malformed response negative"),
        ("remote EOF before head is terminal", "remote EOF negative"),
        ("duplicate response read is rejected", "duplicate read negative"),
        ("fixed body need-more is preserved", "fixed body need-more"),
        ("fixed body and next-message remainder are exact", "fixed body positive"),
        ("no-body status completes without payload", "no-body positive"),
        ("declared body overflow fails before allocation", "body limit negative"),
        ("malformed body fails closed", "body framing negative"),
        ("body EOF before declared length is terminal", "body EOF negative"),
        ("VM cleanup drains transport realm", "VM cleanup evidence"),
        ("native cleanup drains transport realm", "native cleanup evidence"),
        ("VM owner is created", "VM owner evidence"),
        ("native owner begins shutdown", "native owner evidence"),
    ):
        require(focused, snippet, label)

    require(build, 'run_libuv_http_client_response.addArg("--libuv-http-client-response")',
            "focused build target")
    print("PASS: libuv HTTP client response head/body parsing is project-owned and bounded")
    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except AssertionError as error:
        print(f"FAIL: {error}", file=sys.stderr)
        raise SystemExit(1)
