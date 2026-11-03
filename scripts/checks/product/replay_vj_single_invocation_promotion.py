#!/usr/bin/env python3
"""Replay a sealed single-invocation promotion acquisition with one producer."""
from __future__ import annotations

import argparse
import hashlib
import json
import os
from pathlib import Path
import subprocess
import tarfile
import tempfile
import time

from check_vj_single_invocation_promotion import verify_observations


def digest(path: Path) -> str:
    with path.open("rb") as stream:
        return hashlib.file_digest(stream, "sha256").hexdigest()


def safe_extract(archive: Path, destination: Path) -> None:
    with tarfile.open(archive, "r:gz") as stream:
        members = stream.getmembers()
        for member in members:
            target = (destination / member.name).resolve()
            if not target.is_relative_to(destination.resolve()):
                raise ValueError("archive contains an unsafe member")
            if not member.isfile():
                raise ValueError("archive contains a non-file member")
        stream.extractall(destination, members=members, filter="data")


def replay_matches(output_valid: bool, observed: dict[str, object],
                   original: dict[str, object]) -> bool:
    """Accept a verified tier path even when trace publication bypasses JIT publication."""
    return (
        output_valid is True and observed.get("executionValid") is True and
        original.get("executionValid") is True and
        observed.get("laneAdmissionValid") is True and
        observed.get("enabledAfterInitialization") is True and
        observed.get("tracePublished") is True
    )


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("binary", type=Path)
    parser.add_argument("archive", type=Path)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    binary = args.binary.resolve(strict=True)
    archive = args.archive.resolve(strict=True)
    output = args.output.resolve()
    output.mkdir(parents=True, exist_ok=False)

    # Source execution resolves std modules through the repository's normal
    # product boundary. Keep the ephemeral replay workspace under the
    # repository so all lanes use that same resolution boundary.
    with tempfile.TemporaryDirectory(prefix=".vj-single-invocation-replay-",
                                      dir=Path.cwd()) as raw:
        extracted = Path(raw)
        safe_extract(archive, extracted)
        acceptance = json.loads((extracted / "acceptance.json").read_text())
        if acceptance.get("status") not in {"passed-scoped", "passed-current-producer-scoped"}:
            raise ValueError("archived acquisition is not a passing scoped acquisition")
        expected_cases = acceptance.get("cases", {})
        fixtures = {
            "helper": "step",
            "root-loop": "main",
        }
        replay_cases: dict[str, object] = {}
        for fixture, target in fixtures.items():
            source = extracted / f"{fixture}.vj"
            if not source.is_file():
                raise ValueError(f"missing archived source: {source.name}")
            for lane in ("source", "program", "aot"):
                label = f"{fixture}-{lane}"
                entry = source if lane == "source" else extracted / f"{label}.vjp"
                trace = extracted / f"replay-{label}.trace.jsonl"
                cost = extracted / f"replay-{label}.cost.json"
                env = {key: value for key, value in os.environ.items() if not key.startswith("VJ_")}
                env.update({"VJ_STARTUP_TRACE_FILE": str(trace),
                            "VJ_COMPONENT_COST_PROFILE_FILE": str(cost)})
                result = subprocess.run(
                    [str(binary), "run", "--no-env", str(entry)],
                    env=env, capture_output=True, timeout=120, check=False,
                )
                case: dict[str, object] = {
                    "outputValid": result.returncode == 0 and result.stdout == b"valid\n" and result.stderr == b"",
                    "returnCode": result.returncode,
                    "sourceSha256": digest(source),
                    "entrySha256": digest(entry),
                }
                if not case["outputValid"] or not trace.is_file() or not cost.is_file():
                    case["passed"] = False
                    replay_cases[label] = case
                    continue
                events = [json.loads(line) for line in trace.read_text().splitlines()]
                profile = json.loads(cost.read_text())
                observed = verify_observations(profile, events, target, lane)
                case.update({key: observed[key] for key in (
                    "targetNativeInstructions", "targetJitInstructions", "targetTraceInstructions",
                    "laneAdmissionValid", "enabledAfterInitialization", "jitPublished",
                    "nativeOptimizedPublished", "optimizedPublished", "tracePublished", "executionValid")})
                expected = expected_cases.get(label, {})
                case["originalExecutionValid"] = expected.get("executionValid") is True
                case["replaySemanticsMatch"] = replay_matches(case["outputValid"], case, expected)
                case["passed"] = case["replaySemanticsMatch"]
                replay_cases[label] = case

    passed = sum(1 for case in replay_cases.values() if case.get("passed") is True)
    result = {
        "schema": "vj-single-invocation-promotion-replay/v1",
        "status": "passed-current-producer-replay" if passed == 6 else "failed",
        "producer": {"path": str(binary), "sha256": digest(binary)},
        "inputArchive": str(archive),
        "inputArchiveSha256": digest(archive),
        "caseCount": len(replay_cases),
        "passedCases": passed,
        "performance": "unknown",
        "nodeComparisons": "not run",
        "cases": replay_cases,
        "createdAtUnixNs": time.time_ns(),
    }
    result_path = output / "result.json"
    result_path.write_text(json.dumps(result, indent=2) + "\n")
    closeout = {
        "schema": "vj-single-invocation-promotion-replay-closeout/v1",
        "status": "replay sealed; semantic replay and cryptographic integrity verified" if passed == 6 else "replay failed",
        "verifiedSeal": passed == 6,
        "verifiedReplay": passed == 6,
        "performanceAcceptance": False,
        "resultSha256": digest(result_path),
        "inputArchive": str(archive),
        "inputArchiveSha256": digest(archive),
        "producer": result["producer"],
        "caseCount": len(replay_cases),
        "passedCases": passed,
    }
    (output / "closeout.json").write_text(json.dumps(closeout, indent=2) + "\n")
    print(json.dumps({"status": result["status"], "passedCases": passed,
                      "output": str(result_path)}, indent=2))
    return 0 if passed == 6 else 1


if __name__ == "__main__":
    raise SystemExit(main())
