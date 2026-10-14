#!/usr/bin/env python3
"""Verify the first B05 project-owned HTTP client preparation slice."""

from pathlib import Path
import sys


ROOT = Path(__file__).resolve().parents[3]
SOURCE = ROOT / "src/vm/net_backend_libuv_http_client.cpp"
HEADER = ROOT / "include/vj/net_backend_libuv_http_client_impl.hpp"
TEST = ROOT / "tests/unit/test_cpp20_runtime.cpp"
BUILD = ROOT / "build/tests/cpp20.zig"
CORE = ROOT / "build/compiler_core.zig"
DEPENDENCIES = ROOT / "build/dependencies.zig"


def require(text: str, snippet: str, label: str) -> None:
    if snippet not in text:
        raise AssertionError(f"missing {label}: {snippet}")


def main() -> int:
    source = SOURCE.read_text(encoding="utf-8")
    header = HEADER.read_text(encoding="utf-8")
    test = TEST.read_text(encoding="utf-8")
    build = BUILD.read_text(encoding="utf-8")
    core = CORE.read_text(encoding="utf-8")
    dependencies = DEPENDENCIES.read_text(encoding="utf-8")
    start = test.index("static void test_libuv_http_client_request_preparation")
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
        ("VJ_NET_LIBUV_HTTP_CLIENT_MAX_URL_BYTES", "URL bound"),
        ("VJ_NET_LIBUV_HTTP_CLIENT_MAX_HOST_BYTES", "host bound"),
        ("VJ_HTTP_MAX_BODY_BYTES", "body bound"),
        ('lowered == "host"', "authority framing ownership"),
        ('lowered == "content-length"', "length framing ownership"),
        ('lowered == "transfer-encoding"', "transfer framing ownership"),
        ('lowered == "connection"', "connection framing ownership"),
        ("net_http_serialize_request_head_impl", "B03 serializer ownership"),
        ("request->wire.append(request->body)", "owned request body"),
    ):
        require(source, snippet, label)

    for snippet, label in (
        ("valid custom method HTTPS and body survive", "custom method positive"),
        ("B03 parser accepts exact serialized request", "serializer round trip"),
        ("URL credentials are rejected", "credential negative"),
        ("bare-LF header injection is rejected", "header injection negative"),
        ("oversized body fails before transport admission", "body limit negative"),
        ("VM owner prepares request model", "VM evidence"),
        ("native owner prepares request model", "native evidence"),
    ):
        require(focused, snippet, label)

    require(build, 'run_libuv_http_client_prepare.addArg("--libuv-http-client-prepare")',
            "focused build target")
    if core.count("src/vm/net_backend_libuv_http_client.cpp") != 3:
        raise AssertionError("client preparation source is not linked in all libuv/runtime owners")
    require(dependencies, '"src/vm/net_backend_libuv_http_client.cpp"',
            "network archive ownership")
    print("PASS: bounded HTTP client request preparation is project-owned and vendor-free")
    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except AssertionError as error:
        print(f"FAIL: {error}", file=sys.stderr)
        raise SystemExit(1)
