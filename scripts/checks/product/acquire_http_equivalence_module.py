#!/usr/bin/env python3
"""Acquire one isolated HTTP case against VJ and Node."""
from __future__ import annotations

import argparse
import base64
import json
import os
from pathlib import Path
import shutil

from check_http_application_equivalence import ROOT, cases, input_inventory, response
from check_vj_service_correctness import Client, Process, free_port, json_equal, write_json
from correctness_admission import finish_candidate_correctness, qualify_gate, require_candidate_correctness


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--vj", required=True, type=Path)
    parser.add_argument("--correctness-gate", required=True, type=Path)
    parser.add_argument("--case", required=True)
    parser.add_argument("--evidence", required=True, type=Path)
    parser.add_argument("--candidate-correctness", action="store_true", required=True)
    parser.add_argument("--prerequisite-lease", type=Path)
    parser.add_argument("--lease-snapshots", type=Path)
    args = parser.parse_args()
    os.environ["VJ_ALLOW_CANDIDATE_CORRECTNESS"] = "1"
    binary = args.vj.resolve(strict=True)
    gate = args.correctness_gate.resolve(strict=True)
    matches = [case for case in cases() if case[0] == args.case]
    if len(matches) != 1:
        raise ValueError("HTTP case is missing or ambiguous")
    qualify_gate(gate, binary, candidate_mode=True, lease_receipt=args.prerequisite_lease,
                 lease_snapshots=args.lease_snapshots)
    node = Path(shutil.which("node") or "").resolve(strict=True)
    program_vj = ROOT / "benchmarks/http/vjExpressBenchmarkServer.vj"
    program_node = ROOT / "benchmarks/http/nodeExpressBenchmarkServer.mjs"
    dependencies = [ROOT / "benchmarks/http/node_modules", binary.parent.parent / "stdlib",
                    binary.parent.parent / "cpp-runtime/stdlib"]
    dependencies = [directory for directory in dependencies if directory.is_dir()]
    if len(dependencies) < 2:
        raise ValueError("HTTP dependencies are unavailable")
    inputs = [binary, node, gate, program_vj, program_node,
              ROOT / "benchmarks/http/strictJsonDocument.mjs",
              ROOT / "benchmarks/http/httpIdentityCoding.mjs"]
    if args.prerequisite_lease is not None:
        inputs.append(args.prerequisite_lease.resolve(strict=True))
    if args.lease_snapshots is not None:
        inputs.append(args.lease_snapshots.resolve(strict=True))
    identities = input_inventory(inputs, dependencies)
    output = args.evidence.absolute()
    output.mkdir(parents=True, exist_ok=False)
    write_json(output / "identities.json", identities)
    label, method, path, body, content_type, extra = matches[0]
    records = {}
    try:
        for owner, command in (("vj", [str(binary), "run", str(program_vj)]),
                               ("node", [str(node), str(program_node)])):
            if owner == "node":
                require_candidate_correctness(gate)
            port = free_port()
            with Process(output / owner, command, {"BENCHMARK_PORT": str(port),
                         "VJ_ARTIFACT_ROOT": str(binary.parent.parent)}) as server:
                Client(server, port, blog=False).ready(lambda value: json_equal(value, {"status": "ok"}))
                record = {"label": label, "method": method, "path": path,
                          "requestContentType": content_type, "requestExtraHeaders": extra,
                          "inputBase64": base64.b64encode(body or b"").decode()}
                record.update(response(port, method, path, body, content_type, extra))
                write_json(output / owner / "case.json", record)
                records[owner] = record
        keys = ("status", "contentType", "payload", "validLength", "requiredHeadersValid",
                "validRejectionBody", "codingContractValid")
        if any("error" in value or any(value.get(k) is not True for k in keys[3:])
               for value in records.values()) or any(not json_equal(records["vj"].get(k), records["node"].get(k))
                                                     for k in keys):
            raise ValueError("HTTP response or contract differs")
        if input_inventory(inputs, dependencies) != identities:
            raise ValueError("HTTP inputs changed during acquisition")
        finish_candidate_correctness(gate, binary)
        result = {"status": "passed-isolated-http-case", "case": label,
                  "nodeComparisons": "correctness only", "performance": "not measured"}
        write_json(output / "result.json", result)
        print(json.dumps(result))
    except BaseException as error:
        write_json(output / "result.json", {"status": "failed", "case": label, "error": repr(error)})
        raise
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
