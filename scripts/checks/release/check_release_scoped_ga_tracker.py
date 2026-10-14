#!/usr/bin/env python3
"""
Keep the Stage 9 scoped GA P0/P1 tracker tied to the live launch-blocking
owner docs instead of the retired WEEK19 P0/P1 wording.
"""

from __future__ import annotations

from pathlib import Path
import re
import sys


REQUIRED_MAKEFILE_LINES: tuple[str, ...] = (
    "check-release-scoped-ga-tracker:",
    "\t@python3 scripts/checks/release/check_release_scoped_ga_tracker.py",
)

REQUIRED_RELEASE_LINES: tuple[str, ...] = (
    "## Scoped Stage 9 GA Tracker",
    "Use this section as the live Stage 9 replacement for the retired `WEEK19_ISSUE_TRIAGE.md` P0/P1 wording when the current candidate checklist asks for `Confirm zero open P0/P1 issues in the scoped release tracker`.",
    "For the current child `confirm zero open P0 issues in the scoped GA tracker`, `P0` means the still-open top-level launch-blocking bullets under `Still not launch-ready` in `docs/stages/stage9-ga-launch-gate.md`.",
    "The current scoped GA `P0` owner set is:",
    "As long as any scoped `P0` owner item above remains unchecked in `docs/stages/stage9-ga-launch-gate.md`, the candidate child `confirm zero open P0 issues in the scoped GA tracker` stays open.",
    "Do not count broader backlog polish, stress-only wishes, or post-GA work here; this scoped `P0` lane is only the current launch-blocking owner set above.",
    "For the current child `confirm zero open P1 issues in the scoped GA tracker`, `P1` means the still-open top-level GA-closing bullets under `## Final Launch Gate` in `docs/stages/stage9-ga-launch-gate.md`, excluding the tracker summary bullet `no open P0/P1 blockers remain for the scoped GA surface` itself.",
    "The current scoped GA `P1` owner set is:",
    "As long as any scoped `P1` owner item above remains unchecked in `docs/stages/stage9-ga-launch-gate.md`, the candidate child `confirm zero open P1 issues in the scoped GA tracker` stays open.",
    "Do not count the tracker summary bullet itself, broader backlog polish, stress-only wishes, or post-GA work here; this scoped `P1` lane is only the remaining live GA-closing owner set above.",
    "Run `make check-release-scoped-ga-tracker` after editing this section, `docs/stages/stage9-ga-launch-gate.md`, or `docs/stages/stage9-product-release-todo.md` so the scoped Stage 9 GA `P0/P1` tracker stays executable.",
)

REQUIRED_STAGE9_CHILD_TEXTS: tuple[str, ...] = (
    "confirm zero open P0 issues in the scoped GA tracker",
    "confirm zero open P1 issues in the scoped GA tracker",
)

STAGE9_PARENT_TEXT = "Confirm zero open P0/P1 issues in the scoped release tracker"
STAGE9_CHILD_P0_TEXT = "confirm zero open P0 issues in the scoped GA tracker"
STAGE9_CHILD_P1_TEXT = "confirm zero open P1 issues in the scoped GA tracker"
ZERO_OPEN_P0_RELEASE_LINE = "The scoped GA `P0` owner set is empty on the current commit."
ZERO_OPEN_P1_RELEASE_LINE = "The scoped GA `P1` owner set is empty on the current commit."
P1_TRACKER_SUMMARY_TEXT = "no open P0/P1 blockers remain for the scoped GA surface"


def stage9_checkbox_is_checked(stage9_text: str, checkbox_text: str, indent: int) -> bool:
    prefix = " " * indent
    pattern = rf"^{re.escape(prefix)}- \[x\] {re.escape(checkbox_text)}$"
    return re.search(pattern, stage9_text, re.MULTILINE) is not None

def parse_still_not_launch_ready_items(launch_gate_text: str) -> list[dict[str, object]]:
    items: list[dict[str, object]] = []
    in_section = False
    current_item: dict[str, object] | None = None
    for line in launch_gate_text.splitlines():
        if line.strip() == "Still not launch-ready:":
            in_section = True
            continue
        if in_section and line.startswith("## "):
            break
        if not in_section:
            continue
        top_level_match = re.match(r"^- \[([ x])\] (.+)$", line)
        if top_level_match:
            current_item = {
                "text": top_level_match.group(2),
                "is_closed": top_level_match.group(1) == "x",
                "children": [],
            }
            items.append(current_item)
            continue
        child_match = re.match(r"^  - \[([ x])\] (.+)$", line)
        if current_item is not None and child_match:
            children = current_item["children"]
            assert isinstance(children, list)
            children.append((child_match.group(2), child_match.group(1) == "x"))
    return items


def parse_release_owner_items(release_text: str) -> list[str]:
    items: list[str] = []
    in_section = False
    for line in release_text.splitlines():
        if line.strip() == "## Scoped Stage 9 GA Tracker":
            in_section = True
            continue
        if in_section and line.startswith("## "):
            break
        match = re.match(r"^- `(.+)`$", line)
        if in_section and match:
            items.append(match.group(1))
    return items


def parse_release_owner_items_by_lane(release_text: str) -> tuple[list[str], list[str]]:
    p0_items: list[str] = []
    p1_items: list[str] = []
    current_lane: str | None = None
    in_section = False
    for line in release_text.splitlines():
        if line.strip() == "## Scoped Stage 9 GA Tracker":
            in_section = True
            current_lane = None
            continue
        if in_section and line.startswith("## "):
            break
        if not in_section:
            continue
        if line.strip() == "The current scoped GA `P0` owner set is:":
            current_lane = "p0"
            continue
        if line.strip() == "The current scoped GA `P1` owner set is:":
            current_lane = "p1"
            continue
        match = re.match(r"^- `(.+)`$", line)
        if not match or current_lane is None:
            continue
        if current_lane == "p0":
            p0_items.append(match.group(1))
        else:
            p1_items.append(match.group(1))
    return p0_items, p1_items


def parse_final_launch_gate_items(launch_gate_text: str) -> list[dict[str, object]]:
    items: list[dict[str, object]] = []
    in_section = False
    current_item: dict[str, object] | None = None
    for line in launch_gate_text.splitlines():
        if line.strip() == "## Final Launch Gate":
            in_section = True
            continue
        if in_section and line.startswith("## "):
            break
        if not in_section:
            continue
        top_level_match = re.match(r"^- \[([ x])\] (.+)$", line)
        if top_level_match:
            current_item = {
                "text": top_level_match.group(2),
                "is_closed": top_level_match.group(1) == "x",
                "children": [],
            }
            items.append(current_item)
            continue
        child_match = re.match(r"^  - \[([ x])\] (.+)$", line)
        if current_item is not None and child_match:
            children = current_item["children"]
            assert isinstance(children, list)
            children.append((child_match.group(2), child_match.group(1) == "x"))
    return items


def fail(messages: list[str]) -> int:
    print("status=FAILED")
    for message in messages:
        print(message)
    return 1


def main() -> int:
    repo_root = Path(__file__).resolve().parents[3]
    makefile_text = (repo_root / "Makefile").read_text(encoding="utf-8", errors="ignore")
    release_text = (repo_root / "docs/project/RELEASE.md").read_text(encoding="utf-8", errors="ignore")
    stage9_text = (repo_root / "docs/stages/stage9-product-release-todo.md").read_text(
        encoding="utf-8", errors="ignore"
    )
    launch_gate_text = (repo_root / "docs/stages/stage9-ga-launch-gate.md").read_text(
        encoding="utf-8", errors="ignore"
    )

    failures: list[str] = []

    for line in REQUIRED_MAKEFILE_LINES:
        print(f"required_makefile={line}")
        if line not in makefile_text:
            failures.append(f"missing Makefile scoped GA tracker line: {line}")

    for line in REQUIRED_RELEASE_LINES:
        print(f"required_release={line}")
        if line not in release_text:
            failures.append(f"missing release scoped GA tracker line: {line}")

    for child_text in REQUIRED_STAGE9_CHILD_TEXTS:
        print(f"required_stage9_child={child_text}")
        if not re.search(rf"^  - \[[ x]\] {re.escape(child_text)}$", stage9_text, re.MULTILINE):
            failures.append(f"missing Stage 9 scoped GA tracker line: {child_text}")

    launch_gate_items = parse_still_not_launch_ready_items(launch_gate_text)
    final_launch_gate_items = parse_final_launch_gate_items(launch_gate_text)
    open_p0_items = [item["text"] for item in launch_gate_items if not bool(item["is_closed"])]
    open_p1_items = [
        item["text"]
        for item in final_launch_gate_items
        if not bool(item["is_closed"]) and str(item["text"]) != P1_TRACKER_SUMMARY_TEXT
    ]
    release_owner_p0_items, release_owner_p1_items = parse_release_owner_items_by_lane(release_text)

    for item in launch_gate_items:
        item_text = str(item["text"])
        is_closed = bool(item["is_closed"])
        gate_line = f"- [{'x' if is_closed else ' '}] {item_text}"
        print(f"scoped_p0_gate={gate_line}")
        children = item["children"]
        assert isinstance(children, list)
        if not is_closed and children and all(bool(is_child_closed) for _, is_child_closed in children):
            failures.append(
                "open scoped P0 owner has no remaining unchecked direct child checkbox: "
                f"{item_text}"
            )

    for item in final_launch_gate_items:
        item_text = str(item["text"])
        is_closed = bool(item["is_closed"])
        gate_line = f"- [{'x' if is_closed else ' '}] {item_text}"
        print(f"scoped_p1_gate={gate_line}")
        if item_text == P1_TRACKER_SUMMARY_TEXT:
            continue
        children = item["children"]
        assert isinstance(children, list)
        if not is_closed and children and all(bool(is_child_closed) for _, is_child_closed in children):
            failures.append(
                "open scoped P1 owner has no remaining unchecked direct child checkbox: "
                f"{item_text}"
            )

    if not open_p0_items:
        print(f"required_release_zero_state={ZERO_OPEN_P0_RELEASE_LINE}")
        if ZERO_OPEN_P0_RELEASE_LINE not in release_text:
            failures.append("missing zero-open scoped GA tracker release line")
        print(f"required_stage9_checked={STAGE9_CHILD_P0_TEXT}")
        if not stage9_checkbox_is_checked(stage9_text, STAGE9_CHILD_P0_TEXT, indent=2):
            failures.append(
                "scoped GA tracker zero-open P0 state requires the Stage 9 child to be checked: "
                f"{STAGE9_CHILD_P0_TEXT}"
            )

    if not open_p1_items:
        print(f"required_release_zero_state={ZERO_OPEN_P1_RELEASE_LINE}")
        if ZERO_OPEN_P1_RELEASE_LINE not in release_text:
            failures.append("missing zero-open scoped P1 tracker release line")
        print(f"required_stage9_checked={STAGE9_CHILD_P1_TEXT}")
        if not stage9_checkbox_is_checked(stage9_text, STAGE9_CHILD_P1_TEXT, indent=2):
            failures.append(
                "scoped GA tracker zero-open P1 state requires the Stage 9 child to be checked: "
                f"{STAGE9_CHILD_P1_TEXT}"
            )

    if not open_p0_items and not open_p1_items:
        print(f"required_stage9_checked={STAGE9_PARENT_TEXT}")
        if not stage9_checkbox_is_checked(stage9_text, STAGE9_PARENT_TEXT, indent=0):
            failures.append(
                "scoped GA tracker zero-open state requires the Stage 9 parent to be checked: "
                f"{STAGE9_PARENT_TEXT}"
            )

    expected_release_owner_items = [f"- `{item}`" for item in open_p0_items]
    for line in expected_release_owner_items:
        print(f"required_release_owner={line}")

    if release_owner_p0_items != open_p0_items:
        failures.append(
            "release scoped GA P0 owner list does not match the current open top-level `Still not launch-ready` bullets"
        )

    expected_release_owner_items = [f"- `{item}`" for item in open_p1_items]
    for line in expected_release_owner_items:
        print(f"required_release_owner={line}")

    if release_owner_p1_items != open_p1_items:
        failures.append(
            "release scoped GA P1 owner list does not match the current open top-level `Final Launch Gate` bullets"
        )

    if failures:
        return fail(failures)

    print(f"current_open_p0={len(open_p0_items)}")
    for item in open_p0_items:
        print(f"open_p0_item={item}")

    print(f"current_open_p1={len(open_p1_items)}")
    for item in open_p1_items:
        print(f"open_p1_item={item}")

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
