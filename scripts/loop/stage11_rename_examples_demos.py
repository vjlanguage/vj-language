#!/usr/bin/env python3
from __future__ import annotations

import argparse
import re
import sys
from dataclasses import dataclass
from pathlib import Path


REPO_ROOT = Path(__file__).resolve().parents[2]
DEMOS_ROOT = REPO_ROOT / "examples" / "demos"
TOKEN_PATTERN = re.compile(r"[A-Za-z_][A-Za-z0-9_]*")
FUNC_PATTERN = re.compile(r"^\s*(?:export\s+)?func\s+([A-Za-z_][A-Za-z0-9_]*)\s*\(([^)]*)\)", re.M)
LET_PATTERN = re.compile(r"\blet\s+([A-Za-z_][A-Za-z0-9_]*)\b")
IMPORT_ALIAS_PATTERN = re.compile(r"^\s*import\s+\*\s+as\s+([A-Za-z_][A-Za-z0-9_]*)\b", re.M)
STRUCT_PATTERN = re.compile(r"^\s*(?:export\s+)?struct\s+([A-Za-z_][A-Za-z0-9_]*)\s*\{(.*?)^\}", re.M | re.S)
STRUCT_FIELD_PATTERN = re.compile(r"^\s*([A-Za-z_][A-Za-z0-9_]*)\s*:", re.M)
TEXT_FILE_SUFFIXES = {
    "",
    ".c",
    ".cc",
    ".cpp",
    ".h",
    ".hpp",
    ".html",
    ".json",
    ".md",
    ".py",
    ".sh",
    ".txt",
    ".vj",
    ".zig",
}
SKIP_DIRS = {".git", ".stage11-tmp", "build", "build-release", "zig-cache", "zig-out"}
MANUAL_PATH_RENAMES = {
    "examples/demos/sqlite_crud": "examples/demos/sqliteCrud",
    "examples/demos/calculator/testMath.vj": "examples/demos/calculator/testMath.vj",
    "examples/demos/calculator/test_math": "examples/demos/calculator/testMath",
}


@dataclass(frozen=True)
class FileRename:
    old_path: Path
    new_path: Path


@dataclass(frozen=True)
class DirRename:
    old_path: Path
    new_path: Path


def snake_to_camel(name: str) -> str:
    parts = [part for part in name.split("_") if part]
    if not parts:
        return name
    head = parts[0].lower()
    tail = "".join(part[:1].upper() + part[1:] for part in parts[1:])
    return head + tail


def snake_to_title_camel(name: str) -> str:
    parts = [part for part in name.split("_") if part]
    return "".join(part[:1].upper() + part[1:] for part in parts)


def rename_demo_stem(stem: str) -> str:
    if "_" not in stem:
        return stem
    prefix_match = re.match(r"^(\d+)_+(.*)$", stem)
    if prefix_match:
        prefix, rest = prefix_match.groups()
        return prefix + snake_to_title_camel(rest)
    return snake_to_camel(stem)


def demo_source_files() -> list[Path]:
    return sorted(DEMOS_ROOT.rglob("*.vj"))


def collect_param_names(signature: str) -> set[str]:
    names: set[str] = set()
    for raw_part in signature.split(","):
        part = raw_part.strip()
        if not part or ":" not in part:
            continue
        name = part.split(":", 1)[0].strip()
        if "_" in name and name != "_":
            names.add(name)
    return names


def collect_identifier_mapping(files: list[Path]) -> dict[str, str]:
    mapping: dict[str, str] = {}
    for path in files:
        text = path.read_text(encoding="utf-8")

        for match in FUNC_PATTERN.finditer(text):
            name = match.group(1)
            if "_" in name and name != "_":
                mapping.setdefault(name, snake_to_camel(name))
            for param_name in collect_param_names(match.group(2)):
                mapping.setdefault(param_name, snake_to_camel(param_name))

        for name in IMPORT_ALIAS_PATTERN.findall(text):
            if "_" in name and name != "_":
                mapping.setdefault(name, snake_to_camel(name))

        for name in LET_PATTERN.findall(text):
            if "_" in name and name != "_":
                mapping.setdefault(name, snake_to_camel(name))

        for struct_match in STRUCT_PATTERN.finditer(text):
            for field_name in STRUCT_FIELD_PATTERN.findall(struct_match.group(2)):
                if "_" in field_name and field_name != "_":
                    mapping.setdefault(field_name, snake_to_camel(field_name))

    return mapping


def collect_file_renames(files: list[Path]) -> list[FileRename]:
    renames: list[FileRename] = []
    for path in files:
        new_stem = rename_demo_stem(path.stem)
        if new_stem == path.stem:
            continue
        renames.append(FileRename(old_path=path, new_path=path.with_name(new_stem + path.suffix)))
    return renames


def collect_dir_renames() -> list[DirRename]:
    return [
        DirRename(
            old_path=REPO_ROOT / old_rel,
            new_path=REPO_ROOT / new_rel,
        )
        for old_rel, new_rel in sorted(MANUAL_PATH_RENAMES.items())
        if (REPO_ROOT / old_rel).is_dir()
    ]


def path_string_mapping(file_renames: list[FileRename], dir_renames: list[DirRename]) -> dict[str, str]:
    mapping: dict[str, str] = {}

    for rename in file_renames:
        old_rel = rename.old_path.relative_to(REPO_ROOT).as_posix()
        new_rel = rename.new_path.relative_to(REPO_ROOT).as_posix()
        mapping[old_rel] = new_rel
        mapping[old_rel.removesuffix(rename.old_path.suffix)] = new_rel.removesuffix(rename.new_path.suffix)

    for rename in dir_renames:
        old_rel = rename.old_path.relative_to(REPO_ROOT).as_posix()
        new_rel = rename.new_path.relative_to(REPO_ROOT).as_posix()
        mapping[old_rel] = new_rel

    for old_rel, new_rel in MANUAL_PATH_RENAMES.items():
        mapping.setdefault(old_rel, new_rel)

    return mapping


def find_collisions(identifier_mapping: dict[str, str], file_renames: list[FileRename]) -> list[str]:
    collisions: list[str] = []
    reverse_identifiers: dict[str, str] = {}
    for source, target in sorted(identifier_mapping.items()):
        existing = reverse_identifiers.get(target)
        if existing and existing != source:
            collisions.append(f"identifier: {existing} and {source} both map to {target}")
        reverse_identifiers[target] = source

    reverse_paths: dict[Path, Path] = {}
    for rename in file_renames:
        existing = reverse_paths.get(rename.new_path)
        if existing and existing != rename.old_path:
            collisions.append(
                f"path: {existing.relative_to(REPO_ROOT).as_posix()} and "
                f"{rename.old_path.relative_to(REPO_ROOT).as_posix()} both map to "
                f"{rename.new_path.relative_to(REPO_ROOT).as_posix()}"
            )
        reverse_paths[rename.new_path] = rename.old_path

    return collisions


def replace_tokens(text: str, mapping: dict[str, str]) -> str:
    out: list[str] = []
    i = 0
    length = len(text)
    while i < length:
        if text.startswith("//", i):
            end = text.find("\n", i)
            if end == -1:
                out.append(text[i:])
                break
            out.append(text[i:end])
            i = end
            continue
        if text.startswith("/*", i):
            end = text.find("*/", i + 2)
            if end == -1:
                out.append(text[i:])
                break
            out.append(text[i:end + 2])
            i = end + 2
            continue
        if text[i] == '"':
            j = i + 1
            while j < length:
                if text[j] == "\\":
                    j += 2
                    continue
                if text[j] == '"':
                    j += 1
                    break
                j += 1
            out.append(text[i:j])
            i = j
            continue

        match = TOKEN_PATTERN.match(text, i)
        if match:
            token = match.group(0)
            out.append(mapping.get(token, token))
            i = match.end()
            continue

        out.append(text[i])
        i += 1
    return "".join(out)


def replace_exact_strings(text: str, mapping: dict[str, str]) -> str:
    updated = text
    for old, new in sorted(mapping.items(), key=lambda item: len(item[0]), reverse=True):
        updated = updated.replace(old, new)
    return updated


def repo_text_files() -> list[Path]:
    files: list[Path] = []
    for path in REPO_ROOT.rglob("*"):
        if not path.is_file():
            continue
        rel_parts = path.relative_to(REPO_ROOT).parts
        if any(part in SKIP_DIRS for part in rel_parts):
            continue
        if path.suffix.lower() not in TEXT_FILE_SUFFIXES:
            continue
        files.append(path)
    return sorted(files)


def apply_demo_source_rewrites(
    files: list[Path], identifier_mapping: dict[str, str], path_mapping: dict[str, str], write: bool
) -> list[Path]:
    changed_files: list[Path] = []
    for path in files:
        text = path.read_text(encoding="utf-8")
        updated = replace_tokens(text, identifier_mapping)
        updated = replace_exact_strings(updated, path_mapping)
        if updated != text:
            changed_files.append(path)
            if write:
                path.write_text(updated, encoding="utf-8")
    return changed_files


def apply_repo_path_rewrites(path_mapping: dict[str, str], write: bool) -> list[Path]:
    changed_files: list[Path] = []
    self_path = Path(__file__).resolve()
    for path in repo_text_files():
        if path.resolve() == self_path:
            continue
        try:
            text = path.read_text(encoding="utf-8")
        except UnicodeDecodeError:
            continue
        updated = replace_exact_strings(text, path_mapping)
        if updated != text:
            changed_files.append(path)
            if write:
                path.write_text(updated, encoding="utf-8")
    return changed_files


def apply_renames(file_renames: list[FileRename], dir_renames: list[DirRename], write: bool) -> tuple[list[FileRename], list[DirRename]]:
    applied_file_renames: list[FileRename] = []
    applied_dir_renames: list[DirRename] = []

    for rename in file_renames:
        if rename.new_path.exists():
            print(
                f"target already exists: {rename.new_path.relative_to(REPO_ROOT).as_posix()}",
                file=sys.stderr,
            )
            sys.exit(1)
        if write:
            rename.old_path.rename(rename.new_path)
        applied_file_renames.append(rename)

    for rename in sorted(dir_renames, key=lambda item: len(item.old_path.parts), reverse=True):
        if rename.new_path.exists():
            print(
                f"target already exists: {rename.new_path.relative_to(REPO_ROOT).as_posix()}",
                file=sys.stderr,
            )
            sys.exit(1)
        if write:
            rename.old_path.rename(rename.new_path)
        applied_dir_renames.append(rename)

    return applied_file_renames, applied_dir_renames


def main() -> int:
    parser = argparse.ArgumentParser(description="Rename examples/demos VJ source to camelCase.")
    parser.add_argument("--write", action="store_true", help="Apply changes in place.")
    args = parser.parse_args()

    demo_files = demo_source_files()
    identifier_mapping = collect_identifier_mapping(demo_files)
    file_renames = collect_file_renames(demo_files)
    dir_renames = collect_dir_renames()
    path_mapping = path_string_mapping(file_renames, dir_renames)
    collisions = find_collisions(identifier_mapping, file_renames)
    if collisions:
        for item in collisions:
            print(f"collision: {item}", file=sys.stderr)
        return 1

    changed_demo_files = apply_demo_source_rewrites(demo_files, identifier_mapping, path_mapping, args.write)
    changed_repo_paths = apply_repo_path_rewrites(path_mapping, args.write)
    applied_file_renames, applied_dir_renames = apply_renames(file_renames, dir_renames, args.write)

    print(f"identifier_rewrites={len(identifier_mapping)}")
    print(f"path_rewrites={len(path_mapping)}")
    print(f"demo_content_changed={len(changed_demo_files)}")
    print(f"repo_path_refs_changed={len(changed_repo_paths)}")
    print(f"files_renamed={len(applied_file_renames)}")
    print(f"dirs_renamed={len(applied_dir_renames)}")

    if changed_demo_files:
        print("changed_demo_files:")
        for path in changed_demo_files:
            print(path.relative_to(REPO_ROOT).as_posix())

    if changed_repo_paths:
        print("changed_repo_files:")
        for path in changed_repo_paths:
            print(path.relative_to(REPO_ROOT).as_posix())

    if applied_file_renames:
        print("renamed_files:")
        for rename in applied_file_renames:
            print(
                f"{rename.old_path.relative_to(REPO_ROOT).as_posix()} -> "
                f"{rename.new_path.relative_to(REPO_ROOT).as_posix()}"
            )

    if applied_dir_renames:
        print("renamed_dirs:")
        for rename in applied_dir_renames:
            print(
                f"{rename.old_path.relative_to(REPO_ROOT).as_posix()} -> "
                f"{rename.new_path.relative_to(REPO_ROOT).as_posix()}"
            )

    return 0


if __name__ == "__main__":
    raise SystemExit(main())
