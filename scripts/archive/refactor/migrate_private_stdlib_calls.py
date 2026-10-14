#!/usr/bin/env python3
"""Move vjblog's direct runtime builtin calls behind public std modules."""

from pathlib import Path
import re


ROOT = Path(__file__).resolve().parents[3]
FILES = sorted((ROOT / "vjblog").rglob("*.vj"))


def has_module_import(text: str, module: str) -> bool:
    return re.search(rf'import\s+.*\b(?:as\s+)?(?:{module})\b\s+from\s+"std[./]{module}"', text) is not None


def insert_import(text: str, statement: str) -> str:
    lines = text.splitlines(keepends=True)
    index = 0
    while index < len(lines) and lines[index].lstrip().startswith("import "):
        index += 1
    lines.insert(index, statement + "\n")
    return "".join(lines)


for path in FILES:
    original = path.read_text()
    text = original
    if re.search(r"\b(?:_getenv|_setenv)\s*\(", text) and not has_module_import(text, "env"):
        text = insert_import(text, 'import * as env from "std.env";')
    if re.search(r"\b_json_[A-Za-z0-9_]+\s*\(", text) and not has_module_import(text, "json"):
        text = insert_import(text, 'import * as json from "std.json";')
    if re.search(r"\b_array_[A-Za-z0-9_]+\s*\(", text) and not has_module_import(text, "array"):
        text = insert_import(text, 'import * as array from "std.array";')

    replacements = {
        "_getenv": "env.get",
        "_setenv": "env.set",
        "_json_array_get": "json.arrayGet",
        "_json_array_push": "json.arrayPush",
        "_json_get_int": "json.getInt",
        "_json_get": "json.get",
        "_json_length": "json.length",
        "_json_set": "json.set",
        "_array_get_at": "array.getAt",
        "_array_get": "array.at",
        "_array_len": "array.len",
        "_array_push": "array.push",
    }
    for old, new in replacements.items():
        text = re.sub(rf"\b{re.escape(old)}\b", new, text)

    if text != original:
        path.write_text(text)
