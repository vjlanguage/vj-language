#!/usr/bin/env python3
"""Verify B02 TCP connect lifecycle ownership on the single VJ libuv realm."""

from pathlib import Path
import sys


ROOT = Path(__file__).resolve().parents[3]
REALM_HEADER = ROOT / "src/stdlib/task_libuv.hpp"
REALM = ROOT / "src/stdlib/task_libuv.cpp"
TRANSPORT = ROOT / "src/vm/net_backend_libuv_transport.cpp"
HEADER = ROOT / "include/vj/net_backend_libuv_transport_impl.hpp"
TEST = ROOT / "tests/unit/test_cpp20_runtime.cpp"
BUILD = ROOT / "build/tests/cpp20.zig"


def require(text: str, snippet: str, label: str) -> None:
    if snippet not in text:
        raise AssertionError(f"missing {label}: {snippet}")


def main() -> int:
    realm_header = REALM_HEADER.read_text(encoding="utf-8")
    realm = REALM.read_text(encoding="utf-8")
    transport = TRANSPORT.read_text(encoding="utf-8")
    header = HEADER.read_text(encoding="utf-8")
    test = TEST.read_text(encoding="utf-8")
    build = BUILD.read_text(encoding="utf-8")

    for forbidden, label in (
        ("uv_loop_init(", "second loop initialization"),
        ("::socket(", "POSIX socket bypass"),
        ("::connect(", "POSIX connect bypass"),
        ("uv_close(", "realm close-ledger bypass"),
        ("reinterpret_cast<VjNetLibuvTransportHandle>", "pointer-shaped public handle"),
    ):
        if forbidden in transport:
            raise AssertionError(f"forbidden {label}: {forbidden}")

    if realm.count("uv_loop_init(") != 1:
        raise AssertionError("the shared task realm must remain the only loop initializer")

    for snippet, label in (
        ("register_request", "shared request admission"),
        ("vj_task_uv_complete_realm_request", "shared request completion"),
        ("UvRealmVisitMode::Callback", "Open-or-Closing callback access"),
    ):
        require(realm, snippet, label)
    require(realm_header, "bool (*register_request)", "realm request-ledger capability")

    for snippet, label in (
        ("uv_connect_t connect", "stable connect request storage"),
        ("uv_tcp_connect(", "libuv TCP connect"),
        ("raw->request_pending = true;", "post-submit request lifetime guard"),
        ("access->register_request", "request ledger admission"),
        ("vj_task_uv_complete_realm_request", "request ledger completion"),
        ("access->register_handle", "connection handle admission"),
        ("access->close_handle", "central connection close"),
        ("connection_tombstones", "terminal state tombstones"),
        ("finalize_connection_record", "two-callback record retirement"),
    ):
        require(transport, snippet, label)

    connect_body = transport[
        transport.index("bool create_tcp_connection"):
        transport.index("struct AcceptRequest")
    ]
    if connect_body.index("raw->request_pending = true;") > connect_body.index(
        "access->register_request"
    ):
        raise AssertionError("submitted connect must retain its record before ledger admission")

    for snippet, label in (
        ("VjNetLibuvTcpConnectionState", "connection state contract"),
        ("net_libuv_transport_connect_tcp_impl", "connect API"),
        ("net_libuv_transport_connection_state_impl", "state API"),
    ):
        require(header, snippet, label)

    for snippet, label in (
        ("invalid address fails before request admission", "invalid address negative"),
        ("non-owner VM thread cannot create a connection", "owner negative"),
        ("admitted request starts Pending", "pending state"),
        ("close-before-connect enters central close path", "close-before-connect"),
        ("successful callback reaches Connected", "successful connect"),
        ("refused callback reaches Failed tombstone", "connection refusal"),
        ("VM shutdown drains pending request and both handles", "VM shutdown"),
        ("native shutdown drains listener and connection", "native shutdown"),
        ("every admitted handle closes exactly once", "handle ledger balance"),
        ("every admitted connect request completes exactly once", "request ledger balance"),
        ("idempotent close never double-enters uv_close", "duplicate close balance"),
    ):
        require(test, snippet, label)

    require(build, 'run_libuv_tcp_connect.addArg("--libuv-tcp-connect")',
            "focused build target")
    print("PASS: libuv TCP connect owns request and handle lifetimes in the shared realm")
    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except AssertionError as error:
        print(f"FAIL: {error}", file=sys.stderr)
        raise SystemExit(1)
