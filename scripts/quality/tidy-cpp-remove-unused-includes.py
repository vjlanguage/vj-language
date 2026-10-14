#!/usr/bin/env python3
"""Safely remove only clang-tidy's explicit unused-include deletions."""

from __future__ import annotations

import json
import re
import subprocess
import tempfile
from pathlib import Path


ROOT = Path(__file__).resolve().parent.parent.parent
CLANG_TIDY = Path("/opt/homebrew/opt/llvm@18/bin/clang-tidy")
EMPTY_REPLACEMENT = {"''", '""', ""}
REPLACEMENT = re.compile(
    r"^\s*- FilePath: (.+)\n"
    r"\s+Offset: ['\"]?(\d+)['\"]?\n"
    r"\s+Length: ['\"]?(\d+)['\"]?\n"
    r"\s+ReplacementText: (.*)$",
    re.MULTILINE,
)


def project_files() -> list[str]:
    database = json.loads((ROOT / "compile_commands.json").read_text(encoding="utf-8"))
    return sorted(
        {
            entry["file"]
            for entry in database
            if entry["file"].endswith((".cpp", ".cc", ".cxx"))
            and "/src/vendor/" not in entry["file"]
            and "/third_party/" not in entry["file"]
        }
    )


def apply_deletions(fixes: Path) -> int:
    replacements: list[tuple[Path, int, int]] = []
    content = fixes.read_text(encoding="utf-8")
    for match in REPLACEMENT.finditer(content):
        replacement_text = match.group(4).strip()
        if replacement_text in EMPTY_REPLACEMENT:
            file_path = match.group(1).strip().strip("'\"")
            replacements.append((Path(file_path), int(match.group(2)), int(match.group(3))))

    changed = 0
    by_file: dict[Path, list[tuple[int, int]]] = {}
    for path, offset, length in replacements:
        by_file.setdefault(path, []).append((offset, length))
    for path, file_replacements in by_file.items():
        data = path.read_bytes()
        for offset, length in sorted(file_replacements, reverse=True):
            data = data[:offset] + data[offset + length :]
            changed += 1
        path.write_bytes(data)
    return changed


def main() -> int:
    if not CLANG_TIDY.is_file():
        raise SystemExit(f"clang-tidy not found: {CLANG_TIDY}")
    files = project_files()
    total = 0
    failures: list[str] = []
    with tempfile.TemporaryDirectory(prefix="vj-unused-includes-") as temp_dir:
        for index, source in enumerate(files, 1):
            fixes = Path(temp_dir) / f"fixes-{index}.yaml"
            result = subprocess.run(
                [
                    str(CLANG_TIDY),
                    "-p",
                    str(ROOT),
                    "--checks=-*,misc-include-cleaner",
                    "--export-fixes=" + str(fixes),
                    source,
                ],
                cwd=ROOT,
                text=True,
                stdout=subprocess.PIPE,
                stderr=subprocess.STDOUT,
                check=False,
            )
            if result.returncode != 0:
                failures.append(source)
                continue
            if fixes.is_file():
                total += apply_deletions(fixes)
            if index % 25 == 0 or index == len(files):
                print(f"Audited {index}/{len(files)} files; removed {total} unused includes")
    if failures:
        print(f"Skipped {len(failures)} files with compile diagnostics:")
        for source in failures:
            print(f"  {source}")
        return 1
    print(f"Removed {total} unused include declarations")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
