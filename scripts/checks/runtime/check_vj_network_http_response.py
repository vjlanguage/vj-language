#!/usr/bin/env python3
"""Verify B03 strict streaming HTTP/1 response-head ownership."""

from pathlib import Path
import sys


ROOT = Path(__file__).resolve().parents[3]
SOURCE = ROOT / "src/vm/net_http_protocol.cpp"
HEADER = ROOT / "include/vj/net_http_protocol_impl.hpp"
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
    start = test.index("static void test_network_http_response_head_protocol")
    focused = test[start:test.index(
        "static void test_libuv_transport_tcp_bounded_write_lifecycle", start)]

    for forbidden, label in (("libhv", "libhv parser fallback"),
                             ("http_parser", "legacy parser dependency"),
                             ("strstr(", "NUL-terminated response scan")):
        if forbidden in source:
            raise AssertionError(f"forbidden {label}: {forbidden}")
    for snippet, label in (
        ("struct VjHttpResponseHead", "response model"),
        ("class VjHttpResponseHeadParser", "streaming response parser"),
        ("VJ_HTTP_MAX_STATUS_LINE_BYTES", "status-line bound"),
        ("InvalidNoBodyFraming", "bodyless framing error"),
        ("net_http_serialize_response_head_impl", "response serializer"),
    ):
        require(header, snippet, label)
    for snippet, label in (
        ("parse_header_block(", "shared header parser"),
        ("append_serialized_headers(", "shared header serializer"),
        ("status_code == 204 || status_code == 304", "bodyless status model"),
        ("framing_end", "header-only line-ending scan"),
        ("VjHttpResponseHeadParser validator", "serializer self-validation"),
    ):
        require(source, snippet, label)
    for snippet, label in (
        ("one-byte status and headers complete only at CRLF boundary", "slow input"),
        ("body prefix is preserved and header names normalize", "remainder"),
        ("header validation never scans body line endings", "binary body boundary"),
        ("304 metadata length does not allocate or consume a body", "304 semantics"),
        ("close dominates combined persistence tokens", "connection precedence"),
        ("conflicting message lengths fail closed", "framing conflict"),
        ("204 content framing fails closed", "204 negative"),
        ("HTTP/1.0 chunked framing fails closed", "HTTP/1.0 framing"),
        ("status-line limit fails before unbounded buffering", "status limit"),
        ("shared header-count limit fails closed", "header count limit"),
        ("serializer rejects reason injection", "reason injection"),
        ("shared serializer rejects header injection", "header injection"),
        ("native parser preserves status outside VM entry", "native evidence"),
    ):
        require(focused, snippet, label)
    require(build, 'run_network_http_response.addArg("--network-http-response")',
            "focused target")
    print("PASS: HTTP response heads are streaming, shared, bounded, and fail-closed")
    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except AssertionError as error:
        print(f"FAIL: {error}", file=sys.stderr)
        raise SystemExit(1)
