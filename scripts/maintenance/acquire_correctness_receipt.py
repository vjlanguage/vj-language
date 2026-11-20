#!/usr/bin/env python3
"""Run a correctness acquisition and retain its actual input and exit records.

Arguments must be public: the child command is retained as evidence. Environment
values are not copied into this receipt; Process applies the normal redaction.
"""
from __future__ import annotations

import argparse
import json
from pathlib import Path
import shutil
import sys

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT))
sys.path.insert(0, str(ROOT / "scripts/checks/product"))
from check_vj_service_correctness import Process, digest, program_inputs, write_json
from correctness_evidence import EvidenceSet, is_acquisition_tool, verifier_input_paths


def reference(path: Path) -> dict[str, str]:
    return {"path": str(path.resolve()), "sha256": digest(path)}


def observed_inputs(binary: Path, command: list[str], *,
                    source_overrides: dict[Path, Path] | None = None,
                    source_inventory: dict[str, str] | None = None,
                    tool_closures: dict | None = None,
                    pinned_inputs: dict[Path, str] | None = None,
                    source_root: Path | None = None) -> tuple[dict[str, str], dict[str, str]]:
    root = source_root or ROOT
    sources = source_inventory
    if sources is None:
        sources = program_inputs(binary) if source_root is None else program_inputs(binary, source_root=source_root)
    inputs = dict(sources)
    owners = {root / "scripts/maintenance/acquire_correctness_receipt.py",
              root / "scripts/lib/maintenance/with_vj_build_lock.py"}
    executable = shutil.which(command[0])
    if executable is None:
        raise ValueError("acquisition command executable is missing")
    owners.add(Path(executable).resolve(strict=True))
    for argument in command:
        path = Path(argument)
        path = path if path.is_absolute() else root / path
        if path.is_file() and path.suffix in {".vj", ".vjp", ".vjsi", ".json", ".cpp", ".hpp", ".h"}:
            from check_vj_service_correctness import is_module_scoped_input
            if is_module_scoped_input(path.resolve(), source_root=source_root):
                owners.add(path.resolve())
        if path.is_file() and path.suffix in {".py", ".sh"}:
            owners.add(path.resolve())
            if path.suffix == ".py":
                key = (path.resolve(), tuple(sorted((source_overrides or {}).items())))
                if tool_closures is not None and key in tool_closures:
                    closure = tool_closures[key]
                else:
                    closure = verifier_input_paths(path, repository_root=root, source_overrides=source_overrides)
                    if tool_closures is not None:
                        tool_closures[key] = closure
                owners.update(closure)
    inputs.update({str(path): pinned_inputs[path] if pinned_inputs is not None and path in pinned_inputs
                   else digest(path) for path in owners})
    return sources, inputs


def payload_inventory(root: Path) -> dict[str, str]:
    if root.is_symlink() or not root.is_dir() or root.resolve(strict=True) != root:
        raise ValueError("payload root is missing or noncanonical")
    files = {}
    for path in root.rglob("*"):
        if path.is_symlink():
            raise ValueError("payload contains a symbolic link")
        if path.is_file():
            files[path.relative_to(root).as_posix()] = digest(path)
    if not files:
        raise ValueError("payload is empty")
    return files


def verify_receipt(path: Path, binary: Path, *, allow_nonzero: bool = False,
                   retained_tool_snapshots: dict[str, dict[str, str]] | None = None,
                   evidence: EvidenceSet | None = None, source_root: Path | None = None,
                   source_inventory: dict[str, str] | None = None) -> None:
    """Recheck all acquisition-owned references and current input bytes."""
    path = path.absolute()
    if path.is_symlink() or path.resolve(strict=True) != path or path.name != "receipt.json":
        raise ValueError("receipt path is noncanonical")
    receipt = json.loads(path.read_text())
    binary = binary.resolve(strict=True)
    if evidence is not None and (not isinstance(evidence, EvidenceSet) or evidence.binary != binary):
        raise ValueError("receipt source owner differs")
    if evidence is not None:
        source_root = getattr(evidence, "source_root", None)
        source_inventory = evidence.sources
    root = source_root or ROOT
    status = receipt.get("status")
    if receipt.get("schema") != "vj.acquisition-owner-receipt/v1" or status not in (
            {"passed", "completed-expected-nonzero"} if allow_nonzero else {"passed"}):
        raise ValueError("acquisition receipt did not pass")
    producer_sha = (evidence.dependencies[binary] if evidence is not None and binary in evidence.dependencies
                    else digest(binary))
    if receipt.get("producerSha256") != producer_sha:
        raise ValueError("producer identity changed")

    expected_paths = {"inputsBefore": "inputs-before.json", "inputsAfter": "inputs-after.json",
                      "sourceBefore": "source-before.json", "sourceAfter": "source-after.json",
                      "command": "process/command.json", "retirement": "process/exit.json",
                      "payloadInventory": "payload-inventory.json"}

    def read_ref(name: str):
        ref = receipt[name]
        target = Path(ref["path"])
        if not target.is_absolute() or target.is_symlink() or target.resolve(strict=True) != target:
            raise ValueError("receipt reference is noncanonical")
        if target != path.parent / expected_paths[name]:
            raise ValueError("receipt reference belongs to another acquisition")
        if digest(target) != ref["sha256"]:
            raise ValueError("receipt reference changed")
        return json.loads(target.read_text())

    before, after = read_ref("inputsBefore"), read_ref("inputsAfter")
    source_before, source_after = read_ref("sourceBefore"), read_ref("sourceAfter")
    command = read_ref("command")["command"]
    retirement = read_ref("retirement")
    expected_exit = 0 if status == "passed" else 1
    if not (type(retirement.get("exit")) is int and type(retirement.get("expectedExit")) is int and
            retirement.get("exit") == expected_exit and retirement.get("expectedExit") == expected_exit and
            retirement.get("forced") is False and retirement.get("childReaped") is True and
            retirement.get("processGroupExited") is True and retirement.get("interrupted") is None and
            retirement.get("retirementError") is None):
        raise ValueError("acquisition process retirement failed")
    overrides = {}
    for name, expected in before.items():
        if name in source_before:
            continue
        source = Path(name)
        if not is_acquisition_tool(source, source_root=root) or not source.is_file() or digest(source) == expected:
            continue
        snapshot = (retained_tool_snapshots or {}).get(expected, {})
        retained = Path(snapshot.get("path", "/missing"))
        if (snapshot.get("sha256") == expected and retained.is_absolute() and
                not retained.is_symlink() and retained.is_file() and
                retained.resolve(strict=True) == retained and digest(retained) == expected):
            overrides[source.resolve()] = retained
    options = {"source_overrides": overrides}
    if source_root is not None:
        options["source_root"] = source_root
    if source_inventory is not None:
        options["source_inventory"] = source_inventory
    if evidence is not None:
        if not hasattr(evidence, "acquisition_tool_closures"):
            evidence.acquisition_tool_closures = {}
        options["tool_closures"] = evidence.acquisition_tool_closures
        options["pinned_inputs"] = evidence.dependencies
    current_sources, current_inputs = observed_inputs(binary, command, **options)
    # The collector identifies how the acquisition was recorded. Workload
    # replay binds the actual command and its helpers across collector updates.
    current_inputs.pop(str(root / "scripts/maintenance/acquire_correctness_receipt.py"), None)
    from check_vj_service_correctness import product_source_inventory
    if (before != after or source_before != source_after or
            (source_before != current_sources and
             product_source_inventory(source_before, source_root=source_root) != current_sources)):
        raise ValueError("acquisition inputs changed")
    for name, expected in current_inputs.items():
        if before.get(name) == expected:
            continue
        acquired = before.get(name)
        snapshot = (retained_tool_snapshots or {}).get(acquired, {})
        retained = Path(snapshot.get("path", "/missing"))
        if (not is_acquisition_tool(Path(name), source_root=root) or snapshot.get("sha256") != acquired or
                not retained.is_absolute() or retained.is_symlink() or not retained.is_file() or
                retained.resolve(strict=True) != retained or digest(retained) != acquired):
            raise ValueError("acquisition inputs changed")
    if any(before.get(name) != sha for name, sha in source_before.items()):
        raise ValueError("source inventory differs from acquisition inputs")
    payload = Path(receipt["payloadRoot"])
    if payload_inventory(payload) != read_ref("payloadInventory"):
        raise ValueError("acquisition payload changed")


def acquire(binary: Path, directory: Path, payload: Path, command: list[str], timeout: float,
            expected_exit: int = 0) -> int:
    binary = binary.resolve(strict=True)
    directory = directory.resolve()
    payload = payload.absolute()
    if not command or timeout <= 0 or expected_exit not in (0, 1):
        raise ValueError("a public command and positive timeout are required")
    if payload.exists() or payload.is_symlink():
        raise ValueError("payload must not exist before acquisition")
    if payload == directory or payload.is_relative_to(directory) or directory.is_relative_to(payload):
        raise ValueError("payload and receipt must be separate")
    directory.mkdir(parents=True, exist_ok=False)
    before = directory / "inputs-before.json"
    after = directory / "inputs-after.json"
    source_before = directory / "source-before.json"
    source_after = directory / "source-after.json"
    receipt = directory / "receipt.json"
    initial_sources, initial = observed_inputs(binary, command)
    write_json(before, initial)
    write_json(source_before, initial_sources)
    result = {"schema": "vj.acquisition-owner-receipt/v1", "status": "running",
              "producerSha256": digest(binary), "inputsBefore": reference(before),
              "sourceBefore": reference(source_before)}
    write_json(receipt, result)
    failure = None
    try:
        child = Process(directory / "process", command, {"VJ_ARTIFACT_ROOT": str(binary.parent.parent)})
        child.finish(timeout, expected_exit=expected_exit)
    except Exception as error:
        failure = f"{type(error).__name__}: {error}"
    final_sources, final = observed_inputs(binary, command)
    write_json(after, final)
    write_json(source_after, final_sources)
    result["inputsAfter"] = reference(after)
    result["sourceAfter"] = reference(source_after)
    command_file = directory / "process/command.json"
    exit_file = directory / "process/exit.json"
    if command_file.is_file():
        result["command"] = reference(command_file)
    if exit_file.is_file():
        result["retirement"] = reference(exit_file)
    if failure is None and (initial != final or initial_sources != final_sources):
        failure = "acquisition inputs changed"
    if failure is None:
        try:
            inventory = payload_inventory(payload)
            inventory_path = directory / "payload-inventory.json"
            write_json(inventory_path, inventory)
            result["payloadRoot"] = str(payload)
            result["payloadInventory"] = reference(inventory_path)
        except (OSError, ValueError) as error:
            failure = f"{type(error).__name__}: {error}"
    result["status"] = "failed" if failure else ("passed" if expected_exit == 0 else "completed-expected-nonzero")
    if failure:
        result["error"] = failure
    write_json(receipt, result)
    return 1 if failure else 0


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--binary", required=True, type=Path)
    parser.add_argument("--receipt-dir", required=True, type=Path)
    parser.add_argument("--payload", required=True, type=Path)
    parser.add_argument("--timeout", type=float, default=600)
    parser.add_argument("--expected-exit", type=int, choices=[0, 1], default=0)
    parser.add_argument("command", nargs=argparse.REMAINDER)
    args = parser.parse_args()
    command = args.command[1:] if args.command[:1] == ["--"] else args.command
    return acquire(args.binary, args.receipt_dir, args.payload, command, args.timeout, args.expected_exit)


if __name__ == "__main__":
    raise SystemExit(main())
