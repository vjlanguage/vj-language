#!/usr/bin/env python3
"""Replay one independently acquired worker equivalence module."""
from __future__ import annotations

import argparse
import json
from pathlib import Path
import sqlite3
import sys
from types import SimpleNamespace
import cryptography

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/checks/product"))
from acquire_correctness_receipt import verify_receipt
from check_vj_service_correctness import digest, json_equal, require, strict_json, verify_lane_trace, write_json
from correctness_evidence import _retirement, verify_producer_target
from correctness_module_pins import input_identity
from prerequisite_lease import verify as verify_lease
from vjblog_worker_result_contract import ERROR_RESULT, result, timing_contract, validate_stderr
from vjblog_worker_raw_contract import canonical_state, read_output

COLLECTOR = ROOT / "scripts/checks/product/check_vjblog_worker_equivalence.py"
CASES = ("missing", "once", "idempotent", "loop", "sqlFailure", "nativeCancel")
LANES = ("source", "program", "aot")


def option(command: list[str], name: str) -> str:
    locations = [index for index, value in enumerate(command) if value == name]
    require(len(locations) == 1 and locations[0] + 1 < len(command), "worker command option differs")
    return command[locations[0] + 1]


def verify(binary: Path, receipt_path: Path, lane: str, case: str, target: str, snapshots: Path,
           *, evidence=None) -> dict:
    binary, receipt_path = binary.resolve(strict=True), receipt_path.resolve(strict=True)
    require(lane in LANES and case in CASES, "unknown worker module")
    retained = strict_json(snapshots.read_bytes())
    verify_receipt(receipt_path, binary, retained_tool_snapshots=retained, evidence=evidence)
    receipt = strict_json(receipt_path.read_bytes())
    root = Path(receipt["payloadRoot"])
    command = strict_json((receipt_path.parent / "process/command.json").read_bytes())["command"]
    require((ROOT / command[1]).resolve() == COLLECTOR and Path(command[2]).resolve() == binary and
            option(command, "--lane") == lane and option(command, "--case") == case and
            Path(option(command, "--evidence")).resolve() == root and "--vj-only" not in command,
            "worker acquisition owner differs")
    gate = Path(option(command, "--gate")).resolve(strict=True)
    lease = Path(option(command, "--prerequisite-lease")).resolve(strict=True)
    pinned = getattr(evidence, "verified_http_leases", set()) if evidence is not None else set()
    if (lease, gate) not in pinned:
        verify_lease(lease, binary, gate, snapshots=retained)
    require(target.startswith("aarch64-macos."), "worker target is not native ARM64 macOS")
    verify_producer_target(binary, target, evidence)
    node = Path(option(command, "--node")).resolve(strict=True)
    for executable in (binary, node):
        with executable.open("rb") as stream:
            header = stream.read(8)
        require(header[:4] == b"\xcf\xfa\xed\xfe" and int.from_bytes(header[4:8], "little") == 0x0100000c,
                "worker runtime is not ARM64 Mach-O")
    acceptance = strict_json((root / "acceptance.json").read_bytes())
    require(acceptance.get("status") == "passed-bounded-worker-module" and
            acceptance.get("matchingCasePairs") == 1 and acceptance.get("inputStability") == "verified" and
            set(acceptance.get("lanes", {})) == {lane}, "worker module acquisition differs")
    identities = strict_json((root / "inputs.json").read_bytes())
    for directory in (ROOT / "benchmarks/http/node_modules", binary.parent.parent / "stdlib",
                      binary.parent.parent / "cpp-runtime/stdlib", Path(cryptography.__file__).parent):
        if not directory.is_dir():
            continue
        expected_entries = {Path(name).relative_to(directory).as_posix() for name in identities
                            if Path(name).is_relative_to(directory)}
        tracked = getattr(evidence, "http_input_trees", {}) if evidence is not None else {}
        if directory in tracked:
            require(tracked[directory] == expected_entries, "worker dependency population changed")
            continue
        paths = list(directory.rglob("*"))
        require(not directory.is_symlink() and not any(path.is_symlink() and path.is_dir() for path in paths) and
                {path.relative_to(directory).as_posix() for path in paths if path.is_file()} == expected_entries,
                "worker dependency population changed")
    for name, identity in identities.items():
        path = input_identity(name, identity, retained, getattr(evidence, 'owned_module_inputs', set()), evidence)
        if path is None:
            continue
        if (evidence is not None and evidence.dependencies.get(path) == identity["sha256"] and
                path in evidence.links and evidence.links[path] == identity["symlinkTarget"]):
            continue
        require(path.is_file() and digest(path) == identity["sha256"] and
                (str(path.readlink()) if path.is_symlink() else None) == identity["symlinkTarget"],
                "worker input changed: " + name)
    results = {}
    for owner in ("vj", "node"):
        directory = root / lane / owner
        process = directory / case
        runtime = directory / (case + "-runtime")
        recorded = strict_json((directory / "validated-cases.json").read_bytes())
        require(set(recorded) == {case} and recorded[case].get("validated") is True,
                "worker raw case population differs")
        record = recorded[case]
        exit_record = strict_json((process / "exit.json").read_bytes())
        _retirement(exit_record, owner)
        require(exit_record["exit"] == (1 if case == "missing" else 0), "worker exit differs")
        program = ROOT / "vjblog/worker.vj" if lane == "source" else root / (lane + ".vjp")
        expected = ([str(binary), "run", "--no-env", str(program)] if owner == "vj" else
                    [str(node), str(ROOT / "benchmarks/http/nodeVjblogPublishWorker.mjs")])
        require(strict_json((process / "command.json").read_bytes())["command"] == expected,
                "worker runtime command differs")
        interval = "1000" if case == "loop" else "60000" if case == "nativeCancel" else ""
        values = read_output(SimpleNamespace(directory=process), runtime, interval=interval, missing=case == "missing")
        expected_values = ([result(2)] if case == "once" else [result(0)] if case == "idempotent" else
                           [result(2), result(1)] if case == "loop" else [ERROR_RESULT] if case == "sqlFailure" else [])
        require(json_equal(values, expected_values) and json_equal(values, record["results"]),
                "worker raw output differs")
        validate_stderr(owner, case, (process / "stderr").read_text().splitlines())
        if case == "loop":
            release = strict_json((process / "external-release.json").read_bytes())
            require(release == {"afterValidatedIteration": 1,
                                "sql": "UPDATE posts SET published_at='2000-01-01 00:00:00' WHERE id=2"},
                    "worker loop release witness differs")
        if case == "nativeCancel":
            probes = strict_json((process / "writer-probes.json").read_bytes())
            rows = probes.get("observations", [])
            require(probes.get("consecutiveBusy") == 3 and len(rows) >= 3 and
                    all(row.get("sqliteCode") == sqlite3.SQLITE_BUSY for row in rows[-3:]) and
                    all(rows[i]["monotonic"] < rows[i + 1]["monotonic"] for i in range(len(rows) - 1)),
                    "worker active-query cancellation witness differs")
        before = strict_json((directory / (case + "-before.json")).read_bytes())
        after = strict_json((directory / (case + "-after.json")).read_bytes())
        started, stopped = before.get("startedUnixSeconds"), after.get("stoppedUnixSeconds")
        require(type(started) in (int, float) and type(stopped) in (int, float) and
                0 < started <= stopped, "worker capture time bounds differ")
        require(json_equal(before["files"], after["files"]) and json_equal(after["files"], record["files"]),
                "worker file effects differ")
        if case == "missing":
            require(json_equal(before["database"], after["database"]), "missing schema was changed")
            normalized = after["database"]
        else:
            published = {1, 7} if case == "once" else {1, 2, 7} if case == "loop" else set()
            normalized = canonical_state(before["database"], after["database"], published,
                                         started, stopped, released=case == "loop")
        require(json_equal(normalized, record["database"]), "worker database effects differ")
        if owner == "vj":
            verify_lane_trace(process, lane, diagnostic_tiers=False,
                              allow_forced_exit=case in ("loop", "nativeCancel"),
                              expected_exit=1 if case == "missing" else 0)
        results[owner] = record
    comparable = {owner: {key: value for key, value in record.items() if key != "timing"}
                  for owner, record in results.items()}
    require(json_equal(comparable["vj"], comparable["node"]), "worker outputs or effects differ")
    timings = timing_contract({case: results["vj"]}, {case: results["node"]},
                              cases=(case,) if case in ("loop", "nativeCancel") else ())
    require(json_equal(acceptance["lanes"][lane]["timingContract"], timings), "worker timing differs")
    return {"status": "passed-isolated-worker-pair", "module": lane + "-" + case, "target": target,
            "producerSha256": digest(binary), "receipt": {"path": str(receipt_path),
            "sha256": digest(receipt_path)}, "scoreIncrement": 0, "performance": "not measured"}


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("binary", "receipt", "snapshots", "output"):
        parser.add_argument("--" + name, type=Path, required=True)
    parser.add_argument("--lane", choices=LANES, required=True)
    parser.add_argument("--case", choices=CASES, required=True)
    parser.add_argument("--target", required=True)
    args = parser.parse_args()
    value = verify(args.binary, args.receipt, args.lane, args.case, args.target, args.snapshots)
    require(not args.output.exists(), "worker result already exists")
    write_json(args.output, value)
    print(json.dumps({"status": value["status"], "module": value["module"]}))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
