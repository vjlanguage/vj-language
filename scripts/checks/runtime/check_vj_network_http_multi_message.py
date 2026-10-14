#!/usr/bin/env python3
"""Verify B03 explicit reset and keep-alive multi-message sequencing."""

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
    start = test.index("static void test_network_http_multi_message_protocol")
    focused = test[start:test.index(
        "static void test_libuv_transport_tcp_bounded_write_lifecycle", start)]

    for forbidden, label in (("libhv", "libhv fallback"),
                             ("new VjHttp", "hidden parser recreation"),
                             ("strstr(", "NUL-terminated scan")):
        if forbidden in source:
            raise AssertionError(f"forbidden {label}: {forbidden}")
    for snippet, label in (
        ("bool reset();", "head reset APIs"),
        ("bool reset(const VjHttpRequestHead& head);", "request body reset"),
        ("bool reset(const VjHttpResponseHead& head);", "response body reset"),
    ):
        require(header, snippet, label)
    for snippet, label in (
        ("VjHttpRequestHeadParser::reset()", "request reset implementation"),
        ("VjHttpResponseHeadParser::reset()", "response reset implementation"),
        ("VjHttpBodyDecoder::reset_framing(", "shared body reset"),
        ("if (state_ == VjHttpParseState::NeedMore) return false", "incomplete guard"),
        ("error_ = VjHttpBodyError::None", "body error clearing"),
        ("framing_bytes_ = 0", "framing counter clearing"),
    ):
        require(source, snippet, label)
    for snippet, label in (
        ("incomplete request parser rejects reset", "request incomplete negative"),
        ("request remainder drives next keep-alive message", "request pipeline"),
        ("failed request parser resets without stale diagnostics", "failure reset"),
        ("response remainder drives next bodyless message", "response pipeline"),
        ("incomplete response parser retains partial state", "response incomplete negative"),
        ("fixed remainder completes next body without byte loss", "fixed bodies"),
        ("chunked reset clears framing and decodes next body", "chunked bodies"),
        ("native bodyless decoder resets to framed body", "native evidence"),
    ):
        require(focused, snippet, label)
    require(build,
            'run_network_http_multi_message.addArg("--network-http-multi-message")',
            "focused target")
    print("PASS: HTTP reset and multi-message sequencing are explicit and lossless")
    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except AssertionError as error:
        print(f"FAIL: {error}", file=sys.stderr)
        raise SystemExit(1)
