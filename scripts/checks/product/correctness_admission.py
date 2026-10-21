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


def require_candidate_correctness(gate: Path) -> None:
    """Allow only an explicit, non-performance candidate correctness run.

    This breaks the bootstrap cycle where the cross-runtime correctness gate
    itself must be acquired before the formal admission can be published. The
    candidate gate is still qualified by the caller against the exact binary,
    installed inputs, and source manifest; this function only bypasses the
    formal admission record for correctness-only acquisition.
    """
    if os.environ.get("VJ_ALLOW_CANDIDATE_CORRECTNESS") != "1":
        require_current_admission(gate)
        return
    try:
        candidate = json.loads(gate.read_text())
    except (OSError, ValueError) as error:
        raise ValueError("Candidate correctness gate is unavailable") from error
    if candidate.get("replacementCorrectnessGate") != "candidate-current-producer-correctness-acquisition":
        raise ValueError("Candidate correctness gate has an invalid status")
    if candidate.get("performance") != "unknown" or candidate.get("nodeComparisons") != "correctness-only candidate acquisition":
        raise ValueError("Candidate correctness gate cannot authorize performance")
