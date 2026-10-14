#!/usr/bin/env python3
from __future__ import annotations

import argparse
import re
import sys
from dataclasses import dataclass
from pathlib import Path


REPO_ROOT = Path(__file__).resolve().parents[2]
VJBLOG_ROOT = REPO_ROOT / "vjblog"
ACTIVE_SOURCE_GLOB = "*.vj"

FUNC_PATTERN = re.compile(r"^\s*(?:export\s+)?func\s+([A-Za-z_][A-Za-z0-9_]*)\s*\(([^)]*)\)", re.M)
LET_PATTERN = re.compile(r"\blet\s+([A-Za-z_][A-Za-z0-9_]*)\b")
IMPORT_ALIAS_PATTERN = re.compile(r"^\s*import\s+\*\s+as\s+([A-Za-z_][A-Za-z0-9_]*)\b", re.M)
STRUCT_PATTERN = re.compile(r"^\s*(?:export\s+)?struct\s+([A-Za-z_][A-Za-z0-9_]*)\s*\{(.*?)^\}", re.M | re.S)
STRUCT_FIELD_PATTERN = re.compile(r"^\s*([A-Za-z_][A-Za-z0-9_]*)\s*:", re.M)
TOKEN_PATTERN = re.compile(r"[A-Za-z_][A-Za-z0-9_]*")


@dataclass(frozen=True)
class FileChange:
    path: Path
    new_path: Path


def active_source_files() -> list[Path]:
    files: list[Path] = []
    for path in sorted(VJBLOG_ROOT.rglob(ACTIVE_SOURCE_GLOB)):
        rel = path.relative_to(REPO_ROOT).as_posix()
        if "/tests/" in rel or rel.startswith("vjblog/test_"):
            continue
        files.append(path)
    return files


def snake_to_camel(name: str) -> str:
    parts = [part for part in name.split("_") if part]
    if not parts:
        return name
    head = parts[0].lower()
    tail = "".join(part[:1].upper() + part[1:] for part in parts[1:])
    return head + tail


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


def collect_path_mapping(files: list[Path]) -> dict[str, str]:
    mapping: dict[str, str] = {}
    for path in files:
        if "_" not in path.stem:
            continue
        rel = path.relative_to(REPO_ROOT)
        new_name = snake_to_camel(path.stem) + path.suffix
        new_rel = rel.with_name(new_name)
        mapping[rel.with_suffix("").as_posix()] = new_rel.with_suffix("").as_posix()
    return mapping


def find_collisions(identifier_mapping: dict[str, str]) -> list[str]:
    reverse: dict[str, str] = {}
    collisions: list[str] = []
    for source, target in sorted(identifier_mapping.items()):
        existing = reverse.get(target)
        if existing and existing != source:
            collisions.append(f"{existing} and {source} both map to {target}")
        reverse[target] = source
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


def replace_exact_paths(text: str, path_mapping: dict[str, str]) -> str:
    updated = text
    for old, new in sorted(path_mapping.items(), key=lambda item: len(item[0]), reverse=True):
        updated = updated.replace(f'"{old}"', f'"{new}"')
    return updated


def main() -> int:
    parser = argparse.ArgumentParser(description="Rename active vjblog VJ source to camelCase.")
    parser.add_argument("--write", action="store_true", help="Apply changes in place.")
    args = parser.parse_args()

    files = active_source_files()
    identifier_mapping = collect_identifier_mapping(files)
    path_mapping = collect_path_mapping(files)
    collisions = find_collisions(identifier_mapping)
    if collisions:
        for item in collisions:
            print(f"collision: {item}", file=sys.stderr)
        return 1

    changed_files: list[Path] = []
    for path in files:
        text = path.read_text(encoding="utf-8")
        updated = replace_tokens(text, identifier_mapping)
        updated = replace_exact_paths(updated, path_mapping)
        if updated != text:
            changed_files.append(path)
            if args.write:
                path.write_text(updated, encoding="utf-8")

    rename_changes: list[FileChange] = []
    for path in files:
        if "_" not in path.stem:
            continue
        new_path = path.with_name(snake_to_camel(path.stem) + path.suffix)
        rename_changes.append(FileChange(path=path, new_path=new_path))
        if args.write:
            path.rename(new_path)

    print(f"identifier_rewrites={len(identifier_mapping)}")
    print(f"path_rewrites={len(path_mapping)}")
    print(f"content_changed={len(changed_files)}")
    print(f"files_renamed={len(rename_changes)}")

    if changed_files:
        print("changed_files:")
        for path in changed_files:
            print(path.relative_to(REPO_ROOT).as_posix())

    if rename_changes:
        print("renamed_files:")
        for change in rename_changes:
            print(
                f"{change.path.relative_to(REPO_ROOT).as_posix()} -> "
                f"{change.new_path.relative_to(REPO_ROOT).as_posix()}"
            )

    return 0


if __name__ == "__main__":
    raise SystemExit(main())
