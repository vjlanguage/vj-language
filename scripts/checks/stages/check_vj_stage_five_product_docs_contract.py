#!/usr/bin/env python3
"""LT-041: Stage Five product documentation contract + camelCase snippet audit."""

from __future__ import annotations

import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]

DOCS = (
    ROOT / "docs/guides/vj-language-introduction.md",
    ROOT / "docs/guides/vj-product-tutorials.md",
    ROOT / "docs/guides/vj-runtime-boundaries.md",
    ROOT / "docs/guides/vj-documentation-claim-wall-2026-07-30.md",
)

REQUIRED_PHRASES = {
    "vj-language-introduction.md": (
        "VJLANG-LT-041.1",
        "Gradual typing",
        "camelCase",
        "vj run",
    ),
    "vj-product-tutorials.md": (
        "VJLANG-LT-041.2",
        "testStageFourServerProduct.vj",
        "testStageFourGameProduct.vj",
        "testStageFourToolProduct.vj",
        "HOST-001",
    ),
    "vj-runtime-boundaries.md": (
        "VJLANG-LT-041.3",
        "std.task",
        "std.gc",
        "hard-real-time",
        "Explicit non-claims",
    ),
    "vj-documentation-claim-wall-2026-07-30.md": (
        "VJLANG-LT-041.4",
        "VJLANG-LT-041.5",
        "Removed / forbidden claims",
        "async",
        "snake_case",
    ),
}

# snake_case function/variable-looking tokens inside ```vj fences.
SNAKE_RE = re.compile(r"\b[a-z]+(?:_[a-z0-9]+)+\b")
ALLOW_SNAKE = {
    "std",  # not snake
}


def vj_fences(text: str) -> list[str]:
    blocks: list[str] = []
    parts = text.split("```")
    for i in range(1, len(parts), 2):
        header_body = parts[i]
        if "\n" not in header_body:
            continue
        header, body = header_body.split("\n", 1)
        lang = header.strip().lower()
        if lang in {"vj", "vjlang"}:
            blocks.append(body)
    return blocks


def main() -> int:
    errors: list[str] = []
    for path in DOCS:
        if not path.is_file():
            errors.append(f"missing {path.relative_to(ROOT)}")
            continue
        text = path.read_text(encoding="utf-8")
        for phrase in REQUIRED_PHRASES[path.name]:
            if phrase not in text:
                errors.append(f"{path.name} missing: {phrase}")
        for block in vj_fences(text):
            for match in SNAKE_RE.findall(block):
                if match.startswith("std_") or match in {"file_size"}:
                    errors.append(f"{path.name} snake_case in vj fence: {match}")
                elif "_" in match and not match.startswith("STAGE"):
                    # Allow file names in prose fences? only pure vj code fences.
                    # Common false positives: none expected in our small snippets.
                    if match not in {"main_vj"}:
                        # reject snake_case identifiers in product-doc snippets
                        if re.search(rf"\bfunc\s+{match}\b|\b{match}\s*=|\b{match}\(", block):
                            errors.append(f"{path.name} snake_case API in vj fence: {match}")

    if errors:
        for error in errors:
            print(f"ERROR: {error}")
        return 1

    print("PASS: Stage Five product docs present, claim-walled, camelCase snippets")
    print("PASS: completes VJLANG-LT-041")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
