#!/usr/bin/env python3
"""Replay a nine-scenario matrix and independent warmed request JIT evidence.

The caller must authenticate the complete payload manifests and acquisition
input identities before and after invoking this verifier.
"""
import argparse
from pathlib import Path

import check_vj_service_correctness as gate
from check_vj_http_computation_cancellation import verify_observation, verify_warmed_request_jit


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--matrix", type=Path, required=True)
    parser.add_argument("--warm", type=Path, required=True)
    parser.add_argument("--producer", type=Path, required=True)
    parser.add_argument("--fixture", type=Path, required=True)
    parser.add_argument("--producer-sha256", required=True)
    parser.add_argument("--fixture-sha256", required=True)
    args = parser.parse_args()
    read = lambda path: gate.strict_json(path.read_bytes())
    gate.require(gate.digest(args.producer) == args.producer_sha256
                 and gate.digest(args.fixture) == args.fixture_sha256, "producer or fixture changed")
    acceptance = read(args.matrix / "acceptance.json")
    gate.require(acceptance.get("status") in {"passed-scoped", "passed-vj-only", "incomplete-jit-coverage"}
                 and acceptance.get("nodeComparisons") == "not run"
                 and acceptance.get("producerSha256") == args.producer_sha256,
                 "matrix is incomplete or uses a different producer")
    rows = acceptance.get("observations")
    expected = {(lane, scenario) for lane in ("source", "program", "aot")
                for scenario in ("cancel", "drainAbort", "drainComplete")}
    gate.require(isinstance(rows, list) and len(rows) == 9
                 and {(row.get("lane"), row.get("scenario")) for row in rows} == expected
                 and all(row.get("status") == "passed-scoped" for row in rows), "matrix population differs")
    identities, artifacts = read(args.matrix / "identities.json"), read(args.matrix / "artifacts.json")
    gate.require(identities.get(str(args.fixture)) == args.fixture_sha256
                 and identities.get(str(args.producer)) == args.producer_sha256, "matrix producer or fixture differs")
    for row in rows:
        gate.require((identities if row["lane"] == "source" else artifacts).get(row["program"]) == row["programSha256"],
                     "matrix program identity differs")
        folder = args.matrix / row["lane"] / row["scenario"]
        command = read(folder / "process" / "command.json")
        gate.require(command.get("command", [None])[0] == str(args.producer), "matrix executed a different producer")
        gate.require(read(folder / "observation.json") == row, "matrix observation differs")
        verified = verify_observation(folder / "process", row)
        gate.require(all(row.get(k) == v for k, v in verified.items()), "matrix raw replay differs")
    warm_plan, warm_result = read(args.warm / "plan.json"), read(args.warm / "result.json")
    gate.require(warm_plan.get("producerSha256") == args.producer_sha256
                 and warm_plan.get("fixtureSha256") == args.fixture_sha256
                 and warm_result.get("nodeComparison") == "not run", "warmed acquisition identity differs")
    program = args.warm / "program.vjp"
    gate.require(gate.digest(program) == artifacts.get(str(args.matrix / "program.vjp")), "checked programs differ")
    for lane in ("source", "program"):
        record = read(args.warm / lane / "observation.json")
        gate.require(record == warm_result["lanes"][lane], "warmed observation differs")
        entry = args.fixture if lane == "source" else program
        verify_warmed_request_jit(args.warm / lane / "process", record, producer=args.producer, program=entry,
                                  producer_sha256=args.producer_sha256, program_sha256=gate.digest(entry))
    print("HTTP cancellation: 9 scenario replays and source/program pre-abort JIT replays passed")


if __name__ == "__main__":
    main()
