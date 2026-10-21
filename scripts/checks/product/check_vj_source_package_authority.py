#!/usr/bin/env python3
"""Qualify ordinary source ownership and explicit checked-package execution."""
from __future__ import annotations

import argparse
import hashlib
import json
import os
from pathlib import Path
import subprocess
from typing import Any

SELECTOR = "VJ_APPLICATION_BYTECODE_AGGREGATE"
CASE_IDS = (
    "current-source", "same-entry-obsolete-selector", "different-entry-obsolete-selector",
    "missing-obsolete-selector", "explicit-original-package", "build-with-obsolete-selector",
    "current-explicit-package", "valid-adjacent-package", "stale-adjacent-source",
    "explicit-adjacent-revision",
)


def digest(path: Path) -> str:
    return hashlib.sha256(path.read_bytes()).hexdigest()


def write_json(path: Path, value: Any) -> None:
    path.write_text(json.dumps(value, indent=2) + "\n", encoding="utf-8")


def acquire(binary: Path, evidence: Path) -> dict[str, Any]:
    evidence.mkdir(parents=True, exist_ok=False)
    (evidence / "inputs").mkdir()
    source = evidence / "app.vj"
    other_source = evidence / "other.vj"
    old, other, current = (evidence / name for name in ("original.vjp", "other.vjp", "current.vjp"))
    adjacent = source.with_suffix(".vjp")
    tracked = (source, other_source, old, other, current, adjacent)
    producer = {"path": str(binary), "sha256": digest(binary)}
    write_json(evidence / "producer.json", producer)
    (evidence / "gate-source.py").write_bytes(Path(__file__).read_bytes())
    report: dict[str, Any] = {
        "status": "running", "cases": dict.fromkeys(CASE_IDS), "producer": producer,
        "commands": [], "errors": [], "nodeComparisons": "not run", "performance": "unknown",
        "environmentPolicy": "inherit system environment; remove VJ_* except the selected obsolete key",
    }
    write_json(evidence / "acquisition-state.json", report)

    def retained_inputs() -> dict[str, str]:
        identities = {}
        for path in tracked + tuple(p.with_suffix(p.suffix + ".manifest") for p in tracked):
            if not path.is_file():
                continue
            data = path.read_bytes()
            identity = hashlib.sha256(data).hexdigest()
            (evidence / "inputs" / identity).write_bytes(data)
            identities[str(path)] = identity
        return identities

    def run(label: str, args: list[str], selected: Path | None = None) -> subprocess.CompletedProcess[bytes]:
        env = {key: value for key, value in os.environ.items() if not key.startswith("VJ_")}
        if selected is not None:
            env[SELECTOR] = str(selected)
        command = [str(binary), *args]
        record: dict[str, Any] = {"label": label, "command": command, "status": "running",
                                  "exit": None, "selector": str(selected) if selected else None,
                                  "inputs": retained_inputs()}
        report["commands"].append(record)
        write_json(evidence / (label + ".json"), record)
        write_json(evidence / "acquisition-state.json", report)
        try:
            result = subprocess.run(command, env=env, capture_output=True, timeout=120, check=False)
        except subprocess.TimeoutExpired as error:
            (evidence / (label + ".stdout")).write_bytes(error.stdout or b"")
            (evidence / (label + ".stderr")).write_bytes(error.stderr or b"")
            record["status"] = "timeout"
            write_json(evidence / (label + ".json"), record)
            raise RuntimeError(label + ": command timed out; partial output retained") from error
        except OSError as error:
            record.update(status="launch-failed", error=str(error))
            write_json(evidence / (label + ".json"), record)
            raise
        (evidence / (label + ".stdout")).write_bytes(result.stdout)
        (evidence / (label + ".stderr")).write_bytes(result.stderr)
        record.update(status="completed", exit=result.returncode)
        write_json(evidence / (label + ".json"), record)
        return result

    def output(result: subprocess.CompletedProcess[bytes], expected: bytes) -> bool:
        return result.returncode == 0 and result.stdout == expected and result.stderr == b""

    def program(path: Path, value: int) -> None:
        path.write_text(f'import io from "std.io";\nfunc main() {{ io.print("{value}"); }}\n', encoding="utf-8")

    cases = report["cases"]
    try:
        program(source, 17)
        if run("build-original", ["build", "--no-env", str(source), "--emit", "program", "-o", str(old)]).returncode != 0:
            raise RuntimeError("could not produce original checked package")
        program(other_source, 99)
        if run("build-other", ["build", "--no-env", str(other_source), "--emit", "program", "-o", str(other)]).returncode != 0:
            raise RuntimeError("could not produce distinct checked package")
        program(source, 29)
        cases["current-source"] = output(run("current-source", ["run", "--no-env", str(source)]), b"29\n")
        for label, selected in (("same-entry-obsolete-selector", old),
                                ("different-entry-obsolete-selector", other),
                                ("missing-obsolete-selector", evidence / "missing.vjp")):
            cases[label] = output(run(label, ["run", "--no-env", str(source)], selected), b"29\n")
        cases["explicit-original-package"] = output(run("explicit-original-package", ["run", "--no-env", str(old)]), b"17\n")
        cases["build-with-obsolete-selector"] = run("build-with-obsolete-selector",
            ["build", "--no-env", str(source), "--emit", "program", "-o", str(current)], old).returncode == 0
        if cases["build-with-obsolete-selector"]:
            cases["current-explicit-package"] = output(run("current-explicit-package",
                ["run", "--no-env", str(current)]), b"29\n")
        if run("build-adjacent", ["build", "--no-env", str(source), "--emit", "program", "-o", str(adjacent)]).returncode != 0:
            raise RuntimeError("could not produce adjacent checked package")
        cases["valid-adjacent-package"] = output(run("valid-adjacent-package",
            ["run", "--no-env", str(source)], old), b"29\n")
        program(source, 37)
        cases["stale-adjacent-source"] = output(run("stale-adjacent-source",
            ["run", "--no-env", str(source)], old), b"37\n")
        cases["explicit-adjacent-revision"] = output(run("explicit-adjacent-revision",
            ["run", "--no-env", str(adjacent)]), b"29\n")
    except Exception as error:
        report["errors"].append(f"{type(error).__name__}: {error}")
    try:
        if digest(binary) != producer["sha256"]:
            report["errors"].append("producer changed during acquisition")
    except OSError as error:
        report["errors"].append(f"producer unavailable: {error}")
    report["status"] = "passed-scoped" if not report["errors"] and all(v is True for v in cases.values()) else "failed"
    write_json(evidence / "acceptance.json", report)
    write_json(evidence / "acquisition-state.json", report)
    return report


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("binary", type=Path)
    parser.add_argument("--evidence", required=True, type=Path)
    args = parser.parse_args()
    report = acquire(args.binary.resolve(strict=True), args.evidence.resolve())
    print(json.dumps({"status": report["status"], "cases": report["cases"], "errors": report["errors"]}))
    return 0 if report["status"] == "passed-scoped" else 1


if __name__ == "__main__":
    raise SystemExit(main())
