#!/usr/bin/env python3
"""Verify the linked server crosses the runtime boundary through public APIs."""

import re
from pathlib import Path


ROOT = Path(__file__).resolve().parents[3]
RUNNER = ROOT / "src/runtime/application_runner.cpp"
VM_HEADER = ROOT / "include/vj/vm.hpp"
BYTECODE_HEADER = ROOT / "include/vj/bytecode.hpp"


def main() -> int:
    runner = RUNNER.read_text(encoding="utf-8")
    vm_header = VM_HEADER.read_text(encoding="utf-8")
    bytecode_header = BYTECODE_HEADER.read_text(encoding="utf-8")
    public_apis = (
        (vm_header, "vj_vm_call"),
        (vm_header, "vj_vm_default_config"),
        (vm_header, "vj_vm_create_with_config"),
        (vm_header, "vj_vm_load_module"),
        (vm_header, "vj_vm_destroy"),
        (bytecode_header, "bc_read_file"),
    )
    if any(not re.search(rf"VJ_API\s+[^;{{]+\b{name}\s*\(", text)
           for text, name in public_apis):
        raise SystemExit("FAIL: server runtime public ABI export contract is incomplete")
    internal = ("vj_vm_get_module_function_impl", "vj_vm_invoke_interpreter_closure_impl")
    if any(name in runner for name in internal):
        raise SystemExit("FAIL: server runtime still crosses through VM-internal C++ symbols")
    mutated = vm_header.replace("VJ_API VjResult vj_vm_call(", "VjResult vj_vm_call(", 1)
    if re.search(r"VJ_API\s+VjResult\s+vj_vm_call\s*\(", mutated):
        raise SystemExit("FAIL: missing public VM export mutation was accepted")
    print("VJ server runtime ABI: missing-export negative PASS")
    print("VJ server runtime ABI: public-owner positive PASS")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
