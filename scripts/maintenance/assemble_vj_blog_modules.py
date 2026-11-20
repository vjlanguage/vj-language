#!/usr/bin/env python3
"""Assemble independently acquired Blog workflows for one execution lane."""
from __future__ import annotations

import argparse
import json
from pathlib import Path
import sys

from acquire_correctness_receipt import digest, verify_receipt

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/checks/product"))
from vjblog_route_catalog import routes


def read(path: Path):
    return json.loads(path.read_text(encoding="utf-8"))


def write(path: Path, value) -> None:
    path.write_text(json.dumps(value, indent=2) + "\n", encoding="utf-8")


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--binary", required=True, type=Path)
    parser.add_argument("--lane", required=True, choices=("source", "program", "aot"))
    parser.add_argument("--modules", required=True, type=Path, action="append")
    parser.add_argument("--snapshots", required=True, type=Path)
    parser.add_argument("--catalog", required=True, type=Path)
    parser.add_argument("--output", required=True, type=Path)
    args = parser.parse_args()
    binary, output = args.binary.resolve(strict=True), args.output.absolute()
    if output.exists() or output.is_symlink():
        raise ValueError("Blog cohort output already exists")
    snapshots = read(args.snapshots)
    catalog = []
    for path in sorted(args.catalog.resolve(strict=True).glob("case-*.json")):
        label = read(path)["label"]
        catalog.append({"path": str(path), "sha256": digest(path), "label": label})
    expected = {row["label"] for row in catalog}
    if len(catalog) != 75 or len(expected) != 75:
        raise ValueError("Blog case catalog differs")
    references, selected, covered = [], {}, set()
    for directory in args.modules:
        directory = directory.resolve(strict=True)
        plan = read(directory / "acquisition-plan.json")
        if plan.get("status") != "completed-scoped" or plan["producer"]["sha256"] != digest(binary):
            raise ValueError("Blog modules differ from current producer")
        for module_id, row in sorted(plan["moduleReceipts"].items()):
            if not module_id.startswith(args.lane + "-"):
                continue
            receipt = Path(row["path"]).resolve(strict=True)
            origin = Path(row["payload"]).resolve(strict=True)
            if (not receipt.is_relative_to(directory) or not origin.is_relative_to(directory)
                    or digest(receipt) != row["sha256"] or read(receipt).get("payloadRoot") != str(origin)):
                raise ValueError("Blog module ownership differs")
            verify_receipt(receipt, binary, retained_tool_snapshots=snapshots)
            result, state = read(origin / "result.json"), read(origin / "state.json")
            if not (result.get("scope") == "VJ-only" and result.get("lane") == args.lane
                    and result.get("moduleCase") == module_id.removeprefix(args.lane + "-")
                    and result.get("nodeComparisons") == "not run"
                    and state.get("state") == "complete-vj-only-module" and state.get("mismatches") == 0):
                raise ValueError("Blog module result differs: " + module_id)
            coverage = read(origin / "vj/coverage.json")
            if coverage.get("registered") != routes():
                raise ValueError("Blog registered route inventory differs")
            covered.update(tuple(row) for row in coverage["covered"])
            paths = sorted((origin / "vj").glob("case-*.json"))
            if len(paths) != result.get("casesPerRuntime") or not paths:
                raise ValueError("Blog module case population differs")
            for path in paths:
                case = read(path)
                label = case.get("label")
                if case.get("valid") is not True or label not in expected:
                    raise ValueError("Blog module case failed or is outside the catalog")
                selected.setdefault(label, {"path": str(path), "sha256": digest(path), "moduleId": module_id})
            references.append({"moduleId": module_id, "receipt": str(receipt),
                               "receiptSha256": row["sha256"], "payload": str(origin)})
    expected_routes = {(row["method"], row["path"]) for row in routes()}
    if set(selected) != expected or covered != expected_routes:
        raise ValueError("Blog cases or routes are incomplete")
    output.mkdir(parents=True)
    write(output / "input-modules.json", references)
    write(output / "acquisition-tool-snapshots.json", snapshots)
    write(output / "case-catalog.json", catalog)
    write(output / "case-origins.json", selected)
    write(output / "coverage.json", {"registered": routes(), "covered": sorted(covered), "uncovered": []})
    write(output / "result.json", {"scope": "VJ-only", "lane": args.lane, "casesPerRuntime": len(selected),
                                   "nodeComparisons": "not run", "mode": "independent-modules"})
    print("independent Blog cohort passed", args.lane, len(references), len(selected))


if __name__ == "__main__":
    main()
