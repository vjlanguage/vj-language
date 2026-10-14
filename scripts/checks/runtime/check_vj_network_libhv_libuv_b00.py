#!/usr/bin/env python3
"""Independently verify B00 manifest, macOS/Linux evidence, and metric coverage."""

from __future__ import annotations

from copy import deepcopy
import hashlib
import json
from pathlib import Path
import subprocess
import sys
from typing import Any


ROOT = Path(__file__).resolve().parents[3]
EVIDENCE_ROOT = ROOT / "docs/plan/evidence/vj-network-libhv-libuv-b00"
MANIFEST_PATH = EVIDENCE_ROOT / "manifest.json"
EVIDENCE_PATHS = {
    "macos-aarch64": EVIDENCE_ROOT / "macos-aarch64.json",
    "linux-aarch64": EVIDENCE_ROOT / "linux-aarch64.json",
}


def nested_value(value: Any, path: str) -> Any:
    current = value
    for part in path.split("."):
        if not isinstance(current, dict) or part not in current:
            return None
        current = current[part]
    return current


def validate_report(report: dict[str, Any], metrics: list[str], label: str) -> None:
    results = report.get("results")
    if report.get("failure") is not None:
        raise ValueError(f"{label}: failure is not null")
    if not isinstance(results, list) or not results:
        raise ValueError(f"{label}: results are empty")
    for index, result in enumerate(results):
        for metric in metrics:
            if nested_value(result, metric) is None:
                raise ValueError(f"{label}: result {index} missing {metric}")
        if result.get("shutdownForced") is not False:
            raise ValueError(f"{label}: result {index} forced shutdown")


def validate_evidence(
    evidence: dict[str, Any],
    *,
    platform: str,
    manifest: dict[str, Any],
    manifest_hash: str,
) -> None:
    if evidence.get("schema") != "vj-network-libhv-libuv-b00-evidence/v1":
        raise ValueError(f"{platform}: wrong evidence schema")
    if evidence.get("platform") != platform:
        raise ValueError(f"{platform}: evidence platform mismatch")
    if evidence.get("baselineSourceCommit") != manifest["baselineSourceCommit"]:
        raise ValueError(f"{platform}: source commit mismatch")
    if evidence.get("manifestSha256") != manifest_hash:
        raise ValueError(f"{platform}: manifest hash mismatch")
    if evidence.get("status") != "passed" or evidence.get("failure") is not None:
        raise ValueError(f"{platform}: evidence is not passed")

    command_ids = {command.get("id") for command in evidence.get("commands", [])}
    required_commands = {check["id"] for check in manifest["checks"]}
    required_commands.update({
        "release-fast-build",
        "express-http-native-build",
        "vjblog-native-build",
        "express-http-benchmark",
        "vjblog-source-benchmark",
        "vjblog-native-benchmark",
    })
    missing_commands = sorted(required_commands - command_ids)
    if missing_commands:
        raise ValueError(f"{platform}: missing commands {missing_commands}")
    for command in evidence["commands"]:
        if command.get("exitCode") != 0:
            raise ValueError(f"{platform}: command failed: {command.get('id')}")

    benchmarks = evidence.get("benchmarks", {})
    expected_benchmarks = {
        "express-http-benchmark",
        "vjblog-source-benchmark",
        "vjblog-native-benchmark",
    }
    if set(benchmarks) != expected_benchmarks:
        raise ValueError(f"{platform}: benchmark set mismatch")
    for label, report in benchmarks.items():
        validate_report(report, manifest["requiredMetrics"], f"{platform}/{label}")


def gitlink_revision(commit: str, path: str) -> str:
    output = subprocess.check_output(
        ["git", "ls-tree", commit, "--", path],
        cwd=ROOT,
        text=True,
    ).strip()
    fields = output.split()
    if len(fields) < 3 or fields[0] != "160000" or fields[1] != "commit":
        raise ValueError(f"{path}: not a gitlink at {commit}")
    return fields[2]


def main() -> int:
    manifest = json.loads(MANIFEST_PATH.read_text(encoding="utf-8"))
    if manifest.get("schema") != "vj-network-libhv-libuv-b00-manifest/v1":
        raise ValueError("wrong manifest schema")
    if manifest.get("batch") != "B00" or manifest.get("capability") != "NET-LOOP-01":
        raise ValueError("manifest task identity mismatch")
    if manifest.get("platforms") != list(EVIDENCE_PATHS):
        raise ValueError("manifest platform order/scope mismatch")

    baseline = manifest["baselineSourceCommit"]
    for dependency in manifest["dependencies"]:
        actual = gitlink_revision(baseline, dependency["path"])
        if actual != dependency["revision"]:
            raise ValueError(f"{dependency['name']}: gitlink revision mismatch")
    for surface in manifest["linkInventory"]:
        for owner in surface["owners"]:
            if not (ROOT / owner).is_file():
                raise ValueError(f"missing link owner {owner}")

    manifest_hash = hashlib.sha256(MANIFEST_PATH.read_bytes()).hexdigest()
    evidence_by_platform = {}
    for platform, path in EVIDENCE_PATHS.items():
        evidence = json.loads(path.read_text(encoding="utf-8"))
        validate_evidence(
            evidence,
            platform=platform,
            manifest=manifest,
            manifest_hash=manifest_hash,
        )
        evidence_by_platform[platform] = evidence

    systems = {evidence["host"]["system"] for evidence in evidence_by_platform.values()}
    if systems != {"Darwin", "Linux"}:
        raise ValueError(f"expected independent Darwin/Linux hosts, got {sorted(systems)}")

    # Negative checker proof: a missing required metric and a failed status
    # must both be rejected, so presence-only evidence cannot close B00.
    negative = deepcopy(evidence_by_platform["macos-aarch64"])
    del negative["benchmarks"]["express-http-benchmark"]["results"][0]["latencyMs"]["p99"]
    try:
        validate_evidence(
            negative,
            platform="macos-aarch64",
            manifest=manifest,
            manifest_hash=manifest_hash,
        )
    except ValueError:
        pass
    else:
        raise ValueError("negative evidence without p99 was accepted")

    failed = deepcopy(evidence_by_platform["linux-aarch64"])
    failed["status"] = "failed"
    failed["failure"] = "injected checker self-test"
    try:
        validate_evidence(
            failed,
            platform="linux-aarch64",
            manifest=manifest,
            manifest_hash=manifest_hash,
        )
    except ValueError:
        pass
    else:
        raise ValueError("failed evidence was accepted")

    print("VJ network B00: manifest and gitlink inventory PASS")
    print("VJ network B00: macOS/Linux command and benchmark evidence PASS")
    print("VJ network B00: missing-metric and failed-status negatives PASS")
    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except (OSError, ValueError, KeyError, json.JSONDecodeError) as error:
        print(f"ERROR: {error}", file=sys.stderr)
        raise SystemExit(1)
