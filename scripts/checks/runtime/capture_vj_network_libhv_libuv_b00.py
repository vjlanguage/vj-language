#!/usr/bin/env python3
"""Capture the reproducible B00 libhv/libuv behavior and measurement baseline."""

from __future__ import annotations

import argparse
import hashlib
import json
import os
from pathlib import Path
import platform
import shlex
import subprocess
import sys
import tempfile
import time
from typing import Any


def run_process(
    command: list[str],
    *,
    cwd: Path,
    environment: dict[str, str],
    label: str,
) -> dict[str, Any]:
    print(f"B00 RUN {label}: {shlex.join(command)}", flush=True)
    started = time.monotonic()
    completed = subprocess.run(
        command,
        cwd=cwd,
        env=environment,
        text=True,
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
        check=False,
    )
    record = {
        "id": label,
        "command": command,
        "exitCode": completed.returncode,
        "durationSeconds": time.monotonic() - started,
        "stdout": completed.stdout,
        "stderr": completed.stderr,
    }
    outcome = "PASS" if completed.returncode == 0 else "FAIL"
    print(f"B00 {outcome} {label} ({record['durationSeconds']:.2f}s)", flush=True)
    if completed.returncode != 0:
        if completed.stdout:
            print(completed.stdout, end="", flush=True)
        if completed.stderr:
            print(completed.stderr, end="", file=sys.stderr, flush=True)
    return record


def checked_output(command: list[str], *, cwd: Path) -> str:
    return subprocess.check_output(command, cwd=cwd, text=True).strip()


def normalize_arch(machine: str) -> str:
    value = machine.lower()
    if value in {"arm64", "aarch64"}:
        return "aarch64"
    if value in {"x86_64", "amd64"}:
        return "x86_64"
    return value


def observed_platform() -> str:
    system = platform.system().lower()
    if system == "darwin":
        system = "macos"
    return f"{system}-{normalize_arch(platform.machine())}"


def command_version(command: list[str], *, cwd: Path) -> dict[str, Any]:
    try:
        completed = subprocess.run(
            command,
            cwd=cwd,
            text=True,
            stdout=subprocess.PIPE,
            stderr=subprocess.PIPE,
            check=False,
        )
        return {
            "command": command,
            "exitCode": completed.returncode,
            "stdout": completed.stdout.strip(),
            "stderr": completed.stderr.strip(),
        }
    except OSError as error:
        return {"command": command, "exitCode": None, "error": str(error)}


def load_json(path: Path) -> Any:
    return json.loads(path.read_text(encoding="utf-8"))


def nested_value(value: Any, path: str) -> Any:
    current = value
    for part in path.split("."):
        if not isinstance(current, dict) or part not in current:
            return None
        current = current[part]
    return current


def validate_benchmark(report: dict[str, Any], metrics: list[str], label: str) -> None:
    results = report.get("results")
    if report.get("failure"):
        raise RuntimeError(f"{label}: benchmark recorded failure: {report['failure']}")
    if not isinstance(results, list) or not results:
        raise RuntimeError(f"{label}: no benchmark results")
    for index, result in enumerate(results):
        for metric in metrics:
            value = nested_value(result, metric)
            if value is None:
                raise RuntimeError(f"{label}: result {index} missing metric {metric}")
        if result.get("shutdownForced") is not False:
            raise RuntimeError(f"{label}: result {index} required forced shutdown")


def gitlink_revision(root: Path, commit: str, path: str) -> str:
    output = checked_output(["git", "ls-tree", commit, "--", path], cwd=root)
    fields = output.split()
    if len(fields) < 3 or fields[0] != "160000" or fields[1] != "commit":
        raise RuntimeError(f"{path}: expected gitlink at {commit}")
    return fields[2]


def inventory_sources(root: Path, manifest: dict[str, Any]) -> list[dict[str, Any]]:
    baseline = manifest["baselineSourceCommit"]
    inventory = []
    for dependency in manifest["dependencies"]:
        actual = gitlink_revision(root, baseline, dependency["path"])
        if actual != dependency["revision"]:
            raise RuntimeError(
                f"{dependency['name']}: expected {dependency['revision']}, got {actual}"
            )
        inventory.append({**dependency, "observedRevision": actual})
    for surface in manifest["linkInventory"]:
        for owner in surface["owners"]:
            if not (root / owner).is_file():
                raise RuntimeError(f"missing link owner: {owner}")
    return inventory


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--source-root", type=Path, required=True)
    parser.add_argument("--harness-root", type=Path, required=True)
    parser.add_argument("--manifest", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--platform", required=True)
    args = parser.parse_args()

    source_root = args.source_root.resolve()
    harness_root = args.harness_root.resolve()
    manifest_path = args.manifest.resolve()
    output_path = args.output.resolve()
    manifest = load_json(manifest_path)
    actual_platform = observed_platform()
    if actual_platform != args.platform:
        raise RuntimeError(f"platform mismatch: requested {args.platform}, observed {actual_platform}")
    if args.platform not in manifest["platforms"]:
        raise RuntimeError(f"platform not registered in manifest: {args.platform}")

    source_commit = checked_output(["git", "rev-parse", "HEAD"], cwd=source_root)
    if source_commit != manifest["baselineSourceCommit"]:
        raise RuntimeError(
            f"baseline commit mismatch: expected {manifest['baselineSourceCommit']}, got {source_commit}"
        )
    dirty = checked_output(
        ["git", "status", "--porcelain", "--untracked-files=no"],
        cwd=source_root,
    )
    if dirty:
        raise RuntimeError(f"baseline source has tracked changes:\n{dirty}")

    dependency_inventory = inventory_sources(source_root, manifest)
    environment = os.environ.copy()
    environment["VJ_ARTIFACT_CONFIGURATION"] = manifest["build"]["configuration"]
    environment["VJ_BENCHMARK_REPO_ROOT"] = str(source_root)
    records: list[dict[str, Any]] = []
    reports: dict[str, Any] = {}
    failure: str | None = None

    with tempfile.TemporaryDirectory(prefix="vj-network-b00-") as temporary:
        run_root = Path(temporary)
        build = run_process(
            ["zig", "build", "-Doptimize=ReleaseFast"],
            cwd=source_root,
            environment=environment,
            label="release-fast-build",
        )
        records.append(build)
        if build["exitCode"] != 0:
            failure = "release-fast-build failed"
        else:
            artifact_root = checked_output(
                ["bash", "scripts/lib/artifacts/resolve_root.sh"],
                cwd=source_root,
            )
            environment["VJ_ARTIFACT_ROOT"] = artifact_root
            native_http = run_root / "http-transport-native"
            command_specs = [
                (
                    "target-vendor-archives",
                    ["bash", "scripts/build/release/build_vendor_archives.sh", args.platform],
                    source_root,
                    {},
                ),
                (
                    "benchmark-node-dependencies",
                    ["npm", "ci", "--prefix", "website"],
                    source_root,
                    {},
                ),
                (
                    "metrics-positive-negative",
                    ["node", str(harness_root / "scripts/checks/runtime/check_vj_network_b00_process_metrics.mjs")],
                    harness_root,
                    {},
                ),
                (
                    "native-ws-provider-contract",
                    ["python3", "scripts/checks/runtime/check_vj_network_ws_provider_contract.py"],
                    source_root,
                    {},
                ),
                (
                    "bytecode-variant-relocation",
                    ["zig", "build", "test-bytecode", "-Doptimize=ReleaseFast"],
                    source_root,
                    {},
                ),
                (
                    "http-socket-boundary",
                    ["bash", "scripts/checks/language/check_vj_socket_http_boundary_vm_native.sh"],
                    source_root,
                    {},
                ),
                (
                    "libuv-task-bridge",
                    ["bash", "scripts/checks/language/check_vj_libuv_task_bridge.sh"],
                    source_root,
                    {},
                ),
                (
                    "promise-event-loop",
                    ["bash", "scripts/checks/language/concurrency/check_vj_async_await_nodejs_mechanism.sh"],
                    source_root,
                    {},
                ),
                (
                    "express-http-source",
                    ["bash", "tests/express/test_http_transport_contract.sh"],
                    source_root,
                    {},
                ),
                (
                    "express-http-native-build",
                    [artifact_root + "/bin/vj", "build", "tests/express/httpTransportContractFixture.vj", "--emit", "exe", "--opt", "2", "-o", str(native_http)],
                    source_root,
                    {},
                ),
                (
                    "express-http-native",
                    ["bash", "tests/express/test_http_transport_contract.sh"],
                    source_root,
                    {"VJ_HTTP_TRANSPORT_SERVER": str(native_http)},
                ),
            ]
            for label, command, cwd, additions in command_specs:
                command_environment = {**environment, **additions}
                record = run_process(
                    command,
                    cwd=cwd,
                    environment=command_environment,
                    label=label,
                )
                records.append(record)
                if record["exitCode"] != 0:
                    failure = f"{label} failed"
                    break

            if failure is None:
                benchmark_specs = [
                    (
                        "express-http-benchmark",
                        harness_root / "scripts/benchmarks/run_node_vj_http_benchmark.mjs",
                        run_root / "express-http.json",
                        {
                            "BENCHMARK_ROUNDS": "1",
                            "BENCHMARK_REQUESTS": "40",
                            "BENCHMARK_CONCURRENCIES": "4",
                        },
                    ),
                    (
                        "vjblog-source-benchmark",
                        harness_root / "scripts/benchmarks/run_vjblog_api_baseline.mjs",
                        run_root / "vjblog-source.json",
                        {
                            "BENCHMARK_VJBLOG_LANE": "source",
                            "BENCHMARK_ROUNDS": "1",
                            "BENCHMARK_REQUESTS": "30",
                            "BENCHMARK_CONCURRENCIES": "4",
                            "BENCHMARK_REQUIRE_GRACEFUL_SHUTDOWN": "1",
                        },
                    ),
                ]
                for label, script, report_path, additions in benchmark_specs:
                    benchmark_environment = {
                        **environment,
                        **additions,
                        "BENCHMARK_OUTPUT": str(report_path),
                    }
                    record = run_process(
                        ["node", str(script)],
                        cwd=source_root,
                        environment=benchmark_environment,
                        label=label,
                    )
                    records.append(record)
                    if record["exitCode"] != 0:
                        failure = f"{label} failed"
                        break
                    report = load_json(report_path)
                    validate_benchmark(report, manifest["requiredMetrics"], label)
                    reports[label] = report

            native_api = run_root / "vjblog-native" / "api"
            if failure is None:
                build_environment = {
                    **environment,
                    "VJBLOG_API_BINARY": str(native_api),
                    "VJBLOG_MIGRATE_BINARY": str(native_api.parent / "migrate"),
                }
                record = run_process(
                    ["node", "vjblog/scripts/build-api.mjs"],
                    cwd=source_root,
                    environment=build_environment,
                    label="vjblog-native-build",
                )
                records.append(record)
                if record["exitCode"] != 0:
                    failure = "vjblog-native-build failed"

            if failure is None:
                report_path = run_root / "vjblog-native.json"
                benchmark_environment = {
                    **environment,
                    "VJBLOG_API_BINARY": str(native_api),
                    "BENCHMARK_VJBLOG_LANE": "native",
                    "BENCHMARK_ROUNDS": "1",
                    "BENCHMARK_REQUESTS": "30",
                    "BENCHMARK_CONCURRENCIES": "4",
                    "BENCHMARK_REQUIRE_GRACEFUL_SHUTDOWN": "1",
                    "BENCHMARK_OUTPUT": str(report_path),
                }
                record = run_process(
                    ["node", str(harness_root / "scripts/benchmarks/run_vjblog_api_baseline.mjs")],
                    cwd=source_root,
                    environment=benchmark_environment,
                    label="vjblog-native-benchmark",
                )
                records.append(record)
                if record["exitCode"] != 0:
                    failure = "vjblog-native-benchmark failed"
                else:
                    report = load_json(report_path)
                    validate_benchmark(
                        report,
                        manifest["requiredMetrics"],
                        "vjblog-native-benchmark",
                    )
                    reports["vjblog-native-benchmark"] = report

        evidence = {
            "schema": "vj-network-libhv-libuv-b00-evidence/v1",
            "batch": manifest["batch"],
            "capability": manifest["capability"],
            "platform": actual_platform,
            "baselineSourceCommit": source_commit,
            "manifestSha256": hashlib.sha256(manifest_path.read_bytes()).hexdigest(),
            "generatedAtUnixSeconds": int(time.time()),
            "host": {
                "system": platform.system(),
                "release": platform.release(),
                "machine": platform.machine(),
            },
            "tools": {
                "zig": command_version(["zig", "version"], cwd=source_root),
                "node": command_version(["node", "--version"], cwd=source_root),
                "python": command_version([sys.executable, "--version"], cwd=source_root),
                "clang": command_version(["clang", "--version"], cwd=source_root),
                "git": command_version(["git", "--version"], cwd=source_root),
            },
            "dependencies": dependency_inventory,
            "linkInventory": manifest["linkInventory"],
            "commands": records,
            "benchmarks": reports,
            "failure": failure,
            "status": "passed" if failure is None else "failed",
        }
        output_path.parent.mkdir(parents=True, exist_ok=True)
        output_path.write_text(json.dumps(evidence, indent=2) + "\n", encoding="utf-8")

    print(f"B00 evidence: {output_path}", flush=True)
    if failure is not None:
        print(f"B00 FAILED: {failure}", file=sys.stderr, flush=True)
        return 1
    print(f"B00 PASS: {actual_platform}", flush=True)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
