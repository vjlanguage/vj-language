#!/usr/bin/env python3
"""Audit the maintained component graph against the declared external ABI boundary."""
from __future__ import annotations

import argparse
import hashlib
import json
import re
from pathlib import Path
from typing import Any


ROOT = Path(__file__).resolve().parents[3]
PUBLIC_HEADERS = (
    "include/vj/vm.hpp",
    "include/vj/gc.hpp",
    "include/vj/async.hpp",
    "include/vj/event_loop.hpp",
    "include/vj/ffi.hpp",
    "include/vj/runtime.hpp",
    "include/vj/workflow.hpp",
)
PRODUCT_ROOTS = (ROOT / "engine/cpp/include", ROOT / "engine/cpp/src")
PRODUCT_FILES = (ROOT / "build/runtime.zig", ROOT / "build/compiler_core.zig", ROOT / "src/main.cpp")
DESIGN = ROOT / "docs/design/vj-public-abi-boundary-2026-10-21.md"
DECLARATION = re.compile(r"\b(vj_[A-Za-z0-9_]+)\s*\(")


def sha256(path: Path) -> str:
    return hashlib.sha256(path.read_bytes()).hexdigest()


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output", type=Path)
    args = parser.parse_args()

    headers: list[dict[str, Any]] = []
    all_names: set[str] = set()
    for relative in PUBLIC_HEADERS:
        path = ROOT / relative
        text = path.read_text(encoding="utf-8")
        names = sorted(set(DECLARATION.findall(text)))
        all_names.update(names)
        headers.append({"path": relative, "sha256": sha256(path), "declarationCount": len(names),
                        "declarations": names})

    references: list[str] = []
    header_spelling = tuple(f'"vj/{Path(relative).name}"' for relative in PUBLIC_HEADERS)
    for root in PRODUCT_ROOTS:
        for path in sorted(root.rglob("*")):
            if path.suffix not in {".cpp", ".hpp", ".h"}:
                continue
            text = path.read_text(encoding="utf-8", errors="replace")
            if any(spelling in text for spelling in header_spelling):
                references.append(str(path.relative_to(ROOT)))
    for path in PRODUCT_FILES:
        text = path.read_text(encoding="utf-8", errors="replace")
        if any(spelling in text for spelling in header_spelling):
            references.append(str(path.relative_to(ROOT)))

    design_text = DESIGN.read_text(encoding="utf-8")
    required_design_terms = (
        "external C ABI boundary",
        "never an implicit product selector",
        "component package admission",
        "external ABI migration",
    )
    result: dict[str, Any] = {
        "schema": "vj.public-abi-boundary-audit.v1",
        "status": "passed-scoped" if not references and all(term in design_text for term in required_design_terms) else "failed",
        "scope": "declared public VM/GC/async/event-loop/FFI/runtime/workflow headers versus maintained component product graph",
        "headers": headers,
        "headerCount": len(headers),
        "declarationCount": len(all_names),
        "componentProductReferences": sorted(set(references)),
        "componentProductReferenceCount": len(set(references)),
        "componentProductClean": not references,
        "design": {"path": str(DESIGN.relative_to(ROOT)), "sha256": sha256(DESIGN),
                    "requiredTermsPresent": all(term in design_text for term in required_design_terms)},
        "nodeComparisons": "not run",
        "performanceAcceptance": "unknown",
    }
    if args.output:
        output = args.output.resolve()
        output.parent.mkdir(parents=True, exist_ok=True)
        output.write_text(json.dumps(result, indent=2) + "\n", encoding="utf-8")
    print(json.dumps({key: result[key] for key in ("status", "headerCount", "declarationCount",
                                                    "componentProductReferenceCount", "componentProductClean")},
                     sort_keys=True))
    return 0 if result["status"] == "passed-scoped" else 1


if __name__ == "__main__":
    raise SystemExit(main())
