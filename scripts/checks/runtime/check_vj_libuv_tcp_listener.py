#!/usr/bin/env python3
"""Verify B02 TCP listener ownership on the single VJ libuv realm."""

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
        ("::bind(", "POSIX bind bypass"),
        ("uv_close(", "realm close-ledger bypass"),
        ("reinterpret_cast<VjNetLibuvTransportHandle>", "pointer-shaped public handle"),
    ):
        if forbidden in transport:
            raise AssertionError(f"forbidden {label}: {forbidden}")

    if realm.count("uv_loop_init(") != 1:
        raise AssertionError("the shared task realm must remain the only loop initializer")
    if realm.index("#include <uv.h>") > realm.index("namespace vj::stdlib"):
        raise AssertionError("libuv C types must not be declared inside the VJ C++ namespace")
    if "reinterpret_cast<uv_close_cb>" in realm:
        raise AssertionError("realm close callbacks must use the real global libuv type")

    for snippet, label in (
        ("vj_task_uv_with_open_owner_realm", "open owner visit"),
        ("vj_task_uv_with_closing_owner_realm", "shutdown owner visit"),
        ("register_handle(realm", "shared handle ledger"),
        ("complete_handle_close(realm.get(), uv_handle);", "close completion ledger"),
    ):
        require(realm, snippet, label)

    for snippet, label in (
        ("uv_tcp_init(", "libuv TCP initialization"),
        ("uv_tcp_bind(", "libuv TCP bind"),
        ("uv_listen(", "libuv listen"),
        ("uv_tcp_getsockname(", "bound port query"),
        ("access->register_handle", "listener ledger admission"),
        ("access->close_handle", "listener central close"),
        ("vj_task_uv_complete_realm_handle_close", "listener close completion"),
        ("std::unordered_set<VjNetLibuvTransportHandle> closed_handles",
         "idempotent close tombstones"),
    ):
        require(transport, snippet, label)

    for snippet, label in (
        ("VJ_NET_LIBUV_TRANSPORT_INVALID = 0", "opaque invalid ID"),
        ("net_libuv_transport_listen_tcp_impl", "listener API"),
        ("net_libuv_transport_close_impl", "close API"),
    ):
        require(header, snippet, label)

    for snippet, label in (
        ("invalid address fails before handle admission", "invalid address negative"),
        ("non-owner VM thread cannot create, inspect, or close", "owner negative"),
        ("duplicate close is idempotent before callback", "pre-callback duplicate close"),
        ("duplicate close is idempotent after callback", "post-callback duplicate close"),
        ("VM shutdown drains listener before realm removal", "VM shutdown close"),
        ("native shutdown drains listener before realm removal", "native shutdown close"),
        ("idempotent close never double-enters uv_close", "double-close ledger assertion"),
    ):
        require(test, snippet, label)

    require(build, 'run_libuv_tcp_listener.addArg("--libuv-tcp-listener")',
            "focused build target")
    print("PASS: libuv TCP listener uses opaque IDs and the shared realm close ledger")
    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except AssertionError as error:
        print(f"FAIL: {error}", file=sys.stderr)
        raise SystemExit(1)
