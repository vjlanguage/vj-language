#!/usr/bin/env python3
"""Verify the B05 project-owned HTTP client DNS-to-connect lifecycle slice."""

from pathlib import Path
import sys


ROOT = Path(__file__).resolve().parents[3]
SOURCE = ROOT / "src/vm/net_backend_libuv_http_client.cpp"
HEADER = ROOT / "include/vj/net_backend_libuv_http_client_impl.hpp"
TEST = ROOT / "tests/unit/test_cpp20_runtime.cpp"
BUILD = ROOT / "build/tests/cpp20.zig"


def require(text: str, snippet: str, label: str) -> None:
    if snippet not in text:
        raise AssertionError(f"missing {label}: {snippet}")


def main() -> int:
    source = SOURCE.read_text(encoding="utf-8")
    header = HEADER.read_text(encoding="utf-8")
    test = TEST.read_text(encoding="utf-8")
    build = BUILD.read_text(encoding="utf-8")
    start = test.index("static void test_libuv_http_client_connect_lifecycle")
    focused = test[start:test.index(
        "static void test_network_http_request_head_protocol", start)]

    for forbidden, label in (
        ("libhv", "libhv dependency"),
        ("requests::", "vendor HTTP client"),
        ("curl", "external process fallback"),
        ("uv_loop_t", "second loop ownership"),
        ("uv_run(", "nested event loop"),
    ):
        if forbidden in source or forbidden in header:
            raise AssertionError(f"forbidden {label}: {forbidden}")

    for snippet, label in (
        ("ClientRealm", "project-owned client realm"),
        ("vj_task_uv_register_realm_resource", "client resource registration"),
        ("net_libuv_transport_resolve_dns_impl", "B02 DNS seam"),
        ("net_libuv_transport_dns_address_copy_impl", "bounded DNS result copy"),
        ("net_libuv_transport_connect_tcp_impl", "B02 TCP seam"),
        ("VjNetLibuvTransportHandle transport", "private transport handle"),
        ("VjNetLibuvHttpClientConnectState::Resolving", "resolving state"),
        ("VjNetLibuvHttpClientConnectState::Connecting", "connecting state"),
        ("VjNetLibuvHttpClientConnectState::Connected", "connected state"),
        ("VjNetLibuvHttpClientError::DnsFailed", "DNS failure mapping"),
        ("VjNetLibuvHttpClientError::ConnectFailed", "connect failure mapping"),
        ("VjNetLibuvHttpClientError::Cancelled", "cancellation mapping"),
        ("net_libuv_transport_cancel_dns_impl", "DNS cancellation"),
        ("net_libuv_transport_close_impl", "central TCP close"),
        ("shutdown_client_realm", "client realm shutdown hook"),
    ):
        require(source, snippet, label)

    for snippet, label in (
        ("real loopback listener is live", "loopback fixture"),
        ("DNS and real TCP loopback connect complete", "loopback success"),
        ("reserved DNS failure reaches Failed", "DNS failure negative"),
        ("refused TCP connection is terminal", "refused connect negative"),
        ("pending DNS cancellation succeeds", "DNS cancellation negative"),
        ("terminal Connected is stable on repeat", "terminal idempotence"),
        ("duplicate cancellation is rejected", "duplicate cancellation negative"),
        ("VM cleanup drains transport realm", "VM cleanup evidence"),
        ("native cleanup drains transport realm", "native cleanup evidence"),
        ("VM owner is created", "VM owner evidence"),
        ("native owner begins shutdown", "native owner evidence"),
    ):
        require(focused, snippet, label)

    require(build, 'run_libuv_http_client_connect.addArg("--libuv-http-client-connect")',
            "focused build target")
    print("PASS: libuv HTTP client DNS-to-connect lifecycle is project-owned and bounded")
    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except AssertionError as error:
        print(f"FAIL: {error}", file=sys.stderr)
        raise SystemExit(1)
