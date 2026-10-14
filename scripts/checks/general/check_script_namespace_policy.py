#!/usr/bin/env python3
"""Keep executable repository scripts below an explicit owner namespace."""

from pathlib import Path
import sys


def main() -> int:
    repo_root = Path(__file__).resolve().parents[3]
    scripts_root = repo_root / "scripts"
    allowed_root_files = {"README.md"}
    violations = sorted(
        path.relative_to(repo_root).as_posix()
        for path in scripts_root.iterdir()
        if path.is_file() and path.name not in allowed_root_files
    )
    if violations:
        print("status=FAILED")
        print("scripts root may contain only README.md; move executable files into an owner namespace:")
        for violation in violations:
            print(f"  {violation}")
        return 1
    print("status=OK")
    return 0


if __name__ == "__main__":
    sys.exit(main())
