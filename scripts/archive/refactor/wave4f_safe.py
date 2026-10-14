#!/usr/bin/env python3
"""Safe Wave 4f: drop C twin paths, keep C++ if-branches, fix vjbuild."""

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

FLAGS = [
    "cpp20_codegen_opt", "cpp20_codegen_passes", "cpp20_codegen_passes2",
    "cpp20_codegen_passes3", "cpp20_codegen_bytecode", "cpp20_ir_ssa",
]

VJBUILD_OLD = open(ROOT / "scripts/wave4f_vjbuild_old.txt").read() if (ROOT / "scripts/wave4f_vjbuild_old.txt").exists() else None


def remove_addcsource_twins(text: str) -> str:
    for p in TWINS:
        text = re.sub(
            rf'[^\n]*addCSourceFile\(\.\{{[^}}]*b\.path\("{re.escape(p)}"\)[^}}]*\}}\);\n',
            "",
            text,
        )
    return text


def collapse_if_else_to_if_branch(text: str, flag: str) -> str:
    """Turn `if (flag) { cpp } else { c }` into `if (flag) { cpp }`."""
    needle = f"if ({flag}) {{"
    out: list[str] = []
    lines = text.splitlines(keepends=True)
    i = 0
    while i < len(lines):
        if lines[i].strip() != needle:
            out.append(lines[i])
            i += 1
            continue
        start = i
        j = i + 1
        depth = 1
        while j < len(lines) and depth:
            depth += lines[j].count("{") - lines[j].count("}")
            j += 1
        block = lines[start:j]
        joined = "".join(block)
        if j < len(lines) and lines[j].strip() == "} else {":
            k = j + 1
            depth = 1
            while k < len(lines) and depth:
                depth += lines[k].count("{") - lines[k].count("}")
                k += 1
            else_body = "".join(lines[j + 1 : k - 1])
            if any(t in else_body for t in TWINS):
                out.extend(block)
                i = k
                continue
        out.extend(block)
        i = j
    return "".join(out)


def main() -> None:
    text = BUILD.read_text()
    for paths in (TWINS,):
        text = remove_paths_from_files_arrays(text, paths)
    text = remove_addcsource_twins(text)
    for flag in FLAGS:
        text = collapse_if_else_to_if_branch(text, flag)

    # vjbuild: drop duplicate manual pipeline (helpers already wired above)
    old = """    // Link compiler pipeline (required by build.c's compile_source_callback)
    vjbuild_exe.addCSourceFile(.{ .file = b.path("src/lexer/preprocessor.c"), .flags = c_flags });
    vjbuild_exe.addCSourceFile(.{ .file = b.path("src/parser/parser.c"), .flags = c_flags });"""
    if old in text:
        # remove from old marker through bc_peephole if/else (inclusive)
        start = text.index(old)
        end_marker = '    vjbuild_exe.addCSourceFile(.{ .file = b.path("src/codegen/const_prop.c"), .flags = c_flags });'
        end = text.index(end_marker, start)
        repl = """    // Codegen C-only support (lexer/parser/semantic/IR via addCompilerCore* above)
    addCompilerCoreCodegen(b, vjbuild_exe, c_flags, cpp_flags, true, cpp20_codegen_opt, cpp20_codegen_passes, cpp20_codegen_passes2, cpp20_codegen_passes3, cpp20_codegen_bytecode, false);
    vjbuild_exe.addCSourceFile(.{ .file = b.path("src/codegen/bytecode_serial.c"), .flags = c_flags });
    vjbuild_exe.addCSourceFile(.{ .file = b.path("src/codegen/const_prop.c"), .flags = c_flags });"""
        text = text[:start] + repl + text[end:]

    # vjbuild duplicate module.c tail
    text = text.replace(
        '    vjbuild_exe.addCSourceFile(.{ .file = b.path("src/module/module.c"), .flags = c_flags });\n'
        '    vjbuild_exe.addCSourceFile(.{ .file = b.path("src/module/module_parser.c"), .flags = c_flags });\n',
        '    vjbuild_exe.addCSourceFile(.{ .file = b.path("src/module/module_parser.c"), .flags = c_flags });\n',
        1,
    )

    text = migrate_all_exe_blocks(text)
    BUILD.write_text(text)

    remaining = [p for p in TWINS if f'"{p}"' in BUILD.read_text() or f'.path("{p}")' in BUILD.read_text()]
    print("remaining active twin refs:", len(remaining))
    for p in remaining[:10]:
        print(" ", p)


if __name__ == "__main__":
    main()
