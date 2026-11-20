#!/usr/bin/env python3
"""Bind selected native C++ release inputs to build-owned configuration and bytes.

Build receipts describe runtime inputs, not formal release acceptance or clean
source provenance. Explicit maps never discover or reconstruct a product root.
"""
from __future__ import annotations

import argparse
import json
import subprocess
import tempfile
from typing import Literal, cast
from pathlib import Path

from cpp_release_content import SOLUTIONS, content_contract, inspect_content
from cpp_release_schema import BuildConfiguration, BuildIdentity, BuildInputEntry, BuildInputMap, BuildInputReceipt
from stage_cpp_runtime import command, digest, native_target, stage

RECEIPT = "CPP-BUILD.json"


def configuration(value: object) -> BuildConfiguration:
    if not isinstance(value, dict) or set(value) != {
        "target", "targetTriple", "optimization", "linkage", "sanitizer", "llvmAvailable",
    }:
        raise ValueError("invalid embedded build configuration")
    if not isinstance(value["targetTriple"], str) or not value["targetTriple"]:
        raise ValueError("missing target triple")
    if value["optimization"] not in ("Debug", "ReleaseFast", "ReleaseSafe", "ReleaseSmall"):
        raise ValueError("unknown optimization mode")
    if value["linkage"] not in ("static", "dynamic") or value["sanitizer"] not in ("none", "asan", "ubsan", "asan,ubsan", "tsan"):
        raise ValueError("unknown linkage or sanitizer")
    if not isinstance(value["llvmAvailable"], bool):
        raise ValueError("invalid LLVM availability")
    native_target(value["target"])
    return cast(BuildConfiguration, value)


def build_identity(value: object) -> BuildIdentity:
    if not isinstance(value, dict) or set(value) != {"schema", "executionSolution", "startupPolicy", "buildConfiguration"}:
        raise ValueError("invalid build identity object")
    if value["schema"] != "vj-build-info/v1" or value["executionSolution"] not in SOLUTIONS or value["startupPolicy"] != "component":
        raise ValueError("invalid selected build identity")
    configuration(value["buildConfiguration"])
    return cast(BuildIdentity, value)


def write_receipt(root: Path, layout: Literal["installed", "release"], expected: BuildIdentity) -> None:
    root = root.resolve(strict=True)
    build_identity(expected)
    info = build_identity(json.loads(command([str(root / "bin/vj"), "build-info"])))
    if info != expected:
        raise ValueError("actual CLI identity differs from resolved build graph")
    observed = inspect_content(root, content_contract(info["executionSolution"],
                               info["buildConfiguration"]["target"], layout))
    receipt: BuildInputReceipt = {"schema": "vj-cpp-build-input/v1", "scope": "runtime-inputs",
               "formalReleaseAccepted": False, "sourceProvenanceAccepted": False,
               "contentRoot": str(root), "sourceLayout": layout,
               "identity": info, "files": observed["files"]}
    output = root / RECEIPT
    with tempfile.NamedTemporaryFile(mode="w", dir=root, prefix=RECEIPT + ".", delete=False) as stream:
        temporary = Path(stream.name)
        stream.write(json.dumps(receipt, indent=2) + "\n")
    temporary.replace(output)
    print("C++ build input receipt: " + str(output))


def read_receipt(path: Path) -> BuildInputEntry:
    path = path.resolve(strict=True)
    value = json.loads(path.read_text())
    if not isinstance(value, dict) or value.get("schema") != "vj-cpp-build-input/v1" or value.get("scope") != "runtime-inputs" or value.get("formalReleaseAccepted") is not False or value.get("sourceProvenanceAccepted") is not False:
        raise ValueError("invalid build input receipt scope")
    root = Path(value["contentRoot"])
    if not root.is_absolute() or root.resolve(strict=True) != root or path != root / RECEIPT:
        raise ValueError("build receipt must belong to its exact canonical content root")
    info = build_identity(value["identity"])
    config = configuration(info["buildConfiguration"])
    if info.get("schema") != "vj-build-info/v1" or info.get("startupPolicy") != "component":
        raise ValueError("invalid selected build identity")
    if config["optimization"] != "ReleaseFast" or config["linkage"] != "static" or config["sanitizer"] != "none":
        raise ValueError("release inputs require ReleaseFast/static without sanitizers")
    observed = inspect_content(root, content_contract(info["executionSolution"], config["target"], value["sourceLayout"]))
    if observed["files"] != value["files"]:
        raise ValueError("build input bytes or declarations changed")
    if json.loads(command([str(root / "bin/vj"), "build-info"])) != info:
        raise ValueError("build receipt does not match actual CLI configuration")
    return {"target": config["target"], "contentRoot": str(root),
            "buildReceipt": str(path), "buildReceiptSha256": digest(path),
            "sourceLayout": value["sourceLayout"], "identity": info, "files": value["files"]}


def capture(output: Path, receipts: list[Path]) -> None:
    if output.exists() or output.is_symlink():
        raise ValueError("input map already exists")
    entries = [read_receipt(path) for path in receipts]
    if not entries or len({entry["target"] for entry in entries}) != len(entries):
        raise ValueError("empty or duplicate input targets")
    identities = {(entry["identity"]["executionSolution"], entry["identity"]["startupPolicy"]) for entry in entries}
    if len(identities) != 1:
        raise ValueError("input targets disagree on execution selection")
    with output.open("x") as stream:
        stream.write(json.dumps(BuildInputMap(schema="vj-cpp-release-input-map/v1", entries=entries), indent=2) + "\n")


def load_map(path: Path, targets: list[str]) -> list[BuildInputEntry]:
    value = json.loads(path.read_text())
    if not isinstance(value, dict) or value.get("schema") != "vj-cpp-release-input-map/v1" or not isinstance(value.get("entries"), list):
        raise ValueError("invalid selected input map")
    entries = value["entries"]
    if any(not isinstance(entry, dict) or not isinstance(entry.get("target"), str)
           or not isinstance(entry.get("buildReceipt"), str) for entry in entries):
        raise ValueError("malformed selected input entry")
    if not targets or len(targets) != len(set(targets)) or len(entries) != len(targets):
        raise ValueError("input map must match the entire requested target set")
    if {entry["target"] for entry in entries} != set(targets):
        raise ValueError("missing, extra or duplicate selected targets")
    validated: list[BuildInputEntry] = []
    for entry in entries:
        observed = read_receipt(Path(entry["buildReceipt"]))
        if observed != entry:
            raise ValueError("input map identity is stale or mismatched")
        validated.append(observed)
    if len({(e["identity"]["executionSolution"], e["identity"]["startupPolicy"]) for e in validated}) != 1:
        raise ValueError("input targets disagree on execution selection")
    return validated


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    sub = parser.add_subparsers(dest="action", required=True)
    write = sub.add_parser("write-build-receipt")
    write.add_argument("--root", type=Path, required=True)
    write.add_argument("--layout", choices=("installed", "release"), required=True)
    write.add_argument("--expected", required=True)
    create = sub.add_parser("capture")
    create.add_argument("--output", type=Path, required=True)
    create.add_argument("--receipt", type=Path, action="append", required=True)
    verify = sub.add_parser("check")
    verify.add_argument("--inputs", type=Path, required=True)
    verify.add_argument("targets", nargs="+")
    stage_parser = sub.add_parser("stage")
    stage_parser.add_argument("--inputs", type=Path, required=True)
    stage_parser.add_argument("--destination", type=Path, required=True)
    stage_parser.add_argument("--version", required=True)
    stage_parser.add_argument("targets", nargs="+")
    args = parser.parse_args()
    try:
        if args.action == "write-build-receipt":
            write_receipt(args.root, args.layout, build_identity(json.loads(args.expected)))
        elif args.action == "capture":
            capture(args.output, args.receipt)
        else:
            entries = load_map(args.inputs, args.targets)
            if args.action == "stage":
                if not args.version or any(c not in "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789.-" for c in args.version):
                    raise ValueError("unsafe release version")
                for entry in entries:
                    binary = Path(entry["contentRoot"]) / "bin/vj"
                    actual = command([str(binary), "--version"]).strip()
                    if actual != f"vjlanguage {args.version}":
                        raise ValueError(f"release version does not match {entry['target']} CLI: {actual}")
                destinations = [args.destination / f"vj-{args.version}-{entry['target']}" for entry in entries]
                if any(path.exists() or path.is_symlink() for path in destinations):
                    raise ValueError("selected stage destinations must be fresh")
                for entry, destination in zip(entries, destinations):
                    info = entry["identity"]
                    stage(Path(entry["contentRoot"]), destination, info["executionSolution"], entry["target"], entry["sourceLayout"], build_input=entry)
            print("Selected runtime inputs verified; formal release acceptance remains pending")
    except (OSError, ValueError, KeyError, TypeError, subprocess.SubprocessError) as error:
        parser.exit(1, f"Selected C++ release input rejected: {error}\n")


if __name__ == "__main__":
    main()
