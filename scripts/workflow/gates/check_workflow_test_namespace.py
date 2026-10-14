#!/usr/bin/env python3
"""Enforce semantic namespaces for the native workflow shell-test corpus."""

from __future__ import annotations

from pathlib import Path
import sys


ROOT = Path(__file__).resolve().parents[3]
TESTS = ROOT / "scripts" / "workflow" / "tests"


def expected_namespace(name: str) -> str:
    stem = name.removeprefix("test_workflow_").removesuffix(".sh")
    if name in {
        "test_workflow_ir.sh",
        "test_workflow_cli_input.sh",
        "test_workflow_source_native.sh",
        "test_workflow_source_native_build.sh",
        "test_workflow_source_native_host.sh",
        "test_workflow_source_native_parallel_failure.sh",
    }:
        return "support/source"
    if name in {
        "test_workflow_output_literal_native.sh",
        "test_workflow_runtime_expression_sinks_native.sh",
        "test_workflow_schema_result_sink_probe_native.sh",
    }:
        return "support/probes"

    controls = (
        "cancel",
        "compensation",
        "fanout",
        "foreach",
        "join",
        "once",
        "parallel",
        "reduce",
        "retry",
        "timeout",
        "try",
        "multiple_catch",
    )
    if stem.startswith(controls) or any(f"_{item}_" in stem for item in controls) or stem.endswith(controls):
        return "controls"
    if stem.startswith("imported_"):
        return "modules/imported"
    if stem.startswith("recursive_"):
        return "types/recursive"
    if stem.startswith("nullable_"):
        return "types/nullable"
    if stem.startswith(("generic_", "named_schema_", "schema_")):
        return "types/schema"
    if stem.startswith(("dynamic_", "mutable_")):
        return "expressions/dynamic"
    if stem.startswith(("nested_", "shallow_", "array_", "tuple_")):
        return "data/destructuring"
    if stem.startswith(
        (
            "any_array_",
            "bool_array_",
            "float_array_",
            "int_array_",
            "integer_array_",
            "object_array_",
            "string_array_",
            "typed_array_",
            "fixed_array_",
            "nullable_array_",
        )
    ):
        return "data/arrays"
    if stem.startswith(("object_", "map_", "aggregate_")):
        return "data/aggregates"
    if stem.startswith(
        (
            "any_",
            "bool_",
            "boolean_",
            "float_",
            "int_",
            "integer_",
            "null_",
            "numeric_",
            "scalar_",
            "string_",
            "mixed_",
            "reverse_",
        )
    ):
        return "data/scalars"
    if stem.startswith(("activity_", "builtin_", "member_", "output_", "static_", "choose_")):
        return "activities"
    if stem.startswith("binary_"):
        return "expressions/arithmetic"
    if stem.startswith(("source_", "runtime_")):
        return "support/source"
    raise ValueError(f"no namespace rule for {name}")


def main() -> int:
    direct = sorted(TESTS.glob("*.sh"))
    all_shell = sorted(TESTS.rglob("*.sh"))
    allowed_namespaces = {
        "activities",
        "control",
        "data",
        "expression",
        "infrastructure",
        "module",
        "type",
    }
    errors: list[str] = []
    for path in direct:
        errors.append(f"flat test file: {path.relative_to(ROOT)}")
    for path in all_shell:
        relative = path.relative_to(TESTS)
        if relative.parts[0] not in allowed_namespaces:
            errors.append(f"unknown namespace: {path.relative_to(ROOT)}")
        if path.name.startswith("test_workflow_"):
            errors.append(f"legacy filename prefix: {path.relative_to(ROOT)}")
        if relative.parts[0] != "activities" and len(relative.parts) < 3:
            errors.append(f"namespace must include an owner and leaf directory: {path.relative_to(ROOT)}")
    if errors:
        print("status=FAILED")
        for error in errors:
            print(error)
        return 1
    print(f"status=OK workflow_test_scripts={len(all_shell)} namespaces=enforced")
    return 0


if __name__ == "__main__":
    sys.exit(main())
