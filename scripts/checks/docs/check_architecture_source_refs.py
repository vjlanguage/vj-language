#!/usr/bin/env python3
"""Check explicit source-path references in maintained architecture documents."""

import re
import subprocess
import sys
from itertools import product
from pathlib import Path


SOURCE_REFERENCE = re.compile(
    r"`((?:src|engine|stdlib|build|tests|include|scripts|vjblog)/[^`\s]+)`"
)
HISTORICAL_SCOPE = re.compile(
    r"VJ-DOC-SCOPE:[^\n>]*\b(?:historical|retired)\b|Applicability:\s*Historical",
    re.I,
)


def source_path(reference: str) -> Path:
    value = reference.split("#", 1)[0].split("::", 1)[0]
    value = re.sub(r":\d+(?:-\d+)?$", "", value)
    extension = re.search(r"\.(?:h|hpp|c|cc|cpp|zig|rs|vj|py|js|mjs|ts)(?=:)", value)
    if extension:
        value = value[: extension.end()]
    return Path(value.rstrip(".,;:)"))


def expand_braces(pattern: str) -> list[str]:
    match = re.search(r"\{([^{}]+)\}", pattern)
    if not match:
        return [pattern]
    alternatives = match.group(1).split(",")
    return [
        expanded
        for alternative in alternatives
        for expanded in expand_braces(pattern[: match.start()] + alternative + pattern[match.end() :])
    ]


def reference_exists(root: Path, document: str, reference: str) -> bool:
    path = source_path(reference).as_posix()
    bases = [root]
    if document.startswith("vjblog/"):
        bases.append(root / "vjblog")
    return all(
        any(any(base.glob(pattern)) for base in bases)
        for pattern in expand_braces(path)
    )


def missing_references(root: Path, document: str, content: str) -> list[tuple[int, str]]:
    if HISTORICAL_SCOPE.search(content):
        return []

    missing = []
    for match in SOURCE_REFERENCE.finditer(content):
        reference = match.group(1)
        if not reference_exists(root, document, reference):
            line = content.count("\n", 0, match.start()) + 1
            missing.append((line, reference))
    return missing


def documents(root: Path) -> list[Path]:
    names = subprocess.check_output(
        ["git", "ls-files", "--cached", "--others", "--exclude-standard", "-z", "--", "*.md"],
        cwd=root,
    ).decode().split("\0")
    selected = []
    for name in names:
        if not name:
            continue
        path = Path(name)
        if not path.is_file() or {"evidence", "vendor", "third_party"} & set(path.parts):
            continue
        if (
            name.startswith(("docs/design/", "docs/specs/", "docs/reference/"))
            or re.search(r"architecture|specification|(?:^|/)specs?/", name, re.I)
        ):
            selected.append(path)
    return sorted(selected)


def main() -> int:
    root = Path(__file__).resolve().parents[3]
    failures = []
    for path in documents(root):
        content = (root / path).read_text(encoding="utf-8")
        failures.extend(
            (path, line, reference)
            for line, reference in missing_references(root, path.as_posix(), content)
        )
    if failures:
        for path, line, reference in failures:
            print(f"{path}:{line}: source reference does not exist: {reference}", file=sys.stderr)
        print(f"Found {len(failures)} stale source references.", file=sys.stderr)
        return 1
    print("Architecture source references passed.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
