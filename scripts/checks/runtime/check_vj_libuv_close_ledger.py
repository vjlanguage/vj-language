#!/usr/bin/env python3
"""Verify that task_libuv lifecycle ownership stays behind one close ledger."""

from pathlib import Path
import sys


ROOT = Path(__file__).resolve().parents[3]
SOURCE = ROOT / "src/stdlib/task_libuv.cpp"
TEST = ROOT / "tests/unit/test_cpp20_runtime.cpp"


def require(text: str, snippet: str, label: str) -> None:
    if snippet not in text:
        raise AssertionError(f"missing {label}: {snippet}")


def main() -> int:
    source = SOURCE.read_text(encoding="utf-8")
    test = TEST.read_text(encoding="utf-8")

    raw_closes = source.count("uv_close(")
    if raw_closes != 1:
        raise AssertionError(
            f"expected one owning uv_close call, found {raw_closes}"
        )
    require(source, "uv_close(handle, close_callback);", "central close transition")
    if "uv_is_closing(" in source:
        raise AssertionError("uv_is_closing bypasses the realm close ledger")

    for snippet, label in (
        ("std::unordered_set<uv_handle_t*> live_handles", "live handle ledger"),
        ("std::unordered_set<uv_handle_t*> closing_handles", "closing handle ledger"),
        ("std::unordered_set<uv_req_t*> live_requests", "live request ledger"),
        ("complete_handle_close(record->realm, handle);", "record close completion"),
        ("complete_request(record->realm", "request completion"),
        ("record->pending_requests += 1;", "request lifetime hold"),
        ("!realm->live_handles.empty()", "handle-balanced loop close gate"),
        ("!realm->live_requests.empty()", "request-balanced loop close gate"),
    ):
        require(source, snippet, label)

    for snippet, label in (
        ("VJ_TASK_UV_FAILURE_TCP_CLIENT_INIT", "TCP partial-init negative"),
        ("VJ_TASK_UV_FAILURE_UDP_CLIENT_INIT", "UDP partial-init negative"),
        ("VJ_TASK_UV_FAILURE_IMMEDIATE_IDLE_INIT", "immediate partial-init negative"),
        ("every initialized handle closes exactly once", "handle balance assertion"),
        ("every admitted request completes before record release", "request balance assertion"),
        ("repeated cancel/cleanup never asks libuv to close twice", "double-close assertion"),
    ):
        require(test, snippet, label)

    print("PASS: libuv handle/request close ledger is centralized and covered")
    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except AssertionError as error:
        print(f"FAIL: {error}", file=sys.stderr)
        raise SystemExit(1)
