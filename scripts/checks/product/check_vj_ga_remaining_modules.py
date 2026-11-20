#!/usr/bin/env python3
"""Check that every open VJ GA follow-up checkpoint has one isolated module."""
from __future__ import annotations

import json
from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parents[3]
LEDGER = ROOT / "docs/plan/metrics/vj-followup-granular-checkpoints-20261103.json"
MODULES = ROOT / "docs/plan/vj-ga-remaining-modules-2026-11-12.json"
MASTER = ROOT / "docs/plan/vj-ga-module-progress-2026-11-12.json"


def main() -> int:
    ledger = json.loads(LEDGER.read_text(encoding="utf-8"))
    catalog = json.loads(MODULES.read_text(encoding="utf-8"))
    master = json.loads(MASTER.read_text(encoding="utf-8"))
    checkpoints = {item["id"]: item for item in ledger["checkpoints"]}
    modules = catalog["modules"]
    module_ids = [item["moduleId"] for item in modules]
    checkpoint_ids = [item["checkpointId"] for item in modules]
    evidence_roots = [item["isolatedEvidenceRoot"] for item in modules]
    pending_ids = {ident for ident, item in checkpoints.items() if not item["passed"]}
    catalog_ids = set(checkpoint_ids)

    errors = []
    if catalog.get("schema") != "vj.ga.remaining-modules.v1":
        errors.append("unsupported module catalog schema")
    if len(module_ids) != len(set(module_ids)):
        errors.append("module IDs are not unique")
    if len(checkpoint_ids) != len(set(checkpoint_ids)):
        errors.append("a checkpoint is assigned to more than one module")
    if len(evidence_roots) != len(set(evidence_roots)):
        errors.append("modules share a mutable evidence root")
    if catalog.get("totalAtCatalogCreation") != ledger["total"] or len(checkpoints) != ledger["total"]:
        errors.append("checkpoint total differs from the catalog baseline")
    if not pending_ids.issubset(catalog_ids):
        errors.append("an open checkpoint is missing from the remaining-module catalog")
    for module in modules:
        ident = module["checkpointId"]
        checkpoint = checkpoints.get(ident)
        if checkpoint is None:
            continue
        expected_module_id = "checkpoint:" + ident
        if module["moduleId"] != expected_module_id:
            errors.append(f"{ident}: module ID does not derive from checkpoint ID")
        expected_root = f"docs/plan/evidence/ga-modules/{ident.replace('.', '-')}"
        if module["isolatedEvidenceRoot"] != expected_root:
            errors.append(f"{ident}: evidence root is not scoped to its module")
        if module["acceptance"] != checkpoint["checkpoint"]:
            errors.append(f"{ident}: acceptance text differs from checkpoint ledger")
        if module.get("scoreIncrement") != 1:
            errors.append(f"{ident}: accepted module must contribute exactly one point")
        expected_status = "accepted" if checkpoint["passed"] else "pending"
        if module.get("status") != expected_status:
            errors.append(f"{ident}: module status and ledger state disagree")
        if not module.get("isolation") or not module.get("targetRule"):
            errors.append(f"{ident}: module isolation or target rule is missing")

    if errors:
        for error in errors:
            print(f"ERROR: {error}", file=sys.stderr)
        return 1
    # The module catalog contains open checkpoints only. Accepted modules are
    # removed from it, so its historical creation baseline cannot account for
    # later passes. The fixed checkpoint ledger is the score source of truth.
    expected_passed = sum(bool(item["passed"]) for item in checkpoints.values())
    if ledger["passed"] != expected_passed:
        print("ERROR: passed checkpoint count does not reconcile to the checkpoint score", file=sys.stderr)
        return 1
    followup_family = master.get("families", {}).get("followup-checkpoint", {})
    if followup_family.get("passed") != ledger["passed"] or followup_family.get("total") != ledger["total"]:
        print("ERROR: checkpoint family does not reconcile to the shared module score", file=sys.stderr)
        return 1
    print(json.dumps({
        "status": "passed",
        "familyView": {
            "accepted": ledger["passed"],
            "total": ledger["total"],
            "openModules": len(pending_ids),
        },
        "sharedOverall": master["overall"],
        "moduleIds": module_ids,
        "scoreRule": "family view only; each module point is already included in sharedOverall",
    }, ensure_ascii=False, sort_keys=True))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
