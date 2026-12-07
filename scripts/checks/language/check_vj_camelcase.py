#!/usr/bin/env python3
"""
Scan VJ source files for snake_case naming that conflicts with the camelCase-first
product policy.

Two modes are supported:

1. Repository scan mode (default)
   - Summarizes filename/function debt across stdlib/tests/examples.
2. Launch gate mode (`--scope launch-stdlib`)
   - Checks only the launch-critical stdlib surface.
   - Supports a baseline file so existing debt is frozen while new violations fail.
"""

from __future__ import annotations

import argparse
import json
import os
import re
import sys
from dataclasses import asdict
from dataclasses import dataclass
from pathlib import Path


DEFAULT_ROOTS = ("stdlib", "tests", "examples")
DEFAULT_EXCLUDE_PARTS = {
    "tests/debug/",
    "src/vendor/",
    "vendor/",
    "third_party/",
}
LAUNCH_STDLIB_ROOTS = ("engine/vj/rust/std",)
STAGE11_SCOPE_ROOTS: dict[str, tuple[str, ...]] = {
    "stdlib": ("engine/vj/rust/std",),
    "vjblog": ("vjblog/api.vj", "vjblog/config", "vjblog/src"),
    "examples": ("examples",),
}
STAGE11_SCOPE_ORDER = (
    "stdlib",
    "vjblog",
    "examples",
    "canonical-tests",
    "deferred-fixtures",
)
STAGE11_CANONICAL_MANIFEST = Path("scripts/loop/stage11_canonical_vj_usage_tests.txt")
STAGE11_DEFERRED_MANIFEST = Path("scripts/loop/stage11_deferred_vj_test_debt.txt")
STAGE11_ALLOWLIST = Path("scripts/loop/stage11_vj_camelcase_allowlist.txt")
STAGE11_DEBT_REPORT = Path("scripts/loop_runtime/stage11/remaining-debt-report.json")
FUNC_PATTERN = re.compile(r"\b(?:export\s+)?func\s+([A-Za-z][A-Za-z0-9_]*)\b")
EXPORT_FUNC_PATTERN = re.compile(r"^\s*export\s+func\s+([A-Za-z][A-Za-z0-9_]*)\b")
STRUCT_PATTERN = re.compile(r"\b(?:export\s+)?struct\s+([A-Za-z][A-Za-z0-9_]*)\b")
MODULE_PATTERN = re.compile(r"\b(?:pub\s+)?mod\s+([A-Za-z][A-Za-z0-9_]*)\b")
LEGACY_ALIAS_MARKER = "Legacy snake_case compatibility aliases"


@dataclass(frozen=True)
class Violation:
    kind: str
    path: str
    name: str = ""
    line: int = 0

    def baseline_key(self) -> str:
        if self.kind == "file":
            return f"file|{self.path}"
        if self.kind == "module":
            return f"module|{self.path}|{self.name}"
        return f"func|{self.path}|{self.name}"

    def display(self) -> str:
        if self.kind == "file":
            return self.path
        return f"{self.path}:{self.line}:{self.name}"


@dataclass
class ScanResult:
    files_total: int = 0
    files_with_underscore: int = 0
    funcs_total: int = 0
    funcs_with_underscore: int = 0
    modules_total: int = 0
    modules_with_underscore: int = 0
    structs_total: int = 0


def normalize_path(path: Path, repo_root: Path) -> str:
    return path.relative_to(repo_root).as_posix()


def is_excluded(path: str) -> bool:
    return any(part in path for part in DEFAULT_EXCLUDE_PARTS)


def should_scan_file(path: Path, repo_root: Path) -> bool:
    if path.suffix != ".vj":
        return False
    normalized = normalize_path(path, repo_root)
    return not is_excluded(normalized)


def iter_vj_files_under(root: Path, repo_root: Path) -> list[Path]:
    if not root.exists():
        return []
    if root.is_file():
        return [root] if should_scan_file(root, repo_root) else []
    return [
        path
        for path in sorted(root.rglob("*.vj"))
        if should_scan_file(path, repo_root)
    ]


def load_stage11_exact_manifest(repo_root: Path, manifest_rel: Path) -> list[Path]:
    manifest_path = repo_root / manifest_rel
    entries: list[Path] = []
    for raw_line in manifest_path.read_text(encoding="utf-8").splitlines():
        line = raw_line.strip()
        if not line or line.startswith("#"):
            continue
        candidate = repo_root / line
        if not candidate.is_file():
            raise ValueError(f"manifest entry does not exist: {line}")
        if not should_scan_file(candidate, repo_root):
            raise ValueError(f"manifest entry is not a scannable .vj file: {line}")
        entries.append(candidate)
    return entries


def load_stage11_deferred_manifest(repo_root: Path, manifest_rel: Path) -> list[Path]:
    manifest_path = repo_root / manifest_rel
    entries: dict[str, Path] = {}
    for raw_line in manifest_path.read_text(encoding="utf-8").splitlines():
        line = raw_line.strip()
        if not line or line.startswith("#"):
            continue
        parts = line.split("|", 2)
        if len(parts) != 3:
            raise ValueError(f"invalid deferred manifest entry: {line}")
        _bucket, kind, value = parts
        if kind == "file":
            candidate = repo_root / value
            if not candidate.is_file():
                raise ValueError(f"deferred file entry does not exist: {value}")
            if not should_scan_file(candidate, repo_root):
                raise ValueError(f"deferred file entry is not a scannable .vj file: {value}")
            entries[normalize_path(candidate, repo_root)] = candidate
            continue
        if kind == "glob":
            matches = [
                path
                for path in sorted(repo_root.glob(value))
                if path.is_file() and should_scan_file(path, repo_root)
            ]
            if not matches:
                raise ValueError(f"deferred glob matched no scannable .vj files: {value}")
            for match in matches:
                entries[normalize_path(match, repo_root)] = match
            continue
        raise ValueError(f"unsupported deferred manifest kind: {kind}")
    return list(entries.values())


def load_baseline(path: Path) -> set[str]:
    entries: set[str] = set()
    if not path.exists():
        return entries

    for raw_line in path.read_text(encoding="utf-8").splitlines():
        line = raw_line.strip()
        if not line or line.startswith("#"):
            continue
        entries.add(line)
    return entries


def write_baseline(path: Path, violations: list[Violation]) -> None:
    lines = [
        "# Auto-generated launch-scope camelCase baseline.",
        "# Existing entries are frozen debt; new entries should fail the gate.",
        "",
    ]
    for violation in sorted(violations, key=lambda item: item.baseline_key()):
        lines.append(violation.baseline_key())
    path.write_text("\n".join(lines) + "\n", encoding="utf-8")


def violation_to_dict(violation: Violation) -> dict[str, object]:
    return {
        "kind": violation.kind,
        "path": violation.path,
        "name": violation.name,
        "line": violation.line,
        "baseline_key": violation.baseline_key(),
    }


def scan_repo_file(
    path: Path,
    repo_root: Path,
    result: ScanResult,
    samples: dict[str, list[str]],
    sample_limit: int,
) -> None:
    result.files_total += 1
    rel_path = normalize_path(path, repo_root)
    if "_" in path.stem:
        result.files_with_underscore += 1
        if len(samples["file"]) < sample_limit:
            samples["file"].append(rel_path)

    try:
        text = path.read_text(encoding="utf-8", errors="ignore")
    except OSError as exc:
        print(f"warning: failed to read {rel_path}: {exc}", file=sys.stderr)
        return

    in_legacy_alias_section = False
    for lineno, line in enumerate(text.splitlines(), start=1):
        if LEGACY_ALIAS_MARKER in line:
            in_legacy_alias_section = True

        for match in FUNC_PATTERN.finditer(line):
            name = match.group(1)
            result.funcs_total += 1
            if "_" in name and not in_legacy_alias_section:
                result.funcs_with_underscore += 1
                if len(samples["func"]) < sample_limit:
                    samples["func"].append(f"{rel_path}:{lineno}:{name}")

        for match in MODULE_PATTERN.finditer(line):
            name = match.group(1)
            result.modules_total += 1
            if "_" in name:
                result.modules_with_underscore += 1
                if len(samples["module"]) < sample_limit:
                    samples["module"].append(f"{rel_path}:{lineno}:{name}")

        for _match in STRUCT_PATTERN.finditer(line):
            result.structs_total += 1


def scan_launch_stdlib(repo_root: Path) -> tuple[ScanResult, list[Violation]]:
    result = ScanResult()
    violations: list[Violation] = []

    for root_name in LAUNCH_STDLIB_ROOTS:
        root = repo_root / root_name
        if not root.exists():
            continue
        for path in sorted(root.rglob("*.vj")):
            if not should_scan_file(path, repo_root):
                continue

            result.files_total += 1
            rel_path = normalize_path(path, repo_root)
            if "_" in path.stem:
                result.files_with_underscore += 1
                violations.append(Violation(kind="file", path=rel_path))

            try:
                text = path.read_text(encoding="utf-8", errors="ignore")
            except OSError as exc:
                print(f"warning: failed to read {rel_path}: {exc}", file=sys.stderr)
                continue

            in_legacy_alias_section = False
            for lineno, line in enumerate(text.splitlines(), start=1):
                if LEGACY_ALIAS_MARKER in line:
                    in_legacy_alias_section = True

                export_match = EXPORT_FUNC_PATTERN.search(line)
                if export_match:
                    name = export_match.group(1)
                    result.funcs_total += 1
                    if "_" in name and not in_legacy_alias_section:
                        result.funcs_with_underscore += 1
                        violations.append(Violation(kind="func", path=rel_path, name=name, line=lineno))

                for _match in STRUCT_PATTERN.finditer(line):
                    result.structs_total += 1

                for module_match in MODULE_PATTERN.finditer(line):
                    name = module_match.group(1)
                    result.modules_total += 1
                    if "_" in name:
                        result.modules_with_underscore += 1
                        violations.append(Violation(kind="module", path=rel_path, name=name, line=lineno))

    return result, violations


def scan_stage11_whole_surface(
    repo_root: Path,
    sample_limit: int,
) -> tuple[ScanResult, dict[str, list[str]]]:
    return scan_stage11_scope(repo_root, "stage11-whole-surface", sample_limit)


def collect_stage11_scope_files(repo_root: Path, scope: str) -> dict[str, Path]:
    stage11_files: dict[str, Path] = {}

    if scope == "stage11-whole-surface":
        scope_names = STAGE11_SCOPE_ORDER
    else:
        scope_names = (scope,)

    for scope_name in scope_names:
        if scope_name in STAGE11_SCOPE_ROOTS:
            for root_name in STAGE11_SCOPE_ROOTS[scope_name]:
                for path in iter_vj_files_under(repo_root / root_name, repo_root):
                    stage11_files[normalize_path(path, repo_root)] = path
            continue

        if scope_name == "canonical-tests":
            for path in load_stage11_exact_manifest(repo_root, STAGE11_CANONICAL_MANIFEST):
                stage11_files[normalize_path(path, repo_root)] = path
            continue

        if scope_name == "deferred-fixtures":
            for path in load_stage11_deferred_manifest(repo_root, STAGE11_DEFERRED_MANIFEST):
                stage11_files[normalize_path(path, repo_root)] = path
            continue

        raise ValueError(f"unsupported Stage11 scope: {scope_name}")

    return stage11_files


def scan_stage11_scope(
    repo_root: Path,
    scope: str,
    sample_limit: int,
) -> tuple[ScanResult, dict[str, list[str]]]:
    result = ScanResult()
    samples: dict[str, list[str]] = {"file": [], "func": [], "module": []}
    stage11_files = collect_stage11_scope_files(repo_root, scope)

    for path in sorted(stage11_files.values(), key=lambda item: normalize_path(item, repo_root)):
        scan_repo_file(path, repo_root, result, samples, sample_limit)

    return result, samples


def collect_stage11_violations(repo_root: Path, scope: str) -> list[Violation]:
    violations: list[Violation] = []
    stage11_files = collect_stage11_scope_files(repo_root, scope)

    for path in sorted(stage11_files.values(), key=lambda item: normalize_path(item, repo_root)):
        rel_path = normalize_path(path, repo_root)
        if "_" in path.stem:
            violations.append(Violation(kind="file", path=rel_path))

        try:
            text = path.read_text(encoding="utf-8", errors="ignore")
        except OSError as exc:
            print(f"warning: failed to read {rel_path}: {exc}", file=sys.stderr)
            continue

        in_legacy_alias_section = False
        for lineno, line in enumerate(text.splitlines(), start=1):
            if LEGACY_ALIAS_MARKER in line:
                in_legacy_alias_section = True

            for match in FUNC_PATTERN.finditer(line):
                name = match.group(1)
                if "_" in name and not in_legacy_alias_section:
                    violations.append(
                        Violation(kind="func", path=rel_path, name=name, line=lineno)
                    )

            for match in MODULE_PATTERN.finditer(line):
                name = match.group(1)
                if "_" in name:
                    violations.append(
                        Violation(kind="module", path=rel_path, name=name, line=lineno)
                    )

    return violations


def build_stage11_scope_allowlist(repo_root: Path, scope: str) -> set[str]:
    allowlist = load_baseline(repo_root / STAGE11_ALLOWLIST)
    scope_names = STAGE11_SCOPE_ORDER if scope == "stage11-whole-surface" else (scope,)

    if "deferred-fixtures" in scope_names:
        for path in load_stage11_deferred_manifest(repo_root, STAGE11_DEFERRED_MANIFEST):
            rel_path = normalize_path(path, repo_root)
            allowlist.add(f"path|{rel_path}")

    return allowlist


def is_stage11_allowlisted(violation: Violation, allowlist_entries: set[str]) -> bool:
    return (
        violation.baseline_key() in allowlist_entries
        or f"path|{violation.path}" in allowlist_entries
    )


def run_repo_scan(repo_root: Path, sample_limit: int) -> int:
    result = ScanResult()
    samples: dict[str, list[str]] = {"file": [], "func": [], "module": []}

    for root_name in DEFAULT_ROOTS:
        root = repo_root / root_name
        if not root.exists():
            continue
        for dirpath, _dirnames, filenames in os.walk(root):
            for filename in filenames:
                path = Path(dirpath) / filename
                if should_scan_file(path, repo_root):
                    scan_repo_file(path, repo_root, result, samples, sample_limit)

    print("VJ camelCase scan")
    print(f"files_total={result.files_total}")
    print(f"files_with_underscore={result.files_with_underscore}")
    print(f"funcs_total={result.funcs_total}")
    print(f"funcs_with_underscore={result.funcs_with_underscore}")
    print(f"modules_total={result.modules_total}")
    print(f"modules_with_underscore={result.modules_with_underscore}")
    print(f"structs_total={result.structs_total}")

    if samples["file"]:
        print("\nfile_samples:")
        for sample in samples["file"]:
            print(sample)

    if samples["func"]:
        print("\nfunc_samples:")
        for sample in samples["func"]:
            print(sample)

    if samples["module"]:
        print("\nmodule_samples:")
        for sample in samples["module"]:
            print(sample)

    return 0


def run_launch_gate(
    repo_root: Path,
    baseline_path: Path | None,
    fail_on_new_violations: bool,
    write_baseline_path: Path | None,
) -> int:
    result, violations = scan_launch_stdlib(repo_root)
    baseline_entries = load_baseline(baseline_path) if baseline_path else set()
    new_violations = [
        violation for violation in violations if violation.baseline_key() not in baseline_entries
    ]

    print("VJ camelCase launch gate")
    print("scope=launch-stdlib")
    print(f"files_total={result.files_total}")
    print(f"files_with_underscore={result.files_with_underscore}")
    print(f"public_funcs_total={result.funcs_total}")
    print(f"public_funcs_with_underscore={result.funcs_with_underscore}")
    print(f"modules_total={result.modules_total}")
    print(f"modules_with_underscore={result.modules_with_underscore}")
    print(f"structs_total={result.structs_total}")
    print(f"baseline_entries={len(baseline_entries)}")
    print(f"new_violations={len(new_violations)}")

    if violations:
        print("\nremaining_debt_samples:")
        for violation in violations[:40]:
            print(violation.display())

    if new_violations:
        print("\nnew_violation_samples:")
        for violation in new_violations[:40]:
            print(violation.display())

    if write_baseline_path:
        write_baseline(write_baseline_path, violations)
        print(f"\nbaseline_written={write_baseline_path.as_posix()}")

    if fail_on_new_violations and new_violations:
        return 1
    return 0


def run_stage11_whole_surface_gate(repo_root: Path, sample_limit: int) -> int:
    return run_stage11_scope_gate(repo_root, "stage11-whole-surface", sample_limit)


def build_stage11_scope_report(
    repo_root: Path,
    scope: str,
    sample_limit: int,
) -> dict[str, object]:
    result, samples = scan_stage11_scope(repo_root, scope, sample_limit)
    violations = collect_stage11_violations(repo_root, scope)
    allowlist_entries = build_stage11_scope_allowlist(repo_root, scope)
    allowlisted_violations = [
        violation
        for violation in violations
        if is_stage11_allowlisted(violation, allowlist_entries)
    ]
    new_violations = [
        violation
        for violation in violations
        if not is_stage11_allowlisted(violation, allowlist_entries)
    ]
    tracked_surfaces = list(STAGE11_SCOPE_ORDER if scope == "stage11-whole-surface" else (scope,))

    report: dict[str, object] = {
        "scope": scope,
        "tracked_surfaces": tracked_surfaces,
        "summary": asdict(result),
        "debt_total": len(violations),
        "allowlist_entries": len(allowlist_entries),
        "allowlisted_violations": len(allowlisted_violations),
        "new_violations": len(new_violations),
        "sample_limit": sample_limit,
        "samples": samples,
        "violations": {
            "allowlisted": [violation_to_dict(violation) for violation in allowlisted_violations],
            "new": [violation_to_dict(violation) for violation in new_violations],
        },
    }

    if scope == "stage11-whole-surface":
        report["scopes"] = {
            scope_name: build_stage11_scope_report(repo_root, scope_name, sample_limit=0)
            for scope_name in STAGE11_SCOPE_ORDER
        }

    return report


def write_stage11_report(path: Path, report: dict[str, object]) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(json.dumps(report, indent=2, sort_keys=True) + "\n", encoding="utf-8")


def run_stage11_scope_gate(
    repo_root: Path,
    scope: str,
    sample_limit: int,
    write_report_path: Path | None = None,
) -> int:
    report = build_stage11_scope_report(repo_root, scope, sample_limit)
    result = ScanResult(**report["summary"])
    tracked_surfaces_list = report["tracked_surfaces"]
    allowlist_entries = int(report["allowlist_entries"])
    allowlisted_violations = int(report["allowlisted_violations"])
    new_violations = list(report["violations"]["new"])

    print("VJ camelCase Stage11 whole-surface gate")
    print(f"scope={scope}")
    tracked_surfaces = ",".join(tracked_surfaces_list)
    print(f"tracked_surfaces={tracked_surfaces}")
    print(f"files_total={result.files_total}")
    print(f"files_with_underscore={result.files_with_underscore}")
    print(f"funcs_total={result.funcs_total}")
    print(f"funcs_with_underscore={result.funcs_with_underscore}")
    print(f"modules_total={result.modules_total}")
    print(f"modules_with_underscore={result.modules_with_underscore}")
    print(f"structs_total={result.structs_total}")
    print(f"debt_total={report['debt_total']}")
    print(f"allowlist_entries={allowlist_entries}")
    print(f"allowlisted_violations={allowlisted_violations}")
    print(f"new_violations={len(new_violations)}")

    if scope == "stage11-whole-surface":
        print("\nscope_debt_totals:")
        scope_reports = report["scopes"]
        for scope_name in STAGE11_SCOPE_ORDER:
            scope_report = scope_reports[scope_name]
            print(
                f"{scope_name} debt_total={scope_report['debt_total']} "
                f"allowlisted_violations={scope_report['allowlisted_violations']} "
                f"new_violations={scope_report['new_violations']}"
            )

    samples = report["samples"]
    if samples["file"]:
        print("\nfile_samples:")
        for sample in samples["file"]:
            print(sample)

    if samples["func"]:
        print("\nfunc_samples:")
        for sample in samples["func"]:
            print(sample)

    if samples["module"]:
        print("\nmodule_samples:")
        for sample in samples["module"]:
            print(sample)

    if write_report_path:
        write_stage11_report(write_report_path, report)
        print(f"\nreport_written={write_report_path.as_posix()}")

    if new_violations:
        print("\nnew_violation_samples:")
        for violation in new_violations[:40]:
            display = violation["path"]
            if violation["kind"] != "file":
                display = f"{violation['path']}:{violation['line']}:{violation['name']}"
            print(display)
        return 1

    return 0


def main() -> int:
    parser = argparse.ArgumentParser(description="Scan VJ files for camelCase policy violations.")
    parser.add_argument("--sample-limit", type=int, default=20, help="Maximum samples to print per category.")
    parser.add_argument(
        "--scope",
        choices=(
            "repo",
            "launch-stdlib",
            "stage11-whole-surface",
            "stdlib",
            "vjblog",
            "examples",
            "canonical-tests",
            "deferred-fixtures",
        ),
        default="repo",
        help="Choose repository-wide scan mode or launch gate mode.",
    )
    parser.add_argument(
        "--baseline",
        type=Path,
        help="Baseline allowlist file for launch gate mode.",
    )
    parser.add_argument(
        "--write-baseline",
        type=Path,
        help="Write the current launch-scope violations to a baseline file.",
    )
    parser.add_argument(
        "--fail-on-new-violations",
        action="store_true",
        help="Exit non-zero when launch-gate violations are not present in the baseline.",
    )
    parser.add_argument(
        "--write-report",
        type=Path,
        help="Write a machine-readable JSON Stage11 debt report for the selected Stage11 scope.",
    )
    args = parser.parse_args()

    repo_root = Path.cwd()
    if args.scope == "launch-stdlib":
        if args.write_report:
            parser.error("--write-report is only supported for Stage11 scopes.")
        return run_launch_gate(
            repo_root=repo_root,
            baseline_path=args.baseline,
            fail_on_new_violations=args.fail_on_new_violations,
            write_baseline_path=args.write_baseline,
        )
    if args.scope == "stage11-whole-surface" or args.scope in STAGE11_SCOPE_ORDER:
        report_path = args.write_report
        if report_path is None and args.scope == "stage11-whole-surface":
            report_path = STAGE11_DEBT_REPORT
        return run_stage11_scope_gate(repo_root, args.scope, args.sample_limit, report_path)
    if args.write_report:
        parser.error("--write-report is only supported for Stage11 scopes.")
    return run_repo_scan(repo_root, args.sample_limit)


if __name__ == "__main__":
    raise SystemExit(main())
