#!/usr/bin/env python3
"""Verify one independently acquired VJ and Node computation pair."""
from __future__ import annotations

import argparse
import json
from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/checks/product"))
from acquire_correctness_receipt import verify_receipt
from assemble_vj_computation_modules import module_input, option_value
from check_vj_http_computation_cancellation import MODULES
from check_vj_node_computation_cancellation import NODE_PROGRAM, observe
from check_vj_service_correctness import digest, json_equal, require, strict_json, write_json
from correctness_evidence import verify_producer_target

COLLECTOR = ROOT / "scripts/checks/product/acquire_node_computation_module.py"


class Payload:
    def __init__(self, process: Path, record: dict):
        self.process, self.record = process, record

    def bytes(self, name: str) -> bytes:
        return (self.process / name).read_bytes()

    def read(self, name: str):
        return self.record if name == "observation.json" else strict_json(self.bytes(name))


def verify(binary: Path, module: str, vj_receipt: Path, node_receipt: Path,
           snapshots: Path, target: str, *, evidence=None) -> dict:
    binary = binary.resolve(strict=True)
    require(module in MODULES and target.startswith("aarch64-macos."), "unsupported module or target")
    verify_producer_target(binary, target, evidence)
    lane, scenario = MODULES[module]
    retained = strict_json(snapshots.read_bytes())
    vj = module_input(binary, module, vj_receipt, retained_tool_snapshots=retained)
    verify_receipt(node_receipt, binary, retained_tool_snapshots=retained)
    node_receipt = node_receipt.resolve(strict=True)
    binding = strict_json(node_receipt.read_bytes())
    node_root = Path(binding["payloadRoot"])
    command = strict_json((node_receipt.parent / "process/command.json").read_bytes())["command"]
    require(len(command) >= 2 and (ROOT / command[1]).resolve() == COLLECTOR.resolve() and
            option_value(command, "--lane") == lane and option_value(command, "--scenario") == scenario and
            Path(option_value(command, "--evidence")).resolve() == node_root,
            "Node acquisition command does not own this module")
    node = Path(option_value(command, "--node")).resolve(strict=True)
    identities = strict_json((node_root / "identities.json").read_bytes())
    require(identities == {str(node): digest(node), str(NODE_PROGRAM.resolve()): digest(NODE_PROGRAM)},
            "Node runtime or fixture differs")
    for executable in (binary, node):
        with executable.open("rb") as stream:
            header = stream.read(8)
        require(header[:4] == b"\xcf\xfa\xed\xfe" and
                int.from_bytes(header[4:8], "little") == 0x0100000c,
                "runtime is not native ARM64 Mach-O")
    record = strict_json((node_root / "observation.json").read_bytes())
    require(record.get("status") == "passed-isolated-node-module" and
            record.get("lane") == lane and record.get("scenario") == scenario,
            "Node module result differs")
    vp = Path(vj["payload"]) / lane / scenario / "process"
    np = node_root / "process"
    vc = strict_json((vp / "command.json").read_bytes())["command"]
    left = observe(Payload(vp, vj["observation"]), "", lane, scenario, "vj", vc, isolated_work=True)
    right = observe(Payload(np, record), "", lane, scenario, "node",
                    [str(node), str(NODE_PROGRAM.resolve())], isolated_work=True)
    require(left["events"] == right["events"] and json_equal(left["responses"], right["responses"]),
            "paired lifecycle or response differs")
    return {"status": "passed-isolated-pair", "module": module, "target": target,
            "producerSha256": digest(binary), "vjReceipt": {"path": str(vj_receipt.resolve()),
            "sha256": digest(vj_receipt)}, "nodeReceipt": {"path": str(node_receipt),
            "sha256": digest(node_receipt)}, "events": left["events"], "responses": left["responses"],
            "performance": "not measured", "scoreIncrement": 0}


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("binary", "vj-receipt", "node-receipt", "snapshots", "output"):
        parser.add_argument("--" + name, type=Path, required=True)
    parser.add_argument("--module", choices=tuple(MODULES), required=True)
    parser.add_argument("--target", required=True)
    args = parser.parse_args()
    result = verify(args.binary, args.module, args.vj_receipt, args.node_receipt, args.snapshots, args.target)
    require(not args.output.exists(), "pair result already exists")
    write_json(args.output, result)
    print(json.dumps({"status": result["status"], "module": result["module"]}))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
