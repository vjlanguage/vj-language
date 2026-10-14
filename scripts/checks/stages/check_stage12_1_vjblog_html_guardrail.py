#!/usr/bin/env python3
"""Detect inline first-party page/document HTML assembly in vjblog ownership layers."""

from __future__ import annotations

import re
import sys
from pathlib import Path


REPO_ROOT = Path(__file__).resolve().parents[3]
TARGET_FILES = (
    REPO_ROOT / "vjblog" / "src" / "admin",
    REPO_ROOT / "vjblog" / "src" / "public",
    REPO_ROOT / "vjblog" / "src" / "web",
)

TAG_STRING_RE = re.compile(r'["\'][^"\']*?<(?=[A-Za-z!/])[^"\']*["\']')
STRING_CONCAT_CALL_RE = re.compile(r"string\.concat\s*\(")
DIRECT_TAG_RETURN_RE = re.compile(r'^\s*(?:let\s+[A-Za-z_][A-Za-z0-9_]*\s*=|return\s+|[A-Za-z_][A-Za-z0-9_]*\s*=\s*)\s*["\']<(?=[A-Za-z!/])')
EXCEPTION_CATEGORIES = {
    "html escaping helpers": [
        "vjblog/src/htmlSupport.vj",
    ],
    "xml escaping helpers": [
        "vjblog/src/xmlSupport.vj",
    ],
    "markdown tag scanners": [
        "vjblog/src/services/markdownTagScanner.vj",
    ],
    "other non-page structural text transforms": [
        "vjblog/src/public/themeCssSupport.vj",
        "vjblog/src/public/postTocSupport.vj",
        "vjblog/src/services/markdownTemplateSupport.vj",
        "vjblog/src/services/markdownHtmlTaskLists.vj",
        "vjblog/src/services/markdownHtmlSliceSupport.vj",
        "vjblog/src/services/markdownHtmlAttributeSupport.vj",
        "vjblog/src/services/markdownHtmlHeadings.vj",
        "vjblog/src/services/markdownHtmlImages.vj",
        "vjblog/src/services/markdownHtmlAnchors.vj",
        "vjblog/src/services/markdownHtmlCleanup.vj",
        "vjblog/src/services/markdownHtmlStructure.vj",
        "vjblog/src/services/markdownHtmlContract.vj",
        "vjblog/src/admin/templateSupport.vj",
    ],
}

EXEMPT_FILES = {
    relative_path: category
    for category, files in EXCEPTION_CATEGORIES.items()
    for relative_path in files
}


def find_matching_paren(text: str, start: int) -> int:
    depth = 0
    in_single = False
    in_double = False
    escape = False
    for idx in range(start, len(text)):
        ch = text[idx]
        if escape:
            escape = False
            continue
        if ch == "\\" and (in_single or in_double):
            escape = True
            continue
        if not in_double and ch == "'" and not in_single:
            in_single = True
            continue
        if in_single:
            if ch == "'":
                in_single = False
            continue
        if not in_single and ch == '"' and not in_double:
            in_double = True
            continue
        if in_double:
            if ch == '"':
                in_double = False
            continue
        if ch == "(":
            depth += 1
        elif ch == ")":
            depth -= 1
            if depth == 0:
                return idx
    return -1


def scan_file(path: Path) -> list[tuple[int, str]]:
    text = path.read_text(encoding="utf-8")
    full_text = text
    issues: list[tuple[int, str]] = []
    relative = path.relative_to(REPO_ROOT).as_posix()

    # Keep direct async direct-html returns where inline html is built without concat.
    for lineno, line in enumerate(text.splitlines(), start=1):
        if TAG_STRING_RE.search(line) and (
            "string.concat(" in line
            or DIRECT_TAG_RETURN_RE.search(line)
            or re.match(r"^\s*[A-Za-z_][A-Za-z0-9_]*\s*=", line)
            or "return " in line
        ):
            issues.append((lineno, line.strip()))

    # Track string.concat call bodies for multiline call chains.
    pos = 0
    while True:
        match = STRING_CONCAT_CALL_RE.search(full_text, pos)
        if not match:
            break
        start = match.end() - 1
        end = find_matching_paren(full_text, start)
        if end < 0:
            break
        call_text = full_text[start : end + 1]
        match_tag = TAG_STRING_RE.search(call_text)
        if match_tag:
            rel_index = full_text[: start + match_tag.start() + 1].count("\n") + 1
            issues.append((rel_index, call_text.splitlines()[0].strip() if call_text else ""))
        pos = end + 1

    # Filter known non-page structural text-transform helpers.
    if relative in EXEMPT_FILES:
        return []
    deduped: list[tuple[int, str]] = []
    seen: set[tuple[int, str]] = set()
    for item in issues:
        if item not in seen:
            deduped.append(item)
            seen.add(item)
    return deduped


def collect_vj_files() -> list[Path]:
    files: list[Path] = []
    for root in TARGET_FILES:
        if not root.exists():
            continue
        files.extend(sorted(root.rglob("*.vj")))
    return files


def main() -> int:
    exceptions_report = ", ".join(
        f"{category}({len(paths)} owners)"
        for category, paths in EXCEPTION_CATEGORIES.items()
    )
    print(f"Allowed non-page guardrail exceptions: {exceptions_report}")
    failures: list[tuple[str, int, str]] = []
    for path in collect_vj_files():
        if not path.is_file():
            continue
        relative = path.relative_to(REPO_ROOT).as_posix()
        if relative in EXEMPT_FILES:
            continue
        for lineno, line in scan_file(path):
            failures.append((relative, lineno, line))

        if failures:
            for relative, lineno, line in failures:
                print(
                    f"blocked={relative}:{lineno}:inline-first-party-page-html-assembly "
                    f"exception-needed-for-non-page-structural-transform"
                )
                print(f"  snippet={line}")
            print(f"status=FAILED count={len(failures)}")
            print(
                "Allowed non-page structural transform owners remain documented in EXEMPT_FILES and must remain justified."
            )
            return 1

    print("status=OK no inline first-party page/document HTML assembly detected in admin/public/web .vj owners")
    print("Allowed non-page helpers:")
    for category in [
        "html escaping helpers",
        "xml escaping helpers",
        "markdown tag scanners",
        "other non-page structural text transforms",
    ]:
        print(f"  {category}:")
        for path in EXCEPTION_CATEGORIES[category]:
            print(f"    - {path}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
