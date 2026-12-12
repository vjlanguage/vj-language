#!/usr/bin/env python3
"""Bind CMake object files to the project inputs listed in their depfiles."""
from __future__ import annotations

import argparse
import hashlib
import os
from pathlib import Path
import shlex
import tempfile


SOURCE_EXTENSIONS = {".c", ".cc", ".cpp", ".cxx"}
TRACKED_ROOTS = ("include", "src", "engine/cpp", "third_party/vendor")


def parse_depfile(path: Path) -> tuple[str, list[Path]] | None:
    """Return the CMake object target and prerequisites from a Make depfile."""
    contents = path.read_text(encoding="utf-8").replace("\\\r\n", " ").replace("\\\n", " ")
    tokens = shlex.split(contents, comments=False, posix=True)
    if not tokens:
        return None
    target = tokens[0].removesuffix(":")
    dependencies = [Path(token) for token in tokens[1:]]
    return target, dependencies


def absolute_dependency(path: Path, depfile: Path, repository: Path) -> Path:
    if path.is_absolute():
        return path
    repository_path = repository / path
    return repository_path if repository_path.exists() else depfile.parent / path


def is_tracked(path: Path, repository: Path) -> bool:
    try:
        relative = path.relative_to(repository)
    except ValueError:
        return False
    return any(relative == Path(root) or Path(root) in relative.parents for root in TRACKED_ROOTS)


def source_from_depfile(target: str, dependencies: list[Path], depfile: Path, repository: Path) -> Path | None:
    marker = ".dir/"
    marker_index = target.find(marker)
    object_source = target[marker_index + len(marker) :] if marker_index >= 0 else ""
    if object_source.endswith(".o"):
        object_source = object_source[:-2]

    candidates = [
        absolute_dependency(item, depfile, repository)
        for item in dependencies
        if item.suffix.lower() in SOURCE_EXTENSIONS
    ]
    exact = [item for item in candidates if item.as_posix().endswith("/" + object_source) or item.as_posix() == object_source]
    if len(exact) == 1:
        return exact[0]
    if len(exact) > 1:
        raise ValueError(f"ambiguous source mapping for {depfile}: {exact}")
    if len(candidates) == 1:
        return candidates[0]
    if not candidates:
        return None
    raise ValueError(f"cannot map object target to one source in {depfile}: {candidates}")


def source_directory_from_target(target: str, repository: Path) -> Path | None:
    marker = "CMakeFiles/"
    marker_index = target.find(marker)
    if marker_index < 0:
        return None
    subdirectory = target[:marker_index].rstrip("/")
    if subdirectory == "asmjit":
        return repository / "third_party/vendor/asmjit"
    source_directory = repository / "engine/cpp/direct-code"
    if subdirectory:
        source_directory /= subdirectory
    return source_directory


def cmake_literal(value: str) -> str:
    level = 0
    while f"]{'=' * level}]" in value:
        level += 1
    equals = "=" * level
    return f"[{equals}[{value}]{equals}]"


def input_fingerprint(paths: set[Path], repository: Path, file_hashes: dict[Path, bytes]) -> str:
    digest = hashlib.sha256(b"vj.cmake-object-inputs/v1\0")
    for path in sorted(paths, key=lambda item: os.fsencode(item.as_posix())):
        relative = os.fsencode(path.relative_to(repository).as_posix())
        input_identity = hashlib.sha256()
        try:
            if path.is_symlink():
                link = os.fsencode(os.readlink(path))
                input_identity.update(b"symlink\0")
                input_identity.update(len(link).to_bytes(8, "big"))
                input_identity.update(link)
            if path not in file_hashes:
                file_digest = hashlib.sha256()
                with path.open("rb") as source:
                    for chunk in iter(lambda: source.read(1024 * 1024), b""):
                        file_digest.update(chunk)
                file_hashes[path] = file_digest.digest()
        except FileNotFoundError:
            continue
        digest.update(len(relative).to_bytes(8, "big"))
        digest.update(relative)
        digest.update(input_identity.digest())
        digest.update(file_hashes[path])
    return digest.hexdigest()


def write_if_changed(path: Path, contents: bytes) -> bool:
    if path.exists() and path.read_bytes() == contents:
        return False
    path.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.NamedTemporaryFile(dir=path.parent, delete=False) as temporary:
        temporary.write(contents)
        temporary_path = Path(temporary.name)
    os.replace(temporary_path, path)
    return True


def update_dependencies(repository: Path, build_directory: Path) -> tuple[int, int]:
    repository = Path(os.path.abspath(repository))
    build_directory = Path(os.path.abspath(build_directory))
    inputs_by_source: dict[tuple[Path, Path], set[Path]] = {}

    for depfile in sorted(build_directory.rglob("*.o.d")):
        parsed = parse_depfile(depfile)
        if parsed is None:
            continue
        target, dependencies = parsed
        source = source_from_depfile(target, dependencies, depfile, repository)
        source_directory = source_directory_from_target(target, repository)
        if source is None or source_directory is None:
            continue
        tracked = {
            absolute_dependency(item, depfile, repository)
            for item in dependencies
            if is_tracked(absolute_dependency(item, depfile, repository), repository)
        }
        if tracked:
            inputs_by_source.setdefault((source, source_directory), set()).update(tracked)

    file_hashes: dict[Path, bytes] = {}
    stamp_directory = build_directory / ".vj-direct-inputs"
    cmake_lines = ["# Generated by cpp_direct_input_fingerprints.py."]
    updated = 0
    for source, source_directory in sorted(
        inputs_by_source,
        key=lambda item: (os.fsencode(item[1].as_posix()), os.fsencode(item[0].as_posix())),
    ):
        fingerprint = input_fingerprint(inputs_by_source[(source, source_directory)], repository, file_hashes)
        source_key = hashlib.sha256(os.fsencode(source.as_posix())).hexdigest()
        stamp = stamp_directory / f"{source_key}.stamp"
        if write_if_changed(stamp, (fingerprint + "\n").encode("ascii")):
            updated += 1
        cmake_lines.append(
            "set_source_files_properties("
            f"{cmake_literal(source.as_posix())} DIRECTORY {cmake_literal(source_directory.as_posix())} "
            f"PROPERTIES OBJECT_DEPENDS {cmake_literal(stamp.as_posix())})"
        )

    cmake_path = build_directory / "vj_direct_input_dependencies.cmake"
    write_if_changed(cmake_path, ("\n".join(cmake_lines) + "\n").encode("utf-8"))
    return updated, len(inputs_by_source)


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("--repository", type=Path, required=True)
    parser.add_argument("--build-directory", type=Path, required=True)
    arguments = parser.parse_args()
    updated, sources = update_dependencies(arguments.repository, arguments.build_directory)
    if updated:
        print(f"updated {updated} CMake input stamps across {sources} source files")


if __name__ == "__main__":
    main()
