#!/usr/bin/env python3
"""Retain independent host-effect failure lanes for correctness replay."""
from __future__ import annotations

import argparse
import json
from pathlib import Path

from acquire_correctness_receipt import digest, verify_receipt

LANES = ("source", "program", "aot")


def read(path: Path) -> dict:
    return json.loads(path.read_text(encoding="utf-8"))


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--modules", type=Path, required=True)
    parser.add_argument("--binary", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--tool-snapshots", type=Path)
    args = parser.parse_args()
    modules = args.modules.resolve(strict=True)
    binary = args.binary.resolve(strict=True)
    output = args.output.absolute()
    if output.exists() or output.is_symlink():
        raise ValueError("host-effect failure output already exists")
    plan = read(modules / "acquisition-plan.json")
    snapshots = read(args.tool_snapshots or modules / "tool-snapshots.json")
    if (plan.get("status") != "completed-scoped" or plan["producer"]["sha256"] != digest(binary)
            or set(plan["moduleReceipts"]) != set(LANES)):
        raise ValueError("host-effect failure modules differ from current producer")
    records, references = {}, []
    for lane in LANES:
        row = plan["moduleReceipts"][lane]
        receipt = Path(row["path"]).resolve(strict=True)
        payload = Path(row["payload"]).resolve(strict=True)
        if not receipt.is_relative_to(modules) or not payload.is_relative_to(modules):
            raise ValueError("host-effect failure module is outside its acquisition")
        if digest(receipt) != row["sha256"] or read(receipt).get("payloadRoot") != str(payload):
            raise ValueError("host-effect failure receipt differs")
        verify_receipt(receipt, binary, retained_tool_snapshots=snapshots)
        result = read(payload / "result.json")
        if not (result.get("status") == "passed" and result.get("lanes") == [lane]
                and result.get("nodeComparisons") == "not run" and set(result.get("records", {})) == {lane}):
            raise ValueError(f"host-effect failure lane did not pass: {lane}")
        records[lane] = result["records"][lane]
        references.append({"lane": lane, "receipt": str(receipt), "receiptSha256": row["sha256"],
                           "payload": str(payload)})
    output.mkdir(parents=True)
    (output / "result.json").write_text(json.dumps({"status": "passed", "nodeComparisons": "not run",
                                                     "records": records}, indent=2) + "\n")
    (output / "input-modules.json").write_text(json.dumps(references, indent=2) + "\n")
    (output / "acquisition-tool-snapshots.json").write_text(json.dumps(snapshots, indent=2) + "\n")
    print("independent host-effect failure cohort passed")


if __name__ == "__main__":
    main()
