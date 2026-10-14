#!/usr/bin/env python3
"""Inventory existing native-workflow evidence without running the full suite.

This is an evidence-reconciliation tool. It does not infer that a fixture is
GA-complete from its filename; it only assigns existing assets to the stable
control-family index and reports pairing gaps for manual/focused follow-up.
"""

from __future__ import annotations

import re
import sys
from collections import Counter
from pathlib import Path


ROOT = Path(__file__).resolve().parents[3]
WORKFLOW = ROOT / "tests" / "workflow"
LSP = ROOT / "tests" / "lsp" / "corpus"
SCRIPTS = ROOT / "scripts"
RESOLUTIONS = ROOT / "docs" / "plan" / "vj-workflow-evidence-index-resolutions-2026-08-13.tsv"

FAMILY_RULES: tuple[tuple[str, tuple[str, ...]], ...] = (
    ("Iteration / map-reduce", ("map", "reduce", "fanout", "foreach", "parallelfor")),
    ("Reliability / durability", ("retry", "timeout", "suspension", "compensation", "once", "try")),
    ("Composition / branching", ("parallel", "choose", "race", "join", "composition", "control")),
    ("Data flow / input", ("input", "activityargument", "activity")),
    ("Data flow / expression", ("expression", "evaluator", "local", "aggregate", "dynamic", "schema", "named")),
    ("Data flow / sink", ("output", "publish", "artifact", "sink")),
)

# These maintained owners use deliberately narrow names that do not carry one
# of the broad family markers above. Keep their classification explicit rather
# than widening a marker and reclassifying unrelated fixtures.
EXPLICIT_FAMILIES = {
    "workflowBinaryDivisionByZero": "Data flow / expression",
    "workflowCancelCurrentScope": "Reliability / durability",
    "workflowCancelCurrentScopeInvalid": "Reliability / durability",
    "workflowCancelParentScope": "Reliability / durability",
    "workflowCancelParentScopeInvalid": "Reliability / durability",
    "workflowCancelExpression": "Reliability / durability",
    "workflowCancelExpressionInvalid": "Reliability / durability",
    "workflowCancelExpressionCallInvalid": "Reliability / durability",
    "workflowFloatDivisionByZero": "Data flow / expression",
    "workflowFloatModuloByZero": "Data flow / expression",
    "workflowIntegerGreaterThanRejected": "Data flow / input",
    "workflowObjectDataBinding": "Data flow / input",
    "workflowMutableObjectMemberAssignment": "Data flow / expression",
    "workflowMutableObjectMemberCompoundAssignment": "Data flow / expression",
    "workflowMutableObjectMemberCompoundAssignmentInvalid": "Data flow / expression",
    "workflowMutableArrayIndexCompoundAssignment": "Data flow / expression",
    "workflowMutableArrayIndexCompoundAssignmentInvalid": "Data flow / expression",
    "workflowMutableArrayIndexAssignment": "Data flow / expression",
    "workflowMutableArrayIndexAssignmentInvalid": "Data flow / expression",
    "workflowMutableScalarMemberAssignment": "Data flow / expression",
    "workflowMutableScalarMemberAssignmentInvalid": "Data flow / expression",
    "workflowMutableScalarArrayIndexAssignment": "Data flow / expression",
    "workflowMutableNestedObjectMemberAssignment": "Data flow / expression",
    "workflowMutableNestedObjectMemberAssignmentInvalid": "Data flow / expression",
    "workflowMutableNestedAggregatePathAssignment": "Data flow / expression",
    "workflowMutableNestedAggregatePathAssignmentInvalid": "Data flow / expression",
    "workflowMutableNestedScalarPathAssignment": "Data flow / expression",
    "workflowMutableNestedScalarPathAssignmentInvalid": "Data flow / expression",
    "workflowMutableNestedScalarPathCompoundAssignment": "Data flow / expression",
    "workflowMutableNestedScalarPathCompoundAssignmentInvalid": "Data flow / expression",
    "workflowMutableDynamicArrayIndexAssignment": "Data flow / expression",
    "workflowMutableDynamicArrayIndexAssignmentInvalid": "Data flow / expression",
    "workflowMutableDynamicObjectKeyAssignment": "Data flow / expression",
    "workflowMutableDynamicObjectKeyAssignmentInvalid": "Data flow / expression",
    "workflowMutableNestedDynamicObjectKeyAssignment": "Data flow / expression",
    "workflowMutableNestedDynamicObjectKeyAssignmentInvalid": "Data flow / expression",
    "workflowMutableNestedDynamicArrayIndexAssignment": "Data flow / expression",
    "workflowMutableNestedDynamicArrayIndexAssignmentInvalid": "Data flow / expression",
    "workflowMutableDoubleDynamicObjectKeyAssignment": "Data flow / expression",
    "workflowMutableDoubleDynamicObjectKeyAssignmentInvalid": "Data flow / expression",
    "workflowMutableQuadrupleDynamicObjectKeyAssignmentInvalid": "Data flow / expression",
    "workflowMutableTripleDynamicObjectKeyAssignment": "Data flow / expression",
    "workflowChooseMutableObjectMember": "Data flow / expression",
    "workflowParallelMutableObjectMemberInvalid": "Data flow / expression",
    "workflowShallowObjectDestructuring": "Data flow / expression",
    "workflowShallowObjectDestructuringInvalid": "Data flow / expression",
    "workflowShallowArrayDestructuring": "Data flow / expression",
    "workflowShallowTupleDestructuring": "Data flow / expression",
    "workflowNestedArrayDestructuring": "Data flow / expression",
    "workflowNestedArrayDestructuringInvalid": "Data flow / expression",
    "workflowNestedTupleDestructuring": "Data flow / expression",
    "workflowNestedStructDestructuring": "Data flow / expression",
    "workflowArrayRestDestructuring": "Data flow / expression",
    "workflowArrayPrefixRestDestructuring": "Data flow / expression",
    "workflowArrayPrefixRestDestructuringInvalid": "Data flow / expression",
}


def family(stem: str) -> str:
    if stem in EXPLICIT_FAMILIES:
        return EXPLICIT_FAMILIES[stem]
    lowered = re.sub(r"[^a-z0-9]", "", stem.lower())
    for name, markers in FAMILY_RULES:
        if any(marker in lowered for marker in markers):
            return name
    return "Unclassified workflow evidence"


def pairing_class(stem: str, *, source_only: bool) -> str:
    lowered = stem.lower()
    if lowered.endswith("invalid") or "invalid" in lowered:
        return "negative-owner"
    if lowered.endswith("external") or lowered.endswith("local"):
        return "shared-owner"
    if "imported" in lowered or "helper" in lowered:
        return "shared-owner"
    if "cli" in lowered:
        return "historical"
    return "unverified" if source_only else "negative-owner"


def stems(directory: Path) -> set[str]:
    return {path.stem for path in directory.glob("workflow*.vj")}


def resolved_keys() -> dict[str, tuple[str, str]]:
    result: dict[str, tuple[str, str]] = {}
    if not RESOLUTIONS.is_file():
        return result
    for line in RESOLUTIONS.read_text(encoding="utf-8").splitlines():
        if not line.strip() or line.startswith("#"):
            continue
        key, status, owner = line.split("\t", 2)
        result[key] = (status, owner)
    return result


def evidence_key(stem: str) -> str:
    """Normalize fixture suffixes that describe ownership, not a contract."""

    value = stem
    changed = True
    while changed:
        changed = False
        for suffix in ("Invalid", "External", "Local", "DataSink", "Sinks", "Binding", "Argument"):
            if value.endswith(suffix):
                value = value[: -len(suffix)]
                changed = True
    return value


def main() -> int:
    workflow = stems(WORKFLOW)
    lsp = stems(LSP)
    workflow_keys = {evidence_key(stem) for stem in workflow}
    lsp_keys = {evidence_key(stem) for stem in lsp}
    resolutions = resolved_keys()
    scripts = sorted((SCRIPTS / "workflow" / "tests").rglob("*.sh"))
    # Source-backed Workflow targets are domain-owned after the build.zig
    # modularization. Scan the build module tree so the inventory remains
    # independent of the root orchestration file layout.
    build_sources = "\n".join(
        path.read_text(encoding="utf-8")
        for path in sorted((ROOT / "build").rglob("*.zig"))
    )
    vm_targets = set(re.findall(r"test-workflow-source-vm-[a-z0-9-]+", build_sources))
    native_hosts = list(WORKFLOW.glob("test_workflow_native_*.cpp"))
    plan = (ROOT / "docs" / "plan" / "vj-language-native-workflow-plan-2026-08-07.md").read_text(
        encoding="utf-8"
    )
    evidence_paragraphs = len(re.findall(r"^\*\*WF-LANG-004", plan, re.MULTILINE))

    counts = Counter(family(stem) for stem in workflow)
    print("Workflow evidence inventory")
    print(f"workflow_source_fixtures={len(workflow)}")
    print(f"lsp_workflow_fixtures={len(lsp)}")
    print(f"paired_source_lsp={len(workflow & lsp)}")
    print(f"workflow_without_lsp={len(workflow - lsp)}")
    print(f"lsp_without_workflow={len(lsp - workflow)}")
    print(f"normalized_owner_groups={len(workflow_keys & lsp_keys)}")
    unresolved_source_only = (workflow_keys - lsp_keys) - resolutions.keys()
    unresolved_lsp_only = (lsp_keys - workflow_keys) - resolutions.keys()
    print(f"resolved_owner_groups={len(resolutions)}")
    print(f"normalized_source_only_groups={len(unresolved_source_only)}")
    print(f"normalized_lsp_only_groups={len(lsp_keys - workflow_keys)}")
    print(f"unresolved_lsp_only_groups={len(unresolved_lsp_only)}")
    print(f"native_workflow_scripts={len(scripts)}")
    print(f"source_vm_targets={len(vm_targets)}")
    print(f"native_cpp_host_tests={len(native_hosts)}")
    print(f"wf_lang_004_evidence_paragraphs={evidence_paragraphs}")
    print("family_counts:")
    for name, count in sorted(counts.items()):
        print(f"  {name}={count}")

    source_only = sorted(unresolved_source_only)
    lsp_only = sorted(unresolved_lsp_only)
    print("unpaired_classification_candidates:")
    for stem in source_only:
        print(f"  source-only\t{pairing_class(stem, source_only=True)}\t{family(stem)}\t{stem}")
    for stem in lsp_only:
        print(f"  lsp-only\t{pairing_class(stem, source_only=False)}\t{family(stem)}\t{stem}")

    if not workflow or not lsp or not scripts:
        print("ERROR: expected workflow evidence roots are empty", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
