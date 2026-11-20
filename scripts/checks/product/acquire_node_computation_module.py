#!/usr/bin/env python3
"""Acquire one isolated Node computation lifecycle scenario."""
from __future__ import annotations

import argparse
import json
from pathlib import Path

import check_vj_service_correctness as service
from check_vj_http_computation_cancellation import exercise
from check_vj_node_computation_cancellation import LANES, NODE_PROGRAM, SCENARIOS, observe


class Payload:
    def __init__(self, root: Path, record: dict):
        self.root, self.record = root, record

    def bytes(self, name: str) -> bytes:
        return (self.root / name).read_bytes()

    def read(self, name: str):
        return self.record if name == "observation.json" else service.strict_json(self.bytes(name))


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--node", type=Path, required=True)
    parser.add_argument("--lane", choices=LANES, required=True)
    parser.add_argument("--scenario", choices=SCENARIOS, required=True)
    parser.add_argument("--evidence", type=Path, required=True)
    args = parser.parse_args()
    node, program = args.node.resolve(strict=True), NODE_PROGRAM.resolve(strict=True)
    output = args.evidence.absolute()
    output.mkdir(parents=True, exist_ok=False)
    identities = {str(node): service.digest(node), str(program): service.digest(program)}
    port = service.free_port()
    record = {"status": "acquiring", "lane": args.lane, "scenario": args.scenario, "responses": {}}
    try:
        with service.Process(output / "process", [str(node), str(program)],
                             {"HTTP_COMPUTE_PORT": str(port)}) as process:
            exercise(process, port, record, owner="node", isolated_work=True)
        observed = observe(Payload(output / "process", record), "", args.lane, args.scenario,
                           "node", [str(node), str(program)], isolated_work=True)
        service.require(all(service.digest(Path(name)) == expected for name, expected in identities.items()),
                        "Node runtime or application input changed")
        record.update(status="passed-isolated-node-module", validatedResponses=len(observed["responses"]))
    except BaseException as error:
        record.update(status="failed", error=repr(error))
        raise
    finally:
        service.write_json(output / "identities.json", identities)
        service.write_json(output / "observation.json", record)
    print(json.dumps({"status": record["status"], "lane": args.lane, "scenario": args.scenario}))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
