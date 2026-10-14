#!/usr/bin/env python3
"""S2 claim wall: public docs must not present fiber as the async product model."""

from __future__ import annotations

import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]

# Product-facing docs only — plan/contract may still name the private interim.
PUBLIC_DOCS = [
    ROOT / "docs" / "reference" / "language-reference.md",
    ROOT / "docs" / "reference" / "vj-task-api.md",
    ROOT / "README.md",
]

FORBIDDEN = [
    re.compile(r"fiber\s+is\s+the\s+(async|await|product)", re.I),
    re.compile(r"stackful\s+fiber\s+(is|as)\s+(the\s+)?(async|await|Node)", re.I),
    re.compile(r"async/await\s+.*\bstateful\s+fiber\b", re.I),
    re.compile(r"Node\.?js\s+mechanism.*\bfiber\b", re.I),
]

REQUIRED_SNIPPETS = {
    ROOT / "docs" / "reference" / "language-reference.md": [
        "Promise",
        "microtask",
        "Claim wall",
    ],
}


def main() -> int:
    for path in PUBLIC_DOCS:
        if not path.is_file():
            print(f"ERROR: missing public doc {path}", file=sys.stderr)
            return 1
        text = path.read_text(encoding="utf-8")
        for pat in FORBIDDEN:
            if pat.search(text):
                print(
                    f"ERROR: {path.relative_to(ROOT)} claims fiber as async product model "
                    f"(matched {pat.pattern})",
                    file=sys.stderr,
                )
                return 1

    for path, snippets in REQUIRED_SNIPPETS.items():
        text = path.read_text(encoding="utf-8")
        for snip in snippets:
            if snip not in text:
                print(
                    f"ERROR: {path.relative_to(ROOT)} missing required snippet {snip!r}",
                    file=sys.stderr,
                )
                return 1

    lang = (ROOT / "docs" / "reference" / "language-reference.md").read_text(encoding="utf-8")
    if "task.spawn" in lang and "waitFor" in lang and "fromAsyncBody" not in lang:
        # Stale claim that async still lowers only onto spawn/waitFor.
        if re.search(r"lowering still\s+uses\s+`?task\.spawn", lang):
            print(
                "ERROR: language-reference still claims async lowers onto task.spawn/waitFor",
                file=sys.stderr,
            )
            return 1

    print("PASS: native async product model is not fiber (S2 claim wall)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
