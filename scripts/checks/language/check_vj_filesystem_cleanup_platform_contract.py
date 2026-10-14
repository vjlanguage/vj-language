#!/usr/bin/env python3
"""Check the bounded LT-011.4 cleanup and platform contract."""

from pathlib import Path
import sys


ROOT = Path(__file__).resolve().parents[3]
CONTRACT = ROOT / "docs/plan/vj-language-filesystem-cleanup-platform-contract-2026-07-29.md"


def main() -> int:
    text = CONTRACT.read_text(encoding="utf-8")
    required = (
        "VJLANG-LT-011.4",
        "new -> opening -> live -> closing -> closed",
        "fclose",
        "CloseHandle",
        "closedir",
        "FindClose",
        "copy/delete fallback",
        "crossDevice",
        "binary mode",
        "tempFile",
        "tempDir",
        "Finalization must not delete user files",
        "non-owner thread",
        "process-wide",
        "fsync",
        "portable result, error code, and ownership transition",
    )
    missing = [phrase for phrase in required if phrase not in text]
    if missing:
        for phrase in missing:
            print(f"ERROR: cleanup/platform contract is missing: {phrase}")
        return 1

    matrix_rows = sum(text.count(f"| {row} |") for row in (
        "separators", "text/file mode", "file close", "directory close",
        "rename", "permissions", "temporary file", "temporary directory",
        "symlink/type", "sharing/locking", "current directory",
    ))
    if matrix_rows < 10:
        print("ERROR: POSIX/Windows platform matrix is incomplete")
        return 1

    print("VJ filesystem cleanup: whole-file, handle, task, and shutdown lifecycles recorded")
    print("VJ filesystem platform: POSIX/Windows close, rename, permissions, temp, and cwd rules recorded")
    print("VJ filesystem cleanup: no hidden deletion, cross-device fallback, or durability claim recorded")
    return 0


if __name__ == "__main__":
    sys.exit(main())
