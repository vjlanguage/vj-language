#!/usr/bin/env python3
"""Validate that the L5 runtime matrix is complete and machine-readable."""

import csv
import pathlib
import re
import sys


EXPECTED = {f"L5-M{i:02d}" for i in range(1, 99)}
OPTIONAL_WINDOWS = {"L5-M91", "L5-M97"}
REQUIRED = {"id", "lane", "surface", "scenario", "expected", "evidence"}
WINDOWS_CI_DISABLED_MARKER = "# Windows L5 runtime gate disabled by policy."


def evidence_is_executable(evidence: str, row_id: str, root: pathlib.Path) -> bool:
    if evidence.startswith("test_l5_"):
        source = (root / "tests/runtime/test_l5.cpp").read_text(encoding="utf-8")
        escaped = re.escape(evidence)
        defined = re.search(rf"\bTEST\s*\(\s*{escaped}\s*\)", source)
        registered = re.search(rf"\bRUN_TEST\s*\(\s*{escaped}\s*\)", source)
        # The function name alone is too weak: several matrix rows may point
        # at one broad test. Each row therefore needs an explicit ownership
        # marker in that executable evidence source.
        owned = re.search(rf"L5 matrix ownership:.*\b{re.escape(row_id)}\b", source)
        if not (defined is not None and registered is not None and owned is not None):
            return False
        if row_id == "L5-M85":
            return ("VJ_L5_COOPERATIVE_WORKER_PATH" in source and
                    "Windows cooperative worker" in source)
        return True
    if evidence == "test-fuzz-l5":
        return ("test-fuzz-l5" in (root / "build.zig").read_text(encoding="utf-8") and
                (root / "tests/fuzz/fuzz_l5.cpp").is_file())
    if evidence == "test-fuzz-l5-libfuzzer":
        return ("test-fuzz-l5-libfuzzer" in (root / "build.zig").read_text(encoding="utf-8") and
                (root / "scripts/tests/test_vj_l5_libfuzzer.sh").is_file())
    if evidence == "test-l5-lsan":
        return ("test-l5-lsan" in (root / "build.zig").read_text(encoding="utf-8") and
                (root / "scripts/tests/test_vj_l5_lsan.sh").is_file())
    if evidence == "test-fuzz-l5-tsan-linux":
        return ((root / "scripts/tests/test_vj_l5_tsan_linux.sh").is_file() and
                "test-fuzz-l5-tsan-linux" in
                (root / "scripts/tests/test_vj_l5_tsan_linux.sh").read_text(encoding="utf-8"))
    if evidence == "test-fuzz-l5-tsan-macos":
        return ((root / "scripts/tests/test_vj_l5_tsan_macos.sh").is_file() and
                "test-fuzz-l5-tsan-macos" in
                (root / "scripts/tests/test_vj_l5_tsan_macos.sh").read_text(encoding="utf-8"))
    if evidence == "test-l5-windows-worker-build":
        return ((root / "scripts/checks/language/check_vj_l5_windows_worker_build.sh").is_file() and
                "l5_worker_only=true" in
                (root / "scripts/checks/language/check_vj_l5_windows_worker_build.sh").read_text(encoding="utf-8"))
    if evidence == "test-l5-windows-runtime-ci":
        workflow = (root / ".github/workflows/ci.yml").read_text(encoding="utf-8")
        if WINDOWS_CI_DISABLED_MARKER in workflow:
            return ("# l5-windows-runtime:" in workflow and
                    "# project explicitly re-adopts hosted Windows" in workflow)
        return ("l5-windows-runtime:" in workflow and
                "name: L5 Windows Runtime Gate" in workflow and
                "Run L5 native runtime suite (Windows)" in workflow and
                "if: runner.os == 'Windows'" in workflow and
                "zig build -Dl5_sanitizer_minimal=true test-l5 --summary all" in workflow and
                "Validate L5 scenario matrix (Windows)" in workflow and
                "Validate L5 scenario matrix and introspection security" in workflow and
                "python scripts/checks/language/check_vj_l5_scenario_matrix.py" in workflow and
                "python scripts/checks/language/check_vj_introspection_security.py" in workflow and
                workflow.count("submodules: recursive") >= 2 and
                workflow.count("bash scripts/build/release/build_vendor_archives.sh windows-x86_64") >= 2)
    return False


def main() -> int:
    path = pathlib.Path(__file__).parents[1] / "tests/runtime/l5_scenario_matrix.csv"
    root = path.parents[2]
    with path.open(newline="", encoding="utf-8") as stream:
        rows = list(csv.DictReader(stream))
    if not rows or set(rows[0]) != REQUIRED:
        raise SystemExit("L5 matrix header is incomplete")
    ids = [row["id"] for row in rows]
    if set(ids) != EXPECTED or len(ids) != len(set(ids)):
        raise SystemExit(f"L5 matrix IDs do not match {sorted(EXPECTED)}")
    if any(not all(row[field].strip() for field in REQUIRED) for row in rows):
        raise SystemExit("L5 matrix contains an empty field")
    if OPTIONAL_WINDOWS - set(ids):
        raise SystemExit("L5 matrix is missing an explicitly optional Windows row")
    workflow = (root / ".github/workflows/ci.yml").read_text(encoding="utf-8")
    if ("l5-posix-standard:" not in workflow or
            "name: L5 POSIX Standard (${{ matrix.os }})" not in workflow or
            "Run standard POSIX L5 suite" not in workflow or
            "Run standard POSIX L5 ASan/UBSan suite" not in workflow):
        raise SystemExit("L5 matrix has no independent standard POSIX CI gate")
    invalid_evidence = [row["id"] for row in rows
                        if not evidence_is_executable(row["evidence"].strip(), row["id"], path.parents[2])]
    if invalid_evidence:
        raise SystemExit(f"L5 matrix rows have no executable evidence: {invalid_evidence}")
    windows_state = ("disabled" if WINDOWS_CI_DISABLED_MARKER in workflow
                     else "optional")
    print(f"L5 scenario matrix: {len(rows)} rows validated; "
          f"{len(rows) - len(OPTIONAL_WINDOWS)} standard, "
          f"{len(OPTIONAL_WINDOWS)} Windows ({windows_state})")
    return 0


if __name__ == "__main__":
    sys.exit(main())
