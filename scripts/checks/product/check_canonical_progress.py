#!/usr/bin/env python3
"""Verify the immutable current overall-progress contract."""

from __future__ import annotations

import argparse
import hashlib
import json
from pathlib import Path
import re


EXPECTED_PROGRESS = 83.06
EXPECTED_DENOMINATOR = "fixed-seven-workstream-GA-follow-up-rubric"
EXPECTED_SCHEMA = "vj.ga-followup-progress-canonical.v1"
EXPECTED_TARGET = "aarch64-macos.27.0.1...15.6-none"

PROGRESS_SCALAR_KEYS = frozenset(
    {
        "canonicalOverallProgress",
        "canonicalOverallProgressPercent",
        "currentOverallProgressPercent",
        "gaProgress",
        "overallDevelopmentProgress",
        "overallDevelopmentProgressPercent",
        "overallProgress",
        "overallProgressPercent",
    }
)
PROGRESS_CONTAINER_KEYS = frozenset(
    {
        "canonicalProgress",
        "gaOverallProgress",
        "overallDevelopmentProgress",
        "overallProgress",
        "overall_progress",
    }
)
PROGRESS_CONTAINER_VALUE_KEYS = frozenset(
    {
        "canonicalOverallProgress",
        "canonicalOverallProgressPercent",
        "index",
        "percent",
        "value",
    }
)


def _same_denominator(value: object) -> bool:
    return (
        isinstance(value, str)
        and value.casefold() == EXPECTED_DENOMINATOR.casefold()
    )


def _same_progress(value: object) -> bool:
    if isinstance(value, (int, float)) and not isinstance(value, bool):
        return value == EXPECTED_PROGRESS
    if isinstance(value, str):
        # Some published records state the unchanged canonical value in prose.
        # Require the exact value and reject any competing percent in the same
        # claim so prose cannot conceal a second overall percentage.
        percentages = re.findall(r"(?<![\d.])(\d+(?:\.\d+)?)\s*%", value)
        if percentages:
            return all(float(percent) == EXPECTED_PROGRESS for percent in percentages)
        return re.search(r"(?<![\d.])83\.06(?![\d.])", value) is not None
    return False


def _progress_claims(metric: dict[str, object]) -> tuple[list[object], list[object]]:
    """Return progress values and denominator identities from known record shapes."""
    values: list[object] = []
    denominators: list[object] = []

    def visit(value: object) -> None:
        if isinstance(value, dict):
            for key, child in value.items():
                if key in PROGRESS_SCALAR_KEYS and not isinstance(child, dict):
                    values.append(child)
                if key == "progressDenominator":
                    denominators.append(child)
                if key in PROGRESS_CONTAINER_KEYS:
                    if isinstance(child, dict):
                        for field, claim in child.items():
                            if field in PROGRESS_CONTAINER_VALUE_KEYS:
                                values.append(claim)
                            elif field == "denominator":
                                denominators.append(claim)
                    else:
                        values.append(child)
                visit(child)
        elif isinstance(value, list):
            for child in value:
                visit(child)

    visit(metric)
    top_level_denominator = metric.get("denominator")
    if top_level_denominator is not None:
        denominators.append(top_level_denominator)
    return values, denominators


def _metric_sequence(path: Path) -> tuple[str, int] | None:
    match = re.search(r"(\d{8})T(?:-v)?(\d*)", path.name)
    if match is None:
        return None
    return match.group(1), int(match.group(2) or "0")


def check_metric_progress_lock(repo_root: Path, canonical_path: Path) -> None:
    """Reject newly written canonical metric records with a different ruler."""
    metrics_root = repo_root / "docs/plan/metrics"
    canonical_sequence = _metric_sequence(canonical_path)
    if canonical_sequence is None:
        raise SystemExit(
            f"canonical metric path has no sortable sequence: {canonical_path.name}"
        )
    drift = []
    for path in sorted(metrics_root.glob("*.json")):
        if path.resolve() == canonical_path:
            continue
        sequence = _metric_sequence(path)
        if sequence is not None and sequence < canonical_sequence:
            # Earlier observations are immutable historical evidence.  Their
            # diagnostic percentages must not be rewritten as the current
            # overall value, but they also must not invalidate the later lock.
            continue
        try:
            metric = json.loads(path.read_text(encoding="utf-8"))
        except (OSError, json.JSONDecodeError):
            continue
        if not isinstance(metric, dict):
            continue
        values, denominators = _progress_claims(metric)
        for value in values:
            if not _same_progress(value):
                drift.append(f"{path.name}: progress={value!r}")
        for denominator in denominators:
            if not _same_denominator(denominator):
                drift.append(f"{path.name}: denominator={denominator!r}")
    if drift:
        raise SystemExit("canonical metric progress drifted:\n" + "\n".join(drift))


def main() -> int:
    repo_root = Path(__file__).resolve().parents[3]
    parser = argparse.ArgumentParser()
    parser.add_argument("binary", type=Path)
    parser.add_argument(
        "--canonical",
        type=Path,
        default=repo_root / "docs/plan/metrics/current-progress-canonical-20261101T149.json",
    )
    args = parser.parse_args()

    binary = args.binary.resolve()
    canonical = args.canonical.resolve()
    record = json.loads(canonical.read_text(encoding="utf-8"))
    if not isinstance(record, dict) or record.get("schema") != EXPECTED_SCHEMA:
        raise SystemExit(f"unexpected canonical schema: {record.get('schema') if isinstance(record, dict) else type(record).__name__}")
    if record.get("canonicalOverallProgressPercent") != EXPECTED_PROGRESS:
        raise SystemExit(
            f"canonical progress drifted: {record.get('canonicalOverallProgressPercent')}"
        )
    if record.get("denominator") != EXPECTED_DENOMINATOR:
        raise SystemExit(f"canonical denominator drifted: {record.get('denominator')}")
    if record.get("status") != "in-progress":
        raise SystemExit(f"unexpected canonical status: {record.get('status')}")
    check_metric_progress_lock(repo_root, canonical)

    producer = record.get("producer")
    if not isinstance(producer, dict):
        raise SystemExit("canonical producer record is missing")
    if producer.get("target") != EXPECTED_TARGET:
        raise SystemExit(f"canonical target drifted: {producer.get('target')}")
    declared_binary = producer.get("binary")
    if not isinstance(declared_binary, str) or not declared_binary:
        raise SystemExit("canonical producer binary path is missing")
    declared_candidate = Path(declared_binary)
    if declared_candidate.is_absolute():
        raise SystemExit("canonical producer binary must be repository-relative")
    declared_path = (repo_root / declared_candidate).resolve()
    if not declared_path.is_relative_to(repo_root):
        raise SystemExit("canonical producer binary escapes the repository")
    if declared_path != binary:
        raise SystemExit(f"canonical binary path drifted: expected {declared_path}, actual {binary}")
    actual_sha = hashlib.sha256(binary.read_bytes()).hexdigest()
    expected_sha = producer.get("sha256")
    if not isinstance(expected_sha, str) or not re.fullmatch(r"[0-9a-f]{64}", expected_sha):
        raise SystemExit("canonical producer SHA256 is malformed")
    if actual_sha != expected_sha:
        raise SystemExit(
            f"producer drifted: expected {expected_sha}, actual {actual_sha}"
        )
    print(
        "canonical progress PASS: "
        f"{EXPECTED_PROGRESS:.2f}% / {EXPECTED_DENOMINATOR} / {actual_sha}"
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
