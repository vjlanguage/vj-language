#!/usr/bin/env python3
"""
Verify the remaining stdlib snake_case compatibility-tail inventory.

Stage 9 needs the remaining stdlib compatibility aliases to stay explicit and
bounded until they are collapsed. This checker keeps the current file-level
inventory, the no-exemptions-yet post-RC decision, and the RC disposition
executable instead of leaving them as tribal memory.
"""

from __future__ import annotations

from dataclasses import dataclass
from pathlib import Path
import re
import sys


@dataclass(frozen=True)
class AliasInventory:
    alias_count: int
    rc_disposition: str
    marker: str
    note: str


EXPECTED_INVENTORY: dict[str, AliasInventory] = {}

SNAKE_CASE_EXPORT_RE = re.compile(
    r"^export func ([a-z0-9]+(?:_[a-z0-9]+)+)\(",
    re.MULTILINE,
)


def collect_alias_names(file_text: str) -> list[str]:
    return SNAKE_CASE_EXPORT_RE.findall(file_text)


def main() -> int:
    repo_root = Path(__file__).resolve().parents[3]
    stdlib_root = repo_root / "stdlib" / "std"
    contributing = repo_root / "docs" / "CONTRIBUTING.md"
    if not stdlib_root.is_dir():
        print("status=FAILED")
        print("missing directory: engine/vj/cpp/std")
        return 1
    if not contributing.is_file():
        print("status=FAILED")
        print("missing file: docs/CONTRIBUTING.md")
        return 1

    contributing_text = contributing.read_text(encoding="utf-8", errors="ignore")
    missing: list[str] = []
    unexpected_alias_files: list[str] = []
    total_aliases = 0

    required_heading = "#### Remaining stdlib `snake_case` collapse inventory"
    if required_heading not in contributing_text:
        missing.append(f"missing heading: {required_heading}")

    required_command_note = (
        "Run `make check-stdlib-snake-case-inventory` after editing any remaining "
        "legacy stdlib compatibility alias surface or its RC disposition."
    )
    if required_command_note not in contributing_text:
        missing.append("missing stdlib snake_case inventory command note")

    required_exemption_heading = "#### Post-RC stdlib compatibility-tail exemptions"
    if required_exemption_heading not in contributing_text:
        missing.append(f"missing heading: {required_exemption_heading}")

    required_none_line = "Current approved exemptions: none."
    if required_none_line not in contributing_text:
        missing.append("missing explicit no-exemptions decision")

    required_exemption_note = (
        "If any remaining stdlib compatibility tail is ever proposed to survive "
        "post-RC, add that exemption here explicitly and update the "
        "inventory/checker in the same change. Until then, every file listed "
        "above remains on the `collapse-before-RC` lane."
    )
    if required_exemption_note not in contributing_text:
        missing.append("missing post-RC exemption process note")

    for file_path in sorted(stdlib_root.glob("*.vj")):
        rel_path = file_path.relative_to(repo_root).as_posix()
        file_text = file_path.read_text(encoding="utf-8", errors="ignore")
        alias_names = collect_alias_names(file_text)
        if not alias_names:
            continue
        if rel_path not in EXPECTED_INVENTORY:
            unexpected_alias_files.append(rel_path)
            continue

        expected = EXPECTED_INVENTORY[rel_path]
        total_aliases += len(alias_names)

        print(f"alias_file={rel_path}")
        print(f"alias_count={len(alias_names)}")
        print(f"rc_disposition={expected.rc_disposition}")
        print(f"alias_names={','.join(alias_names)}")

        if expected.marker not in file_text:
            missing.append(f"missing marker in {rel_path}: {expected.marker}")
        if len(alias_names) != expected.alias_count:
            missing.append(
                f"alias count drift in {rel_path}: expected {expected.alias_count}, "
                f"found {len(alias_names)}"
            )
        if expected.rc_disposition != "`collapse-before-RC`":
            missing.append(
                f"unexpected post-RC stdlib disposition in checker inventory: "
                f"{rel_path} -> {expected.rc_disposition}"
            )

        expected_row = (
            f"| `{rel_path}` | {expected.alias_count} | "
            f"{expected.rc_disposition} | {expected.note} |"
        )
        if expected_row not in contributing_text:
            missing.append(f"missing inventory row: {expected_row}")

    for rel_path, expected in EXPECTED_INVENTORY.items():
        file_path = repo_root / rel_path
        if not file_path.is_file():
            missing.append(f"missing alias inventory file: {rel_path}")
            continue
        file_text = file_path.read_text(encoding='utf-8', errors='ignore')
        alias_names = collect_alias_names(file_text)
        if not alias_names:
            missing.append(f"expected snake_case aliases missing from {rel_path}")
        elif len(alias_names) != expected.alias_count:
            # Already reported above for present files, but keep the per-file pass explicit.
            pass

    if unexpected_alias_files:
        for rel_path in unexpected_alias_files:
            missing.append(
                "unexpected snake_case stdlib alias surface outside inventory: "
                f"{rel_path}"
            )

    print(f"inventory_files={len(EXPECTED_INVENTORY)}")
    print(f"inventory_total_aliases={total_aliases}")

    if missing:
        print("status=FAILED")
        for item in missing:
            print(item)
        return 1

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
