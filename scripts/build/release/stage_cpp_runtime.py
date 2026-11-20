#!/usr/bin/env python3
"""Stage or verify a selected C++ runtime for a native release target.

A runtime stage is not an accepted formal release. Public tooling and product
surface acceptance remain separate gates. Sources and existing stages are never
rewritten. Failed new stages are retained.
"""

from __future__ import annotations

import argparse
from dataclasses import asdict, dataclass
import hashlib
import json
import os
from pathlib import Path
import platform
import re
import shutil
import subprocess

from cpp_release_content import SOLUTIONS, content_contract, inspect_content
from cpp_release_schema import BuildInputEntry, Identity


ENVIRONMENT = {"PATH": "/usr/bin:/bin:/usr/sbin:/sbin", "LANG": "C", "LC_ALL": "C"}
RECEIPT = "CPP-RUNTIME.json"


@dataclass(frozen=True)
class Image:
    loads: tuple[str, ...]
    rpaths: tuple[str, ...]
    identifier: str | None


@dataclass(frozen=True)
class StagedFile:
    source: str
    path: str
    sourceSha256: str
    sha256: str
    bytes: int


def digest(path: Path) -> str:
    result = hashlib.sha256()
    with path.open("rb") as stream:
        for chunk in iter(lambda: stream.read(1024 * 1024), b""):
            result.update(chunk)
    return result.hexdigest()


def command(arguments: list[str]) -> str:
    return subprocess.run(arguments, env=ENVIRONMENT, capture_output=True,
                          text=True, check=True, timeout=30).stdout


def native_target(target: str) -> None:
    architecture = {"arm64": "aarch64", "aarch64": "aarch64", "x86_64": "x86_64"}.get(platform.machine())
    system = platform.system()
    expected = f"macos-{architecture}" if system == "Darwin" else f"linux-{architecture}"
    if architecture is None or system not in {"Darwin", "Linux"} or target != expected:
        raise ValueError("native macOS or Linux target required; other target staging is not qualified")


def identity(binary: Path, solution: str, startup: str) -> Identity:
    value = json.loads(command([str(binary), "build-info"]))
    expected: Identity = {"schema": "vj-build-info/v1", "executionSolution": solution,
                "startupPolicy": startup}
    if not isinstance(value, dict) or any(value.get(key) != item for key, item in expected.items()):
        raise ValueError("selected CLI strategy/startup identity mismatch")
    if "buildConfiguration" in value:
        if not isinstance(value["buildConfiguration"], dict):
            raise ValueError("malformed CLI build configuration")
        expected["buildConfiguration"] = value["buildConfiguration"]
    return expected


def parse_image(text: str) -> Image:
    loads: list[str] = []
    rpaths: list[str] = []
    identifier = None
    active = ""
    for line in text.splitlines():
        match = re.fullmatch(r"\s*cmd (LC_[A-Z0-9_]+)\s*", line)
        if match:
            active = match[1]
        match = re.fullmatch(r"\s*(?:name|path) (.+) \(offset \d+\)\s*", line)
        if not match:
            continue
        value = match[1]
        if active == "LC_RPATH":
            rpaths.append(value)
        elif active == "LC_ID_DYLIB":
            if identifier is not None:
                raise ValueError("multiple dylib identities")
            identifier = value
        elif active in ("LC_LOAD_DYLIB", "LC_LOAD_WEAK_DYLIB", "LC_REEXPORT_DYLIB", "LC_LOAD_UPWARD_DYLIB"):
            loads.append(value)
        elif active == "LC_LAZY_LOAD_DYLIB":
            raise ValueError("unsupported lazy dylib load")
    return Image(tuple(loads), tuple(rpaths), identifier)


def image(path: Path) -> Image:
    architectures = command(["/usr/bin/lipo", "-archs", str(path)]).strip().split()
    if architectures != [platform.machine()]:
        raise ValueError(f"image architecture mismatch: {path}")
    return parse_image(command(["/usr/bin/otool", "-l", str(path)]))


def system_load(name: str) -> bool:
    return name.startswith("/usr/lib/") or name.startswith("/System/Library/")


def expand_loader(name: str, source: Path) -> Path:
    if name.startswith("@loader_path/"):
        return source.parent / name.removeprefix("@loader_path/")
    if name.startswith("/"):
        return Path(name)
    raise ValueError(f"unsupported source load path: {name}")


def resolve_load(name: str, source: Path, metadata: Image) -> Path:
    if name.startswith("@rpath/"):
        suffix = name.removeprefix("@rpath/")
        matches = {candidate.resolve() for root in metadata.rpaths
                   if (candidate := expand_loader(root, source) / suffix).is_file()}
        if len(matches) != 1:
            raise ValueError(f"unresolved or ambiguous source rpath load: {name}")
        return matches.pop()
    return expand_loader(name, source).resolve(strict=True)


def stage_macos_linker(source: Path, destination: Path) -> None:
    """Resolve LLD's Mach-O loads against the original toolchain installation."""
    executable = Path("bin/ld64.lld")
    sources = {executable: source.resolve(strict=True)}
    images: dict[Path, Image] = {}
    dependencies: dict[Path, dict[str, Path]] = {}
    pending = [executable]
    while pending:
        path = pending.pop()
        if path in images:
            continue
        current = sources[path]
        metadata = image(current)
        images[path] = metadata
        dependencies[path] = {}
        for load in metadata.loads:
            if system_load(load):
                continue
            dependency = resolve_load(load, current, metadata)
            staged = Path("lib") / Path(load).name
            if sources.setdefault(staged, dependency) != dependency:
                raise ValueError(f"conflicting linker dependency basename: {staged.name}")
            dependencies[path][load] = staged
            pending.append(staged)
    for path, current in sources.items():
        output = destination / path
        output.parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(current, output)
        metadata = images[path]
        edits = ["/usr/bin/install_name_tool"]
        for load, staged in dependencies[path].items():
            relative = os.path.relpath(destination / staged, output.parent)
            edits.extend(["-change", load, "@loader_path/" + relative])
        if metadata.identifier:
            edits.extend(["-id", "@rpath/" + output.name])
        for rpath in dict.fromkeys(metadata.rpaths):
            edits.extend(["-delete_rpath", rpath])
        if path != executable:
            edits.extend(["-add_rpath", "@loader_path/../../../lib"])
        if len(edits) > 1:
            command([*edits, str(output)])
        command(["/usr/bin/codesign", "--force", "--sign", "-", str(output)])
        command(["/usr/bin/codesign", "--verify", "--strict", str(output)])
    command([str(destination / executable), "--version"])


def stage(root: Path, destination: Path, solution: str,
          target: str, layout: str, build_input: BuildInputEntry | None = None) -> None:
    native_target(target)
    root = root.resolve(strict=True)
    destination = destination.absolute()
    if destination.exists() or destination.is_symlink():
        raise ValueError("stage destination already exists; provide a fresh directory")
    if destination.resolve().is_relative_to(root):
        raise ValueError("stage destination must be outside the artifact root")
    contract = content_contract(solution, target, layout)
    observed = inspect_content(root, contract)
    selected_identity = identity(root / "bin/vj", solution, "component")
    if build_input is not None:
        if build_input.get("identity") != selected_identity or build_input.get("contentRoot") != str(root) or build_input.get("target") != target or build_input.get("sourceLayout") != layout or build_input.get("files") != observed["files"]:
            raise ValueError("verified build input differs from stage source")
    # Explicit declaration owns roots; dependency traversal cannot discover an
    # alternative product. All source metadata is read before creating a stage.
    sources = {record["destination"]: (root / record["source"]).resolve(strict=True)
               for record in observed["files"]}
    metadata: dict[str, Image] = {}
    dependencies: dict[str, dict[str, str]] = {}
    pending = [record["destination"] for record in observed["files"] if record["role"] != "stdlib"]
    while pending:
        path = pending.pop()
        if path in metadata:
            continue
        if len(metadata) >= 256:
            raise ValueError("runtime dependency image bound exceeded")
        source = sources[path]
        details = image(source)
        metadata[path] = details
        dependencies[path] = {}
        for load in details.loads:
            if system_load(load):
                continue
            dependency = resolve_load(load, source, details)
            dependency_path = "lib/" + dependency.name
            if dependency_path in sources and sources[dependency_path] != dependency:
                raise ValueError("conflicting dependency basename: " + dependency.name)
            sources[dependency_path] = dependency
            dependencies[path][load] = dependency_path
            pending.append(dependency_path)
    source_hashes = {path: digest(source) for path, source in sources.items()}
    for record in observed["files"]:
        if source_hashes[record["destination"]] != record["sha256"]:
            raise ValueError("declared source changed during dependency inspection")
    destination.mkdir(parents=True, exist_ok=False)
    try:
        for path, source in sources.items():
            output = destination / path
            output.parent.mkdir(parents=True, exist_ok=True)
            shutil.copy2(source, output)
            if digest(output) != source_hashes[path]:
                raise ValueError("source/copy identity changed: " + path)
        for path, details in metadata.items():
            output = destination / path
            edits = ["/usr/bin/install_name_tool"]
            for load, dependency_path in dependencies[path].items():
                relative = os.path.relpath(destination / dependency_path, output.parent)
                edits.extend(["-change", load, "@loader_path/" + relative])
            if details.identifier:
                edits.extend(["-id", "@rpath/" + output.name])
            for rpath in dict.fromkeys(details.rpaths):
                edits.extend(["-delete_rpath", rpath])
            if len(edits) > 1:
                command([*edits, str(output)])
            signing_identity = "org.vj.cpp.compiler" if path in ("bin/vj", "bin/vj-compiler") else "org.vj.cpp." + output.name
            command(["/usr/bin/codesign", "--force", "--sign", "-",
                     "--identifier", signing_identity, str(output)])
            command(["/usr/bin/codesign", "--verify", "--strict", str(output)])
        # Both commands install one CLI image. Independent signing can produce
        # different signature bytes, so publish the finalized compiler image
        # under both command names, just as the build owner does.
        shutil.copy2(destination / "bin/vj-compiler", destination / "bin/vj")
        for path, source in sources.items():
            if digest(source) != source_hashes[path]:
                raise ValueError("source changed during stage creation: " + path)
        files = [asdict(StagedFile(str(source), path, source_hashes[path],
                                  digest(destination / path), (destination / path).stat().st_size))
                 for path, source in sorted(sources.items())]
        receipt = {"schema": "vj-cpp-runtime-stage/v1", "scope": "selected-runtime-relocation",
                   "formalReleaseAccepted": False, "target": target, "identity": selected_identity,
                   "artifactRoot": str(root), "sourceLayout": layout, "files": files}
        if build_input is not None:
            receipt["buildInput"] = build_input
        (destination / RECEIPT).write_text(json.dumps(receipt, indent=2) + "\n")
        check(destination)
    except Exception as error:
        (destination / "STAGING-FAILURE.txt").write_text(str(error) + "\n")
        raise


def check(root: Path) -> None:
    root = root.resolve(strict=True)
    receipt = json.loads((root / RECEIPT).read_text())
    if not isinstance(receipt, dict) or receipt.get("schema") != "vj-cpp-runtime-stage/v1" or receipt.get("scope") != "selected-runtime-relocation" or receipt.get("formalReleaseAccepted") is not False:
        raise ValueError("invalid runtime-stage scope")
    native_target(receipt["target"])
    selected = receipt["identity"]
    if not isinstance(selected, dict) or not isinstance(selected.get("executionSolution"), str) or selected.get("startupPolicy") != "component":
        raise ValueError("invalid staged identity")
    contract = content_contract(selected["executionSolution"], receipt["target"], "installed")
    inspect_content(root, contract)
    expected_paths = {record["source"] for record in contract["files"]}
    records = receipt["files"]
    if not isinstance(records, list) or any(
        not isinstance(record, dict) or not isinstance(record.get("path"), str)
        or not isinstance(record.get("source"), str)
        or not isinstance(record.get("bytes"), int) or isinstance(record.get("bytes"), bool)
        or record["bytes"] < 0
        or not isinstance(record.get("sha256"), str)
        or not re.fullmatch(r"[0-9a-f]{64}", record["sha256"])
        or not isinstance(record.get("sourceSha256"), str)
        or not re.fullmatch(r"[0-9a-f]{64}", record["sourceSha256"])
        for record in records
    ):
        raise ValueError("malformed staged file identity")
    paths = [record["path"] for record in records]
    if len(paths) != len(set(paths)) or not expected_paths.issubset(paths):
        raise ValueError("incomplete or duplicated staged content")
    actual_paths = set()
    for path in root.rglob("*"):
        if path.is_symlink():
            raise ValueError("stage contains a symbolic link")
        if path.is_file():
            actual_paths.add(path.relative_to(root).as_posix())
        elif not path.is_dir():
            raise ValueError("stage contains an unsupported filesystem entry")
    if actual_paths != set(paths) | {RECEIPT}:
        raise ValueError("undeclared staged content")
    for record in records:
        relative = Path(record["path"])
        if relative.is_absolute() or ".." in relative.parts:
            raise ValueError("unsafe staged content path")
        if record["path"] not in expected_paths and (relative.parent != Path("lib") or relative.suffix != ".dylib"):
            raise ValueError("undeclared runtime dependency placement")
        path = root / relative
        if digest(path) != record["sha256"] or path.stat().st_size != record["bytes"]:
            raise ValueError("staged content identity mismatch")
        if relative.parts[0] == "lib" or relative.parts[0] == "bin":
            details = image(path)
            if details.rpaths:
                raise ValueError("runtime stage retains loader search paths")
            for load in details.loads:
                if system_load(load):
                    continue
                if not load.startswith("@loader_path/"):
                    raise ValueError("runtime dependency is not loader-relative")
                dependency = expand_loader(load, path).resolve(strict=True)
                if not dependency.is_relative_to(root) or dependency.relative_to(root).as_posix() not in paths:
                    raise ValueError("runtime dependency escapes declared stage")
            command(["/usr/bin/codesign", "--verify", "--strict", str(path)])
    if identity(root / "bin/vj", selected["executionSolution"], selected["startupPolicy"]) != selected:
        raise ValueError("staged build configuration differs from declared identity")
    if "buildInput" in receipt:
        build_input = receipt["buildInput"]
        if not isinstance(build_input, dict) or build_input.get("identity") != selected or build_input.get("target") != receipt["target"] or build_input.get("contentRoot") != receipt["artifactRoot"] or build_input.get("sourceLayout") != receipt["sourceLayout"]:
            raise ValueError("invalid staged build input binding")
        bound_files = build_input["files"]
        if not isinstance(bound_files, list) or any(not isinstance(record, dict)
            or not isinstance(record.get("destination"), str) or not isinstance(record.get("sha256"), str)
            or not re.fullmatch(r"[0-9a-f]{64}", record["sha256"]) for record in bound_files):
            raise ValueError("malformed staged build input files")
        source_hashes = {record["destination"]: record["sha256"] for record in bound_files}
        if len(source_hashes) != len(bound_files) or set(source_hashes) != expected_paths:
            raise ValueError("incomplete staged build input binding")
        for record in records:
            if record["path"] in source_hashes and record["sourceSha256"] != source_hashes[record["path"]]:
                raise ValueError("staged source differs from build input hash")


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    subparsers = parser.add_subparsers(dest="action", required=True)
    create = subparsers.add_parser("stage")
    create.add_argument("--root", type=Path, required=True)
    create.add_argument("--destination", type=Path, required=True)
    create.add_argument("--solution", choices=SOLUTIONS, required=True)
    create.add_argument("--target", required=True)
    create.add_argument("--layout", choices=("installed", "release"), required=True)
    verify = subparsers.add_parser("check")
    verify.add_argument("--root", type=Path, required=True)
    linker = subparsers.add_parser("stage-macos-linker")
    linker.add_argument("--source", type=Path, required=True)
    linker.add_argument("--destination", type=Path, required=True)
    args = parser.parse_args()
    try:
        if args.action == "stage":
            stage(args.root, args.destination, args.solution, args.target, args.layout)
        elif args.action == "stage-macos-linker":
            stage_macos_linker(args.source, args.destination)
            return
        else:
            check(args.root)
    except (OSError, ValueError, KeyError, TypeError, subprocess.SubprocessError) as error:
        parser.exit(1, f"C++ runtime stage rejected: {error}\n")
    print("C++ runtime stage verified; formal release acceptance remains pending")


if __name__ == "__main__":
    main()
