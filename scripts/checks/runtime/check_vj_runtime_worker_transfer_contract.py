#!/usr/bin/env python3
"""Verify the P3-02 compiler-worker ownership transfer contract."""

from pathlib import Path
import sys


ROOT = Path(__file__).resolve().parents[3]
CONTRACT = ROOT / "docs/design/vj-runtime-resource-handle-worker-transfer-contract-2026-08-31.md"
OWNERSHIP = ROOT / "include/vj/runtime/ownership.hpp"
HEADER = ROOT / "include/vj/compiler_worker.hpp"
VIEW = ROOT / "include/vj/compiler_worker_view.hpp"
IMPLEMENTATION = ROOT / "src/compiler/compiler_worker.cpp"
TEST = ROOT / "tests/compiler/test_compiler_worker.cpp"


def main() -> int:
    sources = {
        CONTRACT: CONTRACT.read_text(encoding="utf-8"),
        OWNERSHIP: OWNERSHIP.read_text(encoding="utf-8"),
        HEADER: HEADER.read_text(encoding="utf-8"),
        VIEW: VIEW.read_text(encoding="utf-8"),
        IMPLEMENTATION: IMPLEMENTATION.read_text(encoding="utf-8"),
        TEST: TEST.read_text(encoding="utf-8"),
    }
    errors: list[str] = []
    required = {
        CONTRACT: (
            "Successful admission moves the sole release obligation",
            "poll_result` moves the artifact's sole release obligation",
            "A second take returns `NULL`",
            "test_worker_artifact_payload_transfer",
            "host-only",
        ),
        OWNERSHIP: (
            "struct CompilerWorkerOwnership",
            "submitted_input = HandleTransfer::MoveOnly",
            "polled_artifact = HandleTransfer::MoveOnly",
            "payload_take_transfers_to_caller",
        ),
        HEADER: (
            "borrows that input until it returns",
            "Successful polling transfers the artifact's sole release obligation",
            "A second\n * take returns NULL",
        ),
        VIEW: (
            "CompilerWorkerOwnership::submitted_input",
            "CompilerWorkerOwnership::polled_artifact",
            "payload_take_transfers_to_caller",
        ),
        IMPLEMENTATION: (
            "job.input_destroy =",
            "pool->results.emplace",
            "artifact->payload = nullptr",
            "artifact->payload_destroy = nullptr",
        ),
        TEST: (
            "test_worker_artifact_payload_transfer",
            "CompilerArtifactGuard artifact",
            "cannot be taken twice",
            "caller should release the transferred payload exactly once",
        ),
    }
    for path, phrases in required.items():
        for phrase in phrases:
            if phrase not in sources[path]:
                errors.append(f"missing worker-transfer anchor in {path.name}: {phrase}")

    for forbidden in (
        "worker retains caller input after callback",
        "artifact destructor releases moved payload",
        "VM evidence is applicable",
    ):
        if forbidden in sources[CONTRACT]:
            errors.append(f"forbidden worker-transfer claim: {forbidden}")

    if errors:
        for error in errors:
            print(f"ERROR: {error}")
        return 1

    print("VJ P3-02 worker transfer: input and artifact move owners verified")
    print("VJ P3-02 worker transfer: payload take clears the artifact release hook")
    print("VJ P3-02 worker transfer: native positive/negative evidence anchors verified")
    return 0


if __name__ == "__main__":
    sys.exit(main())
