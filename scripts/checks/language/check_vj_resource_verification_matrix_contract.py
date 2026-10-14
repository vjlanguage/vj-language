#!/usr/bin/env python3
"""Check the bounded LT-019.5 resource verification matrix document."""

from pathlib import Path
import sys


ROOT = Path(__file__).resolve().parents[3]
CONTRACT = ROOT / "docs/plan/vj-language-resource-verification-matrix-2026-07-30.md"
AGGREGATE = ROOT / "scripts/checks/language/check_vj_resource_types_vm_native.sh"


def main() -> int:
    text = CONTRACT.read_text(encoding="utf-8")
    required = (
        "VJLANG-LT-019.5",
        "VJLANG-LT-019.1",
        "VJLANG-LT-019.4",
        "Path-scoped",
        "Opaque network",
        "Opaque process",
        "Opaque task",
        "Integer DB",
        "Integer collections",
        "check_vj_fs_resources_vm_native.sh",
        "check_vj_socket_loopback_failure_vm_native.sh",
        "check_vj_process_matrix_vm_native.sh",
        "check_vj_task_close_matrix.sh",
        "testDbCloseAbandoned.vj",
        "check_vj_typed_collections_lookup_vm_native.sh",
        "check_vj_resource_types_vm_native.sh",
        "Marking 019.5 complete from contract docs alone",
        "public file-handle coverage",
    )
    missing = [phrase for phrase in required if phrase not in text]
    errors = [f"contract missing: {phrase}" for phrase in missing]

    if not AGGREGATE.is_file():
        errors.append("aggregate script missing")

    if "## Matrix" not in text:
        errors.append("matrix section missing")

    if errors:
        for error in errors:
            print(f"ERROR: {error}")
        return 1

    print("VJ resource verification: cross-type matrix recorded")
    print("VJ resource verification: fs/socket/process/task/db/collections gates named")
    print("VJ resource verification: docs-only completion rejected")
    return 0


if __name__ == "__main__":
    sys.exit(main())
