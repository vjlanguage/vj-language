#!/usr/bin/env python3
"""Assemble separately acquired HTTP drain scenarios into a correctness cohort."""
from __future__ import annotations

import argparse
import json
from pathlib import Path
import shutil

from acquire_correctness_receipt import digest, verify_receipt

LANES = ("source", "program", "aot")
CASES = ("drainComplete", "clientCancel", "drainCancel")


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
        raise ValueError("drain cohort output already exists")
    plan = read(modules / "acquisition-plan.json")
    if plan.get("status") != "completed-scoped" or plan["producer"]["sha256"] != digest(binary):
        raise ValueError("drain modules do not match the current producer")
    expected = {f"{lane}-{case}" for lane in LANES for case in CASES}
    if set(plan["moduleReceipts"]) != expected:
        raise ValueError("drain module population differs")
    output.mkdir(parents=True)
    pairs, references = {}, []
    for lane in LANES:
        for case in CASES:
            key = f"{lane}-{case}"
            row = plan["moduleReceipts"][key]
            receipt = Path(row["path"]).resolve(strict=True)
            payload = Path(row["payload"]).resolve(strict=True)
            if not receipt.is_relative_to(modules) or not payload.is_relative_to(modules):
                raise ValueError(f"drain module is outside its acquisition: {key}")
            if digest(receipt) != row["sha256"] or read(receipt).get("payloadRoot") != str(payload):
                raise ValueError(f"drain receipt differs: {key}")
            verify_receipt(receipt, binary)
            acceptance = read(payload / "acceptance.json")
            observation = read(payload / lane / case / "vj/observation.json")
            name = f"{lane}/{case}"
            if not (acceptance.get("status") == "passed-vj-only-http-drain-module"
                    and acceptance.get("scope") == {"lanes": [lane], "cases": [case]}
                    and acceptance.get("selectedScenarios") == 1
                    and acceptance.get("inputStability") == "verified"
                    and set(acceptance.get("pairs", {})) == {name}
                    and observation.get("status") == "passed-scoped"
                    and observation.get("lane") == lane and observation.get("case") == case):
                raise ValueError(f"drain module did not pass: {name}")
            destination = output / lane / case
            destination.parent.mkdir(parents=True, exist_ok=True)
            shutil.copytree(payload / lane / case, destination)
            verify_receipt(receipt, binary)
            pairs[name] = acceptance["pairs"][name]
            references.append({"moduleId": key, "receipt": str(receipt), "sha256": row["sha256"]})
    result = {"status": "passed-vj-only-http-drain", "cases": len(pairs),
              "nodeComparisons": "not run", "inputStability": "verified", "pairs": pairs}
    (output / "acceptance.json").write_text(json.dumps(result, indent=2) + "\n")
    (output / "input-modules.json").write_text(json.dumps(references, indent=2) + "\n")
    print("independent HTTP drain cohort passed")


if __name__ == "__main__":
    main()
