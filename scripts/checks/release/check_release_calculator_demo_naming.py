#!/usr/bin/env python3
"""
Lock the calculator demo onto a camelCase public example surface.

This Stage 9 checker proves that the public multi-file calculator demo no longer
teaches snake_case module filenames or print_* helper exports as the example
shape for VJ module-system guidance.
"""

from __future__ import annotations

from pathlib import Path
import sys


REQUIRED_MAKEFILE_LINES: tuple[str, ...] = (
    "check-release-calculator-demo-naming:",
    "\t@python3 scripts/checks/release/check_release_calculator_demo_naming.py",
)

FORBIDDEN_STRINGS_BY_FILE: dict[str, tuple[str, ...]] = {
    "examples/demos/calculator/main.vj": (
        "./math_ops",
        'from "./format"',
        "print_separator",
        "print_header",
        "print_result",
        "print_kv",
        "print_kv_str",
        "print_kv_float",
    ),
    "examples/demos/calculator/README.md": (
        "math_ops.vj",
        "format.vj",
        "./math_ops",
        'from "./format"',
        "print_separator",
        "print_header",
        "print_result",
        "print_kv",
        "print_kv_str",
        "print_kv_float",
    ),
    "examples/demos/calculator/web/index.html": (
        "math_ops.vj",
    ),
}

REQUIRED_STRINGS_BY_FILE: dict[str, tuple[str, ...]] = {
    "examples/demos/calculator/main.vj": (
        "./mathOps",
        "./formatHelpers",
        "printSeparator",
        "printHeader",
        "printResult",
        "printKv",
        "printKvStr",
        "printKvFloat",
    ),
    "examples/demos/calculator/README.md": (
        "mathOps.vj",
        "formatHelpers.vj",
        "./mathOps",
        "./formatHelpers",
        "printSeparator",
        "printHeader",
    ),
    "examples/demos/calculator/web/index.html": (
        "mathOps.vj",
    ),
}

REQUIRED_STAGE9_LINES: tuple[str, ...] = (
    "      - [x] calculator multi-file demo no longer presents `math_ops.vj`, `format.vj`, or `print_*` helper exports as the public module-system example shape",
    "      - [ ] remaining public examples/readmes do not point at inventory-listed non-GA snake_case helper/module paths as if they were GA example surfaces",
)


def main() -> int:
    repo_root = Path(__file__).resolve().parents[3]
    failures: list[str] = []

    makefile_text = (repo_root / "Makefile").read_text(encoding="utf-8", errors="ignore")
    release_text = (repo_root / "docs/project/RELEASE.md").read_text(encoding="utf-8", errors="ignore")
    contributing_text = (repo_root / "docs/CONTRIBUTING.md").read_text(encoding="utf-8", errors="ignore")
    stage9_text = (repo_root / "docs/stages/stage9-ga-launch-gate.md").read_text(
        encoding="utf-8", errors="ignore"
    )

    for line in REQUIRED_MAKEFILE_LINES:
        print(f"required_makefile={line}")
        if line not in makefile_text:
            failures.append(f"missing Makefile line: {line}")

    for rel_path in ("examples/demos/calculator/mathOps.vj", "examples/demos/calculator/formatHelpers.vj"):
        path = repo_root / rel_path
        print(f"required_file={rel_path}")
        if not path.is_file():
            failures.append(f"missing renamed calculator demo file: {rel_path}")

    for rel_path in ("examples/demos/calculator/mathOps.vj", "examples/demos/calculator/format.vj"):
        path = repo_root / rel_path
        print(f"removed_file={rel_path}")
        if path.exists():
            failures.append(f"legacy snake_case calculator demo file still exists: {rel_path}")

    for rel_path, forbidden_strings in FORBIDDEN_STRINGS_BY_FILE.items():
        text = (repo_root / rel_path).read_text(encoding="utf-8", errors="ignore")
        print(f"checked_forbidden={rel_path}")
        for forbidden in forbidden_strings:
            if forbidden in text:
                failures.append(f"legacy calculator demo naming still present in {rel_path}: {forbidden}")

    for rel_path, required_strings in REQUIRED_STRINGS_BY_FILE.items():
        text = (repo_root / rel_path).read_text(encoding="utf-8", errors="ignore")
        print(f"checked_required={rel_path}")
        for required in required_strings:
            if required not in text:
                failures.append(f"missing updated calculator demo naming in {rel_path}: {required}")

    for text_name, text in (("docs/project/RELEASE.md", release_text), ("docs/CONTRIBUTING.md", contributing_text)):
        print(f"checked_inventory_absence={text_name}")
        if "examples/demos/calculator/format.vj" in text:
            failures.append(f"legacy calculator demo inventory row still present in {text_name}")

    for line in REQUIRED_STAGE9_LINES:
        print(f"required_stage9={line}")
        if line not in stage9_text:
            failures.append(f"missing stage9 calculator demo naming line: {line}")

    if failures:
        print("status=FAILED")
        for failure in failures:
            print(failure)
        return 1

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
