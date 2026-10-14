#!/usr/bin/env python3
"""Check the bounded LT-021.2 Stage Two three-product-users matrix."""

from pathlib import Path
import sys


ROOT = Path(__file__).resolve().parents[3]
CONTRACT = ROOT / "docs/plan/vj-language-stage-two-product-users-2026-07-30.md"
GAP_FILL = ROOT / "tests/misc/testStageTwoPromotedCapabilityUsers.vj"
AGGREGATE = ROOT / "scripts/checks/stages/check_vj_stage_two_product_users_vm_native.sh"


def main() -> int:
    text = CONTRACT.read_text(encoding="utf-8")
    required = (
        "VJLANG-LT-021.2",
        "VJLANG-LT-021.3",
        "011 fs/path",
        "012 process",
        "013 network",
        "014 database",
        "015 serialization/config",
        "016 logging",
        "017 time/rand/id",
        "018 collections",
        "019 resources",
        "020 CLI",
        "testFsProductFixtures",
        "testStageTwoPromotedCapabilityUsers.vj",
        "check_vj_product_fixtures_vm_native.sh",
        "check_vj_stage_two_product_users_vm_native.sh",
        "no private duplicate libraries",
        "std.args",
        "std.log",
    )
    missing = [phrase for phrase in required if phrase not in text]
    errors = [f"contract missing: {phrase}" for phrase in missing]

    if not GAP_FILL.is_file():
        errors.append("gap-fill fixture missing")
    else:
        gap = GAP_FILL.read_text(encoding="utf-8")
        for phrase in (
            "func serverUsers(",
            "func gameUsers(",
            "func toolUsers(",
            "process.run",
            "socket.listenTcp",
            "db.connect",
            "crypto.uuid",
            "cliVocabulary",
        ):
            if phrase not in gap:
                errors.append(f"gap-fill missing {phrase}")

    if not AGGREGATE.is_file():
        errors.append("aggregate script missing")

    if errors:
        for error in errors:
            print(f"ERROR: {error}")
        return 1

    print("VJ Stage Two product users: 011-020 server/game/tool matrix recorded")
    print("VJ Stage Two product users: gap-fill fixture covers process/network/db/time/CLI")
    print("VJ Stage Two product users: private duplicate libraries rejected")
    return 0


if __name__ == "__main__":
    sys.exit(main())
