"""Replay individually owned worker equivalence cases for the complete gate."""
from pathlib import Path
import sys
import cryptography

from correctness_evidence import require
from correctness_module_pins import pin_identities, pin_lease, pin_receipt
from check_vj_service_correctness import json_equal

ROOT = Path(__file__).resolve().parents[3]
sys.path.insert(0, str(ROOT / "scripts/maintenance"))
from verify_worker_equivalence_module import CASES, LANES, option, verify


def pin_worker_inputs(evidence, root, identities, snapshots):
    pin_identities(evidence, root, identities, snapshots)
    directory = Path(cryptography.__file__).parent
    entries = {Path(name).relative_to(directory).as_posix() for name in identities
               if Path(name).is_relative_to(directory)}
    require(bool(entries), "worker cryptography inputs are missing")
    if directory in evidence.http_input_trees:
        require(evidence.http_input_trees[directory] == entries, "worker dependency population differs")
    else:
        evidence.track_input_tree(directory, entries)
        evidence.http_input_trees[directory] = entries


def check(evidence, reference, *, frozen_worker=None):
    index = evidence.reference(reference)
    required = {lane + "-" + case for lane in LANES for case in CASES}
    require(index.get("schema") == "vj.isolated-worker-pairs/v1" and
            set(index.get("modules", {})) == required, "worker module population differs")
    snapshots_ref = index["snapshots"]
    snapshots = evidence.reference(snapshots_ref)
    pairs, across_lanes, seed_identity = {}, {}, None
    for lane in LANES:
        frozen = frozen_worker.read(lane + "/vj/validated-cases.json") if frozen_worker is not None else None
        for case in CASES:
            module = lane + "-" + case
            ref = index["modules"][module]
            receipt, command = pin_receipt(evidence, ref, snapshots)
            lease = Path(option(command, "--prerequisite-lease")).resolve(strict=True)
            gate = Path(option(command, "--gate")).resolve(strict=True)
            pin_lease(evidence, lease, gate, snapshots)
            root = Path(receipt["payloadRoot"])
            inventory = evidence.reference(receipt["payloadInventory"])
            identities = evidence.read_pinned(root / "inputs.json", inventory["inputs.json"])
            pin_worker_inputs(evidence, root, identities, snapshots)
            result = verify(evidence.binary, Path(ref["path"]), lane, case, evidence.target,
                            Path(snapshots_ref["path"]), evidence=evidence)
            require(result["status"] == "passed-isolated-worker-pair", "worker pair did not pass")
            seed = str(Path(option(command, "--seed")).resolve(strict=True))
            require(seed in identities, "worker seed identity is missing")
            current_seed = identities[seed]["sha256"]
            if seed_identity is None:
                seed_identity = current_seed
            require(current_seed == seed_identity, "worker modules use different seed inputs")
            recorded = evidence.read_pinned(root / lane / "vj/validated-cases.json",
                                            inventory[lane + "/vj/validated-cases.json"])[case]
            comparable = {key: value for key, value in recorded.items() if key != "timing"}
            if frozen is not None:
                require(json_equal(comparable, {key: value for key, value in frozen[case].items() if key != "timing"}),
                        "Worker pair differs from the frozen package")
            if case in across_lanes:
                require(json_equal(across_lanes[case], comparable), "worker lane effects differ")
            else:
                across_lanes[case] = comparable
            pairs[module] = result
    return {"lanes": len(LANES), "matchingPairs": len(pairs), "pairs": pairs,
            "scope": "independent-worker-pairs"}
