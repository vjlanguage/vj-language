#!/usr/bin/env python3
"""
Rewrite active stdlib/express VJ source identifiers from snake_case to camelCase.

This keeps leading-underscore implementation/native boundary names unchanged and
touches only identifier tokens outside string/comment regions.
"""

from __future__ import annotations

import argparse
import subprocess
import re
from pathlib import Path


IDENTIFIER_RE = re.compile(r"(?<![A-Za-z0-9_])[A-Za-z][A-Za-z0-9_]*")
LEADING_UNDERSCORE_SNAKE_RE = re.compile(r"_[A-Za-z0-9]+(?:_[A-Za-z0-9]+)+")


def to_camel_case(name: str) -> str:
    if "_" not in name or name.startswith("_"):
        return name
    parts = name.split("_")
    if not parts:
        return name
    head = parts[0]
    tail = "".join(part[:1].upper() + part[1:] for part in parts[1:] if part)
    return head + tail


def rewrite_code_segment(segment: str) -> tuple[str, int]:
    changed = 0

    def replace(match: re.Match[str]) -> str:
        nonlocal changed
        name = match.group(0)
        rewritten = to_camel_case(name)
        if rewritten != name:
            changed += 1
        return rewritten

    return IDENTIFIER_RE.sub(replace, segment), changed


def leading_underscore_to_camel(name: str) -> str:
    return "_" + to_camel_case(name[1:])


def restore_leading_underscore_names_from_head(path: Path, text: str) -> tuple[str, int]:
    try:
        original = subprocess.check_output(
            ["git", "show", f"HEAD:{path.as_posix()}"],
            text=True,
        )
    except subprocess.CalledProcessError:
        return text, 0

    replacements: dict[str, str] = {}
    for match in LEADING_UNDERSCORE_SNAKE_RE.finditer(original):
        old_name = match.group(0)
        replacements[leading_underscore_to_camel(old_name)] = old_name

    if not replacements:
        return text, 0

    pattern = re.compile(
        r"(?<![A-Za-z0-9_])(" + "|".join(re.escape(name) for name in sorted(replacements, key=len, reverse=True)) + r")(?![A-Za-z0-9_])"
    )
    restored = 0

    def replace(match: re.Match[str]) -> str:
        nonlocal restored
        restored += 1
        return replacements[match.group(1)]

    return pattern.sub(replace, text), restored


def rewrite_text(text: str) -> tuple[str, int]:
    out: list[str] = []
    code_buffer: list[str] = []
    changed = 0
    i = 0
    n = len(text)
    state = "code"
    string_delim = ""

    def flush_code() -> None:
        nonlocal changed
        if not code_buffer:
            return
        rewritten, count = rewrite_code_segment("".join(code_buffer))
        out.append(rewritten)
        changed += count
        code_buffer.clear()

    while i < n:
        ch = text[i]
        nxt = text[i + 1] if i + 1 < n else ""

        if state == "code":
            if ch == "/" and nxt == "/":
                flush_code()
                state = "line_comment"
                out.append(ch)
                out.append(nxt)
                i += 2
                continue
            if ch == "/" and nxt == "*":
                flush_code()
                state = "block_comment"
                out.append(ch)
                out.append(nxt)
                i += 2
                continue
            if ch in ("\"", "'"):
                flush_code()
                state = "string"
                string_delim = ch
                out.append(ch)
                i += 1
                continue
            code_buffer.append(ch)
            i += 1
            continue

        if state == "line_comment":
            out.append(ch)
            i += 1
            if ch == "\n":
                state = "code"
            continue

        if state == "block_comment":
            out.append(ch)
            i += 1
            if ch == "*" and nxt == "/":
                out.append(nxt)
                i += 1
                state = "code"
            continue

        if state == "string":
            out.append(ch)
            i += 1
            if ch == "\\" and i < n:
                out.append(text[i])
                i += 1
                continue
            if ch == string_delim:
                state = "code"
            continue

    flush_code()
    return "".join(out), changed


def main() -> int:
    parser = argparse.ArgumentParser(description="Rewrite stdlib/express VJ identifiers to camelCase.")
    parser.add_argument(
        "--root",
        default="stdlib/express",
        help="Directory containing the active VJ Express surface.",
    )
    parser.add_argument(
        "--check",
        action="store_true",
        help="Report files that would change without writing them.",
    )
    args = parser.parse_args()

    root = Path(args.root)
    files = sorted(root.rglob("*.vj"))
    changed_files = 0
    changed_tokens = 0

    for path in files:
        text = path.read_text(encoding="utf-8")
        rewritten, count = rewrite_text(text)
        rewritten, restored = restore_leading_underscore_names_from_head(path, rewritten)
        edit_count = count + restored
        if rewritten == text:
            continue
        changed_files += 1
        changed_tokens += edit_count
        if args.check:
            print(f"would_change {path.as_posix()} {edit_count}")
            continue
        path.write_text(rewritten, encoding="utf-8")
        print(f"rewrote {path.as_posix()} {edit_count}")

    summary = "would_change" if args.check else "rewrote"
    print(f"{summary}_files={changed_files}")
    print(f"{summary}_tokens={changed_tokens}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
