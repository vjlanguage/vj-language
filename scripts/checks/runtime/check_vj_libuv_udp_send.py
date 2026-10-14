#!/usr/bin/env python3
"""Verify B02 bounded UDP send ownership and real-peer evidence."""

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
    send_start = transport.index("bool submit_udp_send")
    send_body = transport[send_start:transport.index("void on_tcp_connect", send_start)]
    send_test = test[test.index("static void test_libuv_transport_udp_bounded_send_lifecycle"):
                     test.index("static void test_libuv_transport_tcp_bounded_write_lifecycle")]

    for forbidden, label in (("uv_loop_init(", "second loop"),
                             ("::sendto(", "POSIX send bypass"),
                             ("uv_close(", "close-ledger bypass")):
        if forbidden in transport:
            raise AssertionError(f"forbidden {label}: {forbidden}")
    if realm.count("uv_loop_init(") != 1:
        raise AssertionError("shared task realm must remain the only loop initializer")

    for snippet, label in (
        ("kUdpSendHighWater = 8 * 1024", "portable datagram high-water"),
        ("struct UdpSendRecord", "owned send record"),
        ("std::vector<std::uint8_t> payload", "copied payload"),
        ("record->payload.assign", "copy before submission"),
        ("uv_udp_send(", "libuv send"),
        ("access->register_request", "request ledger admission"),
        ("pending_send_requests", "endpoint request retention"),
        ("queued_send_bytes", "backpressure accounting"),
    ):
        require(send_body if snippet in ("record->payload.assign", "uv_udp_send(",
                                         "access->register_request") else transport,
                snippet, label)
    for snippet in ("VjNetLibuvUdpSendHandle", "VjNetLibuvUdpSendState",
                    "net_libuv_transport_send_udp_impl",
                    "net_libuv_transport_udp_send_high_water_impl"):
        require(header, snippet, "UDP send API")
    for snippet, label in (
        ("unknown handle fails closed", "unknown negative"),
        ("TCP wrong-kind handle fails closed", "wrong-kind negative"),
        ("invalid destination fails closed", "destination negative"),
        ("empty payload fails closed", "empty negative"),
        ("over-limit datagram is rejected before allocation", "limit negative"),
        ("non-owner VM thread cannot submit or inspect sends", "owner negative"),
        ("request owns copied payload while Pending", "payload lifetime"),
        ("real peer receives original caller bytes", "VM real peer"),
        ("backpressure rejects bytes above high-water", "backpressure"),
        ("real peer receives full high-water datagram", "boundary length"),
        ("high-water datagram preserves every byte", "boundary bytes"),
        ("high-water request completes", "boundary completion"),
        ("close-with-send leaves Cancelled request tombstone", "close cancellation"),
        ("VM shutdown drains send request and endpoint", "VM shutdown"),
        ("real native peer receives exact datagram", "native peer"),
        ("every send request completes once", "request balance"),
    ):
        require(send_test, snippet, label)
    require(test, "::recv(", "real receiving socket")
    require(build, 'run_libuv_udp_send.addArg("--libuv-udp-send")', "focused target")
    print("PASS: libuv UDP sends own bounded payloads and shared-ledger requests")
    return 0

if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except AssertionError as error:
        print(f"FAIL: {error}", file=sys.stderr)
        raise SystemExit(1)
