#!/usr/bin/env python3
"""
Lock the Stage 9 public-doc broken-link inventory to the current repo state.

This focused checker keeps the current inventory child executable by scanning
the public-facing docs surface and requiring the Stage 9 todo inventory block
to match the unresolved internal Markdown links exactly.
"""

from __future__ import annotations

from pathlib import Path
import re
import sys


INVENTORY_START = "<!-- release-public-doc-link-inventory:start -->"
INVENTORY_END = "<!-- release-public-doc-link-inventory:end -->"

PUBLIC_DOC_PATTERNS: tuple[str, ...] = (
    "README.md",
    "docs/guides/*.md",
    "docs/stages/README.md",
)

REQUIRED_TODO_LINES: tuple[str, ...] = (
    "- [x] inventory broken public-facing doc links",
    "- [x] repair remaining guide deep links to maintained reference, examples, testing, architecture, and tool-guide targets or archive the legacy references with no maintained destination",
    "Focused checker `scripts/checks/release/check_release_public_doc_link_inventory.py` plus `Makefile` target `check-release-public-doc-link-inventory` now scan the current public-doc surface and require this inventory block to match the unresolved internal Markdown links exactly, so the next child can fix or quarantine links from one explicit owner list instead of rediscovering them manually.",
)

REQUIRED_MAKE_LINES: tuple[str, ...] = (
    "check-release-public-doc-link-inventory:",
    "\t@python3 scripts/checks/release/check_release_public_doc_link_inventory.py",
)

LINK_RE = re.compile(r"(?<!\!)\[[^\]]+\]\(([^)]+)\)")


def looks_like_doc_link(target: str) -> bool:
    if re.fullmatch(r"[A-Za-z_][A-Za-z0-9_]*", target):
        return False
    return target.startswith("..") or "/" in target or "." in target


def normalize_target(raw_target: str) -> str:
    target = raw_target.strip()
    target = target.split(" ", 1)[0]
    target = target.split("#", 1)[0]
    if target.startswith("<") and target.endswith(">"):
        target = target[1:-1]
    return target


def iter_public_docs(repo_root: Path) -> list[Path]:
    files: list[Path] = []
    for pattern in PUBLIC_DOC_PATTERNS:
        files.extend(sorted(repo_root.glob(pattern)))
    return files


def collect_broken_links(repo_root: Path) -> list[str]:
    broken: set[str] = set()

    for file_path in iter_public_docs(repo_root):
        text = file_path.read_text(encoding="utf-8", errors="ignore")
        for raw_target in LINK_RE.findall(text):
            target = normalize_target(raw_target)
            if not target:
                continue
            if re.match(r"^(https?://|mailto:|ftp://)", target):
                continue
            if not looks_like_doc_link(target):
                continue

            if target.startswith("/"):
                resolved = Path(target)
            else:
                resolved = (file_path.parent / target).resolve()

            if resolved.exists():
                continue

            broken.add(f"{file_path.relative_to(repo_root).as_posix()} -> {target}")

    return sorted(broken)


def extract_inventory_entries(todo_text: str) -> list[str]:
    start = todo_text.find(INVENTORY_START)
    end = todo_text.find(INVENTORY_END)
    if start == -1 or end == -1 or end < start:
        raise ValueError("missing public-doc link inventory markers")

    block = todo_text[start + len(INVENTORY_START) : end]
    entries: list[str] = []
    for raw_line in block.splitlines():
        line = raw_line.strip()
        if not line or line.startswith("```"):
            continue
        entries.append(line)
    return entries


def fail(messages: list[str]) -> int:
    print("status=FAILED")
    for message in messages:
        print(message)
    return 1


def main() -> int:
    repo_root = Path(__file__).resolve().parents[3]
    todo_path = repo_root / "docs/stages/stage9-product-release-todo.md"
    makefile_path = repo_root / "Makefile"

    todo_text = todo_path.read_text(encoding="utf-8", errors="ignore")
    makefile_text = makefile_path.read_text(encoding="utf-8", errors="ignore")

    failures: list[str] = []

    for line in REQUIRED_MAKE_LINES:
        print(f"required_makefile={line}")
        if line not in makefile_text:
            failures.append(f"missing Makefile public-doc-link-inventory line: {line}")

    for line in REQUIRED_TODO_LINES:
        print(f"required_todo={line}")
        if line not in todo_text:
            failures.append(f"missing Stage 9 public-doc-link inventory line: {line}")

    try:
        doc_inventory = extract_inventory_entries(todo_text)
    except ValueError as exc:
        failures.append(str(exc))
        doc_inventory = []

    actual_inventory = collect_broken_links(repo_root)

    print(f"doc_inventory_count={len(doc_inventory)}")
    print(f"actual_inventory_count={len(actual_inventory)}")

    missing_from_doc = [entry for entry in actual_inventory if entry not in doc_inventory]
    stale_in_doc = [entry for entry in doc_inventory if entry not in actual_inventory]

    for entry in actual_inventory:
        print(f"actual_inventory={entry}")

    if missing_from_doc:
        failures.append("missing broken-link inventory entries in docs/stages/stage9-product-release-todo.md:")
        failures.extend(f"  {entry}" for entry in missing_from_doc)

    if stale_in_doc:
        failures.append("stale inventory entries still listed in docs/stages/stage9-product-release-todo.md:")
        failures.extend(f"  {entry}" for entry in stale_in_doc)

    if failures:
        return fail(failures)

    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
