#!/usr/bin/env python3
"""Check the B05 libuv HTTP client owner-realm deadline contract."""

from pathlib import Path
import sys


ROOT = Path(__file__).resolve().parents[3]
SOURCE = ROOT / "src/vm/net_backend_libuv_http_client.cpp"
HEADER = ROOT / "include/vj/net_backend_libuv_http_client_impl.hpp"
TASK_HEADER = ROOT / "src/stdlib/task_libuv.hpp"
TASK_IMPL_HEADER = ROOT / "include/vj/task_libuv_impl.hpp"
TASK_SOURCE = ROOT / "src/stdlib/task_libuv.cpp"
INTEROP = ROOT / "src/stdlib/task_libuv_interop.cpp"
TEST = ROOT / "tests/unit/test_cpp20_runtime.cpp"
HARNESS = ROOT / "scripts/checks/runtime/run_vj_libuv_http_client_tls.py"
BUILD = ROOT / "build/tests/cpp20.zig"


def require(text: str, snippet: str, label: str) -> None:
    if snippet not in text:
        raise AssertionError(f"missing {label}: {snippet}")


def main() -> int:
    source = SOURCE.read_text(encoding="utf-8")
    header = HEADER.read_text(encoding="utf-8")
    task_header = TASK_HEADER.read_text(encoding="utf-8")
    task_impl_header = TASK_IMPL_HEADER.read_text(encoding="utf-8")
    task_source = TASK_SOURCE.read_text(encoding="utf-8")
    interop = INTEROP.read_text(encoding="utf-8")
    test = TEST.read_text(encoding="utf-8")
    harness = HARNESS.read_text(encoding="utf-8")
    build = BUILD.read_text(encoding="utf-8")

    for forbidden, label in (
        ("requests::", "vendor request path"),
        ("curl", "external process fallback"),
        ("MBEDTLS_SSL_VERIFY_NONE", "TLS verification bypass"),
        ("uv_run(", "nested event loop"),
    ):
        if forbidden in source:
            raise AssertionError(f"forbidden {label}: {forbidden}")

    for snippet, label in (
        ("std::int64_t timeout_ms = 0", "request deadline input"),
        ("DeadlineInitFailed", "deadline initialization failure"),
        ("VjNetLibuvHttpClientError::Timeout", "deadline timeout mapping"),
        ("VjTaskUvTimeoutHandle deadline", "owner deadline handle"),
        ("on_client_deadline", "deadline callback"),
        ("net_libuv_transport_cancel_dns_impl", "DNS cancellation"),
        ("net_libuv_transport_close_impl", "transport cancellation"),
        ("ClientDeadlineTerminalGuard", "terminal deadline cleanup"),
        ("close_client_deadline_during_shutdown", "owner shutdown cleanup"),
    ):
        require(source if snippet != "std::int64_t timeout_ms = 0" else header,
                snippet, label)

    for text, name in ((task_header, "task header"),
                       (task_impl_header, "task implementation header"),
                       (task_source, "task implementation"),
                       (interop, "task interop")):
        require(text, "vj_task_uv_schedule_timeout_handle", f"{name} timeout scheduling")
        require(text, "vj_task_uv_cancel_timeout_handle", f"{name} timeout cancellation")
    require(task_source, "CallbackTimerRecord", "owner-loop timer record")
    require(task_source, "g_callback_timers", "owner-loop timer registry")
    for snippet, label in (
        ("CallbackTimerRecord", "timer owner record"),
        ("g_callback_timers", "timer registry"),
        ("close_handle_once", "exactly-once close ledger"),
        ("uv_timer_stop", "timer cancellation"),
    ):
        require(task_source, snippet, label)

    for snippet, label in (
        ("negative deadline fails with invalid argument", "invalid deadline negative test"),
        ("invalid deadline creates no transport", "invalid deadline transport negative test"),
        ("stalled peer reaches deadline timeout", "stalled peer timeout test"),
        ("timeout closes private transport", "transport cleanup test"),
        ("VM cleanup drains client realm", "VM cleanup evidence"),
        ("native cleanup drains client realm", "native cleanup evidence"),
        ("timeout_ms = 30000", "bounded full-lifecycle deadline"),
    ):
        require(test, snippet, label)

    for snippet, label in (
        ("run_python_tls_timeout_peer_case", "real TLS stalled peer harness"),
        ("select.select", "peer-close observation"),
        ("VJ_TLS_TEST_MODE\"] = \"timeout\"", "timeout test mode"),
        ("VJ_NET_TLS_CA_FILE", "real trust source"),
    ):
        require(harness, snippet, label)

    require(build, "test-libuv-http-client-tls", "focused build target")
    print("PASS: libuv HTTP client deadline contract is root-owned and evidence-covered")
    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except AssertionError as error:
        print(f"FAIL: {error}", file=sys.stderr)
        raise SystemExit(1)
