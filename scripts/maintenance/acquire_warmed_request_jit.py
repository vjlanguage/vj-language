#!/usr/bin/env python3
"""Acquire the computation-warmed-jit cohort for one producer.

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


def observe(binary: Path, lane: str, program: Path, out: Path) -> dict:
    out.mkdir()
    port = gate.free_port()
    env_file = out / "runtime.env"
    env_file.write_text(f"HTTP_COMPUTE_PORT={port}\n")
    record = {"lane": lane, "status": "in-progress", "warmups": 0, "warmupCompleted": []}
    try:
        with gate.Process(out / "process", [str(binary), "run", str(program)],
                          {"HTTP_COMPUTE_PORT": str(port)}, diagnostic_tiers=True,
                          env_file=env_file) as process:
            client = ComputationClient(process, port, blog=False)
            client.ready(lambda v: gate.json_equal(v, {"status": "ok"}))
            for _ in range(WARMUPS):
                client.expect("POST", "/work", 200, lambda v: gate.json_equal(v, 0), data=1)
                record["warmups"] += 1
                record["warmupCompleted"].append(time.time_ns() // 1000)
            cursor = TraceCursor(process)
            try:
                record["publication"] = cursor.wait(
                    lambda e: e.get("phase") == "cpp.component-tier.jit-published.function.total")
                while cursor.next_event() is not None:
                    pass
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
        target = [x for x in summary["functions"] if x["name"].split("::")[-1] == "total"]
        gate.require(len(target) == 1, "target identity missing")
        cost = gate.strict_json((out / "process/cost.json").read_bytes())
        record["targetFunction"] = target[0]["id"]
        record["requestJitSnapshot"] = validate_request_jit_snapshot(
            cost, record["admitted"]["value"], record["targetFunction"])
        gate.write_json(out / "process/tier-observations.json", summary)
        record["replay"] = verify_warmed_request_jit(
            out / "process", record, producer=binary, program=program,
            producer_sha256=gate.digest(binary), program_sha256=gate.digest(program))
        record["status"] = "passed-scoped"
    except Exception as error:  # retain the failure as evidence
        record.update(status="failed", error=type(error).__name__ + ": " + str(error))
    gate.write_json(out / "observation.json", record)
    return record


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--binary", type=Path, required=True)
    parser.add_argument("--matrix-program", type=Path, required=True,
                        help="program.vjp retained by the computation cohort")
    parser.add_argument("--evidence", type=Path, required=True)
    args = parser.parse_args()
    binary, evidence = args.binary.resolve(strict=True), args.evidence.resolve()
    evidence.mkdir(parents=False, exist_ok=False)
    program = evidence / "program.vjp"
    shutil.copyfile(args.matrix_program, program)

    inputs = {str(FIXTURE): gate.digest(FIXTURE), str(binary): gate.digest(binary)}
    inventory = evidence / "input-identities.json"
    gate.write_json(inventory, inputs)
    gate.write_json(evidence / "plan.json", {
        "schema": "vj.warm-jit-gate-acquisition.v1",
        "producerSha256": inputs[str(binary)], "fixtureSha256": inputs[str(FIXTURE)],
        "programSha256": gate.digest(program), "inventorySha256": gate.digest(inventory),
        "files": len(inputs), "warmups": WARMUPS, "lanes": ["source", "program"],
        "nodeComparison": "not run"})

    lanes = {"source": FIXTURE, "program": program}
    results = {lane: observe(binary, lane, entry, evidence / lane) for lane, entry in lanes.items()}
    passed = all(row["status"] == "passed-scoped" for row in results.values())
    after = {name: gate.digest(Path(name)) for name in inputs}
    changed = sorted(name for name, sha in inputs.items() if after[name] != sha)
    gate.write_json(evidence / "result.json", {
        "status": "passed-scoped" if passed else "failed", "lanes": results,
        "nodeComparisons": "not run", "nodeComparison": "not run"})
    gate.write_json(evidence / "status.json", {
        "exitCode": 0 if passed and not changed else 1,
        "inputStability": "verified" if not changed else "changed",
        "reason": None if passed else "lane failed", "changedInputs": changed})
    print(json.dumps({"status": "passed-scoped" if passed else "failed",
                      "lanes": {k: v["status"] for k, v in results.items()},
                      "changedInputs": changed}))
    return 0 if passed and not changed else 1


if __name__ == "__main__":
    raise SystemExit(main())
