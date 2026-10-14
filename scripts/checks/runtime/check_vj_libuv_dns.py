#!/usr/bin/env python3
"""Verify B02 owner-scoped asynchronous DNS lifecycle."""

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
    dns_start = transport.index("void on_dns_resolved")
    dns_body = transport[dns_start:transport.index("bool close_udp", dns_start)]
    test_start = test.index("static void test_libuv_transport_dns_lifecycle")
    dns_test = test[test_start:test.index(
        "static void test_libuv_transport_tcp_bounded_write_lifecycle", test_start)]

    for forbidden, label in (("uv_loop_init(", "second loop"),
                             ("::getaddrinfo(", "synchronous resolver bypass"),
                             ("uv_close(", "close-ledger bypass")):
        if forbidden in transport:
            raise AssertionError(f"forbidden {label}: {forbidden}")
    if realm.count("uv_loop_init(") != 1:
        raise AssertionError("shared task realm must remain the only loop initializer")
    for snippet, label in (
        ("struct DnsRecord", "owned DNS record"),
        ("std::string hostname", "copied hostname"),
        ("uv_getaddrinfo(", "asynchronous resolver"),
        ("access->register_request", "shared request admission"),
        ("vj_task_uv_complete_realm_request", "shared request completion"),
        ("uv_freeaddrinfo", "resolver result release"),
        ("uv_cancel", "request cancellation"),
        ("VjNetLibuvDnsState::Cancelled", "cancel terminal state"),
    ):
        require(dns_body if snippet in ("uv_getaddrinfo(", "access->register_request",
                                        "vj_task_uv_complete_realm_request",
                                        "uv_freeaddrinfo") else transport,
                snippet, label)
    for snippet in ("VjNetLibuvDnsHandle", "VjNetLibuvDnsState",
                    "net_libuv_transport_resolve_dns_impl",
                    "net_libuv_transport_cancel_dns_impl",
                    "net_libuv_transport_dns_address_copy_impl"):
        require(header, snippet, "DNS API")
    for snippet, label in (
        ("null hostname fails closed", "null negative"),
        ("empty hostname fails closed", "empty negative"),
        ("over-limit hostname fails before submission", "length negative"),
        ("numeric resolver completes with addresses", "numeric success"),
        ("short address output fails without truncation", "copy negative"),
        ("localhost resolves through real system resolver", "localhost success"),
        ("reserved nonexistent host fails with resolver error", "resolver failure"),
        ("non-owner VM thread cannot submit or inspect DNS", "owner negative"),
        ("cancellation callback leaves Cancelled tombstone", "cancellation"),
        ("VM shutdown drains DNS request and realm", "VM shutdown"),
        ("native owner resolves through real system resolver", "native success"),
        ("every resolver request completes once", "ledger balance"),
    ):
        require(dns_test, snippet, label)
    require(build, 'run_libuv_dns.addArg("--libuv-dns")', "focused target")
    print("PASS: libuv DNS owns async requests, results, cancellation, and shutdown")
    return 0

if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except AssertionError as error:
        print(f"FAIL: {error}", file=sys.stderr)
        raise SystemExit(1)
