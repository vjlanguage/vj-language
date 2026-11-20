#!/usr/bin/env python3
"""Retain independent provider invalidation lanes for correctness replay."""
from __future__ import annotations

import argparse
import json
from pathlib import Path
import shutil

from acquire_correctness_receipt import digest, verify_receipt

LANES = ("source", "program", "aot")
LABELS = {
    "source": {"provider-program", "provider-interface", "source-before",
               "source-after-provider-mutation", "source-after-restore"},
    "program": {"app-program", "program-after-provider-mutation"},
    "aot": {"app-aot", "aot-after-provider-mutation"},
}


def read(path: Path):
    return json.loads(path.read_text(encoding="utf-8"))


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--modules", required=True, type=Path)
    parser.add_argument("--binary", required=True, type=Path)
    parser.add_argument("--output", required=True, type=Path)
    parser.add_argument("--snapshots", type=Path)
    args = parser.parse_args()
    modules = args.modules.resolve(strict=True)
    binary = args.binary.resolve(strict=True)
    output = args.output.absolute()
    if output.exists() or output.is_symlink():
        raise ValueError("provider cohort output already exists")
    plan = read(modules / "acquisition-plan.json")
    snapshots = read(args.snapshots or modules / "tool-snapshots.json")
    if (plan.get("status") != "completed-scoped" or plan["producer"]["sha256"] != digest(binary)
            or set(plan["moduleReceipts"]) != set(LANES)):
        raise ValueError("provider modules differ from current producer")
    results, commands, references = {}, [], []
    output.mkdir(parents=True)
    for lane in LANES:
        row = plan["moduleReceipts"][lane]
        receipt, payload = Path(row["path"]).resolve(strict=True), Path(row["payload"]).resolve(strict=True)
        if (not receipt.is_relative_to(modules) or not payload.is_relative_to(modules)
                or digest(receipt) != row["sha256"] or read(receipt).get("payloadRoot") != str(payload)):
            raise ValueError("provider module ownership differs")
        verify_receipt(receipt, binary, retained_tool_snapshots=snapshots)
        result, original_commands = read(payload / "result.json"), read(payload / "commands.json")
        if (result.get("status") != "passed-scoped" or result.get("lane") != lane
                or result.get("nodeComparisons") != "not run" or not result.get("steps")
                or not all(value is True for value in result["steps"].values())):
            raise ValueError(f"provider module did not pass: {lane}")
        for name, value in result["steps"].items():
            if name in results and results[name] != value:
                raise ValueError("provider module steps conflict")
            results[name] = value
        selected = [command for command in original_commands if command["label"] in LABELS[lane]]
        if {command["label"] for command in selected} != LABELS[lane]:
            raise ValueError(f"provider command population differs: {lane}")
        commands.extend(selected)
        for label in LABELS[lane]:
            for suffix in (".trace.jsonl", ".cost.json"):
                source = payload / (label + suffix)
                if source.exists():
                    shutil.copyfile(source, output / source.name)
        references.append({"lane": lane, "receipt": str(receipt), "receiptSha256": row["sha256"],
                           "payload": str(payload)})
    (output / "result.json").write_text(json.dumps({"status": "passed-scoped", "steps": results,
                                                     "nodeComparisons": "not run"}, indent=2) + "\n")
    (output / "commands.json").write_text(json.dumps(commands, indent=2) + "\n")
    (output / "input-modules.json").write_text(json.dumps(references, indent=2) + "\n")
    (output / "acquisition-tool-snapshots.json").write_text(json.dumps(snapshots, indent=2) + "\n")
    print("independent provider cohort passed")


if __name__ == "__main__":
    main()
