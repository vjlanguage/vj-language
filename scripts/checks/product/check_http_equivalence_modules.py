"""Replay individually owned HTTP equivalence cases for the complete gate."""
from __future__ import annotations

from pathlib import Path
import sys

from http_case_catalog import cases
from correctness_evidence import require
from correctness_module_pins import pin_identities, pin_lease, pin_receipt

ROOT = Path(__file__).resolve().parents[3]
sys.path.insert(0, str(ROOT / "scripts/maintenance"))
from verify_http_equivalence_module import option, verify


def check(evidence, reference):
    index = evidence.reference(reference)
    labels = [row[0] for row in cases()]
    require(index.get("schema") == "vj.isolated-http-pairs/v1" and len(labels) == 53 and
            len(set(labels)) == len(labels) and
            set(index.get("cases", {})) == set(labels), "isolated HTTP case population differs")
    snapshot_ref = index["snapshots"]
    snapshots = evidence.reference(snapshot_ref)
    results = {}
    for label in labels:
        ref = index["cases"][label]
        receipt, command = pin_receipt(evidence, ref, snapshots)
        if "--prerequisite-lease" in command:
            lease = Path(option(command, "--prerequisite-lease")).resolve(strict=True)
            gate = Path(option(command, "--correctness-gate")).resolve(strict=True)
            pin_lease(evidence, lease, gate, snapshots)
        root = Path(receipt["payloadRoot"])
        inventory = evidence.reference(receipt["payloadInventory"])
        identities = evidence.read_pinned(root / "identities.json", inventory["identities.json"])
        pin_identities(evidence, root, identities, snapshots)
        result = verify(evidence.binary, Path(ref["path"]), label, evidence.target,
                        Path(snapshot_ref["path"]), evidence=evidence)
        require(result["status"] == "passed-isolated-http-pair", "isolated HTTP pair did not pass")
        results[label] = result
    return {"casesPerRuntime": len(results), "mismatches": 0, "cases": results,
            "scope": "independent-http-pairs"}
