#!/usr/bin/env python3
"""Verify the Windows VM JSON facade is exported by the runtime owner."""

from pathlib import Path


ROOT = Path(__file__).resolve().parents[3]
HEADER = ROOT / "src/vm/vm_stdlib.hpp"
IMPLEMENTATION = ROOT / "src/vm/vm_stdlib_json_interop.cpp"

DECLARATIONS = (
    "VJ_API void vj_stdlib_register_json(VjVM* vm);",
    "VJ_API VjValue vj_vm_json_value_to_vj_value(const struct VjJsonValue* value);",
    "VJ_API bool vj_vm_coerce_float_array_elements(VjValue value, size_t array_depth);",
    "VJ_API bool vj_vm_workflow_value_to_json(VjValue value, char** out_text, size_t* out_length);",
)

DEFINITIONS = (
    "void vj_stdlib_register_json(VjVM* vm)",
    "VjValue vj_vm_json_value_to_vj_value(const VjJsonValue* value)",
    "bool vj_vm_coerce_float_array_elements(VjValue value, size_t array_depth)",
    "bool vj_vm_workflow_value_to_json(VjValue value, char** out_text,",
)


def validate(header: str, implementation: str) -> None:
    for declaration in DECLARATIONS:
        if declaration not in header:
            raise ValueError(f"missing exported VM JSON facade declaration: {declaration}")
    for definition in DEFINITIONS:
        if definition not in implementation:
            raise ValueError(f"missing VM JSON facade implementation: {definition}")


def main() -> int:
    header = HEADER.read_text(encoding="utf-8")
    implementation = IMPLEMENTATION.read_text(encoding="utf-8")
    validate(header, implementation)

    mutation = header.replace(DECLARATIONS[1], DECLARATIONS[1].removeprefix("VJ_API "), 1)
    try:
        validate(mutation, implementation)
    except ValueError:
        print("VJ Windows VM JSON facade exports: missing-export negative PASS")
    else:
        raise ValueError("checker accepted a VM JSON facade without VJ_API")

    print("VJ Windows VM JSON facade exports: runtime-owned declarations PASS")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
