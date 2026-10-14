#!/usr/bin/env python3
"""Validate the one-row-per-capability Node-class acceptance registry."""

from __future__ import annotations

import argparse
import sys
from pathlib import Path


ROWS = (
    ("N01", "HTTP/1.1", "runtime", "scripts/benchmarks/run_node_vj_http_benchmark.sh", "HTTP parser rejection fixture", True, "partial"),
    ("N02", "Keep-alive and connection reuse", "runtime", "scripts/benchmarks/run_node_vj_http_benchmark.sh", "idle-connection close fixture", True, "partial"),
    ("N03", "Headers", "stdlib", "tests/express/testModRequestAccessors.vj", "invalid-header fixture", True, "partial"),
    ("N04", "Body limits", "runtime", "scripts/checks/runtime/check_vj_network_http_body.py", "oversized-body rejection fixture", True, "observed"),
    ("N05", "Chunked responses", "runtime", "open: dedicated chunked-response fixture", "truncated-chunk fixture", True, "partial"),
    ("N06", "Streaming", "runtime", "open: dedicated streaming fixture", "backpressure overflow fixture", True, "open"),
    ("N07", "Aborts", "runtime", "scripts/checks/runtime/check_vj_network_http_body.py", "abort propagation fixture", True, "observed"),
    ("N08", "Timeouts", "runtime", "scripts/checks/language/check_vj_network_timeout_close_contract.py", "timeout expiry fixture", True, "partial"),
    ("N09", "Routing", "framework", "scripts/checks/product/vjblog/check_vjblog_async_route_http.sh", "missing-route fixture", True, "observed"),
    ("N10", "Middleware", "framework", "scripts/checks/product/vjblog/check_vjblog_async_route_http.sh", "middleware-order fixture", True, "observed"),
    ("N11", "Error middleware", "framework", "tests/express/testMiddlewareErrorPropagation.vj", "unhandled-error fixture", True, "observed"),
    ("N12", "Cookies", "framework", "tests/express/testModRequestAccessors.vj", "malformed-cookie fixture", True, "partial"),
    ("N13", "TLS boundary", "deployment", "open: dedicated TLS fixture", "certificate/handshake rejection fixture", False, "open"),
    ("N14", "WebSocket boundary", "stdlib", "scripts/checks/language/check_vj_network_http_library_boundary.py", "upgrade rejection fixture", True, "partial"),
    ("N15", "Async/await", "language", "scripts/checks/language/concurrency/check_vj_async_await_nodejs_semantics.sh", "rejected-await fixture", True, "observed"),
    ("N16", "Worker offload", "runtime", "open: dedicated worker-transfer fixture", "worker failure/cancellation fixture", True, "partial"),
    ("N17", "Process signals", "runtime", "scripts/checks/product/vjblog/check_vjblog_async_route_http.sh", "forced-shutdown fixture", True, "partial"),
    ("N18", "Logging", "stdlib", "open: dedicated logging fixture", "error-channel fixture", True, "partial"),
    ("N19", "Profiling", "toolchain", "scripts/checks/stages/check_vj_startup_trace.py", "scripts/checks/stages/check_vj_startup_trace_malformed.py", True, "observed"),
    ("N20", "Testing", "toolchain", "zig build test", "failing-fixture reporting", True, "partial"),
    ("N21", "Package dependencies", "package", "scripts/checks/product/vjblog/check_vjblog_npm_package.py", "isolated-install fixture", False, "partial"),
    ("N22", "Deployment", "deployment", "scripts/checks/product/vjblog/check_vjblog_clean_machine_onboarding.sh", "missing-package-root fixture", False, "partial"),
)


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--repo", type=Path, default=Path(__file__).resolve().parents[3])
    parser.add_argument("--list", action="store_true")
    args = parser.parse_args()

    ids = [row[0] for row in ROWS]
    if len(ids) != len(set(ids)) or len(ROWS) != 22:
        print("acceptance registry does not contain exactly one unique row for each capability", file=sys.stderr)
        return 1

    missing = []
    open_rows = []
    for row_id, capability, owner, positive, negative, vm_native, status in ROWS:
        if args.list:
            print(f"{row_id}\t{capability}\t{owner}\t{status}\tvm_native={int(vm_native)}\tpositive={positive}\tnegative={negative}")
        if not positive or not negative or not owner:
            missing.append(f"{row_id}: incomplete acceptance fields")
        if not positive.startswith("open:") and not positive.startswith("zig "):
            fixture = positive.split(" ", 1)[0]
            if not (args.repo / fixture).is_file():
                missing.append(f"{row_id}: missing positive fixture {fixture}")
        if status == "open" or positive.startswith("open:"):
            open_rows.append(row_id)

    if missing:
        print("\n".join(missing), file=sys.stderr)
        return 1
    print(f"vj Node-class acceptance registry: PASS ({len(ROWS)} rows; open={len(open_rows)})")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
