#!/usr/bin/env python3
"""Audit the Node/VJ benchmark fixtures for unreviewed workload mismatches."""

from __future__ import annotations

import argparse
from pathlib import Path
import sys


ROOT = Path(__file__).resolve().parents[3]

PUBLIC_LANES = (
    (
        "shape",
        ROOT / "benchmarks/http/nodeExpressBenchmarkServer.mjs",
        ROOT / "benchmarks/http/vjExpressBenchmarkServer.vj",
        False,
    ),
    (
        "middleware",
        ROOT / "benchmarks/http/nodeExpressMiddlewareBenchmarkServer.mjs",
        ROOT / "benchmarks/http/vjExpressMiddlewareBenchmarkServer.vj",
        True,
    ),
)

ROUTES = (
    ("GET", "/health", ("status", "ok")),
    ("GET", "/api/items/:id", ("id", "status", "ok")),
    ("POST", "/api/echo", ("echo", "status", "ok")),
)


def _route_needles(runtime: str, method: str, path: str) -> tuple[str, ...]:
    if runtime == "node":
        return (f'app.{method.lower()}("{path}"',)
    helper = "getRoute" if method == "GET" else "postRoute"
    return (f'{helper}(app', f'"{path}"')


def audit_pair(node_text: str, vj_text: str, middleware: bool) -> list[str]:
    errors: list[str] = []
    for method, path, response_fields in ROUTES:
        for runtime, text in (("node", node_text), ("vj", vj_text)):
            for needle in _route_needles(runtime, method, path):
                if needle not in text:
                    errors.append(f"{runtime} fixture missing {needle}")
        for field in response_fields:
            if field not in node_text or field not in vj_text:
                errors.append(f"route {method} {path} does not expose field/value {field}")

    for needle in ("express.json()",):
        if needle not in node_text:
            errors.append(f"Node fixture missing {needle}")
    for needle in ("getBodyValue(req)", "json.objectGetString"):
        if needle not in vj_text:
            errors.append(f"VJ fixture missing {needle}")

    node_has_middleware = "app.use((_request, _response, next) => next());" in node_text
    vj_has_middleware = "useGlobalMiddleware(createApp(), passthrough)" in vj_text
    if node_has_middleware != middleware:
        errors.append(f"Node middleware lane declaration mismatch: expected={middleware}")
    if vj_has_middleware != middleware:
        errors.append(f"VJ middleware lane declaration mismatch: expected={middleware}")
    if node_has_middleware != vj_has_middleware:
        errors.append("Node and VJ middleware topology differs")
    return errors


def audit_runner(text: str) -> list[str]:
    errors: list[str] = []
    required = (
        'process.env.BENCHMARK_NATIVE_ROUTE_PLAN ?? "0"',
        'const nativeRoutePlanSuffix = nativeRoutePlan === "1" ? "-route-plan" : "";',
        'vj-express-native${selectedWorkload.runtimeSuffix}${nativeRoutePlanSuffix}',
        'comparisonLane: nativeRoutePlan === "1" ? "specialized-route-plan" : "generic-handler"',
        'new http.Agent({ keepAlive: true',
        'const expectedBody = workload === 0',
        '"/api/items/42"',
        'JSON.stringify({ name: "vj" })',
        "'{\"status\":\"ok\"}'",
        "'{\"id\":\"42\",\"status\":\"ok\"}'",
        "'{\"echo\":\"vj\",\"status\":\"ok\"}'",
        'rawFrame:',
        'timeToPortReady:',
        'timeToApplicationReady:',
    )
    for needle in required:
        if needle not in text:
            errors.append(f"benchmark runner missing {needle}")
    if "BENCHMARK_NATIVE_ROUTE_PLAN ?? \"1\"" in text:
        errors.append("route-plan specialization is enabled by default")
    return errors


def audit_files() -> list[str]:
    errors: list[str] = []
    runner = ROOT / "scripts/benchmarks/run_node_vj_http_benchmark.mjs"
    if not runner.is_file():
        return [f"missing benchmark runner: {runner}"]
    runner_text = runner.read_text(encoding="utf-8")
    errors.extend(audit_runner(runner_text))

    for name, node_path, vj_path, middleware in PUBLIC_LANES:
        if not node_path.is_file() or not vj_path.is_file():
            errors.append(f"{name} lane fixture is missing")
            continue
        errors.extend(
            f"{name}: {error}"
            for error in audit_pair(
                node_path.read_text(encoding="utf-8"),
                vj_path.read_text(encoding="utf-8"),
                middleware,
            )
        )

    raw_node = ROOT / "benchmarks/http/nodeRawFrameBenchmarkServer.mjs"
    raw_vj = ROOT / "tests/express/nativeFrameRouteServer.vj"
    if not raw_node.is_file() or not raw_vj.is_file():
        errors.append("raw RequestFrame/ResponseSink lane fixture is missing")
    else:
        for label, text in (("raw Node", raw_node.read_text(encoding="utf-8")), ("raw VJ", raw_vj.read_text(encoding="utf-8"))):
            if '"/native"' not in text and '"/native"' not in text:
                errors.append(f"{label} fixture missing /native path")
    return errors


def run_negative_tests() -> list[str]:
    node_path = PUBLIC_LANES[0][1]
    runner_path = ROOT / "scripts/benchmarks/run_node_vj_http_benchmark.mjs"
    node_text = node_path.read_text(encoding="utf-8")
    runner_text = runner_path.read_text(encoding="utf-8")
    errors: list[str] = []

    route_mutant = node_text.replace('app.get("/health"', 'app.get("/unreviewed"', 1)
    if not audit_pair(route_mutant, PUBLIC_LANES[0][2].read_text(encoding="utf-8"), False):
        errors.append("negative route mutation was accepted")

    route_plan_mutant = runner_text.replace('BENCHMARK_NATIVE_ROUTE_PLAN ?? "0"', 'BENCHMARK_NATIVE_ROUTE_PLAN ?? "1"', 1)
    if not audit_runner(route_plan_mutant):
        errors.append("negative route-plan-default mutation was accepted")
    return errors


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--self-test", action="store_true", help="also reject two in-memory mismatch mutations")
    args = parser.parse_args()

    errors = audit_files()
    if args.self_test:
        errors.extend(f"negative test: {error}" for error in run_negative_tests())
    if errors:
        for error in errors:
            print(f"ERROR: {error}", file=sys.stderr)
        return 1
    suffix = "; negative mutations rejected" if args.self_test else ""
    print(f"vj Node comparison mismatch review: PASS (2 public-handler lanes; raw frame lane separate{suffix})")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
