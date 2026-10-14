#!/usr/bin/env python3
"""Wave 4f final: remove C IR/codegen twins from build.zig safely."""

from __future__ import annotations

import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
BUILD = ROOT / "build.zig"

sys.path.insert(0, str(ROOT / "scripts"))
from fix_build_cpp_only import IR_MAIN_C, migrate_all_exe_blocks, remove_paths_from_files_arrays  # noqa: E402

IR_SSA_C = {
    "src/ir/cfg.c", "src/ir/ssa.c", "src/ir/ssa_opt.c",
    "src/ir/ir_utils.c", "src/ir/ir_utils_interp.c", "src/ir/ir_serial.c",
}
CODEGEN_C = {
    "src/codegen/optimizer.c", "src/codegen/tail_call.c", "src/codegen/copy_prop.c",
    "src/codegen/strength_reduce.c", "src/codegen/bc_peephole.c", "src/codegen/inline.c",
    "src/codegen/devirt.c", "src/codegen/constant_fold.c", "src/codegen/dce.c",
    "src/codegen/bytecode.c", "src/codegen/bytecode_emitter.c",
    "src/codegen/native.c", "src/codegen/llvm_backend.c", "src/codegen/wasm.c",
}
TWINS = IR_MAIN_C | IR_SSA_C | CODEGEN_C


def remove_addcsource_twins(text: str) -> str:
    for p in TWINS:
        text = re.sub(
            rf'[^\n]*addCSourceFile\(\.\{{[^}}]*b\.path\("{re.escape(p)}"\)[^}}]*\}}\);\n',
            "",
            text,
        )
    return text


def remove_else_branches_with_twins(text: str) -> str:
    """Delete ` else { ... }` when the else body references a C twin path."""
    while True:
        m = re.search(r" else \{", text)
        if not m:
            break
        start = m.start()
        j = m.end()
        depth = 1
        while j < len(text) and depth:
            if text[j] == "{":
                depth += 1
            elif text[j] == "}":
                depth -= 1
            j += 1
        else_body = text[m.end() : j - 1]
        if any(t in else_body for t in TWINS):
            text = text[:start] + text[j:]
            continue
        # skip this else block and search after it
        text = text[:start] + "\0" + text[start + 1 :]
        if text.count("\0") > 500:
            text = text.replace("\0", "")
            break
    return text.replace("\0", "")


def fix_vjbuild(text: str) -> str:
    old = """    // Link compiler pipeline (required by build.c's compile_source_callback)
    vjbuild_exe.addCSourceFile(.{ .file = b.path("src/lexer/preprocessor.c"), .flags = c_flags });
    vjbuild_exe.addCSourceFile(.{ .file = b.path("src/parser/parser.c"), .flags = c_flags });"""
    if old not in text:
        return text
    start = text.index(old)
    end_marker = '    vjbuild_exe.addCSourceFile(.{ .file = b.path("src/codegen/const_prop.c"), .flags = c_flags });'
    end = text.index(end_marker, start)
    repl = """    // Codegen C-only support (lexer/parser/semantic/IR via addCompilerCore* above)
    addCompilerCoreCodegen(b, vjbuild_exe, c_flags, cpp_flags, true, cpp20_codegen_opt, cpp20_codegen_passes, cpp20_codegen_passes2, cpp20_codegen_passes3, cpp20_codegen_bytecode, false);
    vjbuild_exe.addCSourceFile(.{ .file = b.path("src/codegen/bytecode_serial.c"), .flags = c_flags });
    vjbuild_exe.addCSourceFile(.{ .file = b.path("src/codegen/const_prop.c"), .flags = c_flags });"""
    text = text[:start] + repl + text[end:]
    text = text.replace(
        '    vjbuild_exe.addCSourceFile(.{ .file = b.path("src/module/module.c"), .flags = c_flags });\n'
        '    vjbuild_exe.addCSourceFile(.{ .file = b.path("src/module/module_parser.c"), .flags = c_flags });\n',
        '    vjbuild_exe.addCSourceFile(.{ .file = b.path("src/module/module_parser.c"), .flags = c_flags });\n',
        1,
    )
    return text


def inject_ir_codegen_test_helpers(text: str) -> str:
    """Add helpers to IR/codegen unit tests that lost ir.c from file lists."""
    text = re.sub(
        r"    if \(cpp20_ir_ssa\) \{\n(?:        \w+_exe\.addCSourceFile\([^\n]+\n)+"
        r"        \w+_exe\.linkSystemLibrary\(\"c\+\+\"\);\n    \}\n\n",
        "",
        text,
    )

    inject: dict[str, list[str]] = {
        "test_cfg_exe": [
            "addCompilerCoreUtils(b, test_cfg_exe, c_flags, cpp_flags, cpp20_utils, true, true, true);",
            "addCompilerCoreIrMain(b, test_cfg_exe, c_flags, cpp_flags, cpp20_ir_main);",
            "addCompilerCoreIrSsa(b, test_cfg_exe, c_flags, cpp_flags, true, true, false, false, false, false);",
        ],
        "test_ssa_exe": [
            "addCompilerCoreUtils(b, test_ssa_exe, c_flags, cpp_flags, cpp20_utils, true, true, true);",
            "addCompilerCoreIrMain(b, test_ssa_exe, c_flags, cpp_flags, cpp20_ir_main);",
            "addCompilerCoreIrSsa(b, test_ssa_exe, c_flags, cpp_flags, true, true, true, false, false, false);",
        ],
        "test_ssa_opt_exe": [
            "addCompilerCoreUtils(b, test_ssa_opt_exe, c_flags, cpp_flags, cpp20_utils, true, true, true);",
            "addCompilerCoreIrMain(b, test_ssa_opt_exe, c_flags, cpp_flags, cpp20_ir_main);",
            "addCompilerCoreIrSsa(b, test_ssa_opt_exe, c_flags, cpp_flags, true, true, true, true, false, false);",
        ],
        "test_ssa_edge_exe": [
            "addCompilerCoreUtils(b, test_ssa_edge_exe, c_flags, cpp_flags, cpp20_utils, true, true, true);",
            "addCompilerCoreIrMain(b, test_ssa_edge_exe, c_flags, cpp_flags, cpp20_ir_main);",
            "addCompilerCoreIrSsa(b, test_ssa_edge_exe, c_flags, cpp_flags, true, true, true, false, false, false);",
        ],
        "test_const_fold_exe": [
            "addCompilerCoreUtils(b, test_const_fold_exe, c_flags, cpp_flags, cpp20_utils, true, true, true);",
            "addCompilerCoreIrMain(b, test_const_fold_exe, c_flags, cpp_flags, cpp20_ir_main);",
            "addCompilerCoreCodegen(b, test_const_fold_exe, c_flags, cpp_flags, true, false, false, false, true, false, false);",
        ],
        "test_const_prop_exe": [
            "addCompilerCoreUtils(b, test_const_prop_exe, c_flags, cpp_flags, cpp20_utils, true, true, true);",
            "addCompilerCoreIrMain(b, test_const_prop_exe, c_flags, cpp_flags, cpp20_ir_main);",
            "addCompilerCoreCodegen(b, test_const_prop_exe, c_flags, cpp_flags, true, false, false, false, true, false, false);",
        ],
        "test_dce_exe": [
            "addCompilerCoreUtils(b, test_dce_exe, c_flags, cpp_flags, cpp20_utils, true, true, true);",
            "addCompilerCoreIrMain(b, test_dce_exe, c_flags, cpp_flags, cpp20_ir_main);",
            "addCompilerCoreCodegen(b, test_dce_exe, c_flags, cpp_flags, true, false, false, false, true, false, false);",
        ],
        "test_cse_exe": [
            "addCompilerCoreUtils(b, test_cse_exe, c_flags, cpp_flags, cpp20_utils, true, true, true);",
            "addCompilerCoreIrMain(b, test_cse_exe, c_flags, cpp_flags, cpp20_ir_main);",
        ],
        "test_copy_prop_exe": [
            "addCompilerCoreUtils(b, test_copy_prop_exe, c_flags, cpp_flags, cpp20_utils, true, true, true);",
            "addCompilerCoreIrMain(b, test_copy_prop_exe, c_flags, cpp_flags, cpp20_ir_main);",
            "addCompilerCoreCodegen(b, test_copy_prop_exe, c_flags, cpp_flags, true, false, true, false, false, false, false);",
        ],
        "test_algebraic_exe": [
            "addCompilerCoreUtils(b, test_algebraic_exe, c_flags, cpp_flags, cpp20_utils, true, true, true);",
            "addCompilerCoreIrMain(b, test_algebraic_exe, c_flags, cpp_flags, cpp20_ir_main);",
        ],
        "test_strength_reduce_exe": [
            "addCompilerCoreUtils(b, test_strength_reduce_exe, c_flags, cpp_flags, cpp20_utils, true, true, true);",
            "addCompilerCoreIrMain(b, test_strength_reduce_exe, c_flags, cpp_flags, cpp20_ir_main);",
            "addCompilerCoreCodegen(b, test_strength_reduce_exe, c_flags, cpp_flags, true, false, true, false, false, false, false);",
        ],
        "test_regalloc_exe": [
            "addCompilerCoreUtils(b, test_regalloc_exe, c_flags, cpp_flags, cpp20_utils, true, true, true);",
            "addCompilerCoreIrMain(b, test_regalloc_exe, c_flags, cpp_flags, cpp20_ir_main);",
        ],
        "test_ir_utils_exe": [
            "addCompilerCoreUtils(b, test_ir_utils_exe, c_flags, cpp_flags, cpp20_utils, true, true, true);",
            "addCompilerCoreIrMain(b, test_ir_utils_exe, c_flags, cpp_flags, cpp20_ir_main);",
            "addCompilerCoreIrSsa(b, test_ir_utils_exe, c_flags, cpp_flags, true, false, false, true, true, false);",
        ],
        "test_ir_serial_exe": [
            "addCompilerCoreUtils(b, test_ir_serial_exe, c_flags, cpp_flags, cpp20_utils, true, true, true);",
            "addCompilerCoreIrMain(b, test_ir_serial_exe, c_flags, cpp_flags, cpp20_ir_main);",
            "addCompilerCoreIrSsa(b, test_ir_serial_exe, c_flags, cpp_flags, true, false, false, false, false, true);",
        ],
        "test_bytecode_exe": [
            "addCompilerCoreUtils(b, test_bytecode_exe, c_flags, cpp_flags, cpp20_utils, true, true, true);",
            "addCompilerCoreIrMain(b, test_bytecode_exe, c_flags, cpp_flags, cpp20_ir_main);",
            "addCompilerCoreCodegen(b, test_bytecode_exe, c_flags, cpp_flags, true, false, false, false, false, true, false);",
        ],
        "test_bc_peephole_exe": [
            "addCompilerCoreUtils(b, test_bc_peephole_exe, c_flags, cpp_flags, cpp20_utils, true, true, true);",
            "addCompilerCoreIrMain(b, test_bc_peephole_exe, c_flags, cpp_flags, cpp20_ir_main);",
            "addCompilerCoreCodegen(b, test_bc_peephole_exe, c_flags, cpp_flags, true, false, false, true, false, false, false);",
        ],
        "test_native_exe": [
            "addCompilerCoreUtils(b, test_native_exe, c_flags, cpp_flags, cpp20_utils, true, true, true);",
            "addCompilerCoreIrMain(b, test_native_exe, c_flags, cpp_flags, cpp20_ir_main);",
            "addCompilerCoreCodegen(b, test_native_exe, c_flags, cpp_flags, true, false, false, false, false, false, true);",
        ],
        "test_wasm_optimizer_exe": [
            "addCompilerCoreUtils(b, test_wasm_optimizer_exe, c_flags, cpp_flags, cpp20_utils, true, true, true);",
            "addCompilerCoreIrMain(b, test_wasm_optimizer_exe, c_flags, cpp_flags, cpp20_ir_main);",
        ],
        "test_opt_pass_exe": [
            "addCompilerCoreUtils(b, test_opt_pass_exe, c_flags, cpp_flags, cpp20_utils, true, true, true);",
            "addCompilerCoreIrMain(b, test_opt_pass_exe, c_flags, cpp_flags, cpp20_ir_main);",
            "addCompilerCoreCodegen(b, test_opt_pass_exe, c_flags, cpp_flags, true, true, true, true, true, false, false);",
        ],
        "test_opt_integration_exe": [
            "addCompilerCoreUtils(b, test_opt_integration_exe, c_flags, cpp_flags, cpp20_utils, true, true, true);",
            "addCompilerCoreIrMain(b, test_opt_integration_exe, c_flags, cpp_flags, cpp20_ir_main);",
            "addCompilerCoreCodegen(b, test_opt_integration_exe, c_flags, cpp_flags, true, true, true, true, true, false, false);",
        ],
        "test_backend_exe": [
            "addCompilerCoreUtils(b, test_backend_exe, c_flags, cpp_flags, cpp20_utils, true, true, true);",
            "addCompilerCoreIrMain(b, test_backend_exe, c_flags, cpp_flags, cpp20_ir_main);",
            "addCompilerCoreCodegen(b, test_backend_exe, c_flags, cpp_flags, true, false, false, false, false, false, true);",
        ],
        "test_jit_exe": [
            "addCompilerCoreUtils(b, test_jit_exe, c_flags, cpp_flags, cpp20_utils, true, true, true);",
            "addCompilerCoreIrMain(b, test_jit_exe, c_flags, cpp_flags, cpp20_ir_main);",
            "addCompilerCoreCodegen(b, test_jit_exe, c_flags, cpp_flags, true, false, false, false, false, true, false);",
        ],
        "test_optimizer_exe": [
            "addCompilerCoreIrMain(b, test_optimizer_exe, c_flags, cpp_flags, cpp20_ir_main);",
            "addCompilerCoreCodegen(b, test_optimizer_exe, c_flags, cpp_flags, true, true, true, true, true, false, false);",
            "addCompilerCoreUtils(b, test_optimizer_exe, c_flags, cpp_flags, cpp20_utils, true, true, true);",
        ],
        "bench_exe": [
            "addCompilerCoreIrMain(b, bench_exe, c_flags, cpp_flags, cpp20_ir_main);",
            "addCompilerCoreCodegen(b, bench_exe, c_flags, cpp_flags, true, true, true, true, true, false, false);",
            "addCompilerCoreUtils(b, bench_exe, c_flags, cpp_flags, cpp20_utils, true, true, true);",
        ],
    }

    for exe, lines in inject.items():
        if f"addCompilerCoreIrMain(b, {exe}" in text:
            continue
        block = "\n".join(f"    {ln};" if not ln.endswith(";") else f"    {ln}" for ln in lines) + "\n"
        block = block.replace(";;", ";")
        text = re.sub(rf"\n(    {re.escape(exe)}\.linkLibC\(\);)", "\n" + block + r"\1", text, count=1)

    for exe, ssa in [
        ("test_ir_exe", "true, true, false, false, false, false"),
        ("test_ir_builder_exe", "true, true, false, false, false, false"),
    ]:
        if f"addCompilerCoreIrSsa(b, {exe}" in text:
            continue
        line = f"    addCompilerCoreIrSsa(b, {exe}, c_flags, cpp_flags, {ssa});\n"
        text = text.replace(
            f"    addCompilerCoreIrMain(b, {exe}, c_flags, cpp_flags, cpp20_ir_main);\n",
            line + f"    addCompilerCoreIrMain(b, {exe}, c_flags, cpp_flags, cpp20_ir_main);\n",
            1,
        )

    # vjc: add codegen + ir ssa helpers (if blocks may still add dupes - remove manual if blocks later)
    if "addCompilerCoreCodegen(b, vjc_exe" not in text:
        text = text.replace(
            "    addCompilerCoreIrMain(b, vjc_exe, c_flags, cpp_flags, cpp20_ir_main);\n",
            "    addCompilerCoreIrMain(b, vjc_exe, c_flags, cpp_flags, cpp20_ir_main);\n"
            "    addCompilerCoreIrSsa(b, vjc_exe, c_flags, cpp_flags, true, false, false, false, true, true);\n"
            "    addCompilerCoreCodegen(b, vjc_exe, c_flags, cpp_flags, true, cpp20_codegen_opt, cpp20_codegen_passes, cpp20_codegen_passes2, cpp20_codegen_passes3, cpp20_codegen_bytecode, cpp20_codegen_backends);\n",
            1,
        )

    return text


def main() -> None:
    text = BUILD.read_text()
    text = remove_paths_from_files_arrays(text, TWINS)
    text = remove_addcsource_twins(text)
    text = remove_else_branches_with_twins(text)
    text = fix_vjbuild(text)
    text = migrate_all_exe_blocks(text)
    text = inject_ir_codegen_test_helpers(text)
    BUILD.write_text(text)
    print("wave4f_final applied")


if __name__ == "__main__":
    main()
