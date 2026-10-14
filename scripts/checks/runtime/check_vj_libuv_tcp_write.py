#!/usr/bin/env python3
"""Verify B02 bounded TCP writes on the owner-scoped libuv transport."""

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
        ("::send(", "POSIX write bypass"),
        ("uv_close(", "realm close-ledger bypass"),
        ("reinterpret_cast<VjNetLibuvTransportHandle>", "pointer-shaped public handle"),
    ):
        if forbidden in transport:
            raise AssertionError(f"forbidden {label}: {forbidden}")

    if realm.count("uv_loop_init(") != 1:
        raise AssertionError("the shared task realm must remain the only loop initializer")

    for snippet, label in (
        ("kTcpWriteHighWater = 64 * 1024", "queued-byte high-water"),
        ("struct TcpWriteRecord", "owned write record"),
        ("std::vector<std::uint8_t> payload", "copied payload ownership"),
        ("pending_write_requests", "connection request retention"),
        ("queued_write_bytes", "connection backpressure accounting"),
        ("record->payload.assign", "payload copy before submission"),
        ("uv_write(", "libuv write submission"),
        ("access->register_request", "shared request ledger admission"),
        ("vj_task_uv_complete_realm_request", "shared request completion"),
        ("VjNetLibuvTcpWriteState::Cancelled", "close cancellation state"),
        ("connection->state = VjNetLibuvTcpConnectionState::Failed;",
         "sync and async write failure ownership"),
        ("net_libuv_transport_write_tcp_impl", "owner write API"),
    ):
        require(transport, snippet, label)

    for snippet, label in (
        ("VjNetLibuvWriteHandle", "opaque write ID"),
        ("VjNetLibuvTcpWriteState", "write state contract"),
        ("net_libuv_transport_queued_write_bytes_impl", "queued-byte API"),
        ("net_libuv_transport_write_high_water_impl", "high-water API"),
    ):
        require(header, snippet, label)

    for snippet, label in (
        ("listener handle cannot submit bytes", "wrong-kind negative"),
        ("unknown handle fails closed", "unknown-handle negative"),
        ("null payload fails closed", "null-payload negative"),
        ("empty payload fails closed", "empty-payload negative"),
        ("one over-limit payload is rejected before allocation", "single over-limit negative"),
        ("non-owner VM thread cannot submit or inspect writes", "owner negative"),
        ("real peer starts one full-duplex echo exchange", "echo start"),
        ("accepted connection reads the echo payload", "echo read"),
        ("accepted connection submits the same bytes back", "echo write"),
        ("real peer receives exact echoed bytes", "echo completion"),
        ("request owns a copied payload while Pending", "payload lifetime"),
        ("peer receives original bytes after caller mutation", "copy evidence"),
        ("multiple partial requests share bounded accounting", "partial writes"),
        ("real peer receives partial requests in order", "write ordering"),
        ("backpressure rejects bytes above high-water", "backpressure negative"),
        ("completion releases backpressure capacity", "capacity release"),
        ("close-with-write leaves Cancelled request tombstone", "close cancellation"),
        ("peer reset fails request and closes connection", "write failure"),
        ("VM shutdown drains write request and handles", "VM shutdown"),
        ("real native peer receives exact client bytes", "native positive"),
        ("native shutdown drains write request and connection", "native shutdown"),
        ("every connect and write request completes once", "request ledger balance"),
    ):
        require(test, snippet, label)

    for snippet, label in (
        ("::recv(", "real receiving peer"),
        ("SO_LINGER", "real reset peer"),
    ):
        require(test, snippet, label)

    require(build, 'run_libuv_tcp_write.addArg("--libuv-tcp-write")',
            "focused build target")
    print("PASS: libuv TCP writes own payloads, requests, and bounded backpressure")
    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except AssertionError as error:
        print(f"FAIL: {error}", file=sys.stderr)
        raise SystemExit(1)
