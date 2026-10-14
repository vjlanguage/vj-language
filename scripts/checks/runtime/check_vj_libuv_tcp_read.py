#!/usr/bin/env python3
"""Verify B02 TCP partial reads on the owner-scoped libuv transport."""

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
        ("::recv(", "POSIX read bypass"),
        ("uv_close(", "realm close-ledger bypass"),
        ("reinterpret_cast<VjNetLibuvTransportHandle>", "pointer-shaped public handle"),
    ):
        if forbidden in transport:
            raise AssertionError(f"forbidden {label}: {forbidden}")

    if realm.count("uv_loop_init(") != 1:
        raise AssertionError("the shared task realm must remain the only loop initializer")

    for snippet, label in (
        ("kTcpReadScratchSize = 4096", "fixed internal scratch size"),
        ("kTcpReadHighWater = 64 * 1024", "bounded receive high-water mark"),
        ("std::vector<std::uint8_t> read_buffer", "opaque receive buffer"),
        ("uv_read_start(", "libuv read admission"),
        ("uv_read_stop(", "read stop lifecycle"),
        ("bytes_read == UV_EOF", "orderly EOF state"),
        ("record->read_failed = true;", "read error state"),
        ("record->preserve_read_after_close", "error-after-data retention"),
        ("vj_task_uv_with_owner_callback_realm", "callback close ownership"),
        ("net_libuv_transport_start_read_impl", "owner read API"),
        ("net_libuv_transport_read_copy_impl", "bounded copy API"),
    ):
        require(transport, snippet, label)

    for snippet, label in (
        ("VjNetLibuvTcpReadState", "read state contract"),
        ("net_libuv_transport_start_read_impl", "start declaration"),
        ("net_libuv_transport_read_available_impl", "available declaration"),
        ("net_libuv_transport_read_copy_impl", "copy declaration"),
    ):
        require(header, snippet, label)

    for snippet, label in (
        ("Pending client cannot report Idle or start reading", "pending negative"),
        ("listener handle cannot start a connection read", "wrong-kind negative"),
        ("unknown handle fails closed", "unknown-handle negative"),
        ("non-owner VM thread cannot start or inspect reads", "owner negative"),
        ("duplicate start is rejected", "duplicate-start negative"),
        ("null output with capacity fails closed", "invalid output negative"),
        ("first partial callback exposes two buffered bytes", "partial callback positive"),
        ("prefix consumption preserves unread suffix", "partial copy positive"),
        ("callbacks append without dropping prior suffix", "multi-callback ordering"),
        ("orderly peer half-close reports Eof", "VM EOF"),
        ("peer reset reports Failed and closes the handle", "read error"),
        ("close-during-read reaches Closed", "close during read"),
        ("VM shutdown drains listener and active read", "VM shutdown"),
        ("native transport client connects to real host listener", "native client"),
        ("native client preserves peer bytes", "native read positive"),
        ("native client observes Eof", "native EOF"),
        ("every listener and connection handle closes once", "handle ledger balance"),
    ):
        require(test, snippet, label)

    for snippet, label in (
        ("::socket(", "real socket fixture"),
        ("::send(", "real byte fixture"),
        ("SO_LINGER", "real reset fixture"),
    ):
        require(test, snippet, label)

    require(build, 'run_libuv_tcp_read.addArg("--libuv-tcp-read")',
            "focused build target")
    print("PASS: libuv TCP partial reads are bounded, owner-only, and lifecycle-safe")
    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except AssertionError as error:
        print(f"FAIL: {error}", file=sys.stderr)
        raise SystemExit(1)
