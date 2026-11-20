#!/usr/bin/env python3
"""Retain an authenticated prerequisite's immutable dependency closure."""
import argparse
import json
from pathlib import Path

from check_vj_complete_correctness_gate import authenticate_prerequisite
from correctness_evidence import decode, digest


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--binary", type=Path, required=True)
    parser.add_argument("--gate", type=Path, required=True)
    parser.add_argument("--evidence", type=Path, required=True)
    args = parser.parse_args()
    binary, gate = args.binary.resolve(strict=True), args.gate.resolve(strict=True)
    value = decode(gate.read_bytes())
    owner = authenticate_prerequisite(gate, binary, value["targetTriple"])
    output = args.evidence.absolute()
    output.mkdir(parents=True, exist_ok=False)
    lease = {"schema": "vj.prerequisite-lease/v1", "gate": str(gate), "gateSha256": digest(gate),
             "producerSha256": owner.producer_sha256, "targetTriple": owner.target,
             "sources": owner.sources, "dependencies": {str(k): v for k, v in owner.dependencies.items()},
             "payloads": [{"root": str(root), "files": sorted(names)} for root, names in owner.payloads],
             "links": {str(k): v for k, v in owner.links.items()},
             "resolvedLinks": {str(k): str(v) for k, v in owner.resolved_links.items()},
             "inputTrees": [{"root": str(root), "files": sorted(names)} for root, names in owner.input_trees]}
    (output / "lease.json").write_text(json.dumps(lease, indent=2) + "\n")
    owner.verify_unchanged()
    print(json.dumps({"status": "passed-prerequisite-lease", "target": owner.target}))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
