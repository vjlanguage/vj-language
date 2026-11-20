#!/usr/bin/env python3
"""Assemble independent cleanup scenarios into a correctness cohort."""
from __future__ import annotations

import argparse
import json
from pathlib import Path
import shutil

from acquire_correctness_receipt import digest, verify_receipt

LANES = ("source", "program", "aot")
CASES = ("early-return", "normal-completion", "nested-lifo-cancellation")


def read(path: Path) -> dict:
    return json.loads(path.read_text(encoding="utf-8"))


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--modules", type=Path, required=True)
    parser.add_argument("--binary", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    modules = args.modules.resolve(strict=True)
    binary = args.binary.resolve(strict=True)
    output = args.output.absolute()
    if output.exists() or output.is_symlink():
        raise ValueError("cleanup cohort output already exists")
    plan = read(modules / "acquisition-plan.json")
    if plan.get("status") != "completed-scoped" or plan["producer"]["sha256"] != digest(binary):
        raise ValueError("cleanup modules do not match the current producer")
    if set(plan["moduleReceipts"]) != {f"{lane}-{case}" for lane in LANES for case in CASES}:
        raise ValueError("cleanup module population differs")
    output.mkdir(parents=True)
    references = []
    for lane in LANES:
        lane_dir = output / lane
        lane_dir.mkdir()
        for case in CASES:
            key = f"{lane}-{case}"
            row = plan["moduleReceipts"][key]
            receipt = Path(row["path"]).resolve(strict=True)
            payload = Path(row["payload"]).resolve(strict=True)
            if not receipt.is_relative_to(modules) or not payload.is_relative_to(modules):
                raise ValueError(f"cleanup module is outside its acquisition: {key}")
            if digest(receipt) != row["sha256"] or read(receipt).get("payloadRoot") != str(payload):
                raise ValueError(f"cleanup receipt differs: {key}")
            verify_receipt(receipt, binary)
            acceptance = read(payload / "acceptance.json")
            result = read(payload / lane / "result.json")
            if not (acceptance.get("status") == "passed-vj-only-cleanup-module"
                    and acceptance.get("lanes") == 1 and result.get("status") == "passed-scoped"
                    and result.get("lane") == lane and result.get("scenarios") == [case]
                    and result.get("ownedFileRemoved") is True and result.get("cleanupBegin") is True
                    and result.get("cleanupComplete") is True):
                raise ValueError(f"cleanup module did not pass: {key}")
            shutil.copytree(payload / lane, lane_dir / case)
            verify_receipt(receipt, binary)
            references.append({"moduleId": key, "receipt": str(receipt), "sha256": row["sha256"]})
        summary = {"status": "passed-scoped", "ownedFileRemoved": True, "cleanupBegin": True,
                   "cleanupComplete": True, "scenarios": list(CASES)}
        (lane_dir / "result.json").write_text(json.dumps(summary, indent=2) + "\n")
    (output / "acceptance.json").write_text(json.dumps({"status": "passed-vj-only", "lanes": 3,
                                                        "nodeComparisons": "not run"}, indent=2) + "\n")
    (output / "input-modules.json").write_text(json.dumps(references, indent=2) + "\n")
    print("independent cleanup cohort passed")


if __name__ == "__main__":
    main()
