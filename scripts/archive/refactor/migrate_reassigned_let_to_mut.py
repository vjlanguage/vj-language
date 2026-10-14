#!/usr/bin/env python3
"""Convert VJ let bindings that are reassigned in the same source file to mut."""

from __future__ import annotations

import re
import sys
from pathlib import Path

DECL = re.compile(r"^(?P<indent>\s*)let\s+(?P<name>[A-Za-z_][A-Za-z0-9_]*)\b", re.MULTILINE)
ASSIGN = re.compile(r"^\s*(?P<name>[A-Za-z_][A-Za-z0-9_]*)\s*=(?!=)", re.MULTILINE)


def migrate(path: Path) -> bool:
    source = path.read_text()
    assigned = {match.group("name") for match in ASSIGN.finditer(source)}
    replacements = {
        match.group(0): f"{match.group('indent')}mut {match.group('name')}"
        for match in DECL.finditer(source)
        if match.group("name") in assigned
    }
    updated = source
    for old, new in replacements.items():
        updated = updated.replace(old, new)
    if updated == source:
        return False
    path.write_text(updated)
    print(f"{path}: {len(replacements)} declaration(s)")
    return True


def main() -> int:
    roots = [Path(arg) for arg in sys.argv[1:]]
    if not roots:
        print("usage: migrate_reassigned_let_to_mut.py <file-or-directory> ...", file=sys.stderr)
        return 2
    changed = 0
    for root in roots:
        paths = [root] if root.is_file() else sorted(root.rglob("*.vj"))
        for path in paths:
            changed += migrate(path)
    return 0 if changed >= 0 else 1


if __name__ == "__main__":
    raise SystemExit(main())
