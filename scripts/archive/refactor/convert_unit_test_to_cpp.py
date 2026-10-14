#!/usr/bin/env python3
"""Mechanical converter: tests/unit/test_*.c -> test_*.cpp using test.hpp (Week 13 Day 64)."""
from __future__ import annotations

import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]


def strip_c_boilerplate(body: str) -> str:
    body = re.sub(r"/\*\*.*?\*/\s*\n", "", body, count=1, flags=re.DOTALL)
    for inc in (
        '#include <stdio.h>\n',
        '#include <stdlib.h>\n',
        '#include <string.h>\n',
        '#include <stdbool.h>\n',
        '#include <assert.h>\n',
        '#include "vj/type.hpp"\n',
        '#include "vj/type_checker.hpp"\n',
        '#include "vj/symbol_table.hpp"\n',
        '#include "vj/arena.hpp"\n',
        '#include "vj/monomorph.hpp"\n',
        '#include "vj/ir.hpp"\n',
        '#include "vj/ast.hpp"\n',
    ):
        body = body.replace(inc, "", 1)
    return body


def assert_to_expect(body: str) -> str:
    body = re.sub(r"\bNULL\b", "nullptr", body)
    lines = []
    for line in body.split("\n"):
        m = re.match(r"^(\s*)assert\((.+)\);\s*(//.*)?$", line)
        if m:
            comment = m.group(3) or ""
            line = f"{m.group(1)}EXPECT({m.group(2)});{comment}"
        lines.append(line)
    return "\n".join(lines)


def convert_generics() -> None:
    src = (ROOT / "tests/unit/test_generics.c").read_text()
    body = strip_c_boilerplate(src)
    body = assert_to_expect(body)

    # Remove old setup/teardown/static state/main
    body = re.sub(
        r"static Arena test_arena;.*?static void test_teardown\(void\) \{[^}]+\}\n\n",
        "",
        body,
        flags=re.DOTALL,
    )
    body = re.sub(r"static void (test_\w+)\(void\) \{\n", r"TEST(\1) {\n    vj::test::FixtureRunner<GenericsFixture> fx;\n    TypeContext& ctx = fx->ctx;\n", body)
    body = re.sub(r'    printf\("  [^"]+\.\.\."\);\n', "", body)
    body = re.sub(r'    printf\(" PASSED\\n"\);\n', "", body)
    body = re.sub(r"int main\(void\) \{.*", "", body, flags=re.DOTALL)

    header = '''/**
 * @file test_generics.cpp
 * @brief Unit tests for generic type system (Week 13 test.hpp migration)
 *
 * Build: zig build test-generics
 * Rollback: -Duse_cpp_generics_tests=false
 */

#include "test.hpp"

extern "C" {
#include "vj/type.hpp"
#include "vj/arena.hpp"
}

#include <cstring>

namespace {

struct GenericsFixture : vj::test::TestFixture {
    Arena test_arena{};
    TypeContext ctx{};

    void SetUp() override {
        arena_init(&test_arena, 1024 * 1024);
        type_context_init(&ctx, &test_arena);
    }

    void TearDown() override {
        type_context_destroy(&ctx);
        arena_destroy_contents(&test_arena);
    }
};

} // namespace

'''

    tests = re.findall(r"TEST\((test_\w+)\)", body)
    footer = "\nint main() {\n    TEST_SUITE_BEGIN(\"Generic Type System\");\n"
    for t in tests:
        footer += f"    RUN_TEST({t});\n"
    footer += "    TEST_SUITE_END();\n}\n"

    out = header + body.strip() + footer
    (ROOT / "tests/unit/test_generics.cpp").write_text(out)
    print(f"wrote test_generics.cpp ({len(tests)} tests)")


def convert_generics_semantic() -> None:
    src = (ROOT / "tests/unit/test_generics_semantic.c").read_text()
    body = strip_c_boilerplate(src)
    body = assert_to_expect(body)

    body = re.sub(
        r"static Arena test_arena;.*?static void test_teardown\(void\) \{[^}]+\}\n\n",
        "",
        body,
        flags=re.DOTALL,
    )
    body = re.sub(
        r"static void (test_\w+)\(void\) \{\n",
        r"TEST(\1) {\n    vj::test::FixtureRunner<GenericsSemanticFixture> fx;\n",
        body,
    )
    body = body.replace("&checker", "&fx->checker")
    body = re.sub(r'    printf\("  [^"]+\.\.\."\);\n', "", body)
    body = re.sub(r'    printf\(" PASSED\\n"\);\n', "", body)
    body = re.sub(r"int main\(void\) \{.*", "", body, flags=re.DOTALL)

    header = '''/**
 * @file test_generics_semantic.cpp
 * @brief Unit tests for generic semantic analysis (Week 13 test.hpp migration)
 */

#include "test.hpp"

extern "C" {
#include "vj/type.hpp"
#include "vj/type_checker.hpp"
#include "vj/symbol_table.hpp"
#include "vj/arena.hpp"
}

namespace {

struct GenericsSemanticFixture : vj::test::TestFixture {
    Arena test_arena{};
    TypeContext type_ctx{};
    SymbolTable* symbols = nullptr;
    TypeChecker checker{};

    void SetUp() override {
        arena_init(&test_arena, 1024 * 1024);
        type_context_init(&type_ctx, &test_arena);
        symbols = symbol_table_create();
        type_checker_init(&checker, &type_ctx, symbols, &test_arena);
    }

    void TearDown() override {
        type_checker_destroy(&checker);
        symbol_table_destroy(symbols);
        type_context_destroy(&type_ctx);
        arena_destroy_contents(&test_arena);
        symbols = nullptr;
    }
};

} // namespace

'''

    tests = re.findall(r"TEST\((test_\w+)\)", body)
    footer = "\nint main() {\n    TEST_SUITE_BEGIN(\"Generic Semantic Analysis\");\n"
    for t in tests:
        footer += f"    RUN_TEST({t});\n"
    footer += "    TEST_SUITE_END();\n}\n"

    out = header + body.strip() + footer
    (ROOT / "tests/unit/test_generics_semantic.cpp").write_text(out)
    print(f"wrote test_generics_semantic.cpp ({len(tests)} tests)")


def convert_monomorph() -> None:
    src = (ROOT / "tests/unit/test_monomorph.c").read_text()
    body = strip_c_boilerplate(src)

    # Remove custom test framework + fixture + main
    body = re.sub(
        r"// =+\n// Test Framework\n// =+.*?// =+\n// Context Tests\n// =+\n",
        "// ============================================================================\n// Context Tests\n// ============================================================================\n",
        body,
        flags=re.DOTALL,
    )
    body = re.sub(
        r"static Arena\* g_arena.*?static void teardown\(void\) \{[^}]+\}\n\n",
        "",
        body,
        flags=re.DOTALL,
    )

    body = re.sub(r"\bNULL\b", "nullptr", body)
    body = re.sub(
        r"static bool (test_\w+)\(void\) \{\n    setup\(\);\n",
        r"TEST(\1) {\n    vj::test::FixtureRunner<MonomorphFixture> fx;\n",
        body,
    )
    body = re.sub(r"\n    teardown\(\);\n    return true;\n\}", "\n}", body)
    body = re.sub(
        r'TEST_ASSERT\(([^,]+),\s*"([^"]+)"\);',
        r'EXPECT(\1);',
        body,
    )
    body = re.sub(r"int main\(void\) \{.*", "", body, flags=re.DOTALL)

    header = '''/**
 * @file test_monomorph.cpp
 * @brief Unit tests for generic monomorphization (Week 13 test.hpp migration)
 */

#include "test.hpp"

extern "C" {
#include "vj/monomorph.hpp"
#include "vj/type.hpp"
#include "vj/ir.hpp"
#include "vj/arena.hpp"
#include "vj/symbol_table.hpp"
#include "vj/ast.hpp"
}

#include <cstring>

namespace {

struct MonomorphFixture : vj::test::TestFixture {
    Arena* arena = nullptr;
    TypeContext types{};
    SymbolTable* symbols = nullptr;
    IRModule* module = nullptr;

    void SetUp() override {
        arena = arena_create(64 * 1024);
        type_context_init(&types, arena);
        symbols = symbol_table_create();
        module = ir_module_create("test_module");
    }

    void TearDown() override {
        if (module) {
            ir_module_destroy(module);
            module = nullptr;
        }
        type_context_destroy(&types);
        if (arena) {
            arena_destroy(arena);
            arena = nullptr;
        }
        symbols = nullptr;
    }
};

} // namespace

#define g_arena fx->arena
#define g_types fx->types
#define g_symbols fx->symbols
#define g_module fx->module

'''

    tests = re.findall(r"TEST\((test_\w+)\)", body)
    footer = "\n#undef g_arena\n#undef g_types\n#undef g_symbols\n#undef g_module\n\n"
    footer += "int main() {\n    TEST_SUITE_BEGIN(\"Monomorphization\");\n"
    for t in tests:
        footer += f"    RUN_TEST({t});\n"
    footer += "    TEST_SUITE_END();\n}\n"

    # Inject fx macro block - tests need `auto& fx =` - use macro approach
    # Replace g_arena references - already have #define g_arena fx->arena but fx not in scope
    # Fix: each TEST already has FixtureRunner<MonomorphFixture> fx;
    out = header + body.strip() + footer
    out = re.sub(
        r"([\w]+\*)\s+(\w+)\s*=\s*arena_alloc\(([^;]+)\);",
        r"\1 \2 = static_cast<\1>(arena_alloc(\3));",
        out,
    )
    out = re.sub(
        r'((?:->\w+|\w+\[[^\]]+\]\.name|decl->as\.func\.name))\s*=\s*"([^"]*)";',
        r'\1 = const_cast<char*>("\2");',
        out,
    )
    (ROOT / "tests/unit/test_monomorph.cpp").write_text(out)
    print(f"wrote test_monomorph.cpp ({len(tests)} tests)")


def main() -> None:
    convert_generics()
    convert_generics_semantic()
    convert_monomorph()


if __name__ == "__main__":
    main()
