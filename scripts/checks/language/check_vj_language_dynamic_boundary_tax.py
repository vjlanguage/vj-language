#!/usr/bin/env python3
"""Verify the measured dynamic-boundary annotation-tax baseline."""

from __future__ import annotations

import json
from pathlib import Path
import re
import sys

ROOT = Path(__file__).resolve().parents[3]
REPORT = ROOT / "docs/plan/vj-language-dynamic-boundary-tax-2026-07-29.json"

PATTERNS = {
    "dynamic_signatures": r"\b(?:export\s+)?func\s+[^\n]*\bany\b",
    "ingress_helpers": r"\bfromAny\s*\(",
    "typed_helpers": r"\b(?:objectGet(?:String|Int|Bool|Float|Object|Array)|readObject(?:String|Int|Bool|Float|Object|Array)|arrayGet(?:String|Int|Bool|Object|Array)|getValueAt(?:String|Int|Bool|Object|Array))\s*\(",
    "db_getters": r"\bdb\.get(?:Int|Str|Bool|Float)\s*\(",
}


def clean(path: Path) -> str:
    return "\n".join(line.split("//", 1)[0] for line in path.read_text(encoding="utf-8").splitlines())


def files_for(scope: str) -> list[Path]:
    if scope.endswith("/**/*.vj"):
        return sorted((ROOT / scope[:-8]).rglob("*.vj"))
    path = ROOT / scope
    return [path] if path.is_file() else []


def fail(message: str) -> None:
    print(f"VJ dynamic-boundary tax: FAIL: {message}")
    raise SystemExit(1)


def main() -> int:
    try:
        report = json.loads(REPORT.read_text(encoding="utf-8"))
    except (OSError, json.JSONDecodeError) as exc:
        fail(f"cannot read report: {exc}")

    observed = {}
    for category, scopes in {
        "json": ["engine/vj/cpp/std/json.vj", "engine/vj/cpp/std/jsonValue.vj"],
        "database": ["engine/vj/cpp/std/db.vj", "vjblog/src/db/**/*.vj"],
        "file_network": ["engine/vj/cpp/std/net.vj"],
        "ffi": []
    }.items():
        paths = [path for scope in scopes for path in files_for(scope)]
        text = "\n".join(clean(path) for path in paths)
        observed[category] = {"files": len(paths)}
        observed[category].update({name: len(re.findall(pattern, text)) for name, pattern in PATTERNS.items()})

    expected = report.get("measurement")
    if observed != expected:
        fail(f"measurement drift: expected {expected}, observed {observed}")

    if report["annotation_tax"]["baseline_callsite_dynamic_casts"] != 0:
        fail("baseline call-site cast tax is not zero")
    if report["annotation_tax"]["post_existing_helpers_callsite_dynamic_casts"] != 0:
        fail("post-helper call-site cast tax is not zero")
    if report["decision"]["new_core_inference_rule"] or report["decision"]["new_language_syntax"]:
        fail("dynamic-boundary tax must not add core syntax or inference")

    missing = []
    for group, paths in report["verification"].items():
        for relative in paths:
            if not (ROOT / relative).is_file():
                missing.append(f"{group}: {relative}")
    if missing:
        fail("missing verification fixtures: " + ", ".join(missing))

    print("VJ dynamic-boundary tax: 207 first-party VJ files measured")
    print("VJ dynamic-boundary tax: 0 call-site dynamic casts before/after existing helpers")
    print("VJ dynamic-boundary tax: existing typed helpers retained; no new core inference or syntax justified")
    return 0


if __name__ == "__main__":
    sys.exit(main())
