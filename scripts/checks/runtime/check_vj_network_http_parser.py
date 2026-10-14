#!/usr/bin/env python3
"""Verify B03's project-owned strict streaming HTTP/1 request-head slice."""

from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parents[3]
SOURCE = ROOT / "src/vm/net_http_protocol.cpp"
HEADER = ROOT / "include/vj/net_http_protocol_impl.hpp"
TEST = ROOT / "tests/unit/test_cpp20_runtime.cpp"
BUILD = ROOT / "build/compiler_core.zig"
TEST_BUILD = ROOT / "build/tests/cpp20.zig"

def require(text: str, snippet: str, label: str) -> None:
    if snippet not in text:
        raise AssertionError(f"missing {label}: {snippet}")

def main() -> int:
    source = SOURCE.read_text(encoding="utf-8")
    header = HEADER.read_text(encoding="utf-8")
    test = TEST.read_text(encoding="utf-8")
    build = BUILD.read_text(encoding="utf-8")
    test_build = TEST_BUILD.read_text(encoding="utf-8")
    test_start = test.index("static void test_network_http_request_head_protocol")
    parser_test = test[test_start:test.index(
        "static void test_libuv_transport_tcp_bounded_write_lifecycle", test_start)]

    for forbidden, label in (("libhv", "libhv parser dependency"),
                             ("HttpParser.h", "uWebSockets parser dependency"),
                             ("http_parser.h", "legacy node parser dependency"),
                             ("strstr(", "NUL-terminated boundary guess"),
                             ("strlen(static_cast<const char*>", "unbounded input scan")):
        if forbidden in source:
            raise AssertionError(f"forbidden {label}: {forbidden}")
    for snippet, label in (
        ("VJ_HTTP_MAX_REQUEST_LINE_BYTES", "request-line limit"),
        ("VJ_HTTP_MAX_HEADER_BYTES", "aggregate header limit"),
        ("VJ_HTTP_MAX_HEADER_COUNT", "header-count limit"),
        ("VJ_HTTP_MAX_HEADER_VALUE_BYTES", "field-value limit"),
        ("class VjHttpRequestHeadParser", "project-owned parser"),
        ("VjHttpParseState::NeedMore", "streaming state"),
        ("std::string_view remainder()", "body-prefix preservation"),
        ("net_http_serialize_request_head_impl", "serializer contract"),
    ):
        require(header, snippet, label)
    for snippet, label in (
        ('buffer_.find("\\r\\n\\r\\n")', "strict head boundary"),
        ("state_ = VjHttpParseState::Failed", "terminal failure state"),
        ("valid_token(method)", "method grammar"),
        ("valid_target(target)", "target grammar"),
        ("VjHttpParseError::MissingHost", "HTTP/1.1 Host gate"),
        ("VjHttpParseError::ConflictingMessageLength", "smuggling gate"),
        ("validator.feed", "serializer self-validation"),
    ):
        require(source, snippet, label)
    for snippet, label in (
        ("one-byte slow input completes only after full head", "slow-input positive"),
        ("parser preserves body prefix after head boundary", "remainder evidence"),
        ("serializer emits canonical CRLF request head", "serializer positive"),
        ("bare LF request fails closed", "line-ending negative"),
        ("duplicate Host fails closed", "duplicate-host negative"),
        ("conflicting body framing fails closed", "framing negative"),
        ("header-count limit fails closed", "count-limit negative"),
        ("aggregate header limit fails closed", "aggregate-limit negative"),
        ("serializer rejects header injection", "serializer negative"),
        ("native parser honors HTTP/1.0 keep-alive token", "native positive"),
    ):
        require(parser_test, snippet, label)
    if build.count('b.path("src/vm/net_http_protocol.cpp")') != 3:
        raise AssertionError("HTTP protocol owner must be wired to libuv consumers and runtime")
    require(test_build, 'run_network_http_parser.addArg("--network-http-parser")',
            "focused target")
    print("PASS: HTTP/1 request-head parser is strict, streaming, bounded, and libhv-free")
    return 0

if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except AssertionError as error:
        print(f"FAIL: {error}", file=sys.stderr)
        raise SystemExit(1)
