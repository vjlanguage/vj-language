"""Authenticate and replay independently acquired computation pairs."""
from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parents[3]
sys.path.insert(0, str(ROOT / "scripts/maintenance"))
from verify_paired_computation_module import verify
from check_vj_http_computation_cancellation import MODULES
from correctness_evidence import digest, is_acquisition_tool, require


def pin_receipt(evidence, ref, snapshots):
    receipt = evidence.reference(ref)
    for key in ("inputsBefore", "inputsAfter", "sourceBefore", "sourceAfter", "command",
                "retirement", "payloadInventory"):
        evidence.reference(receipt[key])
    inventory = evidence.reference(receipt["payloadInventory"])
    root = Path(receipt["payloadRoot"])
    for name, expected in inventory.items():
        evidence.track(root / name, expected)
    evidence.payloads.append((root, set(inventory)))
    if "identities.json" in inventory:
        identities = evidence.read_pinned(root / "identities.json", inventory["identities.json"])
        for name, expected in identities.items():
            if not is_acquisition_tool(Path(name)):
                evidence.track(Path(name), expected)
    inputs = evidence.reference(receipt["inputsBefore"])
    for name, expected in inputs.items():
        path = Path(name)
        if path.is_file() and digest(path) == expected:
            evidence.track(path, expected)
        elif is_acquisition_tool(path) and expected in snapshots:
            retained = snapshots[expected]
            require(retained.get("sha256") == expected, "retained tool identity differs")
            evidence.track(Path(retained["path"]), expected)
        else:
            require(False, "acquired input changed: " + name)


def check(evidence, reference):
    index = evidence.reference(reference)
    require(index.get("schema") == "vj.isolated-computation-pairs/v1" and
            set(index.get("modules", {})) == set(MODULES), "isolated pair population differs")
    snapshot_ref = index["snapshots"]
    snapshots = evidence.reference(snapshot_ref)
    pairs = {}
    for module in MODULES:
        refs = index["modules"][module]
        require(set(refs) == {"vjReceipt", "nodeReceipt"}, "isolated pair references differ")
        for key in ("vjReceipt", "nodeReceipt"):
            pin_receipt(evidence, refs[key], snapshots)
        result = verify(evidence.binary, module, Path(refs["vjReceipt"]["path"]),
                        Path(refs["nodeReceipt"]["path"]), Path(snapshot_ref["path"]), evidence.target,
                        evidence=evidence)
        require(result["status"] == "passed-isolated-pair", "isolated pair did not pass")
        pairs[module] = result
    return {"pairs": pairs, "validatedScenarios": len(pairs), "scope": "independent-computation-pairs"}
