"""Replay an acquisition-owned prerequisite without repeating semantic checks."""
from __future__ import annotations

import hashlib
import os
from pathlib import Path
import sys

from correctness_evidence import decode, digest, is_acquisition_tool, require
from check_vj_service_correctness import program_inputs

ROOT = Path(__file__).resolve().parents[3]
CREATOR = ROOT / "scripts/checks/product/create_prerequisite_lease.py"


def option(command: list[str], name: str) -> str:
    locations = [index for index, value in enumerate(command) if value == name]
    require(len(locations) == 1 and locations[0] + 1 < len(command), "lease command option differs")
    return command[locations[0] + 1]


def verify(receipt_path: Path, binary: Path, gate: Path, *, snapshots: dict | None = None) -> dict:
    """Verify the real creator process, pinned bytes and all tracked input trees."""
    sys.path.insert(0, str(ROOT / "scripts/maintenance"))
    from acquire_correctness_receipt import verify_receipt
    receipt_path, binary, gate = (path.resolve(strict=True) for path in (receipt_path, binary, gate))
    verify_receipt(receipt_path, binary, retained_tool_snapshots=snapshots)
    receipt = decode(receipt_path.read_bytes())
    payload = Path(receipt["payloadRoot"])
    command = decode((receipt_path.parent / "process/command.json").read_bytes())["command"]
    require((ROOT / command[1]).resolve() == CREATOR and
            Path(option(command, "--binary")).resolve() == binary and
            Path(option(command, "--gate")).resolve() == gate and
            Path(option(command, "--evidence")).resolve() == payload,
            "prerequisite lease creator differs")
    lease = decode((payload / "lease.json").read_bytes())
    gate_bytes = gate.read_bytes()
    require(lease.get("schema") == "vj.prerequisite-lease/v1" and
            lease.get("gate") == str(gate) and lease.get("gateSha256") == hashlib.sha256(gate_bytes).hexdigest() and
            lease.get("producerSha256") == digest(binary), "prerequisite lease identity differs")
    from check_vj_service_correctness import is_module_scoped_input, product_source_inventory
    source_root = None
    gate_record = decode(gate_bytes)
    if "evidenceManifest" in gate_record:
        manifest = Path(gate_record["evidenceManifest"])
        contents = manifest.read_bytes()
        require(hashlib.sha256(contents).hexdigest() == gate_record["evidenceManifestSha256"],
                "prerequisite evidence manifest changed")
        binding = decode(contents)
        if "sourceRoot" in binding:
            source_root = Path(binding["sourceRoot"])
            require(source_root.is_absolute() and source_root.resolve(strict=True) == source_root
                    and source_root.is_dir(), "prerequisite frozen source root differs")
    recorded_sources = lease["sources"]
    current_sources = (program_inputs(binary) if source_root is None
                       else program_inputs(binary, source_root=source_root))
    if product_source_inventory(recorded_sources, source_root=source_root) != recorded_sources:
        ref = (snapshots or {}).get('__test_sources__', {})
        path = Path(ref.get('path', '/missing'))
        require(path.is_file() and not path.is_symlink() and digest(path) == ref.get('sha256'),
                'historical test source inventory missing')
        from ga_scoped_source_inventory import verify as verify_scoped_sources
        verify_scoped_sources(recorded_sources, current_sources, decode(path.read_bytes()), source_root or ROOT,
                              scoped=lambda p: is_module_scoped_input(p, source_root=source_root))
    else:
        require(current_sources == recorded_sources, "prerequisite source inventory changed")
    for name, expected in lease["dependencies"].items():
        path = Path(name)
        if lease["sources"].get(name) != expected:
            tool = is_acquisition_tool(path) or (
                source_root is not None and is_acquisition_tool(path, source_root=source_root))
            if tool and (not path.is_file() or digest(path) != expected):
                snapshot = (snapshots or {}).get(expected, {})
                require(snapshot.get("sha256") == expected, "historical prerequisite tool is missing")
                path = Path(snapshot["path"])
                require(path.is_absolute() and not path.is_symlink() and path.resolve(strict=True) == path,
                        "historical prerequisite tool path differs")
            require(path.is_file() and digest(path) == expected, "prerequisite input changed: " + name)
    for item in lease["payloads"]:
        root = Path(item["root"])
        paths = list(root.rglob("*"))
        require(root.is_dir() and not any(path.is_symlink() for path in paths) and
                {path.relative_to(root).as_posix() for path in paths if path.is_file()} == set(item["files"]),
                "prerequisite payload population changed")
    for name, target in lease["links"].items():
        path = Path(name)
        require((os.readlink(path) if path.is_symlink() else None) == target,
                "prerequisite link changed")
    for name, endpoint in lease["resolvedLinks"].items():
        require(Path(name).resolve(strict=True) == Path(endpoint), "prerequisite link target changed")
    for item in lease["inputTrees"]:
        root = Path(item["root"])
        paths = list(root.rglob("*"))
        require(root.is_dir() and not root.is_symlink() and
                all(path.is_dir() or path.is_file() or path.is_symlink() for path in paths) and
                {path.relative_to(root).as_posix() for path in paths if path.is_file() or path.is_symlink()} ==
                set(item["files"]), "prerequisite input tree changed")
    return lease
