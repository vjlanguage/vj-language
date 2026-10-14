#!/usr/bin/env python3
"""Wave 4j pass 2: fix mixed C/C++ codegen references in build.zig."""
from __future__ import annotations

import re
from pathlib import Path

BUILD = Path(__file__).resolve().parents[3] / "build.zig"
text = BUILD.read_text()

# Strip codegen .cpp entries from addCSourceFiles blocks (keep C tests).
CODEGEN_CPP = {
    "src/codegen/const_prop.cpp",
    "src/codegen/cse.cpp",
    "src/codegen/algebraic.cpp",
    "src/codegen/loop_opt.cpp",
    "src/codegen/lambda_opt.cpp",
    "src/codegen/escape.cpp",
    "src/codegen/pgo.cpp",
    "src/codegen/opt_pass.cpp",
    "src/codegen/bytecode_serial.cpp",
    "src/codegen/bytecode_verify.cpp",
    "src/codegen/linker.cpp",
    "src/codegen/native_codegen.cpp",
    "src/codegen/native_linker.cpp",
    "src/codegen/native_linker_lld.cpp",
    "src/codegen/linker_diagnostics.cpp",
    "src/codegen/object_file.cpp",
    "src/codegen/object_file_elf.cpp",
    "src/codegen/object_file_macho.cpp",
    "src/codegen/object_file_coff.cpp",
    "src/codegen/backend.cpp",
    "src/codegen/backend_targets.cpp",
    "src/codegen/monomorph.cpp",
}
for path in sorted(CODEGEN_CPP, key=len, reverse=True):
    text = text.replace(f'            "{path}",\n', "")

# vjc / test_build / test_repl codegen support
inserts = [
    (
        "addCompilerCoreCodegen(b, vjc_exe, c_flags, cpp_flags, true, cpp20_codegen_opt, cpp20_codegen_passes, cpp20_codegen_passes2, cpp20_codegen_passes3, cpp20_codegen_bytecode, cpp20_codegen_backends);\n    addCompilerCoreUtils",
        "addCompilerCoreCodegen(b, vjc_exe, c_flags, cpp_flags, true, cpp20_codegen_opt, cpp20_codegen_passes, cpp20_codegen_passes2, cpp20_codegen_passes3, cpp20_codegen_bytecode, cpp20_codegen_backends);\n    addCompilerCoreCodegenSupport(b, vjc_exe, cpp_flags, true, false, true, false, true, false, false);\n    addCompilerCoreUtils",
    ),
    (
        "addCompilerCoreCodegen(b, test_build_exe, c_flags, cpp_flags, true, cpp20_codegen_opt, cpp20_codegen_passes, cpp20_codegen_passes2, cpp20_codegen_passes3, cpp20_codegen_bytecode, false);\n    addCompilerCoreUtils",
        "addCompilerCoreCodegen(b, test_build_exe, c_flags, cpp_flags, true, cpp20_codegen_opt, cpp20_codegen_passes, cpp20_codegen_passes2, cpp20_codegen_passes3, cpp20_codegen_bytecode, false);\n    addCompilerCoreCodegenSupport(b, test_build_exe, cpp_flags, true, false, true, false, false, false, false);\n    addCompilerCoreUtils",
    ),
    (
        "addCompilerCoreCodegen(b, test_repl_exe, c_flags, cpp_flags, true, cpp20_codegen_opt, cpp20_codegen_passes, cpp20_codegen_passes2, cpp20_codegen_passes3, cpp20_codegen_bytecode, false);\n    addCompilerCoreUtils",
        "addCompilerCoreCodegen(b, test_repl_exe, c_flags, cpp_flags, true, cpp20_codegen_opt, cpp20_codegen_passes, cpp20_codegen_passes2, cpp20_codegen_passes3, cpp20_codegen_bytecode, false);\n    addCompilerCoreCodegenSupport(b, test_repl_exe, cpp_flags, true, false, true, false, false, false, false);\n    addCompilerCoreUtils",
    ),
    (
        "addCompilerCoreCodegen(b, test_w15_midend_integration_exe, c_flags, cpp_flags, true, true, true, true, true, false, false);\n    addCompilerCoreUtils",
        "addCompilerCoreCodegen(b, test_w15_midend_integration_exe, c_flags, cpp_flags, true, true, true, true, true, false, false);\n    addCompilerCoreCodegenSupport(b, test_w15_midend_integration_exe, cpp_flags, true, true, false, false, false, false, false);\n    addCompilerCoreUtils",
    ),
]
for old, new in inserts:
    if old not in text:
        raise SystemExit(f"missing anchor: {old[:80]}...")
    text = text.replace(old, new, 1)

# monomorph tests
text = text.replace(
    """    test_monomorph_exe.addCSourceFiles(.{
        .files = &.{
        },
        .flags = getPlatformFlags(target.result),
    });""",
    """    addCompilerCoreCodegenSupport(b, test_monomorph_exe, cpp_flags, false, false, false, false, false, true, false);""",
)
text = text.replace(
    '            "tests/integration/test_generics_integration.c",\n            "src/module/module.c",',
    '            "tests/integration/test_generics_integration.c",\n            "src/module/module.c",',
)
# add monomorph support after ast_compare for generics integration
text = text.replace(
    """    test_generics_integration_exe.addCSourceFile(.{ .file = b.path("src/parser/ast_compare.cpp"), .flags = cpp_flags });
    test_generics_integration_exe.linkSystemLibrary("c++");
    addCompilerCoreLexer(b, test_generics_integration_exe""",
    """    test_generics_integration_exe.addCSourceFile(.{ .file = b.path("src/parser/ast_compare.cpp"), .flags = cpp_flags });
    addCompilerCoreCodegenSupport(b, test_generics_integration_exe, cpp_flags, false, false, false, false, false, true, false);
    test_generics_integration_exe.linkSystemLibrary("c++");
    addCompilerCoreLexer(b, test_generics_integration_exe""",
)

# Exception / VM tests needing bytecode_verify
for exe in [
    "testExceptions_exe",
    "testException_propagation_exe",
    "test_finally_execution_exe",
    "testException_in_handlers_exe",
    "test_ffi_exe",
    "test_bytecode_exe",
    "test_vm_exe",
    "test_vm_debug_exe",
    "test_jit_exe",
]:
    old = f"addCompilerCoreCodegen(b, {exe}, c_flags, cpp_flags, true, false, false, false, false, true, false);\n    {exe}.linkLibC();"
    new = f"addCompilerCoreCodegen(b, {exe}, c_flags, cpp_flags, true, false, false, false, false, true, false);\n    addCompilerCoreCodegenSupport(b, {exe}, cpp_flags, false, false, false, true, false, false, false);\n    {exe}.linkLibC();"
    text = text.replace(old, new)

# opt_pass integration tests
for exe in ["test_opt_pass_exe", "test_opt_integration_exe"]:
    old = f"addCompilerCoreCodegen(b, {exe}, c_flags, cpp_flags, true, true, true, true, true, false, false);\n    addCompilerCoreIrBase"
    new = f"addCompilerCoreCodegen(b, {exe}, c_flags, cpp_flags, true, true, true, true, true, false, false);\n    addCompilerCoreCodegenSupport(b, {exe}, cpp_flags, true, true, false, false, false, false, false);\n    addCompilerCoreIrBase"
    text = text.replace(old, new)

# const_prop / cse / algebraic unit tests - ensure cpp add if split failed
for exe, cg in [
    ("test_const_prop_exe", "src/codegen/const_prop.cpp"),
    ("test_cse_exe", "src/codegen/cse.cpp"),
    ("test_algebraic_exe", "src/codegen/algebraic.cpp"),
]:
    marker = f'{exe}.addCSourceFile(.{{ .file = b.path("{cg}")'
    if marker not in text:
        text = text.replace(
            f"addCompilerCoreCodegen(b, {exe}, c_flags, cpp_flags, true, false, false, false, true, false, false);\n    addCompilerCoreIrBase",
            f"addCompilerCoreCodegen(b, {exe}, c_flags, cpp_flags, true, false, false, false, true, false, false);\n    {exe}.addCSourceFile(.{{ .file = b.path(\"{cg}\"), .flags = cpp_flags }});\n    {exe}.linkSystemLibrary(\"c++\");\n    addCompilerCoreIrBase",
        )

BUILD.write_text(text)
print("wave4j_build_fix2 done")
