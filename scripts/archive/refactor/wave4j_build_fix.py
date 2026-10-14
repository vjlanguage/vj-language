#!/usr/bin/env python3
"""Wave 4j: add codegen support helper and migrate build.zig off codegen .c."""
from __future__ import annotations

import re
from pathlib import Path

BUILD = Path(__file__).resolve().parents[3] / "build.zig"
text = BUILD.read_text()

HELPER = '''
fn addCompilerCoreCodegenSupport(
    b: *std.Build,
    exe: *std.Build.Step.Compile,
    cpp_flags: []const []const u8,
    include_opt_passes: bool,
    include_opt_pass: bool,
    include_bytecode_serial: bool,
    include_bytecode_verify: bool,
    include_linker: bool,
    include_monomorph: bool,
    include_wasm_optimizer: bool,
) void {
    if (include_opt_passes) {
        const opt_files = [_][]const u8{
            "src/codegen/const_prop.cpp",
            "src/codegen/cse.cpp",
            "src/codegen/algebraic.cpp",
            "src/codegen/loop_opt.cpp",
            "src/codegen/lambda_opt.cpp",
            "src/codegen/escape.cpp",
            "src/codegen/pgo.cpp",
        };
        for (opt_files) |path| {
            exe.addCSourceFile(.{ .file = b.path(path), .flags = cpp_flags });
        }
    }
    if (include_opt_pass) {
        exe.addCSourceFile(.{ .file = b.path("src/codegen/opt_pass.cpp"), .flags = cpp_flags });
    }
    if (include_bytecode_serial) {
        exe.addCSourceFile(.{ .file = b.path("src/codegen/bytecode_serial.cpp"), .flags = cpp_flags });
    }
    if (include_bytecode_verify) {
        exe.addCSourceFile(.{ .file = b.path("src/codegen/bytecode_verify.cpp"), .flags = cpp_flags });
    }
    if (include_linker) {
        const linker_files = [_][]const u8{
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
        };
        for (linker_files) |path| {
            exe.addCSourceFile(.{ .file = b.path(path), .flags = cpp_flags });
        }
    }
    if (include_monomorph) {
        exe.addCSourceFile(.{ .file = b.path("src/codegen/monomorph.cpp"), .flags = cpp_flags });
    }
    if (include_opt_passes or include_opt_pass or include_bytecode_serial or include_bytecode_verify or
        include_linker or include_monomorph)
    {
        exe.linkSystemLibrary("c++");
    }
}

'''

anchor = "}\n\n\n// Get platform-specific libraries to link"
if anchor not in text:
    raise SystemExit("anchor not found for helper insert")
text = text.replace(anchor, "}\n" + HELPER + "\n// Get platform-specific libraries to link", 1)

# Remove hardcoded codegen .c entries from main vj source list.
CODEGEN_C_LINES = [
    '            "src/codegen/bytecode_serial.c",\n',
    '            "src/codegen/const_prop.c",\n',
    '            "src/codegen/cse.c",\n',
    '            "src/codegen/algebraic.c",\n',
    '            "src/codegen/loop_opt.c",\n',
    '            "src/codegen/lambda_opt.c",\n',
    '            "src/codegen/escape.c",\n',
    '            "src/codegen/partial_eval.c",\n',
    '            "src/codegen/pgo.c",\n',
    '            "src/codegen/linker.c",\n',
    '            "src/codegen/native_codegen.c",\n',
    '            "src/codegen/native_linker.c",\n',
    '            "src/codegen/native_linker_lld.c",\n',
    '            "src/codegen/linker_diagnostics.c",\n',
    '            "src/codegen/object_file.c",\n',
    '            "src/codegen/object_file_elf.c",\n',
    '            "src/codegen/object_file_macho.c",\n',
    '            "src/codegen/object_file_coff.c",\n',
    '            "src/codegen/object_file_ar.c",\n',
    '            "src/codegen/linker_symbols.c",\n',
    '            "src/codegen/backend.c",\n',
    '            "src/codegen/backend_targets.c",\n',
]
for line in CODEGEN_C_LINES:
    text = text.replace(line, "")

# Main vj codegen support after addCompilerCoreCodegen (first occurrence in file)
old_main = """    addCompilerCoreCodegen(b, exe, c_flags, cpp_flags, true, cpp20_codegen_opt, cpp20_codegen_passes, cpp20_codegen_passes2, cpp20_codegen_passes3, cpp20_codegen_bytecode, cpp20_codegen_backends);

    // T-5 Batch B: vm_debug"""
new_main = """    addCompilerCoreCodegen(b, exe, c_flags, cpp_flags, true, cpp20_codegen_opt, cpp20_codegen_passes, cpp20_codegen_passes2, cpp20_codegen_passes3, cpp20_codegen_bytecode, cpp20_codegen_backends);
    addCompilerCoreCodegenSupport(b, exe, cpp_flags, true, false, true, false, true, false, false);

    // T-5 Batch B: vm_debug"""
if old_main not in text:
    raise SystemExit("main vj anchor missing")
text = text.replace(old_main, new_main, 1)

# vjbuild: replace individual C adds
old_vjbuild = """    addCompilerCoreCodegen(b, vjbuild_exe, c_flags, cpp_flags, true, cpp20_codegen_opt, cpp20_codegen_passes, cpp20_codegen_passes2, cpp20_codegen_passes3, cpp20_codegen_bytecode, false);
    vjbuild_exe.addCSourceFile(.{ .file = b.path("src/codegen/bytecode_serial.c"), .flags = c_flags });
    vjbuild_exe.addCSourceFile(.{ .file = b.path("src/codegen/const_prop.c"), .flags = c_flags });
    vjbuild_exe.addCSourceFile(.{ .file = b.path("src/codegen/cse.c"), .flags = c_flags });
    vjbuild_exe.addCSourceFile(.{ .file = b.path("src/codegen/algebraic.c"), .flags = c_flags });
    vjbuild_exe.addCSourceFile(.{ .file = b.path("src/codegen/loop_opt.c"), .flags = c_flags });
    vjbuild_exe.addCSourceFile(.{ .file = b.path("src/codegen/escape.c"), .flags = c_flags });
    vjbuild_exe.addCSourceFile(.{ .file = b.path("src/codegen/partial_eval.c"), .flags = c_flags });"""
new_vjbuild = """    addCompilerCoreCodegen(b, vjbuild_exe, c_flags, cpp_flags, true, cpp20_codegen_opt, cpp20_codegen_passes, cpp20_codegen_passes2, cpp20_codegen_passes3, cpp20_codegen_bytecode, false);
    addCompilerCoreCodegenSupport(b, vjbuild_exe, cpp_flags, true, false, true, false, false, false, false);"""
if old_vjbuild not in text:
    raise SystemExit("vjbuild anchor missing")
text = text.replace(old_vjbuild, new_vjbuild, 1)

# Global: codegen .c -> .cpp in remaining references
text = re.sub(r'"src/codegen/([a-z_0-9]+)\.c"', r'"src/codegen/\1.cpp"', text)

# Fix addCSourceFile lines that still use c_flags for codegen cpp
text = re.sub(
    r'\.addCSourceFile\(\.\{ \.file = b\.path\("src/codegen/[^"]+\.cpp"\), \.flags = c_flags \}\);',
    lambda m: m.group(0).replace("c_flags", "cpp_flags"),
    text,
)

# Slim unit tests: split codegen out of addCSourceFiles with C flags
def split_codegen_from_test_block(content: str, exe: str, test_file: str, codegen_files: list[str]) -> str:
    files_block = "\n".join(f'            "{f}",' for f in [test_file] + codegen_files)
    old = f"""    {exe}.addCSourceFiles(.{{
        .files = &.{{
{files_block}
        }},
        .flags = getPlatformFlags(target.result),
    }});"""
    if old not in content:
        old2 = old.replace("getPlatformFlags(target.result)", "c_flags")
        if old2 not in content:
            return content
        old = old2
    inserts = "\n".join(
        f'    {exe}.addCSourceFile(.{{ .file = b.path("{cg}"), .flags = cpp_flags }});'
        for cg in codegen_files
    )
    new = f"""    {exe}.addCSourceFiles(.{{
        .files = &.{{
            "{test_file}",
        }},
        .flags = getPlatformFlags(target.result),
    }});
{inserts}
    {exe}.linkSystemLibrary("c++");"""
    new2 = new.replace("getPlatformFlags(target.result)", "c_flags")
    return content.replace(old, new2 if "c_flags" in old and "getPlatformFlags" not in old else new, 1)

SPLIT_CASES = [
    ("test_const_prop_exe", "tests/ir/test_const_prop.c", ["src/codegen/const_prop.cpp"]),
    ("test_cse_exe", "tests/ir/test_cse.c", ["src/codegen/cse.cpp"]),
    ("test_algebraic_exe", "tests/ir/test_algebraic.c", ["src/codegen/algebraic.cpp"]),
    ("test_monomorph_exe", "tests/codegen/monomorph.c", ["src/codegen/monomorph.cpp"]),
]
# monomorph test file path - check actual
for exe, test_file, cg in SPLIT_CASES:
    text = split_codegen_from_test_block(text, exe, test_file, cg)

# test_opt_pass and w15 blocks - multi file
MULTI = [
    (
        "test_opt_pass_exe",
        "tests/ir/test_opt_pass.c",
        [
            "src/codegen/opt_pass.cpp",
            "src/codegen/cse.cpp",
            "src/codegen/const_prop.cpp",
            "src/codegen/algebraic.cpp",
            "src/codegen/loop_opt.cpp",
            "src/codegen/escape.cpp",
        ],
    ),
]
for exe, test_file, cg in MULTI:
    text = split_codegen_from_test_block(text, exe, test_file, cg)

BUILD.write_text(text)
print("updated build.zig")
