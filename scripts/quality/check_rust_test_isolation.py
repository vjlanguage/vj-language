#!/usr/bin/env python3
"""Require each Rust test entry point to run through the process isolator."""

from pathlib import Path
import re
import sys


ROOT = Path(__file__).resolve().parents[2]
TEST_MARKER = re.compile(r"(?m)^\s*#\[(tokio::)?test\]\s*$")
TEST_FUNCTION = re.compile(r"\b(?:async\s+)?fn\s+([A-Za-z_]\w*)\s*\(\s*\)\s*\{")
ISOLATION_CALL = re.compile(
    r"crate::isolate_(?:async_)?test!\s*\(|isolated_test_process::run\s*\("
)


def check_file(path: Path) -> tuple[int, list[str]]:
    source = path.read_text()
    failures = []
    count = 0

    for marker in TEST_MARKER.finditer(source):
        function = TEST_FUNCTION.search(source, marker.end(), marker.end() + 600)
        if function is None:
            failures.append(f"{path.relative_to(ROOT)}: test attribute has no simple function")
            continue

        count += 1
        body_start = function.end()
        body_prefix = source[body_start : body_start + 512]
        if ISOLATION_CALL.search(body_prefix) is None:
            name = function.group(1)
            failures.append(f"{path.relative_to(ROOT)}::{name}: missing process-isolation wrapper")

    return count, failures


def main() -> int:
    source_roots = (ROOT / "engine/src", ROOT / "engine/tests")
    test_files = sorted(
        path
        for source_root in source_roots
        for path in source_root.rglob("*.rs")
        if path.name != "isolated_test_process.rs"
    )

    total = 0
    failures = []
    for path in test_files:
        count, file_failures = check_file(path)
        total += count
        failures.extend(file_failures)

    integration_files = sorted((ROOT / "engine/tests").glob("*.rs"))
    missing_runner_modules = [
        str(path.relative_to(ROOT))
        for path in integration_files
        if TEST_MARKER.search(path.read_text())
        and '#[path = "../src/isolated_test_process.rs"]' not in path.read_text()
    ]
    failures.extend(
        f"{path}: integration test target does not include the isolated runner"
        for path in missing_runner_modules
    )

    runner_declarations = {
        ROOT / "engine/src/lib.rs": "mod isolated_test_process;",
        ROOT / "engine/src/main.rs": '#[path = "isolated_test_process.rs"]',
    }
    for source_file, declaration in runner_declarations.items():
        if declaration not in source_file.read_text():
            failures.append(f"{source_file.relative_to(ROOT)}: test target does not include the isolated runner")

    if failures:
        print("Rust test isolation check failed:")
        for failure in failures:
            print(f"  {failure}")
        return 1

    print(f"Rust test isolation check passed: {total} test entries use the process runner.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
