#!/usr/bin/env python3
"""Acquire one lane of the computation-warmed-jit cohort.

The VJ-only prerequisite gate requires this cohort when the cancellation
matrix does not itself prove request-bound JIT work in the source and program
lanes. Warm the target function with short requests, then prove the next
long request runs published JIT code before it is aborted. The program lane
must reuse the matrix's checked program bytes; this tool never runs Node.
"""
from __future__ import annotations

import argparse
import json
import shutil
import socket
import struct
import sys
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/checks/product"))

import check_vj_service_correctness as gate  # noqa: E402
from check_vj_http_computation_cancellation import (  # noqa: E402
    ComputationClient, TraceCursor, validate_request_jit_snapshot, verify_warmed_request_jit)

FIXTURE = ROOT / "tests/integration/http/computeCancellation.vj"
WARMUPS = 16
LANES = ("source", "program")
EVIDENCE_BUDGET_BYTES = 128 * 1024 * 1024


def module_selection(lane: str) -> tuple[str, ...]:
    """Select exactly one independently acquired request-JIT lane."""
    if lane not in LANES:
        raise ValueError("unknown warmed-request JIT lane: " + lane)
    return (lane,)


def evidence_bytes(root: Path) -> int:
    return sum(path.stat().st_size for path in root.rglob("*") if path.is_file())


def observe(binary: Path, lane: str, fixture: Path, program: Path, out: Path, warmups: int,
            require_optimized: bool, promotion_observation: bool) -> dict:
    out.mkdir()
    port = gate.free_port()
    env_file = out / "runtime.env"
    env_file.write_text(f"HTTP_COMPUTE_PORT={port}\n")
    entry = fixture if lane == "source" else program
    record = {"lane": lane, "entry": str(entry), "entrySha256": gate.digest(entry),
              "status": "in-progress", "warmups": 0,
              "warmupCompleted": [], "optimizedRequired": require_optimized,
              "requiredTier": "optimized" if require_optimized else "jit",
              "promotionObservation": promotion_observation}
    try:
        with gate.Process(out / "process", [str(binary), "run", str(entry)],
                          {"HTTP_COMPUTE_PORT": str(port)}, diagnostic_tiers=True,
                          env_file=env_file) as process:
            client = ComputationClient(process, port, blog=False)
            client.ready(lambda v: gate.json_equal(v, {"status": "ok"}))
            for _ in range(warmups):
                client.expect("POST", "/work", 200, lambda v: gate.json_equal(v, 0), data=1)
                record["warmups"] += 1
                record["warmupCompleted"].append(time.time_ns() // 1000)
            cursor = TraceCursor(process)
            try:
                record["publication"] = cursor.wait(
                    lambda e: e.get("phase") == "cpp.component-tier.jit-published.function.total")
                while cursor.next_event() is not None:
                    pass
                if promotion_observation:
                    record["promotionResponse"] = client.expect(
                        "POST", "/work", 200, lambda v: gate.json_equal(v, 0), data=1)
                    client.expect("GET", "/health", 200,
                                  lambda v: gate.json_equal(v, {"status": "ok"}))
                    process.finish(10, terminate=True)
                    record["status"] = "promotion-observation"
                    record["warmupResponseCount"] = record["warmups"]
                    record["gracefulShutdown"] = True
                    return _finish_observation(binary, program, fixture, lane, out, record,
                                               require_optimized, promotion_observation)
                body = b"1000000000"
                with socket.create_connection(("127.0.0.1", port), timeout=5) as conn:
                    conn.sendall((f"POST /work HTTP/1.1\r\nHost: 127.0.0.1:{port}\r\n"
                                  f"Content-Type: application/json\r\nContent-Length: {len(body)}\r\n"
                                  "Connection: close\r\n\r\n").encode() + body)
                    admitted = cursor.wait(lambda e: e.get("metric") == "cpp.http.request.admitted")
                    record["admitted"] = admitted
                    client.expect("GET", "/health", 200, lambda v: gate.json_equal(v, {"status": "ok"}))
                    conn.setsockopt(socket.SOL_SOCKET, socket.SO_LINGER, struct.pack("ii", 1, 0))
                    record["cancelUnixUs"] = time.time_ns() // 1000
                    conn.close()
                    record["aborted"] = cursor.wait(
                        lambda e: e.get("metric") == "cpp.http.request.aborted" and
                        e.get("value") == admitted.get("value"))
                client.expect("GET", "/health", 200, lambda v: gate.json_equal(v, {"status": "ok"}))
                process.finish(10, terminate=True)
            finally:
                cursor.close()
        summary = gate.inspect_lane_trace(out / "process", lane, diagnostic_tiers=True)
        target_name = "work" if require_optimized else "total"
        target = [x for x in summary["functions"] if x["name"].split("::")[-1] == target_name]
        gate.require(len(target) == 1, "target identity missing")
        record["targetName"] = target_name
        record["targetTierInstructions"] = {
            "rooted": target[0]["rootedTierInstructions"],
            "borrowed": target[0].get("borrowedTierInstructions", [0, 0, 0]),
            "nativeTrace": gate.optional_profile_count(target[0], "nativeTraceInstructions"),
            "nativeTraceAttempts": gate.optional_profile_count(target[0], "nativeTraceAttempts"),
            "nativeTraceExits": gate.optional_profile_count(target[0], "nativeTraceExits"),
        }
        optimized = (record["targetTierInstructions"]["rooted"][2] +
                     record["targetTierInstructions"]["borrowed"][2])
        record["optimizedInstructions"] = optimized
        if require_optimized:
            gate.require(optimized > 0,
                         "checked source/program optimized execution missing after validated warmups")
        cost = gate.strict_json((out / "process/cost.json").read_bytes())
        record["targetFunction"] = target[0]["id"]
        if not promotion_observation:
            snapshot = validate_request_jit_snapshot(
                cost, record["admitted"]["value"], record["targetFunction"],
                record["requiredTier"])
            record["requestTierSnapshot"] = snapshot
            if record["requiredTier"] == "jit":
                record["requestJitSnapshot"] = snapshot
        gate.write_json(out / "process/tier-observations.json", summary)
        if not promotion_observation:
            record["replay"] = verify_warmed_request_jit(
                out / "process", record, producer=binary, program=program, entry=entry,
                producer_sha256=gate.digest(binary), program_sha256=gate.digest(program))
        record["status"] = "passed-scoped"
    except Exception as error:  # retain the failure as evidence
        record.update(status="failed", error=type(error).__name__ + ": " + str(error))
    gate.write_json(out / "observation.json", record)
    return record


def _finish_observation(binary: Path, program: Path, fixture: Path, lane: str, out: Path,
                        record: dict, require_optimized: bool,
                        promotion_observation: bool) -> dict:
    """Authenticate the source/program promotion-only cohort from retained raw evidence."""
    summary = gate.inspect_lane_trace(out / "process", lane, diagnostic_tiers=True)
    target = [x for x in summary["functions"] if x["name"].split("::")[-1] == "total"]
    gate.require(len(target) == 1, "target identity missing")
    record["targetTierInstructions"] = {
        "rooted": target[0]["rootedTierInstructions"],
        "borrowed": target[0].get("borrowedTierInstructions", [0, 0, 0]),
        "nativeTrace": gate.optional_profile_count(target[0], "nativeTraceInstructions"),
        "nativeTraceAttempts": gate.optional_profile_count(target[0], "nativeTraceAttempts"),
        "nativeTraceExits": gate.optional_profile_count(target[0], "nativeTraceExits"),
    }
    record["optimizedInstructions"] = (record["targetTierInstructions"]["rooted"][2] +
                                        record["targetTierInstructions"]["borrowed"][2])
    if require_optimized:
        gate.require(record["optimizedInstructions"] > 0,
                     "checked source/program optimized execution missing after validated warmups")
    process_dir = out / "process"
    exit_record = gate.strict_json((process_dir / "exit.json").read_bytes())
    gate.require(exit_record.get("exit") == 0 and exit_record.get("forced") is False and
                 exit_record.get("childReaped") is True and exit_record.get("processGroupExited") is True,
                 "promotion observation process did not shut down cleanly")
    output = (process_dir / "stdout").read_text().splitlines()
    gate.require([x for x in output if x.startswith("work-started:")] ==
                 ["work-started:1"] * (record["warmups"] + 1) and
                 [x for x in output if x.startswith("work-finished:")] ==
                 ["work-finished:1"] * (record["warmups"] + 1),
                 "promotion observation work effects differ")
    gate.write_json(process_dir / "tier-observations.json", summary)
    record["replay"] = {"lane": lane, "producerSha256": gate.digest(binary),
                        "entrySha256": gate.digest(fixture if lane == "source" else program),
                        "programSha256": gate.digest(program), "warmups": record["warmups"],
                        "completedWorkCalls": len([x for x in output if x.startswith("work-finished:")]),
                        "finalPromotionResponseValidated": True,
                        "cleanShutdown": True, "targetOptimizedInstructions": record["optimizedInstructions"]}
    record["status"] = "passed-scoped"
    gate.write_json(out / "observation.json", record)
    return record


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--binary", type=Path, required=True)
    parser.add_argument("--lane", choices=LANES, required=True,
                        help="acquire one lane into its own evidence root")
    parser.add_argument("--source-fixture", type=Path, default=FIXTURE,
                        help="source entry file used by the source lane; copied into evidence")
    parser.add_argument("--matrix-program", type=Path,
                        help="checked program.vjp required for the program lane")
    parser.add_argument("--evidence", type=Path, required=True)
    parser.add_argument("--warmups", type=int, default=WARMUPS,
                        help="validated warmup requests per lane (1..128)")
    parser.add_argument("--require-optimized", action="store_true",
                        help="fail unless each lane executes optimized target instructions")
    parser.add_argument("--promotion-observation", action="store_true",
                        help="use only complete HTTP work requests; do not make cancellation-attribution claims")
    args = parser.parse_args()
    lane, = module_selection(args.lane)
    gate.require(1 <= args.warmups <= 128, "warmup count must be between 1 and 128")
    binary, evidence = args.binary.resolve(strict=True), args.evidence.resolve()
    fixture = args.source_fixture.resolve(strict=True)
    if lane == "program" and args.matrix_program is None:
        parser.error("--matrix-program is required for the program lane")
    evidence.mkdir(parents=False, exist_ok=False)
    gate.write_json(evidence / "acquisition-plan.json", {
        "schema": "vj.warm-jit-module-plan/v1", "moduleId": "computation-warmed-jit-" + lane,
        "producer": str(binary), "owner": str(Path(__file__).resolve()),
        "evidenceBudgetBytes": EVIDENCE_BUDGET_BYTES, "beforeBytes": 0,
        "completionState": "in-progress",
        "retirementPlan": "retain this module's immutable inputs, raw request/trace evidence and receipt"})
    retained_fixture = evidence / "computeCancellation.vj"
    shutil.copyfile(fixture, retained_fixture)
    program = retained_fixture
    if lane == "program":
        program = evidence / "program.vjp"
        shutil.copyfile(args.matrix_program.resolve(strict=True), program)

    acquirer = Path(__file__).resolve()
    inputs = {str(retained_fixture): gate.digest(retained_fixture),
              str(program): gate.digest(program), str(binary): gate.digest(binary),
              str(acquirer): gate.digest(acquirer)}
    inventory = evidence / "input-identities.json"
    gate.write_json(inventory, inputs)
    gate.write_json(evidence / "plan.json", {
        "schema": "vj.warm-jit-gate-acquisition.v2", "lane": lane,
        "producerSha256": inputs[str(binary)], "fixtureSha256": inputs[str(retained_fixture)],
        "entrySha256": gate.digest(program), "inventorySha256": gate.digest(inventory),
        "files": len(inputs), "warmups": args.warmups,
        "requireOptimized": args.require_optimized,
        "promotionObservation": args.promotion_observation, "lanes": [lane],
        "nodeComparison": "not run"})

    result = observe(binary, lane, retained_fixture, program, evidence / lane, args.warmups,
                     args.require_optimized, args.promotion_observation)
    results = {lane: result}
    passed = all(row["status"] == "passed-scoped" for row in results.values())
    after = {name: gate.digest(Path(name)) for name in inputs}
    changed = sorted(name for name, sha in inputs.items() if after[name] != sha)
    after_bytes = evidence_bytes(evidence)
    passed = passed and after_bytes <= EVIDENCE_BUDGET_BYTES
    gate.write_json(evidence / "result.json", {
        "status": "passed-scoped" if passed else "failed", "lanes": results,
        "nodeComparisons": "not run", "nodeComparison": "not run"})
    gate.write_json(evidence / "status.json", {
        "moduleId": "computation-warmed-jit-" + lane,
        "exitCode": 0 if passed and not changed else 1,
        "inputStability": "verified" if not changed else "changed",
        "reason": None if passed else "lane failed or evidence budget exceeded",
        "changedInputs": changed})
    acquisition_plan = {
        "schema": "vj.warm-jit-module-plan/v1", "moduleId": "computation-warmed-jit-" + lane,
        "producer": str(binary), "producerSha256": gate.digest(binary),
        "owner": str(acquirer), "evidenceBudgetBytes": EVIDENCE_BUDGET_BYTES,
        "beforeBytes": 0, "afterBytes": evidence_bytes(evidence),
        "completionState": "complete" if passed and not changed else "failed",
        "retirementPlan": "retain this module's immutable inputs, raw request/trace evidence and receipt"}
    for _ in range(3):
        gate.write_json(evidence / "acquisition-plan.json", acquisition_plan)
        measured = evidence_bytes(evidence)
        if measured == acquisition_plan["afterBytes"]:
            break
        acquisition_plan["afterBytes"] = measured
    else:
        raise RuntimeError("module evidence size did not stabilize")
    if acquisition_plan["afterBytes"] > EVIDENCE_BUDGET_BYTES:
        passed = False
        acquisition_plan["completionState"] = "failed"
        gate.write_json(evidence / "result.json", {
            "status": "failed", "lanes": results,
            "nodeComparisons": "not run", "nodeComparison": "not run"})
        gate.write_json(evidence / "status.json", {
            "moduleId": "computation-warmed-jit-" + lane, "exitCode": 1,
            "inputStability": "verified" if not changed else "changed",
            "reason": "evidence budget exceeded", "changedInputs": changed})
        gate.write_json(evidence / "acquisition-plan.json", acquisition_plan)
    print(json.dumps({"status": "passed-scoped" if passed else "failed",
                      "lane": lane, "module": lane, "laneStatus": result["status"],
                      "changedInputs": changed}))
    return 0 if passed and not changed else 1


if __name__ == "__main__":
    raise SystemExit(main())
