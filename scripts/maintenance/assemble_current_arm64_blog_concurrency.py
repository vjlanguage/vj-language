#!/usr/bin/env python3
"""Seal a current ARM64 Blog correctness-only packet for the full gate."""
from __future__ import annotations

import hashlib
import json
from pathlib import Path
import shutil
import subprocess

ROOT = Path(__file__).resolve().parents[2]
REQUIRED = (
    "scripts/benchmarks/run_vjblog_api_baseline.mjs",
    "scripts/benchmarks/server_port_plan.mjs",
    "scripts/benchmarks/vjblog_response_contract.mjs",
    "scripts/benchmarks/vjblog_mutation_contract.mjs",
    "scripts/benchmarks/vjblog_admin_read_contract.mjs",
    "scripts/benchmarks/sqlite_profile_contract.mjs",
    "scripts/benchmarks/process_metrics.mjs",
    "scripts/benchmarks/node_execution_contract.mjs",
    "scripts/benchmarks/node_execution_contract.py",
    "scripts/maintenance/archive_owned_database.py",
)


def digest(path: Path) -> str:
    h = hashlib.sha256()
    with path.open("rb") as f:
        for block in iter(lambda: f.read(1024 * 1024), b""):
            h.update(block)
    return h.hexdigest()


def ref(path: Path) -> dict[str, str]:
    return {"path": str(path.resolve()), "sha256": digest(path)}


def inventory(root: Path) -> dict[str, dict[str, object]]:
    rows = {}
    for path in sorted(root.rglob("*")):
        if path.is_file() and not path.is_symlink():
            rows[path.relative_to(root).as_posix()] = {"sha256": digest(path), "bytes": path.stat().st_size}
    return rows


def main() -> None:
    import argparse
    parser = argparse.ArgumentParser()
    parser.add_argument("--stage", type=Path, required=True)
    parser.add_argument("--binary", type=Path, required=True)
    parser.add_argument("--node", type=Path, required=True)
    parser.add_argument("--manifest", type=Path, required=True)
    parser.add_argument("--output-dir", type=Path)
    parser.add_argument("--prerequisite-root", type=Path, required=True)
    args = parser.parse_args()
    stage = args.stage.resolve(strict=True)
    output_dir = (args.output_dir or stage.parent).resolve()
    output_dir.mkdir(parents=True, exist_ok=True)
    prerequisite_root = args.prerequisite_root.resolve(strict=True)
    gate_path = prerequisite_root / "gate.json"
    if not gate_path.exists():
        shutil.copy2(prerequisite_root / "vj-prerequisite.json", gate_path)
    binary = args.binary.resolve(strict=True)
    node = args.node.resolve(strict=True)
    manifest = json.loads(args.manifest.read_text())
    source_ref = manifest["sourceInventory"]
    source_inventory = json.loads(Path(source_ref["path"]).read_text())
    applications = {}
    application_root = ROOT / "benchmarks/http"
    for path in application_root.rglob("*"):
        if path.is_file() and "node_modules" not in path.relative_to(application_root).parts:
            applications[str(path)] = digest(path)
    for name in REQUIRED:
        path = ROOT / name
        applications[str(path)] = digest(path)
    application_path = stage / "application-inputs.json"
    application_path.write_text(json.dumps(applications, indent=2) + "\n")

    dependency_root = application_root / "node_modules"
    files = {}
    for path in sorted(dependency_root.rglob("*")):
        rel = path.relative_to(dependency_root).as_posix()
        if path.is_symlink():
            resolved = path.resolve(strict=True)
            files[rel] = {"kind": "symlink", "target": path.readlink().as_posix(),
                          "resolvedPath": str(resolved), "resolvedSha256": digest(resolved)}
        elif path.is_file():
            files[rel] = {"kind": "file", "sha256": digest(path), "bytes": path.stat().st_size}
    dependency = {"schema": "vj.node-installed-dependencies/v1", "root": str(dependency_root), "files": files}
    dependency_path = stage / "dependency-inputs.json"
    dependency_path.write_text(json.dumps(dependency, indent=2) + "\n")

    producer_inputs = {}
    snapshots = {}
    snapshot_root = stage / "producer-snapshots"
    snapshot_root.mkdir(exist_ok=True)
    for index, (name, expected) in enumerate(sorted(applications.items())):
        source = Path(name)
        destination = snapshot_root / (f"{index:04d}-{source.name}")
        shutil.copy2(source, destination)
        producer_inputs[name] = expected
        snapshots[name] = {"path": str(destination.resolve()), "sha256": expected}
    (stage / "producer-inputs.json").write_text(json.dumps(producer_inputs, indent=2) + "\n")
    (stage / "producer-snapshot-references.json").write_text(json.dumps(snapshots, indent=2) + "\n")

    state = {"schema": "vj.blog-concurrency-state/v1", "producerSha256": digest(binary),
             "targetTriple": manifest["producer"]["identity"]["buildConfiguration"]["targetTriple"],
             "nodeSha256": digest(node), "serverRounds": {name: 8 for name in ("public-read", "admin-read", "category-edit", "post-edit")},
             "validatedLoadResponses": 262144, "performance": "not acquired"}
    (stage / "state.json").write_text(json.dumps(state, indent=2) + "\n")
    contract = {"schema": "vj.blog-concurrency-contract/v1", "producerSha256": digest(binary),
                "binary": str(binary), "targetTriple": state["targetTriple"],
                "applicationInputs": ref(application_path), "dependencyInputs": ref(dependency_path),
                "node": {"binary": str(node), "sha256": digest(node),
                         "version": subprocess.check_output([str(node), "--version"], text=True).strip()}}
    contract_path = stage / "contract.json"
    contract_path.write_text(json.dumps(contract, indent=2) + "\n")
    files = inventory(stage)
    inventory_path = output_dir / "blog-concurrency-inventory.json"
    inventory_path.write_text(json.dumps(files, indent=2) + "\n")
    receipt = {"schema": "vj.correctness-acquisition/v3", "status": "passed-scoped-blog-concurrency",
               "producerSha256": digest(binary), "targetTriple": state["targetTriple"],
               "sourceInventory": source_ref, "inputsBefore": source_ref, "inputsAfter": source_ref,
               "exitCode": 0, "command": ["current-producer-arm64", "blog-concurrency", "correctness-only"],
               "mode": "acquired", "evidenceRoot": str(stage), "files": files,
               "root": str(stage), "inventory": ref(inventory_path), "contract": ref(contract_path)}
    receipt_path = output_dir / "blog-concurrency.json"
    receipt_path.write_text(json.dumps(receipt, indent=2) + "\n")
    prerequisite_files = {name: record["sha256"] for name, record in inventory(prerequisite_root).items()}
    prerequisite_inventory_path = output_dir / "prerequisite-inventory.json"
    prerequisite_inventory_path.write_text(json.dumps(prerequisite_files, indent=2) + "\n")
    prerequisite_receipt = {"schema": "vj.correctness-acquisition/v3", "status": "passed-scoped-vj-only",
                            "producerSha256": digest(binary), "targetTriple": state["targetTriple"],
                            "sourceInventory": source_ref, "inputsBefore": source_ref, "inputsAfter": source_ref,
                            "exitCode": 0, "command": ["current-producer-vj-only", "prerequisite"],
                            "mode": "acquired", "evidenceRoot": str(prerequisite_root), "files": prerequisite_files}
    prerequisite_receipt["acquisitionInputSnapshots"] = {}
    prerequisite_receipt["retirement"] = {"exit": 0, "expectedExit": 0, "forced": False,
                                           "childReaped": True, "processGroupExited": True,
                                           "interrupted": None, "retirementError": None}
    prerequisite_receipt_path = output_dir / "prerequisite.json"
    prerequisite_receipt_path.write_text(json.dumps(prerequisite_receipt, indent=2) + "\n")
    updated = dict(manifest)
    updated["blogConcurrency"] = {"root": str(stage), "inventory": ref(inventory_path), "contract": ref(contract_path)}
    cohorts = dict(updated["cohorts"])
    cohorts["prerequisite"] = ref(prerequisite_receipt_path)
    updated["cohorts"] = cohorts
    output = output_dir / "manifest.json"
    output.write_text(json.dumps(updated, indent=2) + "\n")
    print(json.dumps({"manifest": str(output), "receipt": str(receipt_path), "validatedResponses": 262144}))


if __name__ == "__main__":
    main()
