#!/usr/bin/env python3
"""Verify the B05 project-owned HTTP client request-writing slice."""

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
    start = test.index("static void test_libuv_http_client_write_lifecycle")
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
        ("net_libuv_transport_write_high_water_impl", "B02 write bound"),
        ("net_libuv_transport_write_tcp_impl", "B02 write seam"),
        ("net_libuv_transport_write_state_impl", "write state seam"),
        ("VjNetLibuvWriteHandle write", "private write handle"),
        ("VjNetLibuvHttpClientConnectState::Writing", "writing state"),
        ("VjNetLibuvHttpClientConnectState::Written", "written state"),
        ("VjNetLibuvHttpClientError::WriteFailed", "write failure mapping"),
        ("VjNetLibuvHttpClientError::WriteTooLarge", "write limit mapping"),
        ("VjNetLibuvHttpClientError::Cancelled", "cancellation mapping"),
    ):
        require(source, snippet, label)

    for snippet, label in (
        ("write before Connected fails closed", "not-connected negative"),
        ("Connected request submits one wire write", "write admission"),
        ("write callback reaches Written", "write completion"),
        ("real peer receives exact serialized wire", "real peer bytes"),
        ("duplicate submission is rejected", "duplicate submission negative"),
        ("over-limit wire fails before B02 admission", "write limit negative"),
        ("pending write cancellation closes TCP", "write cancellation"),
        ("VM cleanup drains transport realm", "VM cleanup evidence"),
        ("native cleanup drains transport realm", "native cleanup evidence"),
        ("VM owner is created", "VM owner evidence"),
        ("native owner begins shutdown", "native owner evidence"),
    ):
        require(focused, snippet, label)

    require(build, 'run_libuv_http_client_write.addArg("--libuv-http-client-write")',
            "focused build target")
    print("PASS: libuv HTTP client request writing is project-owned and bounded")
    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except AssertionError as error:
        print(f"FAIL: {error}", file=sys.stderr)
        raise SystemExit(1)
