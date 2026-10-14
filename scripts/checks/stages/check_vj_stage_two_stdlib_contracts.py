#!/usr/bin/env python3
"""LT-021.1: run all Stage Two (011–020) standard-library contract checkers."""

from __future__ import annotations

from pathlib import Path
import subprocess
import sys


ROOT = Path(__file__).resolve().parents[3]

# Ordered by Stage Two owner buckets LT-011 .. LT-020.
STAGE_TWO_CONTRACT_CHECKERS = (
    # 011 filesystem / path
    "scripts/checks/language/check_vj_filesystem_path_inventory.py",
    "scripts/checks/language/check_vj_path_semantics_contract.py",
    "scripts/checks/language/check_vj_filesystem_api_contract.py",
    "scripts/checks/language/check_vj_filesystem_error_ownership_contract.py",
    "scripts/checks/language/check_vj_filesystem_cleanup_platform_contract.py",
    # 012 process
    "scripts/checks/language/check_vj_process_handle_ownership_contract.py",
    "scripts/checks/language/check_vj_process_stdio_exit_contract.py",
    "scripts/checks/language/check_vj_process_timeout_signal_env_contract.py",
    "scripts/checks/language/check_vj_process_shell_rejection_contract.py",
    # 013 network
    "scripts/checks/language/check_vj_network_types_contract.py",
    "scripts/checks/language/check_vj_network_timeout_close_contract.py",
    "scripts/checks/language/check_vj_network_resource_task_contract.py",
    "scripts/checks/language/check_vj_network_http_library_boundary.py",
    # 014 database
    "scripts/checks/language/check_vj_database_driver_inventory.py",
    "scripts/checks/language/check_vj_database_ownership_contract.py",
    "scripts/checks/language/check_vj_database_binding_conversion_contract.py",
    "scripts/checks/language/check_vj_database_migration_recovery_contract.py",
    "scripts/checks/language/check_vj_database_abandoned_cleanup_contract.py",
    # 015 serialization / config
    "scripts/checks/language/check_vj_serialization_config_boundary_contract.py",
    "scripts/checks/language/check_vj_jsonvalue_static_conversion_contract.py",
    "scripts/checks/language/check_vj_serialization_schema_policy_contract.py",
    "scripts/checks/language/check_vj_product_config_fixtures_contract.py",
    "scripts/checks/language/check_vj_serialization_config_docs_contract.py",
    # 016 logging
    "scripts/checks/language/check_vj_logging_levels_fields_context_contract.py",
    "scripts/checks/language/check_vj_logging_sinks_ownership_contract.py",
    "scripts/checks/language/check_vj_logging_redaction_secrets_contract.py",
    "scripts/checks/language/check_vj_product_logging_examples_contract.py",
    # 017 time / randomness / ids
    "scripts/checks/language/check_vj_time_wall_monotonic_contract.py",
    "scripts/checks/language/check_vj_time_timezone_formatting_contract.py",
    "scripts/checks/language/check_vj_randomness_boundaries_contract.py",
    "scripts/checks/language/check_vj_identifier_serialization_contract.py",
    # 018 collections
    "scripts/checks/language/check_vj_collections_iteration_audit.py",
    "scripts/checks/language/check_vj_collections_missing_ops.py",
    "scripts/checks/language/check_vj_collections_semantics_contract.py",
    # 019 resource handles
    "scripts/checks/language/check_vj_resource_handle_inventory.py",
    "scripts/checks/language/check_vj_resource_ownership_defer_contract.py",
    "scripts/checks/language/check_vj_resource_gc_abandoned_cleanup_contract.py",
    "scripts/checks/language/check_vj_resource_invalid_use_diagnostics_contract.py",
    "scripts/checks/language/check_vj_resource_verification_matrix_contract.py",
    # 020 CLI
    "scripts/checks/language/check_vj_cli_argument_help_contract.py",
    "scripts/checks/language/check_vj_cli_subcommand_env_config_contract.py",
    "scripts/checks/language/check_vj_cli_exit_code_contract.py",
    "scripts/checks/language/check_vj_cli_completion_diagnostics_contract.py",
)


def main() -> int:
    missing = [rel for rel in STAGE_TWO_CONTRACT_CHECKERS if not (ROOT / rel).is_file()]
    if missing:
        for rel in missing:
            print(f"ERROR: missing Stage Two contract checker: {rel}")
        return 1

    failures: list[str] = []
    for rel in STAGE_TWO_CONTRACT_CHECKERS:
        print(f"=== Stage Two contract: {rel} ===")
        result = subprocess.run([sys.executable, str(ROOT / rel)], cwd=ROOT)
        if result.returncode != 0:
            failures.append(f"{rel} (exit {result.returncode})")

    if failures:
        print("ERROR: Stage Two stdlib contract lane failed:")
        for failure in failures:
            print(f"  - {failure}")
        return 1

    print(
        f"VJ Stage Two stdlib contracts: {len(STAGE_TWO_CONTRACT_CHECKERS)}/"
        f"{len(STAGE_TWO_CONTRACT_CHECKERS)} checkers passed"
    )
    return 0


if __name__ == "__main__":
    sys.exit(main())
