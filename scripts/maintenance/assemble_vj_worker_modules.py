#!/usr/bin/env python3
"""Assemble independently acquired VJ worker cases into one correctness cohort."""
from __future__ import annotations

import argparse
import hashlib
import json
from pathlib import Path
import shutil
import sys

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "scripts/checks/product"))
from check_vj_complete_correctness_gate import check_worker

LANES = ("source", "program", "aot")
CASES = ("missing", "once", "idempotent", "loop", "sqlFailure", "nativeCancel")


def digest(path: Path) -> str:
    value = hashlib.sha256()
    with path.open("rb") as stream:
        for block in iter(lambda: stream.read(1024 * 1024), b""):
            value.update(block)
    return value.hexdigest()


def read(path: Path) -> dict:
    return json.loads(path.read_text(encoding="utf-8"))


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--modules", required=True, type=Path)
    parser.add_argument("--binary", required=True, type=Path)
    parser.add_argument("--output", required=True, type=Path)
    args = parser.parse_args()
    modules = args.modules.resolve(strict=True)
    binary = args.binary.resolve(strict=True)
    output = args.output.absolute()
    if output.exists() or output.is_symlink():
        raise ValueError("worker cohort output already exists")
    plan = read(modules / "acquisition-plan.json")
    if plan.get("status") != "completed-scoped" or plan["producer"]["sha256"] != digest(binary):
        raise ValueError("worker modules do not match the current producer")
    manifest = read(modules / "evidence-manifest.json")
    authenticated = {}
    for row in manifest:
        path = Path(row["path"]).resolve(strict=True)
        if not path.is_relative_to(modules) or digest(path) != row["sha256"] or path in authenticated:
            raise ValueError("worker evidence manifest differs")
        authenticated[path] = row["sha256"]

    def verified(path: Path) -> Path:
        path = path.resolve(strict=True)
        if path not in authenticated:
            raise ValueError("worker input is absent from the evidence manifest")
        return path

    output.mkdir(parents=True)
    references, lanes = [], {}
    for lane in LANES:
        destination = output / lane / "vj"
        destination.mkdir(parents=True)
        records = {}
        for case in CASES:
            module = modules / lane / case
            owner_path = verified(module / "acquisition-plan.json")
            owner = read(owner_path)
            acceptance_path = verified(module / "evidence/acceptance.json")
            acceptance = read(acceptance_path)
            raw_path = verified(module / "evidence" / lane / "vj/validated-cases.json")
            raw = read(raw_path)
            if not (owner.get("status") == "passed-scoped" and owner.get("exitCode") == 0
                    and owner.get("producer", {}).get("sha256") == plan["producer"]["sha256"]
                    and acceptance.get("status") == "passed-vj-only-worker-module"
                    and acceptance.get("inputStability") == "verified"
                    and acceptance.get("validatedCases") == 1 and set(raw) == {case}
                    and raw[case].get("validated") is True
                    and digest(verified(module / "seed.db")) == plan["seedSha256"]):
                raise ValueError(f"worker module did not pass: {lane}/{case}")
            source = module / "evidence" / lane / "vj"
            for suffix in ("before.json", "after.json"):
                path = verified(source / (case + "-" + suffix))
                shutil.copyfile(path, destination / path.name)
            source_process = source / case
            for path in source_process.rglob("*"):
                if path.is_file():
                    verified(path)
            shutil.copytree(source_process, destination / case)
            records[case] = raw[case]
            references.append({"moduleId": f"{lane}-{case}", "plan": str(owner_path),
                               "planSha256": digest(owner_path),
                               "acceptance": str(acceptance_path), "acceptanceSha256": digest(acceptance_path),
                               "case": str(raw_path), "caseSha256": digest(raw_path)})
        (destination / "validated-cases.json").write_text(json.dumps(records, indent=2) + "\n")
        lanes[lane] = {"validatedCases": len(records), "nodeComparisons": "not run"}
    acceptance = {"status": "passed-vj-only-worker-equivalence", "scope": "VJ-only",
                  "validatedCases": len(references), "inputStability": "verified",
                  "lanes": lanes, "nodeComparisons": "not run", "performance": "unknown"}
    (output / "acceptance.json").write_text(json.dumps(acceptance, indent=2) + "\n")
    (output / "input-modules.json").write_text(json.dumps(references, indent=2) + "\n")

    class Payload:
        def read(self, name: str) -> dict:
            return read(output / name)

    class Evidence:
        def cohort(self, name: str) -> Payload:
            if name != "worker":
                raise ValueError("unexpected cohort")
            return Payload()

    if check_worker(Evidence()) != {"lanes": sorted(LANES), "cases": len(LANES) * len(CASES)}:
        raise ValueError("worker correctness contract differs")
    print("independent worker cohort passed")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
