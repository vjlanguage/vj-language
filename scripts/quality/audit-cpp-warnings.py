#!/usr/bin/env python3
"""Aggregate clang-tidy diagnostics for project-owned C/C++ translation units.

import os
The report deliberately excludes vendor and third_party paths and separates
raw diagnostics from unique source/check/line diagnostics.  clang-tidy also
prints the number of diagnostics produced while expanding system headers;
those summary lines are intentionally not counted here.
"""

from __future__ import annotations

import argparse
import json
import re
import shlex
import subprocess
from collections import Counter, defaultdict
from concurrent.futures import ThreadPoolExecutor, as_completed
from pathlib import Path


ROOT = Path(__file__).resolve().parent.parent.parent
CLANG_TIDY = os.environ.get("CLANG_TIDY", "/opt/homebrew/opt/llvm@18/bin/clang-tidy")
BUILD_PATH = Path(os.environ.get("CPP_AUDIT_BUILD_PATH", str(ROOT))).resolve()
EXTRA_ARGS = shlex.split(os.environ.get("CPP_AUDIT_EXTRA_ARGS", ""))
AUDIT_TIMEOUT_SECONDS = float(os.environ.get("CPP_WARNING_AUDIT_TIMEOUT", "120"))
REPORT_TOP_N = int(os.environ.get("CPP_AUDIT_TOP_N", "10"))
DIAGNOSTIC = re.compile(
    r"^(?P<path>.*?):(?P<line>\d+):(?P<column>\d+): "
    r"(?P<severity>warning|error): (?P<message>.*?) \[(?P<check>[^]]+)\]$"
)
EXCLUDED_PARTS = ("/vendor/", "/third_party/")


def is_project_path(path: str) -> bool:
    normalized = str(Path(path).resolve())
    return str(ROOT) in normalized and not any(part in normalized for part in EXCLUDED_PARTS)


def source_files(scopes: list[str]) -> list[str]:
    database = json.loads((BUILD_PATH / "compile_commands.json").read_text(encoding="utf-8"))
    scope_paths = [
        (ROOT / scope).resolve() if not Path(scope).is_absolute() else Path(scope).resolve()
        for scope in scopes
    ]

    def in_scope(path: str) -> bool:
        if not scope_paths:
            return True
        resolved = Path(path).resolve()
        return any(resolved == scope or scope in resolved.parents for scope in scope_paths)

    return sorted(
        {
            entry["file"]
            for entry in database
            if entry["file"].endswith((".cpp", ".cc", ".cxx"))
            and is_project_path(entry["file"])
            and in_scope(entry["file"])
        }
    )


def audit_file(path: str) -> tuple[str, list[dict[str, str]], bool, bool]:
    try:
        command = [CLANG_TIDY, "-p", str(BUILD_PATH), *EXTRA_ARGS]
        if FIX_MODE:
            command.extend(["--fix", "--fix-errors"])
        if CHECKS:
            command.append(f"-checks={CHECKS}")
        command.extend(["--quiet", path])
        result = subprocess.run(
            command,
            cwd=ROOT,
            text=True,
            stdout=subprocess.PIPE,
            stderr=subprocess.STDOUT,
            check=False,
            timeout=AUDIT_TIMEOUT_SECONDS,
        )
    except subprocess.TimeoutExpired:
        return path, [], False, True
    diagnostics: list[dict[str, str]] = []
    for line in result.stdout.splitlines():
        match = DIAGNOSTIC.match(line)
        if not match or not is_project_path(match.group("path")):
            continue
        diagnostics.append(match.groupdict())
    return path, diagnostics, result.returncode != 0 and "error:" in result.stdout, False


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--jobs", type=int, default=min(8, os.cpu_count() or 1))
    parser.add_argument(
        "--scope",
        action="append",
        default=[],
        help="limit the audit to a project-relative source directory; repeatable",
    )
    parser.add_argument(
        "--output",
        type=Path,
        default=ROOT / ".zig-cache" / "cpp-warning-audit.txt",
        help="write the summary to this file as well as stdout",
    )
    parser.add_argument(
        "--fix",
        action="store_true",
        help="apply clang-tidy fixes while auditing",
    )
    parser.add_argument(
        "--checks",
        default="",
        help="override checks for this run, for example '-*,readability-use-std-min-max'",
    )
    args = parser.parse_args()

    global FIX_MODE, CHECKS
    FIX_MODE = args.fix
    CHECKS = args.checks

    if not Path(CLANG_TIDY).is_file():
        raise SystemExit(f"clang-tidy not found: {CLANG_TIDY}")

    files = source_files(args.scope)
    diagnostics: list[tuple[str, dict[str, str]]] = []
    compile_errors: list[str] = []
    timeouts: list[str] = []
    with ThreadPoolExecutor(max_workers=max(1, args.jobs)) as pool:
        futures = [pool.submit(audit_file, path) for path in files]
        for index, future in enumerate(as_completed(futures), 1):
            path, file_diagnostics, has_compile_error, timed_out = future.result()
            diagnostics.extend((path, item) for item in file_diagnostics)
            if has_compile_error:
                compile_errors.append(path)
            if timed_out:
                timeouts.append(path)
            if index % 50 == 0 or index == len(files):
                print(f"scanned={index}/{len(files)}", flush=True)

    unique = {
        (path, item["line"], item["column"], item["check"], item["message"])
        for path, item in diagnostics
    }
    by_check = Counter(item["check"] for _, item in diagnostics)
    files_by_check: defaultdict[str, set[str]] = defaultdict(set)
    for path, item in diagnostics:
        files_by_check[item["check"]].add(path)

    report: list[str] = [
        f"project_translation_units={len(files)}",
        f"project_warning_total={len(diagnostics)}",
        f"project_warning_unique={len(unique)}",
        f"compile_error_translation_units={len(compile_errors)}",
        f"timeout_translation_units={len(timeouts)}",
        "category\twarnings\tfiles\tstrategy",
    ]
    strategies = {
        "misc-include-cleaner": "add direct owning headers; preserve C ABI headers",
        "readability-braces-around-statements": "safe automatic brace fix",
        "misc-const-correctness": "safe const propagation, then compile",
        "readability-implicit-bool-conversion": "explicit nullptr/function checks",
        "readability-function-size": "extract cohesive helpers; do not raise threshold",
        "clang-analyzer-core.NullDereference": "root-cause control-flow/dataflow fix",
        "cert-err34-c": "validated strtol/strtoul conversion",
        "bugprone-narrowing-conversions": "explicit range-preserving conversion",
    }
    for check, count in by_check.most_common():
        strategy = strategies.get(check, "inspect category and fix project code")
        report.append(f"{check}\t{count}\t{len(files_by_check[check])}\t{strategy}")
    report.append("top_files_by_category")
    category_file_counts: defaultdict[str, Counter[str]] = defaultdict(Counter)
    category_message_counts: defaultdict[str, Counter[str]] = defaultdict(Counter)
    for path, item in diagnostics:
        category_file_counts[item["check"]][path] += 1
        category_message_counts[item["check"]][item["message"]] += 1
    for check in by_check:
        for path, count in category_file_counts[check].most_common(REPORT_TOP_N):
            report.append(f"{check}\t{count}\t{path}")
    report.append("top_messages_by_category")
    for check in by_check:
        for message, count in category_message_counts[check].most_common(REPORT_TOP_N):
            report.append(f"{check}\t{count}\t{message}")
    if compile_errors:
        report.append("compile_error_files")
        report.extend(sorted(compile_errors))
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text("\n".join(report) + "\n", encoding="utf-8")
    print("\n".join(report))
    if timeouts:
        print("audit timeouts:")
        print("\n".join(sorted(timeouts)))
    return 0 if not compile_errors and not timeouts else 2


if __name__ == "__main__":
    raise SystemExit(main())
