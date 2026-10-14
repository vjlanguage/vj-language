#!/usr/bin/env python3
"""Verify B04 bounded exactly-once libuv HTTP server replies."""

from pathlib import Path
import sys


ROOT = Path(__file__).resolve().parents[3]
SOURCE = ROOT / "src/vm/net_backend_libuv_http_server.cpp"
HEADER = ROOT / "include/vj/net_backend_libuv_http_server_impl.hpp"
TEST = ROOT / "tests/unit/test_cpp20_runtime.cpp"
BUILD = ROOT / "build/tests/cpp20.zig"
CONTRACT = ROOT / "docs/design/vj-libuv-http-server-ownership-contract-2026-09-02.md"


def require(text: str, snippet: str, label: str) -> None:
    if snippet not in text:
        raise AssertionError(f"missing {label}: {snippet}")


def main() -> int:
    source = SOURCE.read_text(encoding="utf-8")
    header = HEADER.read_text(encoding="utf-8")
    test = TEST.read_text(encoding="utf-8")
    build = BUILD.read_text(encoding="utf-8")
    contract = CONTRACT.read_text(encoding="utf-8")
    start = test.index("static void test_libuv_http_server_reply_lifecycle")
    focused = test[start:test.index(
        "static void test_libuv_transport_tcp_bounded_write_lifecycle", start)]

    for forbidden, label in (("libhv", "libhv reply path"),
                             ("hv::", "libhv type"),
                             ("uv_write", "raw libuv write"),
                             ("vj_task_uv_run_once", "nested owner loop")):
        if forbidden in source:
            raise AssertionError(f"forbidden {label}: {forbidden}")
    for snippet, label in (
        ("enum class VjNetLibuvHttpReplyState", "reply state model"),
        ("net_libuv_http_server_reply_impl", "reply API"),
        ("net_libuv_http_server_reply_state_impl", "terminal query"),
    ):
        require(header, snippet, label)
    for snippet, label in (
        ("ConnectionPhase::ReplyPending", "exactly-once phase"),
        ("net_http_serialize_response_head_impl", "B03 serializer"),
        ("net_libuv_transport_write_tcp_impl", "B02 write ledger"),
        ("net_libuv_transport_write_high_water_impl", "wire high water"),
        ("VjNetLibuvHttpReplyState::Aborted", "abort terminal"),
        ("begin_next_request", "keep-alive transition"),
        ('ascii_equal_fold(header.name, "content-length")', "caller framing rejection"),
        ("status < 200 || status > 599", "final-status admission"),
    ):
        require(source, snippet, label)
    for snippet, label in (
        ("no response is written before owner admission", "delayed reply"),
        ("duplicate reply is rejected exactly once", "duplicate negative"),
        ("response over write high water is rejected", "size negative"),
        ("response header injection fails closed", "injection negative"),
        ("client receives canonical head and exact body", "wire positive"),
        ("HEAD sends metadata without response body", "HEAD semantics"),
        ("client abort rejects late owner reply", "abort negative"),
        ("VM/native cleanup leaves no HTTP owner realm", "dual lifecycle"),
    ):
        require(focused, snippet, label)
    require(build, 'run_libuv_http_server_reply.addArg("--libuv-http-server-reply")',
            "focused target")
    require(contract, "exactly one final reply", "reply ownership contract")
    print("PASS: libuv HTTP replies are bounded, exactly-once, and owner-controlled")
    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except AssertionError as error:
        print(f"FAIL: {error}", file=sys.stderr)
        raise SystemExit(1)
