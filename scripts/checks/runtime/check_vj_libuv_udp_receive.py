#!/usr/bin/env python3
"""Verify B02 bounded UDP receive ownership and datagram semantics."""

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
    receive_start = transport.index("void allocate_udp_receive_buffer")
    receive_body = transport[receive_start:transport.index("void on_udp_send", receive_start)]
    test_start = test.index("static void test_libuv_transport_udp_bounded_receive_lifecycle")
    receive_test = test[test_start:test.index(
        "static void test_libuv_transport_tcp_bounded_write_lifecycle", test_start)]

    for forbidden, label in (("uv_loop_init(", "second loop"),
                             ("::recvfrom(", "POSIX receive bypass"),
                             ("uv_close(", "close-ledger bypass")):
        if forbidden in transport:
            raise AssertionError(f"forbidden {label}: {forbidden}")
    if realm.count("uv_loop_init(") != 1:
        raise AssertionError("shared task realm must remain the only loop initializer")

    for snippet, label in (
        ("kUdpReceiveScratchSize = 8 * 1024", "datagram scratch bound"),
        ("kUdpReceiveHighWater = 64 * 1024", "queue high-water"),
        ("struct UdpDatagram", "owned datagram"),
        ("std::deque<UdpDatagram> datagrams", "boundary-preserving queue"),
        ("uv_udp_recv_start", "libuv receive start"),
        ("UV_UDP_PARTIAL", "truncation failure"),
        ("uv_ip4_name", "sender host metadata"),
        ("datagram.sender_port", "sender port metadata"),
        ("datagrams.pop_front", "whole-datagram consumption"),
    ):
        require(receive_body if snippet in ("uv_udp_recv_start", "UV_UDP_PARTIAL",
                                             "uv_ip4_name", "datagram.sender_port",
                                             "datagrams.pop_front") else transport,
                snippet, label)
    for snippet in ("VjNetLibuvUdpReceiveState",
                    "net_libuv_transport_start_udp_receive_impl",
                    "net_libuv_transport_udp_next_datagram_size_impl",
                    "net_libuv_transport_udp_receive_copy_impl"):
        require(header, snippet, "UDP receive API")
    for snippet, label in (
        ("unknown handle fails closed", "unknown negative"),
        ("TCP wrong-kind handle fails closed", "wrong-kind negative"),
        ("non-owner VM thread cannot start or inspect receives", "owner negative"),
        ("duplicate start is rejected", "duplicate-start negative"),
        ("queue preserves two datagram boundaries", "datagram boundaries"),
        ("short output rejects without truncation", "copy capacity negative"),
        ("null output fails without consuming data", "null output negative"),
        ("short sender metadata buffer preserves datagram", "metadata capacity negative"),
        ("payload and sender metadata are exact", "sender metadata"),
        ("eight real datagrams fill exact queue high-water", "queue high-water"),
        ("released capacity re-arms real peer intake", "queue resume"),
        ("resumed callback appends one complete datagram", "resumed datagram"),
        ("UV_UDP_PARTIAL fails closed without truncated data", "truncation error"),
        ("close-during-receive leaves Closed tombstone", "close lifecycle"),
        ("VM shutdown drains active receive and endpoints", "VM shutdown"),
        ("native payload and sender metadata are exact", "native real peer"),
        ("receive lifecycle creates no request imbalance", "ledger balance"),
    ):
        require(receive_test, snippet, label)
    require(test, "::sendto(", "real sending socket")
    require(build, 'run_libuv_udp_receive.addArg("--libuv-udp-receive")',
            "focused target")
    print("PASS: libuv UDP receive preserves bounded datagrams and sender metadata")
    return 0

if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except AssertionError as error:
        print(f"FAIL: {error}", file=sys.stderr)
        raise SystemExit(1)
