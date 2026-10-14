#!/usr/bin/env python3
"""Verify the Windows compiler/runtime VM public-symbol ownership boundary."""

from pathlib import Path


ROOT = Path(__file__).resolve().parents[3]
BUILD = ROOT / "build/runtime.zig"
CORE = ROOT / "build/compiler_core.zig"


def validate(build: str, core: str) -> None:
    required_core = (
        "pub fn addCompilerCoreValueCoreWithPublicInterop(",
        "if (include_public_interop) {",
        'b.path("src/vm/value_objects_interop.cpp")',
        "include_public_value_interop: bool,",
        "addCompilerCoreValueCoreWithPublicInterop(b, exe, cpp_flags, include_public_value_interop);",
    )
    for phrase in required_core:
        if phrase not in core:
            raise ValueError(f"VM/value owner split is missing: {phrase}")

    required_build = (
        'compiler_core.addCompilerCoreVmCore(b, vj_application_runtime, c_flags, cpp_flags, true, true, true);',
        'compiler_core.addCompilerCoreVmCore(b, vj_core_vm, c_flags, cpp_flags, true, true, false);',
        'vj_core_vm.root_module.addCMacro("VJ_USE_DLL", "1");',
    )
    for phrase in required_build:
        if phrase not in build:
            raise ValueError(f"Windows VM/runtime owner is missing: {phrase}")


def reject_mutation(build: str, core: str) -> None:
    duplicate_mutation = build.replace(
        'compiler_core.addCompilerCoreVmCore(b, vj_core_vm, c_flags, cpp_flags, true, true, false);',
        'compiler_core.addCompilerCoreVmCore(b, vj_core_vm, c_flags, cpp_flags, true, true, true);',
        1,
    )
    if duplicate_mutation == build:
        raise ValueError("duplicate-owner negative mutation did not apply")
    try:
        validate(duplicate_mutation, core)
    except ValueError:
        pass
    else:
        raise ValueError("checker accepted compiler VM public interop as a second owner")

    import_mutation = build.replace(
        'vj_core_vm.root_module.addCMacro("VJ_USE_DLL", "1");',
        '// compiler VM import boundary removed',
        1,
    )
    if import_mutation == build:
        raise ValueError("DLL-import negative mutation did not apply")
    try:
        validate(import_mutation, core)
    except ValueError:
        return
    raise ValueError("checker accepted a compiler VM without the runtime DLL ABI")


def main() -> int:
    build = BUILD.read_text(encoding="utf-8")
    core = CORE.read_text(encoding="utf-8")
    validate(build, core)
    reject_mutation(build, core)
    print("VJ Windows VM/runtime public owner: single runtime interop owner PASS")
    print("VJ Windows VM/runtime public owner: duplicate-owner negative PASS")
    print("VJ Windows VM/runtime public owner: DLL-import boundary negative PASS")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
