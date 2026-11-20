#!/usr/bin/env python3
"""Retain current isolated GA boundary passes without executing the runtime."""
from __future__ import annotations

import argparse
import json
from pathlib import Path
import shutil
import subprocess
import sys
from typing import Any

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT))
sys.path.insert(0, str(ROOT / "scripts/checks/product"))
import scripts.checks.product.vjblog.run_ga_module as ga
from check_vj_service_correctness import digest, require, strict_json, write_json

LANES = ("source", "program", "aot")
DOMAINS = {
    "host-effects": tuple(f"host-effects-{lane}" for lane in LANES),
    "package": ("checked-package-invalidation",),
    "cycle": ("package-cycle-rejection",),
}
PACKAGE_OUTPUTS = {
    "lockfile-decoy-source": "ONE", "first": "ONE", "adjacent": "ONE", "aot-first": "ONE",
    "lockfile-decoy-artifact": "ONE", "second": "TWO", "artifact-v2": "TWO",
    "artifact-aot-v2": "TWO", "aot-v1-again": "ONE", "third": "THREE",
    "artifact-v2-again": "TWO", "artifact-aot-v2-again": "TWO",
}


def read_json(path: Path) -> Any:
    return strict_json(path.read_bytes())


def refresh_ga_inputs() -> None:
    for value in vars(ga).values():
        clear = getattr(value, "cache_clear", None)
        if clear is not None:
            clear()


def inventory(root: Path) -> dict[str, str]:
    require(root.is_dir() and not root.is_symlink(), f"module payload is missing: {root}")
    files = {}
    for path in sorted(root.rglob("*")):
        require(not path.is_symlink(), f"module payload contains a symbolic link: {path}")
        if path.is_file():
            files[path.relative_to(root).as_posix()] = digest(path)
    require(bool(files), f"module payload is empty: {root}")
    return files


def declared_files(payload: Path, acceptance: dict[str, Any]) -> None:
    files = acceptance.get("files")
    require(isinstance(files, dict) and bool(files), "module acceptance has no file identities")
    for name, sha256 in files.items():
        path = payload / name
        require(path.is_relative_to(payload) and ".." not in Path(name).parts and
                path.is_file() and not path.is_symlink() and digest(path) == sha256,
                f"module acceptance file differs: {name}")


def load_module(binary: Path, module_id: str) -> dict[str, Any]:
    identity, producer = ga.module_identity(module_id, binary.parent.parent)
    require(producer == digest(binary), f"GA module producer differs: {module_id}")
    fingerprint = ga.module_fingerprint(module_id)
    receipt_path = ga.receipt_path(module_id, identity, producer, fingerprint).resolve(strict=True)
    require(ga.receipt_is_current(module_id, identity, producer), f"GA module is not current: {module_id}")
    receipt = read_json(receipt_path)
    require(receipt.get("schema") == "vjblog-ga-module-result/v1" and
            receipt.get("runnerContractVersion") == ga.RUNNER_CONTRACT_VERSION and
            receipt.get("module") == module_id and receipt.get("status") == "passed" and
            type(receipt.get("exitCode")) is int and receipt["exitCode"] == 0 and
            receipt.get("scratchCleanup") == "complete" and
            receipt.get("targetIdentity") == identity and receipt.get("producerSha256") == producer and
            receipt.get("moduleSourceFingerprint") == fingerprint,
            f"GA module identity or acceptance differs: {module_id}")
    evidence = Path(receipt["evidence"]).resolve(strict=True)
    payload = evidence / "acceptance"
    return {"module": module_id, "targetIdentity": identity, "producerSha256": producer,
            "moduleSourceFingerprint": fingerprint,
            "receipt": {"path": str(receipt_path), "sha256": digest(receipt_path)},
            "evidence": str(evidence), "payloadRoot": str(payload), "files": inventory(payload)}


def validate_host(payload: Path, binary: Path, lane: str) -> None:
    result = read_json(payload / "result.json")
    require(result.get("schema") == "vjblog-host-effects/v2" and result.get("status") == "passed" and
            result.get("lanes") == [lane] and result.get("cleanupVerified") is True and
            result.get("nodeComparisons") == "not run", f"host-effects lane is incomplete: {lane}")
    require((payload / (lane + ".log")).read_bytes().strip() == b"VJBLOG_HOST_EFFECTS_PASS",
            f"host-effects raw success marker differs: {lane}")
    fixture = ga.ROOT / "vjblog/tests/integration/hostEffectsProductContract.vj"
    require((payload / fixture.name).read_bytes() == fixture.read_bytes(),
            f"host-effects fixture differs: {lane}")
    identities = {}
    for line in (payload / "identities.sha256").read_text().splitlines():
        sha256, path = line.split("  ", 1)
        require(path not in identities, f"host-effects identity is duplicated: {lane}")
        identities[path] = sha256
    require(identities == {str(binary): digest(binary), str(fixture): digest(fixture)},
            f"host-effects input identities differ: {lane}")


def validate_package(payload: Path, binary: Path) -> None:
    acceptance = read_json(payload / "acceptance.json")
    require(acceptance.get("schema") == "checked-package-invalidation/v1" and
            acceptance.get("status") == "passed-vj-only" and acceptance.get("nodeComparisons") == "not run" and
            acceptance.get("mutations") == 2 and acceptance.get("runtimeBinary") == str(binary),
            "package invalidation acceptance is incomplete")
    declared_files(payload, acceptance)
    for name, expected in PACKAGE_OUTPUTS.items():
        require((payload / (name + ".log")).read_bytes().strip() == expected.encode(),
                f"raw package mutation output differs: {name}")
        events = [strict_json(line) for line in (payload / (name + ".trace")).read_bytes().splitlines()
                  if line.strip()]
        phases = {event.get("phase") for event in events}
        if name in {"lockfile-decoy-source", "second", "third"}:
            require({"source.parse", "cpp.checked-program-lowering"} <= phases,
                    f"mutated package source skipped rechecking: {name}")
        else:
            require(not {"source.parse", "cpp.checked-program-lowering"} & phases and
                    "artifact.file-read.digest" in phases, f"package artifact admission differs: {name}")


def validate_cycle(payload: Path, binary: Path) -> None:
    acceptance = read_json(payload / "acceptance.json")
    require(acceptance.get("schema") == "package-cycle-rejection/v1" and
            acceptance.get("status") == "passed-vj-only" and
            acceptance.get("admission") == {"cycleRejected": True, "beforeUserEffects": True, "exitCode": 0} and
            acceptance.get("binary") == {"path": str(binary), "sha256": digest(binary)},
            "package cycle acceptance is incomplete")
    declared_files(payload, acceptance)
    stdout = (payload / "stdout.log").read_bytes()
    stderr = (payload / "stderr.log").read_bytes()
    require(b"UNEXPECTED_USER_EFFECT" not in stdout + stderr and
            any(marker in stderr for marker in (b"Circular dependency",
                b"Package namespace owner admission failed", b"Package admission encountered an import cycle")),
            "raw cycle diagnostic or effect boundary differs")


def clone(source: Path, destination: Path) -> None:
    destination.parent.mkdir(parents=True, exist_ok=True)
    if sys.platform == "darwin":
        subprocess.run(["cp", "-cR", str(source), str(destination)], check=True)
    elif source.is_dir():
        shutil.copytree(source, destination)
    else:
        shutil.copy2(source, destination)


def retain(binary: Path, domain: str, output: Path) -> dict[str, Any]:
    binary = binary.resolve(strict=True)
    require(binary.name == "vj" and binary.parent.name == "bin", "binary is not a GA artifact producer")
    output = output.absolute()
    require(not output.exists() and not output.is_symlink(), "retained payload must have a fresh output root")
    refresh_ga_inputs()
    modules = [load_module(binary, module_id) for module_id in DOMAINS[domain]]
    for row in modules:
        payload = Path(row["payloadRoot"])
        require(not output.is_relative_to(payload) and not payload.is_relative_to(output),
                "retention output overlaps an input payload")
        if domain == "host-effects":
            validate_host(payload, binary, row["module"].removeprefix("host-effects-"))
        elif domain == "package":
            validate_package(payload, binary)
        else:
            validate_cycle(payload, binary)
    if domain == "host-effects":
        output.mkdir(parents=True)
        for row, lane in zip(modules, LANES):
            source = Path(row["payloadRoot"])
            retained = output / "input-modules" / row["module"]
            clone(source, retained)
            require(inventory(retained) == row["files"], f"retained module bytes differ: {row['module']}")
            clone(source / (lane + ".log"), output / (lane + ".log"))
            require(digest(output / (lane + ".log")) == row["files"][lane + ".log"],
                    f"retained host-effects log differs: {lane}")
            row["retainedPayload"] = retained.relative_to(output).as_posix()
        result = {"schema": "vjblog-host-effects/v2", "status": "passed", "lanes": list(LANES),
                  "cleanupVerified": True, "nodeComparisons": "not run", "performance": "unknown"}
    else:
        clone(Path(modules[0]["payloadRoot"]), output)
        require(inventory(output) == modules[0]["files"], "retained domain bytes differ")
        modules[0]["retainedPayload"] = "."
        result = None
    refresh_ga_inputs()
    for row in modules:
        current = load_module(binary, row["module"])
        require(current == {key: value for key, value in row.items() if key != "retainedPayload"},
                f"GA module input changed during retention: {row['module']}")
    manifest = {"schema": "vj.ga.retained-domain/v1", "domain": domain, "status": "passed",
                "acquisitionMode": "retained-module-evidence", "runtimeExecuted": False,
                "producerSha256": digest(binary), "targetIdentity": modules[0]["targetIdentity"],
                "modules": modules}
    write_json(output / "retained-modules.json", manifest)
    if result is not None:
        write_json(output / "result.json", result)
    return manifest


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--binary", type=Path, required=True)
    parser.add_argument("--domain", choices=tuple(DOMAINS), required=True)
    parser.add_argument("--evidence", type=Path, required=True)
    args = parser.parse_args()
    try:
        result = retain(args.binary, args.domain, args.evidence)
    except (OSError, ValueError, RuntimeError, subprocess.CalledProcessError) as error:
        print(str(error), file=sys.stderr)
        return 1
    print(json.dumps({"domain": result["domain"], "status": result["status"],
                      "runtimeExecuted": False, "evidence": str(args.evidence.absolute())}))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
