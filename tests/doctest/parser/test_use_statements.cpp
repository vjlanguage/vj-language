#include <memory>

#include "doctest/doctest.h"
#include "vj/arena.hpp"
#include "vj/ast.hpp"
using enum ASTDeclType;
#include "vj/module.hpp"

extern "C" {
#include "parser/llstar_test_helpers.h"
}

namespace {

using ArenaOwner = std::unique_ptr<Arena, decltype(&arena_destroy)>;

ASTProgram* parse_source(Arena* arena, const char* source, bool* had_error) {
    return test_parse_program_llstar(source, arena, had_error);
}

}  // namespace

TEST_CASE("reserved use forms are rejected") {
    const char* const cases[] = {
        "use module::item;",
        "use module::item as alias;",
        "use module::{first, second as local};",
        "use module::*;",
        "pub use module::item;",
        "mod nested { use module::item; }",
    };
    for (const char* source : cases) {
        ArenaOwner arena(arena_create(static_cast<size_t>(1024) * 1024), arena_destroy);
        REQUIRE(arena != nullptr);
        bool had_error = false;
        const ASTProgram* program = parse_source(arena.get(), source, &had_error);
        REQUIRE(program != nullptr);
        REQUIRE(had_error);
    }
}

TEST_CASE("canonical import binding forms parse with their declared kinds") {
    const char* const cases[] = {
        "import { first, second as local } from \"module\";",
        "import * as module from \"module\";",
        "import module from \"module\";",
        "import \"module\";",
    };
    const VJImportKind kinds[] = {
        IMPORT_NAMED,
        IMPORT_NAMESPACE,
        IMPORT_MODULE_ALIAS,
        IMPORT_SIDE_EFFECT,
    };
    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i) {
        ArenaOwner arena(arena_create(static_cast<size_t>(1024) * 1024), arena_destroy);
        REQUIRE(arena != nullptr);
        bool had_error = false;
        const ASTProgram* program = parse_source(arena.get(), cases[i], &had_error);
        REQUIRE(program != nullptr);
        REQUIRE_FALSE(had_error);
        REQUIRE(program->decl_count == 1);
        REQUIRE(program->declarations[0]->type == DECL_IMPORT);
        REQUIRE(program->declarations[0]->as.import->kind == kinds[i]);
    }
}

TEST_CASE("canonical reexport forms parse with their declared kinds") {
    const char* const cases[] = {
        "export { first, second as local } from \"module\";",
        "export * from \"module\";",
        "export * as module from \"module\";",
    };
    const VJExportKind kinds[] = {
        EXPORT_NAMED,
        EXPORT_ALL,
        EXPORT_ALL_AS,
    };
    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i) {
        ArenaOwner arena(arena_create(static_cast<size_t>(1024) * 1024), arena_destroy);
        REQUIRE(arena != nullptr);
        bool had_error = false;
        const ASTProgram* program = parse_source(arena.get(), cases[i], &had_error);
        REQUIRE(program != nullptr);
        REQUIRE_FALSE(had_error);
        REQUIRE(program->decl_count == 1);
        REQUIRE(program->declarations[0]->type == DECL_EXPORT);
        REQUIRE(program->declarations[0]->as.export_decl->kind == kinds[i]);
    }
}
