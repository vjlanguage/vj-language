#!/usr/bin/env python3
"""Declare and inspect the selected C++ product's runtime content.

This contract does not qualify public tooling, dependency relocation, release
signatures, or performance. It never discovers an artifact root or copies files.
"""

import argparse
import hashlib
import json
import os
from pathlib import Path
from typing import Literal, TypedDict, Union


class FileDeclaration(TypedDict):
    source: str
    destination: str
    role: Literal["executable", "stdlib", "compiler-provider"]


class ObservedFile(FileDeclaration):
    bytes: int
    sha256: str


class ContentMetadata(TypedDict):
    schema: str
    executionSolution: str
    target: str
    sourceLayout: str


class ContentContract(ContentMetadata):
    files: list[FileDeclaration]


class ContentInspection(ContentMetadata):
    files: list[ObservedFile]
    artifactRoot: str
    status: Literal["required-content-present"]
    qualification: str


# The release contract has one maintained product owner. Historical C++
# strategy names are focused-test evidence, not selectable production runtimes.
SOLUTIONS = ("component-runtime",)
TARGETS = ("linux-x86_64", "linux-aarch64", "macos-x86_64", "macos-aarch64")
STDLIB_FILES = (
    "bytes.vj", "clock.vj", "crypto.vj", "cryptoTypes.vj", "datetime.vj",
    "db.vj", "dbTypes.vj", "env.vj", "fs.vj", "fsTypes.vj", "http.vj",
    "httpRouter.vj", "httpRouterTypes.vj", "httpTypes.vj", "io.vj",
    "gc.vj", "json.vj", "jsonValue.vj", "markdown.vj", "result.vj", "string.vj", "task.vj", "url.vj",
)

def content_contract(solution: str, target: str, layout: str) -> ContentContract:
    if solution not in SOLUTIONS or target not in TARGETS:
        raise ValueError("unsupported C++ solution or release target")
    if layout not in ("installed", "release"):
        raise ValueError("layout must be installed or release")
    files: list[FileDeclaration] = [{"source": f"bin/{name}", "destination": f"bin/{name}",
              "role": "executable"} for name in ("vj", "vj-compiler")]
    files.extend({"source": f"cpp-runtime/stdlib/std/{name}",
                  "destination": f"cpp-runtime/stdlib/std/{name}", "role": "stdlib"}
                 for name in STDLIB_FILES)
    return {"schema": "vj-cpp-release-content/v1", "executionSolution": solution,
            "target": target, "sourceLayout": layout, "files": files}


def inspect_content(root: Union[str, Path], contract: ContentContract) -> ContentInspection:
    root = Path(root).resolve(strict=True)
    if not root.is_dir():
        raise ValueError("artifact root is not a directory")
    observed: list[ObservedFile] = []
    for record in contract["files"]:
        source = root / record["source"]
        resolved = source.resolve(strict=True)
        if not resolved.is_relative_to(root) or not source.is_file():
            raise ValueError(f"content escapes artifact root or is not a file: {record['source']}")
        if record["role"] == "executable" and not os.access(source, os.X_OK):
            raise ValueError(f"content is not executable: {record['source']}")
        digest = hashlib.sha256()
        with source.open("rb") as stream:
            for block in iter(lambda: stream.read(1024 * 1024), b""):
                digest.update(block)
        observed.append({**record, "bytes": source.stat().st_size,
                         "sha256": digest.hexdigest()})
    executables = {record["source"]: record["sha256"] for record in observed
                   if record["role"] == "executable"}
    if executables["bin/vj"] != executables["bin/vj-compiler"]:
        raise ValueError("vj and vj-compiler must install the same selected CLI image")
    stdlib = root / "cpp-runtime/stdlib"
    actual = set()
    for path in stdlib.rglob("*"):
        if path.is_symlink() or not path.resolve().is_relative_to(root):
            raise ValueError("stdlib contains a symbolic link or escaped path")
        if path.is_file():
            actual.add(path.relative_to(stdlib).as_posix())
        elif not path.is_dir():
            raise ValueError("stdlib contains an unsupported filesystem entry")
    expected = {f"std/{name}" for name in STDLIB_FILES}
    if actual != expected:
        raise ValueError(f"stdlib content differs: missing={sorted(expected-actual)}, extra={sorted(actual-expected)}")
    return {**contract, "artifactRoot": str(root), "files": observed,
            "status": "required-content-present",
            "qualification": "runtime-content inventory only; build identity and release acceptance unproven"}


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--solution", required=True, choices=SOLUTIONS)
    parser.add_argument("--target", required=True, choices=TARGETS)
    parser.add_argument("--layout", required=True, choices=("installed", "release"))
    parser.add_argument("--root", type=Path)
    args = parser.parse_args()
    contract = content_contract(args.solution, args.target, args.layout)
    try:
        result = inspect_content(args.root, contract) if args.root else contract
    except (OSError, ValueError) as error:
        parser.exit(1, f"C++ release content rejected: {error}\n")
    print(json.dumps(result, indent=2))


if __name__ == "__main__":
    main()
