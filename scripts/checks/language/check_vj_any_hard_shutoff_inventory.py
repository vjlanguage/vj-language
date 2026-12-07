#!/usr/bin/env python3
"""Inventory any/object annotations for Hard any shutoff (VJLANG-GRAMMAR-045).

Read-only report. Classifies rough buckets for Express and vjblog surfaces.
"""

from __future__ import annotations

import argparse
import re
from collections import defaultdict
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]

ANY_ANN = re.compile(r"(?::\s*any\b|->\s*any\b|\[\s*any\s*\])")
OBJECT_ANN = re.compile(r"(?::\s*object\b|->\s*object\b|\[\s*object\s*\])")

# Bind / wire keep-any name hints (not exhaustive; human table is authoritative).
KEEP_ANY_HINTS = (
    "bodyValue",
    "sendJson",
    "sendJsonp",
    "parseValue",
    "Params",  # build*Params bind arrays
    "params:",
    "event:",
    "data:",
    "details:",
    "loggerCtx",
)

MUST_OBJECT_HINTS = (
    "queryParams",
    "headers",
    "cookies",
    "settings",
    "locals",
    "pageModel",
    "rowTo",
    "themeOptions",
)


def classify_line(line: str) -> str:
    lower = line.lower()
    if any(h.lower() in lower for h in MUST_OBJECT_HINTS):
        return "must_object"
    if any(h.lower() in lower for h in KEEP_ANY_HINTS):
        return "keep_any"
    if "->" in line and "any" in line:
        return "needs_review_return"
    if "[any]" in line.replace(" ", ""):
        return "needs_review_array"
    return "needs_as_t_or_object"


def scan(paths: list[Path]) -> dict[str, dict[str, int]]:
    by_bucket: dict[str, dict[str, int]] = defaultdict(lambda: defaultdict(int))
    for base in paths:
        for path in sorted(base.rglob("*.vj")):
            rel = str(path.relative_to(ROOT))
            text = path.read_text(encoding="utf-8", errors="ignore")
            for line in text.splitlines():
                if not ANY_ANN.search(line):
                    continue
                bucket = classify_line(line)
                by_bucket[rel][bucket] += 1
                by_bucket[rel]["any_hits"] += 1
            obj_hits = len(OBJECT_ANN.findall(text))
            if obj_hits:
                by_bucket[rel]["object_hits"] = obj_hits
    return by_bucket


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument(
        "--roots",
        nargs="*",
        default=["vjblog", "engine/vj/cpp/std"],
        help="Relative roots to scan",
    )
    args = parser.parse_args()
    paths = [ROOT / r for r in args.roots]
    data = scan(paths)

    totals: dict[str, int] = defaultdict(int)
    print("path\tany_hits\tmust_object\tkeep_any\tneeds_review_return\tneeds_review_array\tneeds_as_t_or_object\tobject_hits")
    for rel in sorted(data):
        row = data[rel]
        if row.get("any_hits", 0) == 0 and row.get("object_hits", 0) == 0:
            continue
        cols = [
            rel,
            str(row.get("any_hits", 0)),
            str(row.get("must_object", 0)),
            str(row.get("keep_any", 0)),
            str(row.get("needs_review_return", 0)),
            str(row.get("needs_review_array", 0)),
            str(row.get("needs_as_t_or_object", 0)),
            str(row.get("object_hits", 0)),
        ]
        print("\t".join(cols))
        for k, v in row.items():
            totals[k] += v

    print("---")
    print(
        "TOTAL\t"
        + "\t".join(
            str(totals.get(k, 0))
            for k in (
                "any_hits",
                "must_object",
                "keep_any",
                "needs_review_return",
                "needs_review_array",
                "needs_as_t_or_object",
                "object_hits",
            )
        )
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
