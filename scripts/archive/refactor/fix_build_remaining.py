#!/usr/bin/env python3
"""Fix remaining build.zig issues for C++-only deleted modules."""

from __future__ import annotations

import re
from pathlib import Path

BUILD = Path(__file__).resolve().parents[3] / "build.zig"

# C parser infra files superseded by addCompilerCoreParser C++ paths
PARSER_CPP_TWINS = [
    "src/parser/token_stream.c",
    "src/parser/memo_table.c",
    "src/parser/dfa_state.c",
    "src/parser/parse_state.c",
    "src/parser/lookahead_dfa.c",
    "src/parser/ast_clone.c",
    "src/parser/ast_mutate.c",
]

# C codegen files when cpp20_codegen_* defaults are true
CODEGEN_CPP_TWINS = [
    "src/codegen/bytecode.c",
    "src/codegen/bytecode_emitter.c",
    "src/codegen/optimizer.c",
    "src/codegen/tail_call.c",
    "src/codegen/copy_prop.c",
    "src/codegen/strength_reduce.c",
    "src/codegen/bc_peephole.c",
    "src/codegen/inline.c",
    "src/codegen/devirt.c",
    "src/codegen/constant_fold.c",
    "src/codegen/dce.c",
]

# Parser-only tests: remove incorrectly injected full semantic helper
PARSER_ONLY_SEMANTIC_REMOVAL = [
    "test_vj_grammar_exe",
    "test_llstar_parser_exe",
    "test_llstar_statistics_exe",
    "test_llstar_multistatement_exe",
    "test_llstar_control_flow_exe",
    "test_hybrid_examples_exe",
    "test_minimal_parse_exe",
    "test_debug_predict_exe",
    "test_choice_exe",
    "test_parser_bridge_exe",
    "test_llstar_vs_recursive_exe",
    "testStringInterp_parser_exe",
]


def remove_line(content: str, pattern: str) -> str:
    return re.sub(pattern + r"\n?", "", content)


def main() -> None:
    text = BUILD.read_text()

    # 1. Remove duplicate module_parser-only parse support calls
    text = remove_line(
        text,
        r"    addCompilerCoreParseSupport\(b, \w+, c_flags, false, false, false, false, true\);\n",
    )

    # 2. Remove duplicate module.c addCSourceFile when already in files list (same exe block)
    dup_module = re.compile(
        r'(\w+)\.addCSourceFiles\(\{[^}]*"src/module/module\.c"[^}]*\}\);\s*\n'
        r'(?:[^\n]*\n)*?'
        r'    \1\.addCSourceFile\(\{ \.file = b\.path\("src/module/module\.c"\), \.flags = c_flags \}\);\n',
        re.MULTILINE,
    )
    text = dup_module.sub(
        lambda m: m.group(0).split(
            '    ' + m.group(1) + '.addCSourceFile(.{ .file = b.path("src/module/module.c"), .flags = c_flags });'
        )[0]
        + "\n",
        text,
    )

    # 3. Remove semantic from parser-only tests
    for exe in PARSER_ONLY_SEMANTIC_REMOVAL:
        text = remove_line(
            text,
            rf"    addCompilerCoreSemantic\(b, {exe}, c_flags, cpp_flags, cpp20_semantic, (?:true|false)\);\n",
        )

    # 4. Remove parser C twins from file lists
    for path in PARSER_CPP_TWINS:
        text = re.sub(rf'\s*"{re.escape(path)}",\n', "", text)

    # 5. Remove codegen C twins from file lists (cpp paths added via if blocks/helpers)
    for path in CODEGEN_CPP_TWINS:
        text = re.sub(rf'\s*"{re.escape(path)}",\n', "", text)

    # 6. Fix test_package / test_vjpm — always C++ package + utils
    pkg_fix = """    test_package_exe.addCSourceFiles(.{
        .files = &.{
            "tests/package/test_package.c",
        },
        .flags = getPlatformFlags(target.result),
    });
    test_package_exe.addCSourceFile(.{
        .file = b.path("src/package/package.cpp"),
        .flags = cpp_flags,
    });
    addCompilerCoreUtils(b, test_package_exe, c_flags, cpp_flags, true, true, true, false);"""

    text = re.sub(
        r"    test_package_exe\.addCSourceFiles\(\{[^;]+;\s*\}\);\s*"
        r"if \(use_cpp_package\) \{[^}]+\} else \{\s*\}",
        pkg_fix,
        text,
        flags=re.DOTALL,
    )

    vjpm_fix = """    test_vjpm_exe.addCSourceFiles(.{
        .files = &.{
            "tests/package/test_vjpm.c",
        },
        .flags = getPlatformFlags(target.result),
    });
    test_vjpm_exe.addCSourceFile(.{
        .file = b.path("src/package/package.cpp"),
        .flags = cpp_flags,
    });
    addCompilerCoreUtils(b, test_vjpm_exe, c_flags, cpp_flags, true, true, true, false);"""

    text = re.sub(
        r"    test_vjpm_exe\.addCSourceFiles\(\{[^;]+;\s*\}\);\s*"
        r"if \(use_cpp_package\) \{[^}]+\} else \{\s*\}",
        vjpm_fix,
        text,
        flags=re.DOTALL,
    )

    # 7. Minimal semantic tests — add type.cpp dependency
    for exe, cpp_file in [
        ("test_type_compat_exe", "type_compat.cpp"),
        ("test_type_guard_exe", "type_guard.cpp"),
        ("test_semantic_error_exe", "semantic_error.cpp"),
    ]:
        needle = f'    {exe}.addCSourceFile(.{{ .file = b.path("src/semantic/{cpp_file}"), .flags = cpp_flags }});'
        if needle in text and f'{exe}.addCSourceFile(.{{ .file = b.path("src/semantic/type.cpp")' not in text:
            text = text.replace(
                needle,
                needle
                + '\n    '
                + exe
                + '.addCSourceFile(.{ .file = b.path("src/semantic/type.cpp"), .flags = cpp_flags });',
            )

    # 8. test_token_stream — use parser helper instead of hardcoded C
    token_stream_block = """    test_token_stream_exe.addCSourceFiles(.{
        .files = &.{
            "tests/parser/test_token_stream.c",
            "src/platform/platform.c",
        },
        .flags = c_flags,
    });
    addCompilerCoreUtils(b, test_token_stream_exe, c_flags, cpp_flags, true, false, false, false);
    addCompilerCoreLexer(b, test_token_stream_exe, c_flags, cpp_flags, cpp20_lexer);
    addCompilerCoreParseSupport(b, test_token_stream_exe, c_flags, false, true, false, false, false);
    addCompilerCoreParser(b, test_token_stream_exe, c_flags, cpp_flags, cpp20_parser, false, true);"""

    text = re.sub(
        r"    test_token_stream_exe\.addCSourceFiles\(\{[^}]+\}\);\s*"
        r"addCompilerCoreLexer\(b, test_token_stream_exe[^;]+;\s*"
        r"test_token_stream_exe\.linkLibC\(\);",
        token_stream_block + "\n    test_token_stream_exe.linkLibC();",
        text,
        flags=re.DOTALL,
    )

    # 9. test_lookahead_dfa
    lookahead_block = """    test_lookahead_dfa_exe.addCSourceFiles(.{
        .files = &.{
            "tests/parser/test_lookahead_dfa.c",
            "src/platform/platform.c",
        },
        .flags = c_flags,
    });
    addCompilerCoreUtils(b, test_lookahead_dfa_exe, c_flags, cpp_flags, true, false, false, false);
    addCompilerCoreLexer(b, test_lookahead_dfa_exe, c_flags, cpp_flags, cpp20_lexer);
    addCompilerCoreParseSupport(b, test_lookahead_dfa_exe, c_flags, false, true, false, false, false);
    addCompilerCoreParser(b, test_lookahead_dfa_exe, c_flags, cpp_flags, cpp20_parser, false, true);"""

    text = re.sub(
        r"    test_lookahead_dfa_exe\.addCSourceFiles\(\{[^}]+\}\);\s*"
        r"addCompilerCoreLexer\(b, test_lookahead_dfa_exe[^;]+;\s*"
        r"test_lookahead_dfa_exe\.linkLibC\(\);",
        lookahead_block + "\n    test_lookahead_dfa_exe.linkLibC();",
        text,
        flags=re.DOTALL,
    )

    # 10. test_memo_table — C++ memo_table only
    text = re.sub(
        r'"src/parser/memo_table\.c"',
        '"src/parser/memo_table.cpp"',
        text,
        count=1,
    )
    if "test_memo_table_exe.addCSourceFile" not in text.split("test_memo_table_exe")[1].split("test_parse_state_exe")[0]:
        text = text.replace(
            "    test_memo_table_exe.linkLibC();",
            '    test_memo_table_exe.addCSourceFile(.{ .file = b.path("src/parser/memo_table.cpp"), .flags = cpp_flags });\n'
            "    addCompilerCoreUtils(b, test_memo_table_exe, c_flags, cpp_flags, true, false, false, false);\n"
            "    test_memo_table_exe.linkSystemLibrary(\"c++\");\n"
            "    test_memo_table_exe.linkLibC();",
            1,
        )

    # 11. test_parse_state — parser helper
    parse_state_block = """    test_parse_state_exe.addCSourceFiles(.{
        .root = b.path("."),
        .files = &.{
            "tests/parser/test_parse_state.c",
        },
    });
    addCompilerCoreUtils(b, test_parse_state_exe, c_flags, cpp_flags, true, false, false, false);
    addCompilerCoreLexer(b, test_parse_state_exe, c_flags, cpp_flags, cpp20_lexer);
    addCompilerCoreParseSupport(b, test_parse_state_exe, c_flags, false, true, false, false, false);
    addCompilerCoreParser(b, test_parse_state_exe, c_flags, cpp_flags, cpp20_parser, false, true);"""

    text = re.sub(
        r"    test_parse_state_exe\.addCSourceFiles\(\{[^}]+\}\);\s*"
        r"addCompilerCoreLexer\(b, test_parse_state_exe[^;]+;\s*"
        r"test_parse_state_exe\.linkLibC\(\);",
        parse_state_block + "\n    test_parse_state_exe.linkLibC();",
        text,
        flags=re.DOTALL,
    )

    # 12. test_build — remove duplicate module.c line and bytecode C files already handled
    text = remove_line(
        text,
        r"    test_build_exe\.addCSourceFile\(\{ \.file = b\.path\(\"src/module/module\.c\"\), \.flags = c_flags \}\);\n",
    )

    # 13. test_ir_builder / test_native — remove duplicate module.c
    for exe in ["test_ir_builder_exe", "test_native_exe", "test_repl_exe"]:
        text = remove_line(
            text,
            rf"    {exe}\.addCSourceFile\(\{{ \.file = b\.path\(\"src/module/module\.c\"\), \.flags = c_flags \}}\);\n",
        )

    # 14. test_grammar — needs arena
    if "addCompilerCoreArenaOnly(b, test_grammar_exe" not in text:
        text = text.replace(
            "    test_grammar_exe.linkLibC();",
            "    addCompilerCoreArenaOnly(b, test_grammar_exe, cpp_flags);\n    test_grammar_exe.linkLibC();",
            1,
        )

    BUILD.write_text(text)
    print("Applied fixes to build.zig")


if __name__ == "__main__":
    main()
