#!/usr/bin/env python3
"""Validate the single one-point-per-module VJ GA progress ledger."""
from __future__ import annotations

import argparse
import hashlib
import json
import math
import re
import sys
from collections import Counter
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
if str(ROOT) not in sys.path:
    sys.path.insert(0, str(ROOT))
LEDGER = ROOT / "docs/plan/vj-ga-module-progress-2026-11-12.json"
FROZEN_MODULE_CATALOG_SIZE = 341
FROZEN_ROLLUP_CATALOG_SIZE = 7
FROZEN_CATALOG_ENTRY_COUNT = FROZEN_MODULE_CATALOG_SIZE + FROZEN_ROLLUP_CATALOG_SIZE
FOLLOWUP = ROOT / "docs/plan/metrics/vj-followup-granular-checkpoints-20261103.json"
RELEASE_GATES = ROOT / "docs/plan/vj-ga-cumulative-verified-progress-20261103.json"
CURRENT_RELEASE_INVENTORY = ROOT / "docs/plan/metrics/vj-ga-release-readiness-inventory-20261103-rc1.json"
HISTORICAL_SCORE = ROOT / "docs/plan/metrics/current-progress-canonical-20261101T149.json"
SCORE_DASHBOARD = ROOT / "docs/plan/vj-ga-progress-dashboard-2026-11-03.md"
SCORE_CONTROL = ROOT / "docs/plan/vj-ga-followup-progress-control-2026-11-03.md"
REMAINING_MODULES = ROOT / "docs/plan/vj-ga-remaining-modular-acceptance-2026-11-12.md"
FOLLOWUP_DASHBOARD = ROOT / "docs/plan/vj-ga-followup-granular-checkpoints-2026-11-03.md"
ACCEPTED_PREFIX = "accepted"
SCORE_BLOCK_START = "<!-- GA-MODULE-CURRENT-SCORE:BEGIN -->"
SCORE_BLOCK_END = "<!-- GA-MODULE-CURRENT-SCORE:END -->"
OPEN_MODULES_START = "<!-- GA-MODULE-OPEN:BEGIN -->"
OPEN_MODULES_END = "<!-- GA-MODULE-OPEN:END -->"
FAMILY_MODULES_START = "<!-- GA-MODULE-FAMILIES:BEGIN -->"
FAMILY_MODULES_END = "<!-- GA-MODULE-FAMILIES:END -->"
FOLLOWUP_SCORE_START = "<!-- GA-MODULE-FOLLOWUP-SCORE:BEGIN -->"
FOLLOWUP_SCORE_END = "<!-- GA-MODULE-FOLLOWUP-SCORE:END -->"

FAMILY_LABELS = {
    "vjblog-ga": "VJBlog acceptance",
    "followup-checkpoint": "Follow-up checkpoint",
    "release-gate": "Release gate",
    "p1-diagnostic": "P1 diagnostic",
    "p2-diagnostic": "P2 diagnostic",
    "p2-lifecycle": "P2 lifecycle",
    "p2-database-lifecycle": "P2 database lifecycle",
    "p2-cancellation-drain": "P2 cancellation and drain",
    "p2-warmed-jit": "P2 warmed JIT",
    "p2-memory-attribution": "P2 memory attribution",
    "p2-memory-reduction": "P2 memory reduction",
    "p2-performance": "P2 performance measurement",
    "p2-candidate-phase-attribution": "P2 candidate phase attribution",
    "p2-candidate-derivation-attribution": "P2 candidate derivation attribution",
    "p2-candidate-root-cause": "P2 candidate root cause",
    "p3-trace-lifecycle": "P3 trace lifecycle",
    "p3-trace-coverage": "P3 trace coverage",
    "p3-cross-lane-equivalence": "P3 cross-lane equivalence",
    "p3-trace-admission": "P3 trace admission",
    "ga-test-isolation": "GA test isolation",
    "p1-performance-measurement": "P1 performance measurement",
    "p1-native-ratio": "P1 native ratio",
    "p5-source-cold-correctness": "P5 source-cold correctness",
    "p5-source-cold-measurement": "P5 source-cold measurement",
}


def _score_line(ledger: dict[str, object]) -> str:
    overall = ledger.get("overall", {})
    return (
        f"**{overall.get('passed')}/{overall.get('total')} acceptance modules accepted "
        f"({overall.get('percent'):.2f}%).**"
    )


def _remaining_modules_score_block(ledger: dict[str, object]) -> str:
    families = ledger.get("families", {})
    family_totals = {
        name: family.get("total", 0) for name, family in families.items()
    }
    diagnostic_total = sum(
        family.get("total", 0)
        for name, family in families.items()
        if name.startswith("p1-") or name.startswith("p2-") or name.startswith("p3-")
    )
    overall = ledger.get("overall", {})
    other_module_total = overall.get("total", 0) - sum((
        family_totals.get("vjblog-ga", 0),
        family_totals.get("followup-checkpoint", 0),
        family_totals.get("release-gate", 0),
        diagnostic_total,
    ))
    other_module_text = (
        f", and {other_module_total} other independently scoped modules"
        if other_module_total else ""
    )
    return "\n".join((
        SCORE_BLOCK_START,
        f"The [master GA module ledger](vj-ga-module-progress-2026-11-12.json) remains the sole overall scoring source. Its {overall.get('total')} unique atomic module IDs cover {family_totals.get('vjblog-ga')} VJBlog acceptance modules, {family_totals.get('followup-checkpoint')} follow-up checkpoints, {family_totals.get('release-gate')} release-gate modules, {diagnostic_total} diagnostic, lifecycle, memory and performance-measurement modules{other_module_text}. Historical P1-P7 optimization rollups remain status-only provenance outside the score denominator; their former route and raw experiment trees are archived/purged (see [archive](archive/optimization-p1-p7/)). Active backend validation is tracked by the [runtime backend validation plan](vj-runtime-backend-validation-reset-2026-11-23.md). Every accepted atomic module adds exactly one cumulative point; later producer builds do not revoke prior scoped passes. Current module progress is **{overall.get('passed')}/{overall.get('total')} ({overall.get('percent'):.2f}%)**, with {overall.get('remaining')} atomic modules open. Family counts are views of this shared score, not parallel scores.",
        SCORE_BLOCK_END,
    ))


def _open_modules_table(ledger: dict[str, object]) -> str:
    rows = [
        OPEN_MODULES_START,
        "| Module | Family | Acceptance boundary |",
        "|---|---|---|",
    ]
    pending = sorted(
        (module for module in ledger.get("modules", []) if module.get("status") == "pending"),
        key=lambda module: (module.get("family", ""), module.get("moduleId", "")),
    )
    for module in pending:
        acceptance = str(module.get("acceptance", "")).replace("|", "\\|")
        rows.append(
            f"| `{module.get('moduleId')}` | {module.get('family')} | {acceptance} |"
        )
    rows.append(OPEN_MODULES_END)
    return "\n".join(rows)


def _family_modules_table(ledger: dict[str, object]) -> str:
    families = ledger.get("families", {})
    rows = [
        FAMILY_MODULES_START,
        "| Module family | Accepted modules | Share of family |",
        "|---|---:|---:|",
    ]
    for family, summary in sorted(families.items()):
        passed = int(summary.get("passed", 0))
        total = int(summary.get("total", 0))
        percent = 100 * passed / total if total else 0.0
        label = FAMILY_LABELS.get(family, family.replace("-", " ").capitalize())
        rows.append(f"| {label} | **{passed}/{total}** | {percent:.2f}% |")
    rows.append(FAMILY_MODULES_END)
    return "\n".join(rows)


def _followup_family_score_block(ledger: dict[str, object]) -> str:
    family = ledger.get("families", {}).get("followup-checkpoint", {})
    pending = sorted(
        str(module.get("moduleId"))
        for module in ledger.get("modules", [])
        if module.get("family") == "followup-checkpoint" and module.get("status") == "pending"
    )
    passed = int(family.get("passed", 0))
    total = int(family.get("total", 0))
    percent = 100 * passed / total if total else 0.0
    pending_text = ", ".join(f"`{module_id}`" for module_id in pending) or "none"
    return "\n".join((
        FOLLOWUP_SCORE_START,
        f"Current snapshot: {ledger.get('asOf')}. Follow-up modules accepted: **{passed}/{total} ({percent:.2f}%)**. "
        f"{len(pending)} modules remain open: {pending_text}.",
        "Each checkpoint is one row in the master GA module ledger and contributes one point when accepted. "
        "This family view is derived from those rows and is not a second overall score.",
        FOLLOWUP_SCORE_END,
    ))


def _has_duplicate_overall_score_row(text: str) -> bool:
    return re.search(
        r"^\|\s*Overall (?:accepted|acceptance) modules\s*\|",
        text,
        flags=re.MULTILINE,
    ) is not None


def _source_summary_errors(
    name: str, summary: dict[str, object], *, passed: int, total: int
) -> list[str]:
    """Require family source summaries to reconcile with their module rows."""
    errors: list[str] = []
    if summary.get("passed") != passed:
        errors.append(f"{name}: family passed count differs from its module rows")
    if summary.get("total") != total:
        errors.append(f"{name}: family denominator differs from its module catalog")
    if "percent" in summary:
        exact = 100 * passed / total if total else 0.0
        rounded = round(exact, 2)
        try:
            actual = float(summary["percent"])
        except (TypeError, ValueError):
            actual = math.nan
        if not math.isfinite(actual) or not (
            math.isclose(actual, exact, rel_tol=0, abs_tol=1e-9)
            or math.isclose(actual, rounded, rel_tol=0, abs_tol=1e-9)
        ):
            errors.append(f"{name}: family percentage differs from its module rows")
    return errors


def _shared_module_evidence_errors(modules: list[dict[str, object]]) -> list[str]:
    """Prevent one unscoped evidence artifact from scoring multiple modules."""
    evidence_owners: dict[str, dict[str, dict[str, object]]] = {}
    owned_roots: dict[str, dict[str, dict[str, object]]] = {}
    for module in modules:
        module_id = str(module.get("moduleId"))
        for key in ("receipt", "evidenceRoot", "isolatedEvidenceRoot"):
            ref = module.get(key)
            if isinstance(ref, str) and ref:
                owned_roots.setdefault(ref, {})[module_id] = module
        if not str(module.get("status", "")).startswith(ACCEPTED_PREFIX):
            continue
        evidence = module.get("evidence")
        refs = evidence if isinstance(evidence, list) else [evidence]
        for ref in refs:
            if isinstance(ref, str) and ref:
                evidence_owners.setdefault(ref, {})[module_id] = module

    errors: list[str] = []
    for ref, owner_map in owned_roots.items():
        owners = list(owner_map.values())
        if len(owners) > 1:
            ids = ", ".join(str(module.get("moduleId")) for module in owners)
            errors.append(f"module-owned {ref} is shared by scored modules {ids}")
    for ref, owner_map in evidence_owners.items():
        owners = list(owner_map.values())
        if len(owners) < 2:
            continue
        commands = [module.get("command") for module in owners]
        isolated_results = [
            any(isinstance(module.get(key), str) and module.get(key) for key in ("receipt", "evidenceRoot", "isolatedEvidenceRoot"))
            for module in owners
        ]
        if (
            all(isinstance(command, str) and command.strip() for command in commands)
            and len(set(commands)) == len(commands)
            and all(isolated_results)
        ):
            continue
        ids = ", ".join(str(module.get("moduleId")) for module in owners)
        errors.append(
            f"shared evidence {ref!r} cannot independently score modules {ids}; "
            "record distinct module-specific commands and module-owned receipts or evidence roots"
        )
    return errors


def _test_module_registrations(root: Path) -> tuple[set[str], dict[str, str], list[str]]:
    """Read isolated module registrations and directly named callbacks."""
    selectors: set[str] = set()
    callbacks: dict[str, str] = {}
    selector_owners: dict[tuple[Path, str], int] = {}
    callback_owners: dict[tuple[Path, str], list[str]] = {}
    registration_errors: list[str] = []
    selector_pattern = re.compile(
        r"\b(?:modules\.run|run_test_module)\s*\(\s*['\"]([^'\"]+)['\"]"
    )
    named_callback_pattern = re.compile(
        r"\b(?:modules\.run|run_test_module)\s*\(\s*['\"]([^'\"]+)['\"]\s*,\s*([A-Za-z_][A-Za-z0-9_]*)"
    )
    macro_pattern = re.compile(
        r"\bVJ_BASELINE_MODULE\s*\(\s*([A-Za-z_][A-Za-z0-9_]*)\b"
    )
    doctest_pattern = re.compile(r'\bTEST_CASE\s*\(\s*"([^"]+)"')
    for source_root in (root / "engine/cpp/tests", root / "tests"):
        if not source_root.is_dir():
            continue
        for path in source_root.rglob("*"):
            if not path.is_file() or path.suffix not in {".c", ".cc", ".cpp", ".h", ".hpp"}:
                continue
            try:
                text = path.read_text(encoding="utf-8")
            except (OSError, UnicodeError):
                continue
            relative_path = path.relative_to(root)
            for selector in selector_pattern.findall(text):
                selectors.add(selector)
                owner = (relative_path, selector)
                selector_owners[owner] = selector_owners.get(owner, 0) + 1
            if path.is_relative_to(root / "tests/doctest"):
                for selector in doctest_pattern.findall(text):
                    selectors.add(selector)
                    owner = (relative_path, selector)
                    selector_owners[owner] = selector_owners.get(owner, 0) + 1
            named_callbacks = named_callback_pattern.findall(text)
            callbacks.update(named_callbacks)
            for selector, callback in named_callbacks:
                callback_owners.setdefault((relative_path, callback), []).append(selector)
            macro_selectors = macro_pattern.findall(text)
            for selector in macro_selectors:
                selectors.add(selector)
                callbacks[selector] = selector
                owner = (relative_path, selector)
                selector_owners[owner] = selector_owners.get(owner, 0) + 1

    for (path, selector), count in selector_owners.items():
        if count > 1:
            registration_errors.append(
                f"{path}: test selector {selector!r} is registered {count} times; "
                "each module must select one callback"
            )
    for (path, callback), owners in callback_owners.items():
        if len(owners) > 1:
            registration_errors.append(
                f"{path}: test callback {callback!r} is shared by modules "
                f"{', '.join(repr(selector) for selector in owners)}"
            )
    return selectors, callbacks, registration_errors


def _shared_test_selector_errors(modules: list[dict[str, object]]) -> list[str]:
    """Require each executable GA module to have a current, unique selector."""
    selector_owners: dict[str, list[str]] = {}
    callback_owners: dict[str, list[str]] = {}
    selector_pattern = re.compile(
        r"(?<![A-Za-z0-9_-])VJ_GA_TEST_MODULE=([A-Za-z0-9_-]+)(?=$|[^A-Za-z0-9_-])|"
        r"(?<![A-Za-z0-9_-])--module\s+([A-Za-z0-9_-]+)(?=$|[^A-Za-z0-9_-])"
    )
    declared_selectors = {
        str(module["testModule"])
        for module in modules
        if isinstance(module.get("testModule"), str) and module["testModule"]
    }
    errors: list[str] = []
    registered_selectors: set[str] | None = None
    registered_callbacks: dict[str, str] = {}
    if declared_selectors:
        registered_selectors, registered_callbacks, registration_errors = _test_module_registrations(ROOT)
        errors.extend(registration_errors)
    for module in modules:
        expected_selector = module.get("testModule")
        command = module.get("command")
        family = str(module.get("family", ""))
        if (module.get("status") == "pending" and family.startswith(("p1-", "p2-", "p3-"))
                and not (isinstance(command, str) and command.strip())):
            errors.append(
                f"{module.get('moduleId')}: pending diagnostic module needs an executable isolated command"
            )
        if not isinstance(command, str):
            if isinstance(expected_selector, str) and expected_selector:
                errors.append(
                    f"module {module.get('moduleId')} declares test selector {expected_selector!r} "
                    "without a module-specific command"
                )
            continue
        is_cpp_module_runner = (
            "scripts/maintenance/vj_build.sh" in command
            and re.search(r"(?:^|\s)test-[A-Za-z0-9_-]+(?:\s|$)", command) is not None
        ) or re.search(r"(?:^|/)vj-[A-Za-z0-9_-]*-test(?:\s|$)", command) is not None
        if is_cpp_module_runner and not (isinstance(expected_selector, str) and expected_selector):
            errors.append(
                f"module {module.get('moduleId')} runs a C++ GA test without declaring its isolated testModule"
            )
        matches = selector_pattern.finditer(command)
        command_selectors = [next(group for group in match.groups() if group) for match in matches]
        if command_selectors:
            selector = command_selectors[0]
            if len(set(command_selectors)) > 1:
                errors.append(
                    f"module {module.get('moduleId')} command selects conflicting test modules "
                    f"{', '.join(repr(value) for value in command_selectors)}"
                )
            selector_owners.setdefault(selector, []).append(str(module.get("moduleId")))
            if isinstance(expected_selector, str) and expected_selector and selector != expected_selector:
                errors.append(
                    f"module {module.get('moduleId')} declares test selector {expected_selector!r} "
                    f"but its command selects {selector!r}"
                )
        elif isinstance(expected_selector, str) and expected_selector:
            errors.append(
                f"module {module.get('moduleId')} declares test selector {expected_selector!r} "
                "but its command has no isolated selector"
            )
        if (isinstance(expected_selector, str) and expected_selector
                and registered_selectors is not None and expected_selector not in registered_selectors):
            errors.append(
                f"module {module.get('moduleId')} test selector {expected_selector!r} "
                "has no current test-source registration"
            )
        elif isinstance(expected_selector, str) and expected_selector in registered_callbacks:
            callback_owners.setdefault(registered_callbacks[expected_selector], []).append(
                str(module.get("moduleId"))
            )
    errors.extend(
        f"test selector {selector!r} is shared by modules {', '.join(owners)}; "
        "each acceptance module needs its own selector"
        for selector, owners in selector_owners.items()
        if len(owners) > 1
    )
    errors.extend(
        f"test callback {callback!r} is shared by modules {', '.join(owners)}; "
        "each acceptance module needs its own test function"
        for callback, owners in callback_owners.items()
        if len(owners) > 1
    )
    return errors


def _test_module_receipt_errors(modules: list[dict[str, object]]) -> list[str]:
    """Keep a scored test selector and its retained execution receipt aligned."""
    errors: list[str] = []
    selector_pattern = re.compile(
        r"(?<![A-Za-z0-9_-])VJ_GA_TEST_MODULE=([A-Za-z0-9_-]+)(?=$|[^A-Za-z0-9_-])|"
        r"(?<![A-Za-z0-9_-])--module\s+([A-Za-z0-9_-]+)(?=$|[^A-Za-z0-9_-])"
    )
    for module in modules:
        expected = module.get("testModule")
        if not isinstance(expected, str) or not expected:
            continue
        receipt_ref = module.get("receipt")
        if not isinstance(receipt_ref, str) or not receipt_ref:
            continue
        path = ROOT / receipt_ref
        if not path.is_file():
            continue
        try:
            receipt = json.loads(path.read_text(encoding="utf-8"))
        except (OSError, json.JSONDecodeError):
            continue
        if receipt.get("schema") != "vj.ga.module-receipt.v1":
            continue
        actual = receipt.get("testModule")
        if actual is not None and actual != expected:
            errors.append(
                f"module {module.get('moduleId')} test selector {expected!r} "
                f"differs from receipt selector {actual!r}"
            )
        receipt_command = receipt.get("command")
        if isinstance(receipt_command, dict):
            receipt_command = receipt_command.get("value")
        if isinstance(receipt_command, str):
            selected = [next(group for group in match.groups() if group)
                        for match in selector_pattern.finditer(receipt_command)]
            if selected != [expected]:
                errors.append(
                    f"module {module.get('moduleId')} receipt command does not select "
                    f"its sole test module {expected!r}"
                )
    return errors


def _scored_refresh_errors(modules: list[dict[str, object]]) -> list[str]:
    """Keep a receipt's zero-credit refresh within its original module."""
    errors: list[str] = []
    for module in modules:
        if not str(module.get("status", "")).startswith(ACCEPTED_PREFIX):
            continue
        reference = module.get("receipt") or module.get("evidence")
        if not isinstance(reference, str) or not reference.endswith(".json"):
            continue
        path = ROOT / reference
        if not path.is_file():
            continue
        receipt = json.loads(path.read_text(encoding="utf-8"))
        if receipt.get("schema") not in {"vj.ga.module-receipt.v1", "vj.ga-module-receipt.v1"}:
            continue
        if (receipt.get("scoreIncrement") == 0
                or receipt.get("additionalScorePoint") is False
                or receipt.get("relatedScoredModuleId")):
            errors.append(
                f"{module.get('moduleId')}: a zero-credit refresh receipt cannot add a module point"
            )
    return errors


def _target_policy_errors(modules: list[dict[str, object]]) -> list[str]:
    """Keep x86 modules correctness-only; performance qualification is ARM64-only."""
    errors: list[str] = []
    performance_families = {
        "p1-performance-measurement",
        "p1-native-ratio",
        "p2-performance",
    }
    performance_terms = re.compile(
        r"\b(performance|speedup|latency|throughput|node ratio|"
        r"confidence interval|p95|p99)\b",
        re.IGNORECASE,
    )
    for module in modules:
        target = " ".join(str(module.get(key, "")) for key in ("target", "targetIdentity"))
        if not re.search(r"\b(?:x86_64|x86|intel)\b", target, re.IGNORECASE):
            continue
        acceptance = str(module.get("acceptance", ""))
        if module.get("family") in performance_families or performance_terms.search(acceptance):
            errors.append(
                f"{module.get('moduleId')}: x86/Intel modules are correctness-only; "
                "performance qualification requires native ARM64"
            )
    return errors


def _score_view_errors(ledger: dict[str, object]) -> list[str]:
    errors: list[str] = []
    expected_line = _score_line(ledger)
    for path in (SCORE_DASHBOARD, SCORE_CONTROL):
        text = path.read_text(encoding="utf-8")
        opening = "\n".join(text.splitlines()[:15])
        if expected_line not in opening:
            errors.append(f"{path.relative_to(ROOT)}: current score view is stale")
        if _has_duplicate_overall_score_row(text):
            errors.append(f"{path.relative_to(ROOT)}: duplicate overall score row bypasses the master ledger view")
        family_marker = re.escape(FAMILY_MODULES_START) + r".*?" + re.escape(FAMILY_MODULES_END)
        family_matches = list(re.finditer(family_marker, text, flags=re.DOTALL))
        if len(family_matches) != 1 or family_matches[0].group(0) != _family_modules_table(ledger):
            errors.append(f"{path.relative_to(ROOT)}: current module-family view is stale")
        if "| Family or status view | Latest value |" in text:
            errors.append(f"{path.relative_to(ROOT)}: legacy hand-maintained family score table remains")

    text = REMAINING_MODULES.read_text(encoding="utf-8")
    marker = re.escape(SCORE_BLOCK_START) + r".*?" + re.escape(SCORE_BLOCK_END)
    match = re.search(marker, text, flags=re.DOTALL)
    if match is None or match.group(0) != _remaining_modules_score_block(ledger):
        errors.append(f"{REMAINING_MODULES.relative_to(ROOT)}: current score view is stale")
    open_marker = re.escape(OPEN_MODULES_START) + r".*?" + re.escape(OPEN_MODULES_END)
    open_match = re.search(open_marker, text, flags=re.DOTALL)
    if open_match is None or open_match.group(0) != _open_modules_table(ledger):
        errors.append(f"{REMAINING_MODULES.relative_to(ROOT)}: remaining module table is stale")

    text = FOLLOWUP_DASHBOARD.read_text(encoding="utf-8")
    followup_marker = re.escape(FOLLOWUP_SCORE_START) + r".*?" + re.escape(FOLLOWUP_SCORE_END)
    followup_match = re.search(followup_marker, text, flags=re.DOTALL)
    if followup_match is None or followup_match.group(0) != _followup_family_score_block(ledger):
        errors.append(f"{FOLLOWUP_DASHBOARD.relative_to(ROOT)}: current follow-up score view is stale")
    return errors


def _refresh_score_views(ledger: dict[str, object]) -> None:
    expected_line = _score_line(ledger)
    score_pattern = re.compile(r"\*\*\d+/\d+ acceptance modules accepted \(\d+\.\d+%\)\.\*\*")
    for path in (SCORE_DASHBOARD, SCORE_CONTROL):
        text = path.read_text(encoding="utf-8")
        updated, replacements = score_pattern.subn(expected_line, text, count=1)
        if replacements != 1:
            raise ValueError(f"{path.relative_to(ROOT)}: could not find the current score line")
        family_marker = re.escape(FAMILY_MODULES_START) + r".*?" + re.escape(FAMILY_MODULES_END)
        updated, family_replacements = re.subn(
            family_marker,
            lambda _: _family_modules_table(ledger),
            updated,
            count=1,
            flags=re.DOTALL,
        )
        if family_replacements != 1:
            raise ValueError(f"{path.relative_to(ROOT)}: module-family summary markers are missing")
        path.write_text(updated, encoding="utf-8")

    text = REMAINING_MODULES.read_text(encoding="utf-8")
    marker = re.escape(SCORE_BLOCK_START) + r".*?" + re.escape(SCORE_BLOCK_END)
    updated, replacements = re.subn(
        marker,
        lambda _: _remaining_modules_score_block(ledger),
        text,
        count=1,
        flags=re.DOTALL,
    )
    if replacements != 1:
        raise ValueError(f"{REMAINING_MODULES.relative_to(ROOT)}: current score block markers are missing")
    open_marker = re.escape(OPEN_MODULES_START) + r".*?" + re.escape(OPEN_MODULES_END)
    updated, replacements = re.subn(
        open_marker,
        lambda _: _open_modules_table(ledger),
        updated,
        count=1,
        flags=re.DOTALL,
    )
    if replacements != 1:
        raise ValueError(f"{REMAINING_MODULES.relative_to(ROOT)}: open module table markers are missing")
    REMAINING_MODULES.write_text(updated, encoding="utf-8")

    text = FOLLOWUP_DASHBOARD.read_text(encoding="utf-8")
    followup_marker = re.escape(FOLLOWUP_SCORE_START) + r".*?" + re.escape(FOLLOWUP_SCORE_END)
    updated, replacements = re.subn(
        followup_marker,
        lambda _: _followup_family_score_block(ledger),
        text,
        count=1,
        flags=re.DOTALL,
    )
    if replacements != 1:
        raise ValueError(f"{FOLLOWUP_DASHBOARD.relative_to(ROOT)}: current follow-up score markers are missing")
    FOLLOWUP_DASHBOARD.write_text(updated, encoding="utf-8")


def _vjblog_receipt_path(runner: object, module_id: str, identity: str, producer: str) -> Path:
    fingerprint = runner.module_fingerprint(module_id)
    receipt = runner.receipt_path(module_id, identity, producer, fingerprint)
    if receipt.is_file() or module_id not in runner.SERVER_SOURCE_MODULES:
        return receipt
    legacy = runner.receipt_path(
        module_id, identity, producer, runner.legacy_server_module_fingerprint(module_id)
    )
    return legacy if legacy.is_file() else receipt


def _historical_vjblog_receipt(
    runner: object, module_id: str, identity: str
) -> tuple[Path, dict[str, object]] | None:
    """Find the newest passing receipt for this module and target, independent of producer."""
    target_key = identity.replace("/", "--")
    root = runner.EVIDENCE / "receipts" / target_key
    candidates = sorted(
        root.glob(f"*/*/{module_id}.json"),
        key=lambda path: path.stat().st_mtime_ns,
        reverse=True,
    ) if root.is_dir() else []
    for path in candidates:
        try:
            payload = json.loads(path.read_text(encoding="utf-8"))
        except (OSError, ValueError):
            continue
        producer = payload.get("producerSha256")
        fingerprint = payload.get("moduleSourceFingerprint")
        evidence = payload.get("evidence")
        try:
            evidence_path = Path(evidence).resolve()
            evidence_path.relative_to(ROOT)
        except (TypeError, ValueError):
            continue
        if (
            payload.get("schema") != "vjblog-ga-module-result/v1"
            or payload.get("runnerContractVersion") != runner.RUNNER_CONTRACT_VERSION
            or payload.get("module") != module_id
            or payload.get("status") != "passed"
            or payload.get("exitCode") != 0
            or payload.get("targetIdentity") != identity
            or (producer is not None and not re.fullmatch(r"[0-9a-f]{64}", str(producer)))
            or not isinstance(fingerprint, str)
            or not re.fullmatch(r"[0-9a-f]{64}", fingerprint)
            or path.resolve() != runner.receipt_path(module_id, identity, producer, fingerprint).resolve()
            or not evidence_path.is_dir()
        ):
            continue
        return path, payload
    return None


def _sync_vjblog_rows(ledger: dict[str, object]) -> None:
    """Keep earned module points cumulative using their own receipts."""
    from scripts.checks.product.vjblog import run_ga_module as runner

    try:
        artifact_root = runner.artifact_root(build=False)
    except RuntimeError:
        artifact_root = None

    for row in ledger.get("modules", []):
        if row.get("family") != "vjblog-ga":
            continue
        row.pop("currentProducerStatus", None)
        module_id = row["moduleId"].removeprefix("vjb:")
        identity, producer = runner.module_identity(module_id, artifact_root)
        receipt = _vjblog_receipt_path(runner, module_id, identity, producer)
        current_pass = runner.receipt_is_current(module_id, identity, producer)
        scoped_receipt = None
        if current_pass:
            payload = json.loads(receipt.read_text(encoding="utf-8"))
        else:
            scoped_receipt = _historical_vjblog_receipt(runner, module_id, identity)
            if scoped_receipt:
                receipt, payload = scoped_receipt
            elif row.get("status", "pending").startswith(ACCEPTED_PREFIX):
                # Preserve the prior scored row so validation reports missing evidence
                # rather than silently revoking a point.
                continue
            else:
                row["status"] = "pending"
                row["evidenceRoot"] = "docs/plan/evidence/vjblog-ga-modules"
        if current_pass or scoped_receipt:
            row["status"] = "accepted"
            row["receipt"] = receipt.resolve().relative_to(ROOT.resolve()).as_posix()
            row["targetIdentity"] = identity
            row["producerSha256"] = payload.get("producerSha256")
            evidence = Path(payload["evidence"]).resolve()
            row["evidenceRoot"] = evidence.relative_to(ROOT.resolve()).as_posix()
        elif row.get("status") != "accepted":
            row["status"] = "pending"
    family_summary = ledger.get("families", {}).get("vjblog-ga", {})
    family_summary.pop("producerSha256", None)
    family_summary.pop("currentProducerQualified", None)
    family_summary.pop("currentProducerSha256", None)
def _trace_lifecycle_receipt_errors(
    modules: list[dict[str, object]], root: Path = ROOT
) -> list[str]:
    """Require each scored trace lifecycle module to have its own passing receipt."""
    errors: list[str] = []
    seen_receipts: set[str] = set()
    for row in modules:
        if row.get("family") != "p3-trace-lifecycle":
            continue
        module_id = str(row.get("moduleId", ""))
        reference = row.get("evidence")
        if not isinstance(reference, str) or not reference:
            errors.append(f"{module_id}: trace lifecycle module has no receipt path")
            continue
        if reference in seen_receipts:
            errors.append(f"{module_id}: trace lifecycle receipt is shared with another module")
            continue
        seen_receipts.add(reference)
        receipt_path = root / reference
        try:
            receipt = json.loads(receipt_path.read_text(encoding="utf-8"))
        except (OSError, ValueError):
            errors.append(f"{module_id}: trace lifecycle receipt is missing or invalid JSON")
            continue
        if (
            receipt.get("schema") != "vj.ga.module-receipt.v1"
            or receipt.get("moduleId") != module_id
            or receipt.get("family") != "p3-trace-lifecycle"
            or receipt.get("status") != row.get("status")
            or receipt.get("scoreIncrement") != 1
            or receipt.get("testModule") is None
        ):
            errors.append(f"{module_id}: trace lifecycle receipt does not prove its own one-point module")
            continue
        result = receipt.get("result", {})
        output_ref = result.get("retainedOutput")
        expected_digest = result.get("retainedOutputSha256")
        if not isinstance(output_ref, str) or not isinstance(expected_digest, str):
            errors.append(f"{module_id}: trace lifecycle receipt has no retained module output")
            continue
        try:
            output = (root / output_ref).read_bytes()
        except OSError:
            errors.append(f"{module_id}: retained trace lifecycle module output is missing")
            continue
        actual_digest = hashlib.sha256(output).hexdigest()
        if actual_digest != expected_digest:
            errors.append(f"{module_id}: retained trace lifecycle module output digest differs")
        if result.get("status") != "passed" or "GA test module passed [+1/1]" not in output.decode("utf-8", errors="replace"):
            errors.append(f"{module_id}: retained output does not show an isolated one-module pass")
    return errors


def _sync_trace_lifecycle_rows(ledger: dict[str, object]) -> None:
    """Keep trace lifecycle points synchronized with their isolated receipts."""
    for row in ledger.get("modules", []):
        if row.get("family") != "p3-trace-lifecycle":
            continue
        reference = row.get("evidence")
        if not isinstance(reference, str):
            row["status"] = "pending"
            continue
        try:
            receipt = json.loads((ROOT / reference).read_text(encoding="utf-8"))
        except (OSError, ValueError):
            row["status"] = "pending"
            continue
        if receipt.get("moduleId") == row.get("moduleId") and receipt.get("status") == "accepted-scoped":
            row["status"] = "accepted-scoped"
        else:
            row["status"] = "pending"


def _release_gate_errors(
    modules: list[dict[str, object]], release: dict[str, object],
    candidate_inventory: dict[str, object], candidate_summary_ids: list[str],
    current_inventory: dict[str, object], candidate_inventory_path: Path,
) -> list[str]:
    """Check each one-point release module against its gate-specific source row."""
    errors: list[str] = []
    cumulative = release.get("cumulative", {})
    passed_gate_ids = cumulative.get("passedGateIds", [])
    catalog_ids = [item.get("id") for item in current_inventory.get("items", [])]
    if len(catalog_ids) != len(set(catalog_ids)):
        errors.append("release-gate inventory contains duplicate IDs")
    if len(passed_gate_ids) != len(set(passed_gate_ids)):
        errors.append("cumulative release-gate source contains duplicate accepted IDs")
    if not set(passed_gate_ids).issubset(set(catalog_ids)):
        errors.append("cumulative release-gate source contains IDs outside the frozen inventory")
    if release.get("catalog", {}).get("denominator") != len(catalog_ids):
        errors.append("release-gate catalog denominator differs from the frozen inventory")
    errors.extend(_source_summary_errors(
        "cumulative release-gate family source",
        cumulative,
        passed=len(set(passed_gate_ids)),
        total=len(catalog_ids),
    ))

    candidate_passed = {
        item.get("id") for item in candidate_inventory.get("items", [])
        if item.get("status") == "passed"
    }
    candidate_source_ids = set(candidate_summary_ids)
    if candidate_passed != candidate_source_ids:
        errors.append("scoped candidate gate IDs differ from its per-gate inventory rows")

    cumulative_evidence = release.get("cumulativeGateEvidence", {})
    cumulative_only = set(passed_gate_ids) - candidate_source_ids
    evidenced_cumulative = {
        ident for ident, item in cumulative_evidence.items()
        if isinstance(item, dict) and item.get("evidence")
    }
    linux_c09 = release.get("linuxArm64CorrectnessEvidence", {})
    if linux_c09.get("gateId") == "C09" and linux_c09.get("status") == "passed" and linux_c09.get("path"):
        evidenced_cumulative.add("C09")
    if not cumulative_only.issubset(evidenced_cumulative):
        errors.append("cumulative-only release gates lack gate-specific scoped evidence")
    expected_passed = candidate_source_ids | (set(passed_gate_ids) & evidenced_cumulative)
    if set(passed_gate_ids) != expected_passed:
        errors.append("cumulative release-gate IDs do not reconcile to scoped per-gate evidence")

    candidate_path = candidate_inventory_path.relative_to(ROOT).as_posix()
    current_path = CURRENT_RELEASE_INVENTORY.relative_to(ROOT).as_posix()
    current_items = {item.get("id"): item for item in current_inventory.get("items", [])}
    candidate_items = {item.get("id"): item for item in candidate_inventory.get("items", [])}
    rows = {
        item["moduleId"].removeprefix("gate:"): item for item in modules
        if item.get("family") == "release-gate"
    }
    for ident in catalog_ids:
        row = rows.get(ident)
        if row is None:
            continue
        if ident in candidate_source_ids:
            expected_status = "accepted-scoped-cumulative"
            expected_evidence = f"{candidate_path}#items[{ident}]"
        elif ident in cumulative_only and ident in cumulative_evidence:
            expected_status = "accepted-scoped-cumulative"
            expected_evidence = f"{RELEASE_GATES.relative_to(ROOT).as_posix()}#cumulativeGateEvidence[{ident}]"
        elif ident == "C09" and ident in cumulative_only:
            expected_status = "accepted-scoped-cumulative"
            expected_evidence = f"{RELEASE_GATES.relative_to(ROOT).as_posix()}#linuxArm64CorrectnessEvidence"
        else:
            expected_status = "pending"
            expected_evidence = f"{current_path}#items[{ident}]"
        if row.get("status") != expected_status:
            errors.append(f"gate:{ident}: module status differs from its scoped gate evidence")
        if row.get("evidence") != expected_evidence:
            errors.append(f"gate:{ident}: evidence must point to its own inventory item")
    return errors


def _source_catalog_errors(ledger: dict[str, object]) -> list[str]:
    """Ensure the shared score contains every independently catalogued GA module."""
    errors: list[str] = []
    modules = ledger.get("modules", [])
    family_ids: dict[str, set[str]] = {}
    for module in modules:
        family_ids.setdefault(module.get("family", ""), set()).add(module.get("moduleId", ""))
    if "optimization-contract" in family_ids:
        errors.append("P1-P7 parent contracts must not appear in the atomic module catalog")

    try:
        from scripts.checks.product.vjblog import run_ga_module as vjblog_runner
        expected_vjblog = {f"vjb:{module.module_id}" for module in vjblog_runner.MODULES}
        if family_ids.get("vjblog-ga") != expected_vjblog:
            errors.append("VJBlog module IDs do not match the isolated GA runner catalog")

        vjblog_rows = {
            item["moduleId"].removeprefix("vjb:"): item
            for item in modules if item.get("family") == "vjblog-ga"
        }
        seen_receipts: set[Path] = set()
        seen_run_roots: set[str] = set()
        try:
            current_artifact = vjblog_runner.artifact_root(build=False)
        except RuntimeError:
            current_artifact = None
        for module_id, row in vjblog_rows.items():
            accepted = str(row.get("status", "")).startswith(ACCEPTED_PREFIX)
            receipt_ref = row.get("receipt")
            identity, producer = vjblog_runner.module_identity(module_id, current_artifact)
            has_current_receipt = vjblog_runner.receipt_is_current(module_id, identity, producer)
            if not accepted:
                if receipt_ref:
                    errors.append(f"vjb:{module_id}: pending module has a counted receipt")
                if has_current_receipt:
                    errors.append(f"vjb:{module_id}: current isolated receipt is missing one score point")
                continue
            if not receipt_ref:
                errors.append(f"vjb:{module_id}: accepted module has no isolated receipt")
                continue
            receipt_path = (ROOT / receipt_ref).resolve()
            if receipt_path in seen_receipts:
                errors.append(f"vjb:{module_id}: receipt is shared with another scored module")
            seen_receipts.add(receipt_path)
            try:
                receipt = json.loads(receipt_path.read_text(encoding="utf-8"))
            except (OSError, ValueError):
                errors.append(f"vjb:{module_id}: isolated receipt is missing or invalid JSON")
                continue
            recorded_identity = row.get("targetIdentity")
            recorded_producer = row.get("producerSha256")
            fingerprint = receipt.get("moduleSourceFingerprint")
            if not isinstance(fingerprint, str) or not re.fullmatch(r"[0-9a-f]{64}", fingerprint):
                errors.append(f"vjb:{module_id}: receipt has no module-scoped source fingerprint")
                continue
            expected_path = vjblog_runner.receipt_path(
                module_id, recorded_identity, recorded_producer, fingerprint
            ).resolve()
            if (
                receipt_path != expected_path
                or not recorded_identity
                or receipt.get("targetIdentity") != recorded_identity
                or receipt.get("producerSha256") != recorded_producer
                or receipt.get("schema") != "vjblog-ga-module-result/v1"
                or receipt.get("runnerContractVersion") != vjblog_runner.RUNNER_CONTRACT_VERSION
                or receipt.get("module") != module_id
                or receipt.get("status") != "passed"
                or receipt.get("exitCode") != 0
            ):
                errors.append(f"vjb:{module_id}: receipt does not prove its scoped isolated pass")
                continue
            evidence_root = receipt.get("evidence")
            try:
                relative_evidence_root = Path(evidence_root).resolve().relative_to(ROOT).as_posix()
            except (TypeError, ValueError):
                errors.append(f"vjb:{module_id}: receipt does not identify an in-repository run root")
                continue
            if row.get("evidenceRoot") != relative_evidence_root:
                errors.append(f"vjb:{module_id}: module run root differs from its receipt")
            if relative_evidence_root in seen_run_roots:
                errors.append(f"vjb:{module_id}: module run root is shared with another scored module")
            seen_run_roots.add(relative_evidence_root)

    except (ImportError, AttributeError) as error:
        errors.append(f"VJBlog module catalog could not be loaded: {error}")

    followup = json.loads(FOLLOWUP.read_text(encoding="utf-8"))
    followup_checkpoints = followup.get("checkpoints", [])
    followup_ids = [item["id"] for item in followup_checkpoints]
    expected_followup = {f"checkpoint:{ident}" for ident in followup_ids}
    if len(followup_ids) != len(set(followup_ids)):
        errors.append("follow-up checkpoint catalog contains duplicate IDs")
    if family_ids.get("followup-checkpoint") != expected_followup:
        errors.append("follow-up module IDs do not match the 35-checkpoint catalog")
    followup_rows = {
        item["moduleId"]: item for item in modules
        if item.get("family") == "followup-checkpoint"
    }
    for checkpoint in followup_checkpoints:
        module_id = f"checkpoint:{checkpoint['id']}"
        row = followup_rows.get(module_id)
        if row is None:
            continue
        expected_accepted = bool(checkpoint.get("passed"))
        actual_accepted = str(row.get("status", "")).startswith(ACCEPTED_PREFIX)
        if actual_accepted != expected_accepted:
            errors.append(f"{module_id}: module status differs from the checkpoint source")
    errors.extend(_source_summary_errors(
        "follow-up checkpoint source",
        followup,
        passed=sum(bool(item.get("passed")) for item in followup_checkpoints),
        total=len(followup_checkpoints),
    ))

    remaining_catalog = json.loads((ROOT / "docs/plan/vj-ga-remaining-modules-2026-11-12.json").read_text(encoding="utf-8"))
    remaining_rows = remaining_catalog.get("modules", [])
    master_pending_checkpoints = {
        item["moduleId"] for item in modules
        if item.get("family") == "followup-checkpoint" and item.get("status") == "pending"
    }
    catalog_ids = {item.get("moduleId") for item in remaining_rows}
    if catalog_ids != master_pending_checkpoints:
        errors.append("remaining checkpoint catalog IDs do not match pending master modules")
    roots = [item.get("isolatedEvidenceRoot") for item in remaining_rows]
    if len(roots) != len(set(roots)):
        errors.append("remaining checkpoint modules share an isolated evidence root")

    release = json.loads(RELEASE_GATES.read_text(encoding="utf-8"))
    candidate_summary = release.get("latestCandidateQualification", {})
    candidate_inventory_path = ROOT / "docs/plan/metrics" / candidate_summary.get("path", "")
    try:
        candidate_inventory = json.loads(candidate_inventory_path.read_text(encoding="utf-8"))
    except (OSError, ValueError):
        candidate_inventory = {}
        errors.append("scoped candidate release inventory is missing or invalid JSON")
    current_inventory = json.loads(CURRENT_RELEASE_INVENTORY.read_text(encoding="utf-8"))
    inventory_ids = [item.get("id") for item in current_inventory.get("items", [])]
    expected_release = {f"gate:{ident}" for ident in inventory_ids}
    if family_ids.get("release-gate") != expected_release:
        errors.append("release-gate module IDs do not match the active release-gate inventory")
    errors.extend(_release_gate_errors(
        modules,
        release,
        candidate_inventory,
        candidate_summary.get("passedGateIds", []),
        current_inventory,
        candidate_inventory_path,
    ))

    stale_overall_claim = "the canonical overall GA progress is cumulative.passed / cumulative.total"
    if stale_overall_claim in json.dumps(release, ensure_ascii=False):
        errors.append("release-gate family source still labels its subtotal as overall GA progress")

    optimization_rollups = ledger.get("rollups", {})
    expected_optimization_ids = {
        "optimization:p1-typed-slot-native-baseline",
        "optimization:p2-source-program-promotion",
        "optimization:p3-trace-specialization",
        "optimization:p4-p95-latency-jitter",
        "optimization:p5-source-cold-startup",
        "optimization:p6-tier-statistics-consistency",
        "optimization:p7-unified-env",
    }
    if set(optimization_rollups) != expected_optimization_ids:
        errors.append("the seven P1-P7 contracts must remain status-only rollups")
    for ident, rollup in optimization_rollups.items():
        if (rollup.get("moduleId") != ident
                or rollup.get("family") != "optimization-contract"
                or rollup.get("scoreIncrement") != 0
                or rollup.get("scoredSeparately", False)):
            errors.append(f"{ident}: P1-P7 rollups cannot be atomic modules or add points")
        if not any(rollup.get(key) for key in ("evidence", "receipt", "statusSource")):
            errors.append(f"{ident}: rollup has no evidence reference")
    errors.extend(_trace_lifecycle_receipt_errors(modules))

    historical = json.loads(HISTORICAL_SCORE.read_text(encoding="utf-8"))
    if historical.get("status") != "historical-snapshot-superseded" or historical.get("supersededBy") != LEDGER.relative_to(ROOT).as_posix():
        errors.append("legacy four-workstream progress record is not marked superseded by the module ledger")
    return errors


def validate_ledger(
    ledger: dict[str, object], *, check_sources: bool = True, check_views: bool = True
) -> tuple[list[str], dict[str, object]]:
    modules = ledger.get("modules", [])
    rollups = ledger.get("rollups", {})
    errors: list[str] = []
    ids = [item.get("moduleId") for item in modules]
    if not modules or any(not ident for ident in ids):
        errors.append("module catalog is empty or contains a missing ID")
    if len(ids) != len(set(ids)):
        errors.append("module IDs are not unique")
    if not isinstance(rollups, dict):
        errors.append("rollup catalog must be an object keyed by rollup ID")
        rollups = {}
    rollup_ids = [item.get("moduleId") for item in rollups.values()]
    if any(not ident for ident in rollup_ids) or len(rollup_ids) != len(set(rollup_ids)):
        errors.append("rollup catalog contains a missing or duplicate ID")
    if set(ids).intersection(rollup_ids):
        errors.append("a scoring module is also catalogued as a rollup")
    if any(key != item.get("moduleId") for key, item in rollups.items()):
        errors.append("rollup keys must match their IDs")
    errors.extend(_shared_module_evidence_errors(modules))
    errors.extend(_shared_test_selector_errors(modules))
    errors.extend(_test_module_receipt_errors(modules))
    errors.extend(_scored_refresh_errors(modules))
    errors.extend(_target_policy_errors(modules))

    family_counts: Counter[str] = Counter()
    family_passed: Counter[str] = Counter()
    accepted = 0
    for module in modules:
        family = module.get("family")
        status = module.get("status", "")
        if not family:
            errors.append(f"{module.get('moduleId')}: family is missing")
            continue
        family_counts[family] += 1
        if module.get("scoreIncrement") != 1:
            errors.append(f"{module.get('moduleId')}: score increment must be exactly one")
        if status.startswith(ACCEPTED_PREFIX):
            accepted += 1
            family_passed[family] += 1
            if not any(module.get(key) for key in ("evidence", "receipt", "statusSource")):
                errors.append(f"{module.get('moduleId')}: accepted module has no evidence reference")
        elif status == "pending":
            if not any(module.get(key) for key in ("evidenceRoot", "evidence", "isolatedEvidenceRoot")):
                errors.append(f"{module.get('moduleId')}: pending module has no evidence location")
            if not any(module.get(key) for key in ("evidenceRoot", "isolatedEvidenceRoot")):
                errors.append(f"{module.get('moduleId')}: pending module has no isolated evidence root")
        else:
            errors.append(f"{module.get('moduleId')}: unsupported score status {status!r}")

    summaries = ledger.get("families", {})
    if set(summaries) != set(family_counts):
        errors.append("family summaries and module families do not cover the same catalog")
    for family, total in family_counts.items():
        summary = summaries.get(family)
        if summary is None:
            errors.append(f"{family}: family summary is missing")
            continue
        if summary.get("total") != total or summary.get("passed") != family_passed[family]:
            errors.append(f"{family}: family summary does not match its module rows")
        pending = sorted(
            item["moduleId"] for item in modules
            if item.get("family") == family and item.get("status") == "pending"
        )
        if "pendingModuleIds" in summary and sorted(summary["pendingModuleIds"]) != pending:
            errors.append(f"{family}: pending module IDs do not match the module rows")
        module_ids = sorted(
            item["moduleId"] for item in modules if item.get("family") == family
        )
        if "moduleIds" in summary and sorted(summary["moduleIds"]) != module_ids:
            errors.append(f"{family}: module IDs do not match the module rows")

    overall = ledger.get("overall", {})
    total = sum(family_counts.values())
    expected_percent = round(100 * accepted / total, 2) if total else 0.0
    if overall.get("passed") != accepted or overall.get("total") != total:
        errors.append("overall score does not equal the sum of unique one-point modules")
    if overall.get("remaining") != total - accepted or overall.get("percent") != expected_percent:
        errors.append("overall percentage or remaining count does not reconcile")

    if "diagnosticSubmodules" in ledger:
        errors.append("diagnostic modules must be rows in the single score catalog")
    for name, rollup in rollups.items():
        if rollup.get("scoredSeparately", False) or rollup.get("scoreIncrement") != 0:
            errors.append(f"{name}: rollups cannot create a score")

    if ledger.get("schema") != "vj.ga.modular-progress.v2":
        errors.append("unsupported master module ledger schema")
    if not isinstance(modules, list) or any(not isinstance(item, dict) for item in modules):
        errors.append("module catalog rows must be objects")
    elif check_sources:
        if len(modules) != FROZEN_MODULE_CATALOG_SIZE:
            errors.append(
                "frozen GA module catalog size changed: "
                f"expected {FROZEN_MODULE_CATALOG_SIZE}, found {len(modules)}; "
                "do not widen the atomic acceptance boundary while modularizing"
            )
        if len(rollups) != FROZEN_ROLLUP_CATALOG_SIZE:
            errors.append(
                "frozen P1-P7 rollup catalog size changed: "
                f"expected {FROZEN_ROLLUP_CATALOG_SIZE}, found {len(rollups)}"
            )
        if len(modules) + len(rollups) != FROZEN_CATALOG_ENTRY_COUNT:
            errors.append("frozen GA catalog entry count changed")
        errors.extend(_source_catalog_errors(ledger))
    if check_views:
        errors.extend(_score_view_errors(ledger))

    return errors, {
        "status": "passed",
        "accepted": accepted,
        "total": total,
        "percent": expected_percent,
        "remaining": total - accepted,
        "families": {
            family: {"accepted": family_passed[family], "total": count}
            for family, count in sorted(family_counts.items())
        },
        "rule": "one point per accepted unique module; rollups add no points",
    }


def recompute_summaries(ledger: dict[str, object]) -> None:
    """Refresh persisted summaries from module rows; module rows remain authoritative."""
    modules = ledger.get("modules", [])
    family_counts: Counter[str] = Counter()
    family_passed: Counter[str] = Counter()
    accepted = 0
    for module in modules:
        family = module.get("family", "")
        family_counts[family] += 1
        if str(module.get("status", "")).startswith(ACCEPTED_PREFIX):
            accepted += int(module.get("scoreIncrement", 0))
            family_passed[family] += int(module.get("scoreIncrement", 0))

    summaries = ledger.setdefault("families", {})
    for family, total in family_counts.items():
        summary = summaries.setdefault(family, {})
        summary["passed"] = family_passed[family]
        summary["total"] = total
        if "pendingModuleIds" in summary:
            summary["pendingModuleIds"] = sorted(
                item["moduleId"] for item in modules
                if item.get("family") == family and item.get("status") == "pending"
            )
        if "moduleIds" in summary:
            summary["moduleIds"] = [
                item["moduleId"] for item in modules if item.get("family") == family
            ]

    total = sum(family_counts.values())
    ledger["overall"] = {
        "passed": accepted,
        "total": total,
        "percent": round(100 * accepted / total, 2) if total else 0.0,
        "remaining": total - accepted,
    }


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument(
        "--refresh",
        action="store_true",
        help="recompute summaries and synchronize current score views from module rows",
    )
    args = parser.parse_args()
    ledger = json.loads(LEDGER.read_text(encoding="utf-8"))
    if args.refresh:
        _sync_vjblog_rows(ledger)
        _sync_trace_lifecycle_rows(ledger)
        recompute_summaries(ledger)
    errors, result = validate_ledger(ledger, check_views=not args.refresh)
    if errors:
        for error in errors:
            print(f"ERROR: {error}", file=sys.stderr)
        return 1
    if args.refresh:
        LEDGER.write_text(json.dumps(ledger, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")
        _refresh_score_views(ledger)
        errors, result = validate_ledger(ledger)
        if errors:
            for error in errors:
                print(f"ERROR: {error}", file=sys.stderr)
            return 1
    print(json.dumps(result, ensure_ascii=False, sort_keys=True))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
