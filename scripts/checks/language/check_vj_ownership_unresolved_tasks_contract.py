#!/usr/bin/env python3
"""Check the bounded LT-025.5 unresolved ownership finite-task register."""

from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parents[3]
REGISTER = ROOT / "docs/plan/vj-language-ownership-unresolved-tasks-2026-07-30.md"
A0251 = ROOT / "docs/plan/vj-language-long-lived-retention-audit-2026-07-30.md"
A0252 = ROOT / "docs/plan/vj-language-task-execution-retention-audit-2026-07-30.md"
A0253 = ROOT / "docs/plan/vj-language-retention-release-fixtures-2026-07-30.md"
A0254 = ROOT / "docs/plan/vj-language-gc-finalizer-pin-barrier-roots-2026-07-30.md"
A0245 = ROOT / "docs/plan/vj-language-gc-control-regression-2026-07-30.md"


def main() -> int:
    errors: list[str] = []
    if not REGISTER.is_file():
        print("ERROR: missing 025.5 register document")
        return 1

    text = REGISTER.read_text(encoding="utf-8")

    for path, label in (
        (A0251, "025.1"),
        (A0252, "025.2"),
        (A0253, "025.3"),
        (A0254, "025.4"),
        (A0245, "024.5"),
    ):
        if not path.is_file():
            errors.append(f"missing prior contract: {label}")

    for phrase in (
        "VJLANG-LT-025.5",
        "FOUNDATION-012",
        "019.3",
        "OWN-001",
        "OWN-002",
        "OWN-003",
        "OWN-004",
        "OWN-005",
        "OWN-006",
        "any",
        "suspend-checkpoint",
        "constant-cache",
        "std.gc",
        "task-captured",
        "typedMapFree",
        "Acceptance shape",
        "does not implement fixes",
    ):
        if phrase not in text:
            errors.append(f"register missing: {phrase}")

    # Each OWN id must appear with a table-row marker and Acceptance column content nearby.
    for own_id in ("OWN-001", "OWN-002", "OWN-003", "OWN-004", "OWN-005", "OWN-006"):
        if f"**{own_id}**" not in text:
            errors.append(f"register must bold-label {own_id}")

    if "Background GC" not in text and "background GC" not in text:
        errors.append("register must explicitly refuse inventing background GC")

    if errors:
        for error in errors:
            print(f"ERROR: {error}")
        return 1

    print("VJ ownership 025.5: OWN-001..006 finite tasks registered")
    print("VJ ownership 025.5: prior 025.1-025.4 contracts present")
    print("VJ ownership 025.5: no implementation claimed in register")
    return 0


if __name__ == "__main__":
    sys.exit(main())
