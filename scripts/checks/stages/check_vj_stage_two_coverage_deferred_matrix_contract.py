#!/usr/bin/env python3
"""Check the bounded LT-021.4 Stage Two coverage/deferred matrix."""

import re
from pathlib import Path
import sys


ROOT = Path(__file__).resolve().parents[3]
CONTRACT = ROOT / "docs/plan/vj-language-stage-two-coverage-deferred-matrix-2026-07-30.md"
STAGE_TWO_CONTRACTS = ROOT / "scripts/checks/stages/check_vj_stage_two_stdlib_contracts.py"
PRODUCT_USERS = ROOT / "scripts/checks/stages/check_vj_stage_two_product_users_vm_native.sh"
TOOLING = ROOT / "scripts/checks/stages/check_vj_stage_two_tooling_parity.sh"


def main() -> int:
    text = CONTRACT.read_text(encoding="utf-8")
    required = (
        "VJLANG-LT-021.4",
        "VJLANG-LT-021.5",
        "Covered (promoted Stage Two surface)",
        "Explicitly deferred (not Stage Two acceptance)",
        "| 011 |",
        "| 012 |",
        "| 013 |",
        "| 014 |",
        "| 015 |",
        "| 016 |",
        "| 017 |",
        "| 018 |",
        "| 019 |",
        "| 020 |",
        "check_vj_stage_two_stdlib_contracts.py",
        "check_vj_stage_two_product_users_vm_native.sh",
        "check_vj_stage_two_tooling_parity.sh",
        "Public `std.log` implementation",
        "Public `std.args`",
        "Public `std.fs` open file/dir handles",
        "PostgreSQL/MySQL",
        "TOML/YAML/INI",
        "IANA timezone database",
        "`async`/`await`",
        "no private duplicate libraries",
        "vj-language-stdlib-layering-deferred-triage-2026-07-30.md",
        "VJLANG-STDLIB-LAYER-002.1",
        "VJLANG-STDLIB-LAYER-002.2",
        "VJLANG-STDLIB-LAYER-002.3",
        "Driver SPI",
        "ecosystem",
        "check_vj_std_args_exit.sh",
        "check_vj_std_log.sh",
        "check_vj_std_fs_handles.sh",
    )
    missing = [phrase for phrase in required if phrase not in text]
    errors = [f"contract missing: {phrase}" for phrase in missing]

    for path, label in (
        (STAGE_TWO_CONTRACTS, "021.1 aggregate"),
        (PRODUCT_USERS, "021.2 aggregate"),
        (TOOLING, "021.3 aggregate"),
    ):
        if not path.is_file():
            errors.append(f"{label} missing: {path.name}")

    covered_ids = {
        m.group(1) for m in re.finditer(r"^\| (01[1-9]|020) \|", text, re.M)
    }
    expected = {f"{i:03d}" for i in range(11, 21)}
    if covered_ids != expected:
        errors.append(
            "covered owner rows incomplete: expected 011-020, got "
            + ",".join(sorted(covered_ids))
        )

    if "## Explicitly deferred" not in text:
        errors.append("deferred section missing")

    if errors:
        for error in errors:
            print(f"ERROR: {error}")
        return 1

    print("VJ Stage Two coverage: 011-020 covered rows recorded")
    print("VJ Stage Two coverage: std.args/std.log/fs-handles shipped; db drivers classified")
    print("VJ Stage Two coverage: async/await and std.config remain non-acceptance")
    return 0


if __name__ == "__main__":
    sys.exit(main())
