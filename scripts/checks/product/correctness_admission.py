"""Current comparison admission; a sealed historical gate cannot override revocation."""
from __future__ import annotations

import hashlib
import json
import os
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
ADMISSION = ROOT / "docs/plan/metrics/active-correctness-admission.json"


def require_current_admission(gate: Path) -> None:
    try:
        record = json.loads(ADMISSION.read_text())
    except (OSError, ValueError) as error:
        raise ValueError("Current correctness admission is unavailable") from error
    if record.get("schema") != 1 or record.get("state") != "admitted":
        raise ValueError("Node comparison admission is suspended: " + str(record.get("reason", "not admitted")))
    gate = gate.resolve()
    if record.get("gate") != str(gate) or record.get("gateSha256") != hashlib.sha256(gate.read_bytes()).hexdigest():
        raise ValueError("Correctness admission belongs to a different gate identity")


class _CandidateLease:
    """One authenticated current gate, bounded to this checker process."""

    def __init__(self, path: Path, expected: str) -> None:
        self.path, self.sha256 = path, expected


_candidate_lease: _CandidateLease | None = None


def _read_gate(path: Path) -> dict:
    from correctness_evidence import decode
    value = decode(path.read_bytes())
    if not isinstance(value, dict):
        raise ValueError("Correctness gate must be an object")
    return value


def require_candidate_correctness(gate: Path) -> None:
    """Recheck the current acquisition lease before a Node action."""
    if os.environ.get("VJ_ALLOW_CANDIDATE_CORRECTNESS") != "1":
        require_current_admission(gate)
        return
    path = gate.resolve(strict=True)
    value = _read_gate(path)
    if value.get("status") == "passed-full-replacement-correctness":
        require_current_admission(path)
        return
    if (_candidate_lease is None or _candidate_lease.path != path or
            _candidate_lease.sha256 != hashlib.sha256(path.read_bytes()).hexdigest()):
        raise ValueError("Current VJ prerequisite has no authenticated acquisition lease")


def qualify_gate(path: Path, binary: Path, *, candidate_mode: bool = False) -> dict:
    """Replay current predicates before permitting correctness acquisition."""
    global _candidate_lease
    _candidate_lease = None
    from correctness_evidence import EvidenceSet, digest, require
    from check_vj_complete_correctness_gate import authenticate_prerequisite

    if not candidate_mode:
        require_current_admission(path)
    elif os.environ.get("VJ_ALLOW_CANDIDATE_CORRECTNESS") != "1":
        raise ValueError("Explicit correctness-only candidate mode is required")
    path = path.resolve(strict=True)
    expected = digest(path)
    gate = _read_gate(path)
    if gate.get("status") == "passed-vj-complete-prerequisite":
        require(candidate_mode, "VJ prerequisite permits correctness acquisition only")
        _candidate_lease = None
        owner = authenticate_prerequisite(path, binary, gate["targetTriple"])
        owner.verify_unchanged()
        require(digest(path) == expected, "VJ prerequisite changed during admission")
        _candidate_lease = _CandidateLease(path, expected)
        return gate
    require_current_admission(path)
    active = _read_gate(ADMISSION)
    require(active.get("producerSha256") == digest(binary),
            "admitted producer does not match VJ binary")
    require(gate.get("schema") == "vj-current-correctness-gate/v3" and
            gate.get("status") == "passed-full-replacement-correctness" and
            gate.get("fullReplacementGate") is True,
            "Current complete correctness gate is required; historical formats are retired")
    owner = EvidenceSet(Path(gate["evidenceManifest"]), binary, gate["targetTriple"])
    from check_vj_full_replacement_correctness_gate import check
    require(gate.get("evidenceManifestSha256") == owner.manifest_sha256 and
            gate.get("producerSha256") == owner.producer_sha256 and
            gate.get("verifierInputs") == owner.verifier_inputs and
            gate.get("checks") == check(owner), "Current correctness predicates changed")
    owner.verify_unchanged()
    require(digest(path) == expected, "Current correctness gate changed during admission")
    require_current_admission(path)
    return gate
