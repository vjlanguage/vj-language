#!/usr/bin/env python3
"""Verify B02 TCP accept ownership on the single VJ libuv realm."""

from pathlib import Path
import sys


ROOT = Path(__file__).resolve().parents[3]
REALM = ROOT / "src/stdlib/task_libuv.cpp"
TRANSPORT = ROOT / "src/vm/net_backend_libuv_transport.cpp"
HEADER = ROOT / "include/vj/net_backend_libuv_transport_impl.hpp"
TEST = ROOT / "tests/unit/test_cpp20_runtime.cpp"
BUILD = ROOT / "build/tests/cpp20.zig"


def require(text: str, snippet: str, label: str) -> None:
    if snippet not in text:
        raise AssertionError(f"missing {label}: {snippet}")


def main() -> int:
    realm = REALM.read_text(encoding="utf-8")
    transport = TRANSPORT.read_text(encoding="utf-8")
    header = HEADER.read_text(encoding="utf-8")
    test = TEST.read_text(encoding="utf-8")
    build = BUILD.read_text(encoding="utf-8")

    for forbidden, label in (
        ("uv_loop_init(", "second loop initialization"),
        ("::socket(", "POSIX socket bypass"),
        ("::accept(", "POSIX accept bypass"),
        ("uv_close(", "realm close-ledger bypass"),
        ("pending_connections", "callback-count approximation"),
        ("reinterpret_cast<VjNetLibuvTransportHandle>", "pointer-shaped public handle"),
    ):
        if forbidden in transport:
            raise AssertionError(f"forbidden {label}: {forbidden}")

    if realm.count("uv_loop_init(") != 1:
        raise AssertionError("the shared task realm must remain the only loop initializer")

    for snippet, label in (
        ("bool accept_ready = false;", "listener readiness state"),
        ("record->accept_ready = true;", "connection callback readiness"),
        ("uv_accept(", "libuv accept"),
        ("request->listener->accept_ready = false;", "empty-queue readiness clearing"),
        ("access->register_handle", "accepted handle ledger admission"),
        ("request->realm->connections.emplace", "shared opaque connection registry"),
        ("VjNetLibuvTcpConnectionState::Connected", "accepted connected state"),
        ("close_connection(access, raw)", "failed accept central close"),
        ("net_libuv_transport_accept_tcp_impl", "owner-only accept API"),
    ):
        require(transport, snippet, label)

    require(header, "net_libuv_transport_accept_tcp_impl", "accept API declaration")

    for snippet, label in (
        ("empty listener fails without allocating a handle", "empty accept negative"),
        ("unknown listener ID fails closed", "unknown listener negative"),
        ("non-owner VM thread cannot consume pending accepts", "owner negative"),
        ("a connection ID cannot be used as a listener", "handle-kind negative"),
        ("each pending arrival gets an opaque connection ID", "VM accept positive"),
        ("owner drains readiness until the queue is empty", "readiness lifecycle"),
        ("duplicate close is idempotent before callback", "pre-callback duplicate close"),
        ("duplicate close is idempotent after callback", "post-callback duplicate close"),
        ("VM shutdown drains listener, clients, and accepted handle", "VM shutdown"),
        ("native host accepts a real loopback client", "native accept positive"),
        ("native shutdown drains listener, client, and accepted handle", "native shutdown"),
        ("every listener, client, and accepted handle closes once", "handle ledger balance"),
    ):
        require(test, snippet, label)

    require(build, 'run_libuv_tcp_accept.addArg("--libuv-tcp-accept")',
            "focused build target")
    print("PASS: libuv TCP accept drains readiness with shared opaque ownership")
    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except AssertionError as error:
        print(f"FAIL: {error}", file=sys.stderr)
        raise SystemExit(1)
