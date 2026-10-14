#!/usr/bin/env python3
"""Inventory VJ-facing standard-library exports and migration risks.

This is an audit tool, not a source transformer.  It intentionally reports
the current public surface without deciding that legacy APIs are acceptable.
"""

from __future__ import annotations

import argparse
import json
import re
from pathlib import Path


EXPORT_RE = re.compile(
    r"^\s*export\s+(?P<kind>func|enum|struct|type|const|let|var)"
    r"(?:\s+|$)(?P<name>[A-Za-z_][A-Za-z0-9_]*)?(?P<rest>.*)$"
)


def classify(signature: str) -> list[str]:
    risks: list[str] = []
    if re.search(r"\bany\b", signature):
        risks.append("any")
    if re.search(r"\b(?:int|float)\b", signature) and re.search(
        r"\b(?:handle|id|result|connection|listener|socket|regex|process|task|server)\b",
        signature,
        re.IGNORECASE,
    ):
        risks.append("integer-handle-candidate")
    if re.search(r"\b(?:free|delete|close|stop|cancel)\s*\(", signature):
        risks.append("explicit-lifecycle")
    if re.search(r"\b(?:get|read|firstMatch|mapGet)\s*\(", signature):
        risks.append("absence-contract-review")
    if re.search(r"->\s*(?:string|int|float)\b", signature) and re.search(
        r"\b(?:get|read|parse|query|connect|accept|receive|recv|wait|run|spawn)\w*\s*\(",
        signature,
        re.IGNORECASE,
    ):
        risks.append("fallible-return-review")
    return risks


def initial_status(path: Path, name: str, risks: list[str]) -> str:
    """Assign only evidence-backed provisional statuses.

    The inventory must not turn a heuristic into a false conformance claim.
    Low-risk rows are candidates for review, while dynamic/handle/lifecycle
    rows remain explicitly unresolved until an owner signs off the contract.
    """
    if risks:
        return "review-required"
    if path.parent.name == "express":
        return "framework-candidate"
    return "canonical-candidate"


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--root", default="stdlib", type=Path)
    parser.add_argument(
        "--format",
        choices=("markdown", "json"),
        default="markdown",
        help="render the inventory as a human report or machine-readable JSON",
    )
    args = parser.parse_args()

    files = sorted((args.root / "std", args.root / "express"))
    rows: list[tuple[str, int, str, str, str, str, list[str], str]] = []
    for directory in files:
        for path in sorted(directory.glob("*.vj")):
            for line_number, line in enumerate(path.read_text().splitlines(), 1):
                match = EXPORT_RE.match(line)
                if not match:
                    continue
                kind = match.group("kind")
                name = match.group("name") or "<anonymous>"
                rest = match.group("rest").strip()
                signature = f"export {kind} {name}{rest}"
                risks = classify(signature)
                layer = "framework" if directory.name == "express" else "std"
                status = initial_status(path, name, risks)
                rows.append((layer, line_number, str(path), kind, name, signature, risks, status))

    if args.format == "json":
        payload = {
            "schema": "vj.stdlib-api-inventory.v1",
            "root": str(args.root),
            "filesScanned": len({row[2] for row in rows}),
            "publicExports": len(rows),
            "reviewRequired": sum(row[6] != [] for row in rows),
            "statusCounts": {
                status: sum(row[7] == status for row in rows)
                for status in sorted({row[7] for row in rows})
            },
            "entries": [
                {
                    "layer": layer,
                    "line": line_number,
                    "source": path,
                    "kind": kind,
                    "name": name,
                    "signature": signature,
                    "risks": risks,
                    "initialStatus": status,
                }
                for layer, line_number, path, kind, name, signature, risks, status in rows
            ],
        }
        print(json.dumps(payload, indent=2, sort_keys=True))
        return 0

    # The risk list is field 6; field 7 is the provisional status.  Counting
    # the status would incorrectly classify every export as a risk because all
    # rows always have a non-empty status string.
    risk_count = sum(bool(row[6]) for row in rows)
    print("# VJ standard-library public API inventory")
    print()
    print(f"- Files scanned: {len({row[2] for row in rows})}")
    print(f"- Public exports: {len(rows)}")
    print(f"- Exports requiring contract review: {risk_count}")
    print()
    print("| Layer | Source | Line | Kind | Name | Review flags |")
    print("| --- | --- | ---: | --- | --- | --- |")
    print("- Provisional status: `review-required`, `canonical-candidate`, or `framework-candidate`;")
    print("  no row is marked canonical/deprecated/compatibility without owner review.")
    print()
    print("| Layer | Source | Line | Kind | Name | Initial status | Review flags |")
    print("| --- | --- | ---: | --- | --- | --- | --- |")
    for layer, line_number, path, kind, name, signature, risks, status in rows:
        if not risks:
            flags = ""
        else:
            flags = ", ".join(risks)
        print(f"| {layer} | `{path}` | {line_number} | {kind} | `{name}` | `{status}` | {flags} |")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
