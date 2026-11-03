#!/usr/bin/env python3
"""Retain actual computation pairs with one shared HTTP/action driver."""
from __future__ import annotations

import argparse
from pathlib import Path
import re
from typing import Any

from correctness_evidence import decode, digest, require, retain_input_reference
from check_vj_complete_correctness_gate import authenticate_prerequisite
from check_vj_http_computation_cancellation import FIXTURE, exercise, verify_observation
from check_vj_node_computation_cancellation import LANES, SCENARIOS, NODE_PROGRAM, observe, runtime_inputs
import check_vj_service_correctness as service

ROOT = Path(__file__).resolve().parents[3]


class CapturedPayload:
    """Read newly captured files; final admission uses an authenticated Cohort."""

    def __init__(self, root: Path):
        self.root = root

    def bytes(self, name: str) -> bytes:
        return (self.root / name).read_bytes()

    def read(self, name: str) -> Any:
        return decode(self.bytes(name))


def capture_case(output: Path, binary: Path, program: Path, lane: str, scenario: str,
                 owner: str) -> dict[str, Any]:
    require(lane in LANES and scenario in SCENARIOS and owner in {"vj", "node"}, "unknown capture scope")
    prefix = lane + "/" + scenario + "/" + owner + "/"
    directory = output / prefix
    directory.parent.mkdir(parents=True, exist_ok=True)
    port = service.free_port()
    record = {"status":"acquiring", "lane":lane, "scenario":scenario, "responses":{},
              "program":str(program), "programSha256":digest(program)}
    environment = {"HTTP_COMPUTE_PORT":str(port)}
    options = {}
    command = [str(binary), str(program)]
    if owner == "vj":
        env_file = directory.parent / "vj.env"
        env_file.write_text(f"HTTP_COMPUTE_PORT={port}\n")
        options = {"env_file":env_file, "diagnostic_tiers":True}
        command = [str(binary), "run", str(program)]
    try:
        with service.Process(directory, command, environment, **options) as process:
            exercise(process, port, record, owner=owner)
        if owner == "vj":
            service.verify_lane_trace(directory, lane, diagnostic_tiers=True)
            record.update(verify_observation(directory, record, shared_requests=True))
        else:
            (directory / "trace.jsonl").write_bytes(project_node_stdout((directory / "stdout").read_bytes()))
        record["status"] = "acquired-raw-observation"
        service.write_json(directory / "observation.json", record)

        captured = CapturedPayload(output)
        observed = observe(captured, prefix, lane, scenario, owner,
                           captured.read(prefix + "command.json")["command"])
        record["validatedResponses"] = len(observed["responses"])
        return record
    except BaseException as error:
        record.update(status="failed", error=repr(error))
        raise
    finally:
        service.write_json(directory / "observation.json", record)


def project_node_stdout(stdout: bytes) -> bytes:
    """Keep original JSON bytes; never create terminal events from scenario names."""
    require(stdout.endswith(b"\n"), "Node stdout has an incomplete writer tail")
    projection = []
    for line in stdout.splitlines():
        if line.startswith(b"{"):
            require(isinstance(decode(line), dict), "Node trace record is not an object")
            projection.append(line + b"\n")
    return b"".join(projection)

def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--binary", type=Path, required=True)
    parser.add_argument("--node", type=Path, required=True)
    parser.add_argument("--target", required=True)
    parser.add_argument("--prerequisite", type=Path, required=True)
    parser.add_argument("--source-evidence-manifest", type=Path, required=True)
    parser.add_argument("--evidence", type=Path, required=True)
    args = parser.parse_args()
    binary, node = args.binary.resolve(strict=True), args.node.resolve(strict=True)
    evidence = authenticate_prerequisite(args.prerequisite, binary, args.target)
    output = args.evidence.resolve()
    output.mkdir(parents=True, exist_ok=False)
    report = {"schema":"vj.raw-computation-pairs/v1", "status":"acquiring",
              "nodeComparisons":"raw correctness acquisition only; no performance", "performance":"unknown",
              "producerSha256":evidence.producer_sha256, "targetTriple":args.target, "observations":[]}
    try:
        inputs = service.acquisition_inputs(binary)
        for path in (Path(__file__).resolve(), FIXTURE, NODE_PROGRAM,
                     Path(__file__).with_name("check_vj_http_computation_cancellation.py"),
                     Path(__file__).with_name("check_vj_node_computation_cancellation.py"),
                     Path(__file__).with_name("correctness_evidence.py")):
            inputs[str(path)] = digest(path)
        retain_input_reference(args.source_evidence_manifest, binary, output, inputs)
        service.write_json(output / "inputs.json", inputs)
        identities = {**inputs, str(node):digest(node)}
        service.write_json(output / "identities.json", identities)
        service.write_json(output / "runtime-inputs.json", {name:{"path":str(path), "sha256":identities[str(path)]}
            for name,path in {"vj":binary,"node":node,"nodeProgram":NODE_PROGRAM}.items()})
        runtime_inputs(evidence, CapturedPayload(output))
        with service.Process(output / "node-version", [str(node), "--version"], {}) as process:
            process.finish(10)
        version = (output / "node-version/stdout").read_text()
        require(re.fullmatch(r"v[0-9]+\.[0-9]+\.[0-9]+\n", version) is not None and
                (output / "node-version/stderr").read_bytes() == b"", "Node version observation differs")
        report["nodeVersion"] = version.strip()
        programs = {"source":FIXTURE}
        artifacts = {}
        for lane in ("program", "aot"):
            program = output / (lane + ".vjp")
            command = [str(binary), "build", str(FIXTURE), "--emit", "program",
                       *(["--aot"] if lane == "aot" else []), "-o", str(program)]
            with service.Process(output / "build" / lane, command, {}) as process:
                process.finish(120)
            programs[lane] = program
            artifacts[str(program)] = digest(program)
        service.write_json(output / "artifacts.json", artifacts)
        for lane in LANES:
            for scenario in SCENARIOS:
                for owner, runtime, program in (("vj",binary,programs[lane]), ("node",node,NODE_PROGRAM)):
                    report["observations"].append(capture_case(output,runtime,program,lane,scenario,owner))
        require(all(digest(Path(name)) == expected for name,expected in {**identities,**artifacts}.items()),
                "computation acquisition inputs changed")
        evidence.verify_unchanged()
        report["status"] = "acquired-raw-pairs"
        return 0
    except BaseException as error:
        report.update(status="failed", error=repr(error))
        raise
    finally:
        service.write_json(output / "acceptance.json", report)


if __name__ == "__main__":
    raise SystemExit(main())
