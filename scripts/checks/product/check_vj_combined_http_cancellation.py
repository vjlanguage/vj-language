#!/usr/bin/env python3
"""Replay a nine-scenario matrix and independent warmed request JIT evidence.

The caller must authenticate the complete payload manifests and acquisition
input identities before and after invoking this verifier.
"""
import argparse
from pathlib import Path

import check_vj_service_correctness as gate
from check_vj_http_computation_cancellation import verify_observation, verify_warmed_request_jit


def matrix_scenario_root(matrix: Path, row: dict) -> Path:
    """Replay a modular matrix from each module's original acquisition root."""
    lane, scenario = row["lane"], row["scenario"]
    module_id = lane + "-" + scenario
    references_path = matrix / "input-modules.json"
    if not references_path.is_file():
        return matrix / lane / scenario

    references = gate.strict_json(references_path.read_bytes())
    expected = {f"{name}-{case}" for name in ("source", "program", "aot")
                for case in ("cancel", "drainAbort", "drainComplete")}
    gate.require(isinstance(references, list) and len(references) == len(expected)
                 and {item.get("moduleId") for item in references} == expected,
                 "matrix module references differ")
    matches = [item for item in references if item.get("moduleId") == module_id]
    gate.require(len(matches) == 1 and isinstance(matches[0].get("payload"), str),
                 "matrix scenario owner differs")
    payload = Path(matches[0]["payload"])
    gate.require(payload.is_absolute() and payload.resolve(strict=True) == payload,
                 "matrix scenario owner path differs")
    return payload / lane / scenario


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--matrix", type=Path, required=True)
    parser.add_argument("--warm-source", type=Path, required=True)
    parser.add_argument("--warm-program", type=Path, required=True)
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
        folder = matrix_scenario_root(args.matrix, row)
        command = read(folder / "process" / "command.json")
        gate.require(command.get("command", [None])[0] == str(args.producer), "matrix executed a different producer")
        gate.require(read(folder / "observation.json") == row, "matrix observation differs")
        verified = verify_observation(folder / "process", row)
        gate.require(all(row.get(k) == v for k, v in verified.items()), "matrix raw replay differs")
    program = args.warm_program / "program.vjp"
    gate.require(gate.digest(program) == artifacts.get(str(args.matrix / "program.vjp")), "checked programs differ")
    for lane in ("source", "program"):
        warm = args.warm_source if lane == "source" else args.warm_program
        warm_plan, warm_result = read(warm / "plan.json"), read(warm / "result.json")
        warm_status = read(warm / "status.json")
        acquisition = read(warm / "acquisition-plan.json")
        identities = read(warm / "input-identities.json")
        entry = warm / "computeCancellation.vj" if lane == "source" else program
        owner = Path(__file__).resolve().parents[2] / "maintenance/acquire_warmed_request_jit.py"
        gate.require(warm_plan.get("schema") == "vj.warm-jit-gate-acquisition.v2"
                     and warm_plan.get("lane") == lane and warm_plan.get("lanes") == [lane]
                     and warm_plan.get("producerSha256") == args.producer_sha256
                     and warm_plan.get("fixtureSha256") == args.fixture_sha256
                     and warm_plan.get("entrySha256") == gate.digest(entry)
                     and warm_plan.get("files") == len(identities)
                     and identities.get(str(warm / "computeCancellation.vj")) == args.fixture_sha256
                     and identities.get(str(entry)) == gate.digest(entry)
                     and identities.get(str(args.producer)) == args.producer_sha256
                     and identities.get(str(owner)) == gate.digest(owner)
                     and acquisition.get("schema") == "vj.warm-jit-module-plan/v1"
                     and acquisition.get("moduleId") == "computation-warmed-jit-" + lane
                     and acquisition.get("producer") == str(args.producer)
                     and acquisition.get("producerSha256") == args.producer_sha256
                     and acquisition.get("owner") == str(owner)
                     and acquisition.get("beforeBytes") == 0
                     and type(acquisition.get("afterBytes")) is int
                     and 0 < acquisition["afterBytes"] <= acquisition.get("evidenceBudgetBytes", 0)
                     and acquisition.get("completionState") == "complete"
                     and warm_status.get("moduleId") == "computation-warmed-jit-" + lane
                     and warm_status.get("exitCode") == 0
                     and warm_status.get("inputStability") == "verified"
                     and warm_status.get("changedInputs") == []
                     and warm_result.get("status") == "passed-scoped"
                     and warm_result.get("nodeComparison") == "not run"
                     and set(warm_result.get("lanes", {})) == {lane},
                     "warmed module identity differs")
        record = read(warm / lane / "observation.json")
        gate.require(record == warm_result["lanes"][lane], "warmed observation differs")
        verify_warmed_request_jit(warm / lane / "process", record, producer=args.producer, program=entry,
                                  producer_sha256=args.producer_sha256, program_sha256=gate.digest(entry))
    print("HTTP cancellation: 9 scenario replays and source/program pre-abort JIT replays passed")


if __name__ == "__main__":
    main()
