#!/usr/bin/env python3
"""Verify B02 UDP bind ownership on the shared libuv realm."""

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
    udp_body = transport[
        transport.index("bool create_udp_handle"):
        transport.index("struct ConnectRequest")
    ]
    udp_test = test[
        test.index("static void test_libuv_transport_udp_bind_lifecycle"):
        test.index("static void test_libuv_transport_tcp_bounded_write_lifecycle")
    ]

    for forbidden, label in (
        ("uv_loop_init(", "second loop initialization"),
        ("::socket(", "POSIX socket bypass"),
        ("::bind(", "POSIX bind bypass"),
        ("uv_close(", "realm close-ledger bypass"),
        ("reinterpret_cast<VjNetLibuvTransportHandle>", "pointer-shaped handle"),
    ):
        if forbidden in transport:
            raise AssertionError(f"forbidden {label}: {forbidden}")
    if realm.count("uv_loop_init(") != 1:
        raise AssertionError("the shared task realm must remain the only loop initializer")

    for snippet, label in (
        ("struct UdpRecord", "owned UDP record"),
        ("std::unordered_map<VjNetLibuvTransportHandle, std::unique_ptr<UdpRecord>>",
         "opaque UDP registry"),
        ("uv_udp_init(", "libuv UDP initialization"),
        ("access->register_handle", "shared handle-ledger admission"),
        ("uv_udp_bind(", "libuv UDP bind"),
        ("uv_udp_getsockname(", "bound-port query"),
        ("on_udp_closed", "UDP close callback"),
        ("vj_task_uv_complete_realm_handle_close", "shared close completion"),
        ("net_libuv_transport_bind_udp_impl", "owner bind API"),
    ):
        require(udp_body if snippet in (
            "uv_udp_init(", "access->register_handle", "uv_udp_bind(",
            "uv_udp_getsockname(",
        ) else transport, snippet, label)

    for snippet, label in (
        ("net_libuv_transport_bind_udp_impl", "header bind API"),
        ("net_libuv_transport_udp_local_port_impl", "header port API"),
        ("net_libuv_transport_is_udp_impl", "header kind API"),
    ):
        require(header, snippet, label)

    for snippet, label in (
        ("null address fails closed", "null-address negative"),
        ("invalid address fails closed", "invalid-address negative"),
        ("negative port fails closed", "negative-port negative"),
        ("oversized port fails closed", "oversized-port negative"),
        ("VM owner receives opaque bound handle and port", "VM positive"),
        ("TCP listener is not a UDP handle", "wrong-kind negative"),
        ("occupied address fails without exposing a handle", "collision negative"),
        ("non-owner VM thread cannot bind or inspect UDP handles", "owner negative"),
        ("duplicate close is idempotent before callback", "pre-callback duplicate close"),
        ("duplicate close is idempotent after callback", "tombstone duplicate close"),
        ("VM shutdown drains UDP handle and realm", "VM shutdown"),
        ("native owner binds a real loopback UDP handle", "native positive"),
        ("native shutdown drains UDP handle and realm", "native shutdown"),
        ("every initialized UDP handle closes once", "ledger balance"),
    ):
        require(udp_test, snippet, label)

    require(build, 'run_libuv_udp_bind.addArg("--libuv-udp-bind")',
            "focused build target")
    print("PASS: libuv UDP bind uses opaque IDs and the shared realm close ledger")
    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except AssertionError as error:
        print(f"FAIL: {error}", file=sys.stderr)
        raise SystemExit(1)
