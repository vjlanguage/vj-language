#!/usr/bin/env python3
from __future__ import annotations

import argparse
import re
import sys
from dataclasses import dataclass
from pathlib import Path


REPO_ROOT = Path(__file__).resolve().parents[2]
TESTS_ROOT = REPO_ROOT / "examples" / "tests"
TOKEN_PATTERN = re.compile(r"[A-Za-z_][A-Za-z0-9_]*")
CALLABLE_PATTERN = re.compile(r"^\s*(?:export\s+)?(?:func|fn)\s+([A-Za-z_][A-Za-z0-9_]*)\s*\(([^)]*)\)", re.M)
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
REPO_REFERENCE_ROOTS = [
    REPO_ROOT / "docs",
    REPO_ROOT / "examples",
    REPO_ROOT / "scripts",
    REPO_ROOT / "tests",
]
REPO_REFERENCE_FILES = [
    REPO_ROOT / "README.md",
    REPO_ROOT / "Makefile",
]


@dataclass(frozen=True)
class FileRename:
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


def rename_tests_stem(stem: str) -> str:
    if "_" not in stem:
        return stem
    prefix_match = re.match(r"^(\d+)_+(.*)$", stem)
    if prefix_match:
        prefix, rest = prefix_match.groups()
        return prefix + snake_to_title_camel(rest)
    return snake_to_camel(stem)


def tests_source_files() -> list[Path]:
    return sorted(TESTS_ROOT.rglob("*.vj"))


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

        for match in CALLABLE_PATTERN.finditer(text):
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
        new_stem = rename_tests_stem(path.stem)
        if new_stem == path.stem:
            continue
        renames.append(FileRename(old_path=path, new_path=path.with_name(new_stem + path.suffix)))
    return renames


def local_path_string_mapping(file_renames: list[FileRename]) -> dict[str, str]:
    mapping: dict[str, str] = {}
    for rename in file_renames:
        old_rel = rename.old_path.relative_to(REPO_ROOT).as_posix()
        new_rel = rename.new_path.relative_to(REPO_ROOT).as_posix()
        mapping[old_rel] = new_rel
        mapping[old_rel.removesuffix(rename.old_path.suffix)] = new_rel.removesuffix(rename.new_path.suffix)
        mapping[rename.old_path.name] = rename.new_path.name
        mapping[rename.old_path.stem] = rename.new_path.stem
        mapping[f"tests/{rename.old_path.name}"] = f"tests/{rename.new_path.name}"
        mapping[f"tests/{rename.old_path.stem}"] = f"tests/{rename.new_path.stem}"
    return mapping


def repo_path_string_mapping(file_renames: list[FileRename]) -> dict[str, str]:
    mapping: dict[str, str] = {}
    for rename in file_renames:
        old_rel = rename.old_path.relative_to(REPO_ROOT).as_posix()
        new_rel = rename.new_path.relative_to(REPO_ROOT).as_posix()
        mapping[old_rel] = new_rel
        mapping[old_rel.removesuffix(rename.old_path.suffix)] = new_rel.removesuffix(rename.new_path.suffix)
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
            out.append(text[i : end + 2])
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
    seen: set[Path] = set()
    for fixed_path in REPO_REFERENCE_FILES:
        if fixed_path.is_file():
            files.append(fixed_path)
            seen.add(fixed_path.resolve())
    for root in REPO_REFERENCE_ROOTS:
        if not root.exists():
            continue
        for path in root.rglob("*"):
            if not path.is_file():
                continue
            rel_parts = path.relative_to(REPO_ROOT).parts
            if any(part in SKIP_DIRS for part in rel_parts):
                continue
            if path.suffix.lower() not in TEXT_FILE_SUFFIXES:
                continue
            resolved = path.resolve()
            if resolved in seen:
                continue
            files.append(path)
            seen.add(resolved)
    return sorted(files)


def apply_tests_source_rewrites(
    files: list[Path], identifier_mapping: dict[str, str], local_path_mapping: dict[str, str], write: bool
) -> list[Path]:
    changed_files: list[Path] = []
    for path in files:
        text = path.read_text(encoding="utf-8")
        updated = replace_tokens(text, identifier_mapping)
        updated = replace_exact_strings(updated, local_path_mapping)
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


def apply_renames(file_renames: list[FileRename], write: bool) -> list[FileRename]:
    applied_file_renames: list[FileRename] = []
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
    return applied_file_renames


def main() -> int:
    parser = argparse.ArgumentParser(description="Rename examples/tests VJ source to camelCase.")
    parser.add_argument("--write", action="store_true", help="Apply changes in place.")
    args = parser.parse_args()

    tests_files = tests_source_files()
    identifier_mapping = collect_identifier_mapping(tests_files)
    file_renames = collect_file_renames(tests_files)
    local_path_mapping = local_path_string_mapping(file_renames)
    repo_path_mapping = repo_path_string_mapping(file_renames)
    collisions = find_collisions(identifier_mapping, file_renames)
    if collisions:
        for item in collisions:
            print(f"collision: {item}", file=sys.stderr)
        return 1

    changed_tests_files = apply_tests_source_rewrites(
        tests_files, identifier_mapping, local_path_mapping, args.write
    )
    changed_repo_paths = apply_repo_path_rewrites(repo_path_mapping, args.write)
    applied_file_renames = apply_renames(file_renames, args.write)

    print(f"identifier_rewrites={len(identifier_mapping)}")
    print(f"path_rewrites={len(repo_path_mapping)}")
    print(f"tests_content_changed={len(changed_tests_files)}")
    print(f"repo_path_refs_changed={len(changed_repo_paths)}")
    print(f"files_renamed={len(applied_file_renames)}")

    if changed_tests_files:
        print("changed_tests_files:")
        for path in changed_tests_files:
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

    return 0


if __name__ == "__main__":
    raise SystemExit(main())
