#!/usr/bin/env python3
from __future__ import annotations

import argparse
import re
import sys
from pathlib import Path


REPO_ROOT = Path(__file__).resolve().parents[2]
TUTORIAL_ROOT = REPO_ROOT / "examples" / "tutorial"
TOKEN_PATTERN = re.compile(r"[A-Za-z_][A-Za-z0-9_]*")
FUNC_PATTERN = re.compile(r"^\s*(?:export\s+)?(?:func|fn)\s+([A-Za-z_][A-Za-z0-9_]*)\s*\(([^)]*)\)", re.M)
LET_PATTERN = re.compile(r"\blet\s+([A-Za-z_][A-Za-z0-9_]*)\b")
CONST_PATTERN = re.compile(r"\bconst\s+([A-Za-z_][A-Za-z0-9_]*)\b")


def snake_to_camel(name: str) -> str:
    parts = [part for part in name.split("_") if part]
    if not parts:
        return name
    normalized = [part.lower() for part in parts]
    return normalized[0] + "".join(part[:1].upper() + part[1:] for part in normalized[1:])


def tutorial_source_files() -> list[Path]:
    return sorted(TUTORIAL_ROOT.glob("*.vj"))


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

        for name in LET_PATTERN.findall(text):
            if "_" in name and name != "_":
                mapping.setdefault(name, snake_to_camel(name))

        for name in CONST_PATTERN.findall(text):
            if "_" in name and name != "_":
                mapping.setdefault(name, snake_to_camel(name))

    return mapping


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


def apply_rewrites(files: list[Path], identifier_mapping: dict[str, str], write: bool) -> list[Path]:
    changed_files: list[Path] = []
    for path in files:
        text = path.read_text(encoding="utf-8")
        updated = replace_tokens(text, identifier_mapping)
        updated = replace_exact_strings(updated, identifier_mapping)
        if updated != text:
            changed_files.append(path)
            if write:
                path.write_text(updated, encoding="utf-8")
    return changed_files


def main(argv: list[str]) -> int:
    parser = argparse.ArgumentParser(description="Rename tutorial VJ example identifiers to camelCase.")
    parser.add_argument("--write", action="store_true", help="Apply changes in place.")
    args = parser.parse_args(argv)

    files = tutorial_source_files()
    identifier_mapping = collect_identifier_mapping(files)
    changed_files = apply_rewrites(files, identifier_mapping, write=args.write)

    print(f"identifier_rewrites={len(identifier_mapping)}")
    print(f"tutorial_content_changed={len(changed_files)}")
    for old, new in sorted(identifier_mapping.items()):
        print(f"rename {old} -> {new}")
    for path in changed_files:
        print(path.relative_to(REPO_ROOT).as_posix())

    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
