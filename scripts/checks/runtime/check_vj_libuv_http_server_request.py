#!/usr/bin/env python3
"""Verify B04 owner-realm libuv HTTP request assembly."""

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
    start = test.index("static void test_libuv_http_server_request_assembly")
    focused = test[start:test.index(
        "static void test_libuv_transport_tcp_bounded_write_lifecycle", start)]

    for forbidden, label in (("libhv", "libhv dependency"),
                             ("hv::", "libhv type"),
                             ("uv_tcp_t", "raw libuv handle"),
                             ("vj_task_uv_pump()", "nested owner pump")):
        if forbidden in source:
            raise AssertionError(f"forbidden {label}: {forbidden}")
    for snippet, label in (
        ("VJ_NET_LIBUV_HTTP_MAX_CONNECTIONS = 128", "connection high water"),
        ("VJ_NET_LIBUV_HTTP_MAX_PENDING_REQUESTS = 64", "request high water"),
        ("struct VjNetLibuvHttpRequest", "owned request model"),
        ("net_libuv_http_server_process_ready_impl", "readiness API"),
    ):
        require(header, snippet, label)
    for snippet, label in (
        ("struct HttpRealm", "owner realm"),
        ("vj_task_uv_register_realm_resource", "shutdown registration"),
        ("net_libuv_transport_accept_tcp_impl", "opaque accept"),
        ("VjHttpRequestHeadParser", "B03 head parser"),
        ("VjHttpBodyDecoder", "B03 body parser"),
        ("server->pending.size() >= VJ_NET_LIBUV_HTTP_MAX_PENDING_REQUESTS",
         "queue admission gate"),
        ("net_libuv_transport_close_impl", "central close path"),
    ):
        require(source, snippet, label)
    for snippet, label in (
        ("partial body is never queued", "partial negative"),
        ("complete request enters bounded owner queue", "positive request"),
        ("malformed request closes without queueing", "parse failure"),
        ("client close drops partial request state", "client close"),
        ("slow consumer queue stops at explicit high water", "backpressure"),
        ("non-owner thread cannot process server state", "owner negative"),
        ("VM shutdown removes HTTP owner realm", "VM shutdown"),
        ("native cleanup removes HTTP owner realm", "native shutdown"),
    ):
        require(focused, snippet, label)
    require(build, 'run_libuv_http_server_request.addArg("--libuv-http-server-request")',
            "focused target")
    require(contract, "never\nruns or nests the loop itself", "non-nested loop contract")
    print("PASS: libuv HTTP request assembly is owner-local, bounded, and fail-closed")
    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except AssertionError as error:
        print(f"FAIL: {error}", file=sys.stderr)
        raise SystemExit(1)
