/**
 * @file test_module_edge_cases.cpp
 * @brief Tests for module system edge cases and refinements
 */

#include "vj/ast.hpp"
#include "vj/ast.hpp"
using enum ASTDeclType;
#include "vj/ast.hpp"
using enum ASTExprType;
#include "vj/ast.hpp"
using enum ASTStmtType;
#include "vj/symbol_table.hpp"
#include "vj/scope.hpp"
#include "vj/type_checker.hpp"
#include "vj/semantic_analyzer.hpp"
#include "../../src/module/package_manifest.hpp"
#include "vj/arena.hpp"
#include "vj/type.hpp"
using enum TypeKind;
#include "vj/module.hpp"
extern "C" {
#include "vj/llstar_parser.hpp"
}

#include "../parser/llstar_test_helpers.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cassert>
#include <filesystem>
#include <sys/stat.h>
#include <unistd.h>


// Test counters
static int tests_run = 0;
static int tests_passed = 0;
static int tests_failed = 0;

#define TEST(name) \
    static void test_##name(void); \
    static void test_##name(void)

#define RUN_TEST(name) do { \
    printf("Running test: %s... ", #name); \
    tests_run++; \
    test_##name(); \
    tests_passed++; \
    printf("PASSED\n"); \
} while(0)

#define ASSERT(cond) do { \
    if (static_cast<bool>(cond) == false) { \
        printf("FAILED\n"); \
        printf("  Assertion failed: %s\n", #cond); \
        printf("  File: %s, Line: %d\n", __FILE__, __LINE__); \
        tests_failed++; \
        return; \
    } \
} while(0)

#define ASSERT_STR_EQ(a, b) ASSERT(strcmp((a), (b)) == 0)
#define ASSERT_NOT_NULL(x) ASSERT((x) != nullptr)
#define ASSERT_NULL(x) ASSERT((x) == nullptr)

static bool write_text_file(const char* path, const char* content) {
    FILE* file = fopen(path, "wb");
    if (!file) return false;
    size_t const len = strlen(content);
    size_t const written = fwrite(content, 1, len, file);
    fclose(file);
    return written == len;
}

static bool make_temp_dir(char* buffer, size_t size) {
    if (!buffer || size < 32) return false;
    snprintf(buffer, size, "/tmp/vj-module-cycle-XXXXXX");
    return mkdtemp(buffer) != nullptr;
}

static void cleanup_temp_module_dir(const char* dir) {
    if (!dir || dir[0] == '\0') return;

    const char* const files[] = {
        "/pkg/util.vj", "/sub/types.vj", "/sub/api.vj", "/a.vj", "/b.vj", "/c.vj", "/entry.vj",
    };

    for (size_t i = 0; i < sizeof(files) / sizeof(files[0]); i++) {
        char path[1024];
        snprintf(path, sizeof(path), "%s%s", dir, files[i]);
        unlink(path);
    }

    char nested_dir[1024];
    snprintf(nested_dir, sizeof(nested_dir), "%s/sub", dir);
    rmdir(nested_dir);
    char package_dir[1024];
    snprintf(package_dir, sizeof(package_dir), "%s/pkg", dir);
    rmdir(package_dir);
    rmdir(dir);
}

static ASTProgram* parse_program_source(Arena* arena, const char* source) {
    return test_parse_program_llstar(source, arena);
}

static bool contains_undefined_diagnostic(const char* message) {
    return (message != nullptr) && (strstr(message, "Undefined") != nullptr ||
                                    strstr(message, "Cannot resolve") != nullptr);
}

static bool contains_semantic_failure_diagnostic(const char* message) {
    return (message != nullptr) && message[0] != '\0' &&
           (contains_undefined_diagnostic(message) || strstr(message, "Semantic error") != nullptr);
}

static bool create_relative_signature_fixture_files(char* temp_dir, size_t temp_dir_size,
                                                    char* types_path, size_t types_path_size,
                                                    char* api_path, size_t api_path_size,
                                                    char* entry_path, size_t entry_path_size) {
    if (!make_temp_dir(temp_dir, temp_dir_size)) {
        return false;
    }
    char nested_dir[1024];
    snprintf(nested_dir, sizeof(nested_dir), "%s/sub", temp_dir);
    if (mkdir(nested_dir, 0755) != 0) {
        return false;
    }
    snprintf(types_path, types_path_size, "%s/sub/types.vj", temp_dir);
    snprintf(api_path, api_path_size, "%s/sub/api.vj", temp_dir);
    snprintf(entry_path, entry_path_size, "%s/entry.vj", temp_dir);
    return write_text_file(types_path,
                           "export struct Payload {\n"
                           "    value: int,\n"
                           "}\n") &&
           write_text_file(api_path,
                           "import * as types from \"./types\";\n"
                           "export func readPayload(payload: types.Payload) -> int {\n"
                           "    return payload.value;\n"
                           "}\n") &&
           write_text_file(entry_path,
                           "import { readPayload } from \"./sub/api\";\n"
                           "func main() -> int {\n"
                           "    return 0;\n"
                           "}\n");
}

static SemanticAnalyzer* create_edge_case_semantic_analyzer(Arena* arena,
                                                            const char* project_root,
                                                            const char* source_path) {
    TypeContext* type_ctx = static_cast<TypeContext*>(arena_alloc(arena, sizeof(TypeContext)));
    if (type_ctx == nullptr || !type_context_init(type_ctx, arena)) {
        return nullptr;
    }

    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, type_ctx, arena);
    if (analyzer == nullptr) {
        return nullptr;
    }
    analyzer->source_path = source_path;

    VJModuleResolverConfig const config = {.search_paths = nullptr,
                                           .search_path_count = 0,
                                           .std_lib_path = nullptr,
                                           .project_root = project_root,
                                           .allow_relative = true,
                                           .allow_absolute = true};
    module_loader_free(analyzer->module_loader);
    analyzer->module_loader = module_loader_create(arena, &config);
    analyzer->canonical_stdlib_path = config.std_lib_path;
    if (analyzer->module_loader == nullptr) {
        return nullptr;
    }
    semantic_register_builtins(analyzer);
    return analyzer;
}

static VJModule* create_unfinalized_type_module(Arena* arena, TypeContext* type_ctx) {
    if (arena == nullptr || type_ctx == nullptr) {
        return nullptr;
    }
    VJModule* module = module_create(arena, "pkg", 3, "/project/pkg.vj", 15);
    if (module == nullptr) {
        return nullptr;
    }
    module->resolved_path = const_cast<char*>("/project/pkg.vj");
    module->resolved_path_length = strlen(module->resolved_path);
    module->status = MODULE_STATUS_ERROR;
    module->compile_phase = MODULE_COMPILE_PHASE_SEMANTIC_BOUND;
    module->ast = static_cast<ASTProgram*>(arena_alloc(arena, sizeof(ASTProgram)));
    if (module->ast == nullptr) {
        return nullptr;
    }
    memset(module->ast, 0, sizeof(ASTProgram));
    module->semantic_symbol_table = symbol_table_create();
    if (module->semantic_symbol_table == nullptr) {
        return nullptr;
    }

    SourceLocation const loc{};
    Symbol* exported_type = symbol_table_define(
        static_cast<SymbolTable*>(module->semantic_symbol_table), "Value", SYMBOL_TYPE, 0, loc);
    if (exported_type == nullptr) {
        return nullptr;
    }
    symbol_set_type(exported_type, type_int(type_ctx));
    return module;
}

struct ModuleAccessTypeCheckFixture {
    TypeContext* type_ctx;
    SymbolTable* symbols;
    VJModuleLoader* loader;
    ASTExpr const* expression;
};

static bool create_module_access_typecheck_fixture(Arena* arena, const char* source,
                                                   const char* exported_name, SymbolKind kind,
                                                   bool assign_exported_type,
                                                   ModuleAccessTypeCheckFixture* fixture);

static bool create_scope_access_failure_fixture(Arena* arena, bool alias_has_data,
                                                ModuleAccessTypeCheckFixture* fixture) {
    if (!create_module_access_typecheck_fixture(
            arena, "func main() { let callback = alias::foo; }", "foo", SYMBOL_FUNCTION, false,
            fixture)) {
        return false;
    }
    Symbol* imported_func = symbol_table_define(
        fixture->symbols, "alias::foo", SYMBOL_FUNCTION, SYMBOL_FLAG_IMPORTED, SourceLocation{});
    if (imported_func == nullptr) {
        return false;
    }
    imported_func->module_path = "/project/pkg.vj";
    imported_func->type = type_function(fixture->type_ctx, nullptr, 0,
                                        type_int(fixture->type_ctx), false);
    if (!alias_has_data) {
        Symbol* alias = symbol_table_lookup(fixture->symbols, "alias");
        if (alias == nullptr) {
            return false;
        }
        alias->data = nullptr;
    }
    return true;
}

static ASTExpr const* parse_scope_access_initializer(Arena* arena) {
    ASTProgram const* program =
        parse_program_source(arena, "func main() { let callback = alias::foo; }");
    if (program == nullptr || program->decl_count != 1) {
        return nullptr;
    }
    ASTDecl const* function_decl = program->declarations[0];
    if (function_decl == nullptr || function_decl->type != DECL_FUNCTION) {
        return nullptr;
    }
    ASTStmt const* body = function_decl->as.func.body;
    if (body == nullptr || body->type != STMT_BLOCK || body->as.block.count != 1) {
        return nullptr;
    }
    ASTStmt const* statement = body->as.block.statements[0];
    if (statement == nullptr || statement->type != STMT_DECL) {
        return nullptr;
    }
    ASTDecl const* local_decl = statement->as.decl_stmt.decl;
    if (local_decl == nullptr || local_decl->type != DECL_VARIABLE) {
        return nullptr;
    }
    ASTExpr const* initializer = local_decl->as.var.initializer;
    if (initializer == nullptr || initializer->type != EXPR_SCOPE_ACCESS) {
        return nullptr;
    }
    return initializer;
}

static void assert_conflicting_stale_raw_path_error(TypeContext* type_ctx, SymbolTable* symbols,
                                                    VJModuleLoader* loader, Arena* arena,
                                                    ASTExpr const* initializer) {
    TypeChecker checker{};
    ASSERT(type_checker_init(&checker, type_ctx, symbols, arena));
    type_checker_set_module_loader(&checker, loader);
    type_checker_set_source_path(&checker, "/project/entry.vj");

    Type const* resolved = type_check_expr(&checker, initializer);
    ASSERT_NOT_NULL(resolved);
    ASSERT(resolved->kind == TYPE_ERROR);
    ASSERT(type_checker_has_errors(&checker));

    const TypeError* error = type_checker_get_error(&checker, 0);
    ASSERT_NOT_NULL(error);
    ASSERT(error->message != nullptr);
    ASSERT(strstr(error->message, "alias::foo") != nullptr);
    ASSERT(strstr(error->message, "stale") == nullptr);
    type_checker_destroy(&checker);
}

static bool create_conflicting_stale_raw_path_fixture(
    Arena* arena, ModuleAccessTypeCheckFixture* fixture) {
    if (arena == nullptr || fixture == nullptr) {
        return false;
    }
    fixture->type_ctx = static_cast<TypeContext*>(arena_alloc(arena, sizeof(TypeContext)));
    if (fixture->type_ctx == nullptr || !type_context_init(fixture->type_ctx, arena)) {
        return false;
    }
    fixture->symbols = symbol_table_create();
    if (fixture->symbols == nullptr) {
        return false;
    }
    VJModuleResolverConfig const config = {.search_paths = nullptr,
                                           .search_path_count = 0,
                                           .std_lib_path = nullptr,
                                           .project_root = "/project",
                                           .allow_relative = true,
                                           .allow_absolute = true};
    fixture->loader = module_loader_create(arena, &config);
    if (fixture->loader == nullptr) {
        return false;
    }
    const char* stale_path = "/project/stale.vj";
    ASTProgram* stale_program =
        parse_program_source(arena, "export func foo() -> int { return 9; }");
    if (stale_program == nullptr) {
        return false;
    }
    SemanticAnalyzer* stale_analyzer = semantic_analyzer_create(nullptr, fixture->type_ctx, arena, fixture->loader);
    if (stale_analyzer == nullptr) {
        return false;
    }
    stale_analyzer->source_path = stale_path;
    if (!semantic_analyze(stale_analyzer, stale_program)) {
        return false;
    }
    VJModule* stale_module = module_create(arena, "stale", 5, stale_path, strlen(stale_path));
    if (stale_module == nullptr) {
        return false;
    }
    stale_module->resolved_path = stale_path;
    stale_module->resolved_path_length = strlen(stale_path);
    stale_module->ast = stale_program;
    stale_module->semantic_symbol_table = stale_analyzer->symbol_table;
    stale_module->status = MODULE_STATUS_LOADED;
    stale_module->compile_phase = MODULE_COMPILE_PHASE_FINALIZED;
    Symbol* alias = symbol_table_define(
        fixture->symbols, "alias", SYMBOL_MODULE, SYMBOL_FLAG_IMPORTED, SourceLocation{});
    if (alias == nullptr) {
        return false;
    }
    alias->data = stale_module;
    alias->module_path = "/project/pkg.vj";
    fixture->expression = parse_scope_access_initializer(arena);
    return fixture->expression != nullptr;
}

static ASTExpr const* parse_single_initializer(Arena* arena, const char* source);

static bool create_member_chain_failure_fixture(Arena* arena,
                                                ModuleAccessTypeCheckFixture* fixture) {
    if (arena == nullptr || fixture == nullptr) {
        return false;
    }
    fixture->type_ctx = static_cast<TypeContext*>(arena_alloc(arena, sizeof(TypeContext)));
    if (fixture->type_ctx == nullptr || !type_context_init(fixture->type_ctx, arena)) {
        return false;
    }
    fixture->symbols = symbol_table_create();
    if (fixture->symbols == nullptr) {
        return false;
    }
    VJModuleResolverConfig const config = {.search_paths = nullptr,
                                           .search_path_count = 0,
                                           .std_lib_path = nullptr,
                                           .project_root = "/project",
                                           .allow_relative = true,
                                           .allow_absolute = true};
    fixture->loader = module_loader_create(arena, &config);
    if (fixture->loader == nullptr) {
        return false;
    }
    VJModule* stale_module = module_create(arena, "pkg", 3, "/project/pkg.vj",
                                           strlen("/project/pkg.vj"));
    if (stale_module == nullptr) {
        return false;
    }
    stale_module->resolved_path = "/project/pkg.vj";
    stale_module->resolved_path_length = strlen(stale_module->resolved_path);
    stale_module->status = MODULE_STATUS_ERROR;
    stale_module->compile_phase = MODULE_COMPILE_PHASE_SEMANTIC_BOUND;
    stale_module->error_message = const_cast<char*>("stale semantic failure");
    stale_module->semantic_symbol_table = symbol_table_create();
    if (stale_module->semantic_symbol_table == nullptr) {
        return false;
    }
    SourceLocation const loc{};
    SymbolTable* stale_symbols = static_cast<SymbolTable*>(stale_module->semantic_symbol_table);
    if (symbol_table_define(stale_symbols, "Direction", SYMBOL_ENUM, 0, loc) == nullptr) {
        return false;
    }
    Symbol* enum_member =
        symbol_table_define(stale_symbols, "Direction::South", SYMBOL_ENUM_MEMBER, 0, loc);
    if (enum_member == nullptr) {
        return false;
    }
    enum_member->enum_discriminant = 1;
    if (symbol_table_define(stale_symbols, "Direction::code", SYMBOL_FUNCTION, 0, loc) ==
        nullptr) {
        return false;
    }
    module_cache_add(fixture->loader->cache, stale_module);
    Symbol* alias = symbol_table_define(
        fixture->symbols, "alias", SYMBOL_MODULE, SYMBOL_FLAG_IMPORTED, loc);
    if (alias == nullptr) {
        return false;
    }
    alias->data = stale_module;
    alias->module_path = stale_module->resolved_path;
    fixture->expression = parse_single_initializer(
        arena, "func main() { let callback = alias.Direction.code; }");
    return fixture->expression != nullptr && fixture->expression->type == EXPR_MEMBER;
}

static void assert_member_chain_loader_failure(ModuleAccessTypeCheckFixture* fixture,
                                               Arena* arena) {
    TypeChecker checker{};
    ASSERT(type_checker_init(&checker, fixture->type_ctx, fixture->symbols, arena));
    type_checker_set_module_loader(&checker, fixture->loader);
    type_checker_set_source_path(&checker, "/project/entry.vj");

    Type* resolved = type_check_expr(&checker, fixture->expression);
    ASSERT_NOT_NULL(resolved);
    ASSERT(type_resolve(resolved)->kind == TYPE_ERROR);
    ASSERT(type_checker_has_errors(&checker));
    ASSERT(checker.error_count > 0);
    ASSERT(strstr(checker.errors[0].message, "stale semantic failure") != nullptr);
    type_checker_destroy(&checker);
}

static ASTExpr const* parse_single_initializer(Arena* arena, const char* source) {
    ASTProgram const* program = parse_program_source(arena, source);
    if (program == nullptr || program->decl_count != 1) {
        return nullptr;
    }
    ASTDecl const* function_decl = program->declarations[0];
    if (function_decl == nullptr || function_decl->type != DECL_FUNCTION ||
        function_decl->as.func.body == nullptr || function_decl->as.func.body->type != STMT_BLOCK ||
        function_decl->as.func.body->as.block.count != 1) {
        return nullptr;
    }
    ASTStmt const* statement = function_decl->as.func.body->as.block.statements[0];
    if (statement == nullptr || statement->type != STMT_DECL ||
        statement->as.decl_stmt.decl == nullptr ||
        statement->as.decl_stmt.decl->type != DECL_VARIABLE) {
        return nullptr;
    }
    return statement->as.decl_stmt.decl->as.var.initializer;
}

static bool create_module_access_typecheck_fixture(Arena* arena, const char* source,
                                                   const char* exported_name, SymbolKind kind,
                                                   bool assign_exported_type,
                                                   ModuleAccessTypeCheckFixture* fixture) {
    if (arena == nullptr || source == nullptr || exported_name == nullptr || fixture == nullptr) {
        return false;
    }
    fixture->type_ctx = static_cast<TypeContext*>(arena_alloc(arena, sizeof(TypeContext)));
    if (fixture->type_ctx == nullptr || !type_context_init(fixture->type_ctx, arena)) {
        return false;
    }
    fixture->symbols = symbol_table_create();
    if (fixture->symbols == nullptr) {
        return false;
    }
    VJModuleResolverConfig const config = {.search_paths = nullptr,
                                           .search_path_count = 0,
                                           .std_lib_path = nullptr,
                                           .project_root = "/project",
                                           .allow_relative = true,
                                           .allow_absolute = true};
    fixture->loader = module_loader_create(arena, &config);
    if (fixture->loader == nullptr) {
        return false;
    }
    VJModule* stale_module = module_create(arena, "pkg", 3, "/project/pkg.vj", 15);
    if (stale_module == nullptr) {
        return false;
    }
    stale_module->resolved_path = "/project/pkg.vj";
    stale_module->resolved_path_length = strlen(stale_module->resolved_path);
    stale_module->status = MODULE_STATUS_ERROR;
    stale_module->compile_phase = MODULE_COMPILE_PHASE_SEMANTIC_BOUND;
    stale_module->error_message = "stale semantic failure";
    stale_module->semantic_symbol_table = symbol_table_create();
    if (stale_module->semantic_symbol_table == nullptr) {
        return false;
    }
    SourceLocation const loc{};
    Symbol* exported_symbol = symbol_table_define(
        static_cast<SymbolTable*>(stale_module->semantic_symbol_table), exported_name, kind, 0, loc);
    if (exported_symbol == nullptr) {
        return false;
    }
    if (assign_exported_type) {
        symbol_set_type(exported_symbol, type_int(fixture->type_ctx));
    }
    module_cache_add(fixture->loader->cache, stale_module);
    Symbol* alias = symbol_table_define(
        fixture->symbols, "alias", SYMBOL_MODULE, SYMBOL_FLAG_IMPORTED, loc);
    if (alias == nullptr) {
        return false;
    }
    alias->data = stale_module;
    alias->module_path = stale_module->resolved_path;
    fixture->expression = parse_single_initializer(arena, source);
    return fixture->expression != nullptr;
}

static bool create_ready_module_access_fixture(Arena* arena, const char* module_source,
                                               const char* expression_source,
                                               ModuleAccessTypeCheckFixture* fixture) {
    if (arena == nullptr || module_source == nullptr || expression_source == nullptr ||
        fixture == nullptr) {
        return false;
    }
    fixture->type_ctx = static_cast<TypeContext*>(arena_alloc(arena, sizeof(TypeContext)));
    if (fixture->type_ctx == nullptr || !type_context_init(fixture->type_ctx, arena)) {
        return false;
    }
    fixture->symbols = symbol_table_create();
    if (fixture->symbols == nullptr) {
        return false;
    }
    VJModuleResolverConfig const config = {.search_paths = nullptr,
                                           .search_path_count = 0,
                                           .std_lib_path = nullptr,
                                           .project_root = "/project",
                                           .allow_relative = true,
                                           .allow_absolute = true};
    fixture->loader = module_loader_create(arena, &config);
    if (fixture->loader == nullptr) {
        return false;
    }
    const char* module_path = "/project/pkg.vj";
    ASTProgram* ready_program = parse_program_source(arena, module_source);
    if (ready_program == nullptr) {
        return false;
    }
    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, fixture->type_ctx, arena, fixture->loader);
    if (analyzer == nullptr) {
        return false;
    }
    analyzer->source_path = module_path;
    if (!semantic_analyze(analyzer, ready_program)) {
        return false;
    }
    VJModule* ready_module = module_loader_register_cli_module(
        fixture->loader, module_path, ready_program, analyzer->symbol_table, analyzer);
    if (ready_module == nullptr) {
        return false;
    }
    Symbol* alias = symbol_table_define(
        fixture->symbols, "alias", SYMBOL_MODULE, SYMBOL_FLAG_IMPORTED, SourceLocation{});
    if (alias == nullptr) {
        return false;
    }
    alias->data = ready_module;
    alias->module_path = ready_module->resolved_path;
    fixture->expression = parse_single_initializer(arena, expression_source);
    return fixture->expression != nullptr;
}

static bool typecheck_reports_loader_owned_failure(TypeChecker* checker,
                                                   ASTExpr const* expression,
                                                   const char* expected_expression,
                                                   const char* alternate_expression = nullptr) {
    if (checker == nullptr || expression == nullptr || expected_expression == nullptr) {
        return false;
    }
    Type const* resolved = type_check_expr(checker, expression);
    if (resolved == nullptr || resolved->kind != TYPE_ERROR || !type_checker_has_errors(checker)) {
        return false;
    }
    const TypeError* error = type_checker_get_error(checker, 0);
    if (error == nullptr || error->message == nullptr ||
        (strstr(error->message, expected_expression) == nullptr &&
         (alternate_expression == nullptr || strstr(error->message, alternate_expression) == nullptr))) {
        return false;
    }
    return strstr(error->message, "stale semantic failure") != nullptr;
}

struct QualifiedTypeReadyFixture {
    TypeContext* type_ctx;
    SymbolTable* symbols;
    VJModuleLoader* loader;
};

static bool create_qualified_type_ready_fixture(Arena* arena, const char* module_path,
                                                const char* alias_path,
                                                QualifiedTypeReadyFixture* fixture) {
    if (arena == nullptr || module_path == nullptr || alias_path == nullptr || fixture == nullptr) {
        return false;
    }
    fixture->type_ctx = static_cast<TypeContext*>(arena_alloc(arena, sizeof(TypeContext)));
    if (fixture->type_ctx == nullptr || !type_context_init(fixture->type_ctx, arena)) {
        return false;
    }
    fixture->symbols = symbol_table_create();
    if (fixture->symbols == nullptr) {
        return false;
    }
    VJModuleResolverConfig const config = {.search_paths = nullptr,
                                           .search_path_count = 0,
                                           .std_lib_path = nullptr,
                                           .project_root = "/project",
                                           .allow_relative = true,
                                           .allow_absolute = true};
    fixture->loader = module_loader_create(arena, &config);
    if (fixture->loader == nullptr) {
        return false;
    }

    VJModule* stale_module = module_create(arena, "pkg", 3, module_path, strlen(module_path));
    if (stale_module == nullptr) {
        return false;
    }
    stale_module->resolved_path = const_cast<char*>(module_path);
    stale_module->resolved_path_length = strlen(module_path);
    stale_module->status = MODULE_STATUS_ERROR;
    stale_module->compile_phase = MODULE_COMPILE_PHASE_SEMANTIC_BOUND;
    stale_module->ast = static_cast<ASTProgram*>(arena_alloc(arena, sizeof(ASTProgram)));
    if (stale_module->ast == nullptr) {
        return false;
    }
    memset(stale_module->ast, 0, sizeof(ASTProgram));
    stale_module->semantic_symbol_table = symbol_table_create();
    if (stale_module->semantic_symbol_table == nullptr) {
        return false;
    }

    SymbolTable* ready_symbols = symbol_table_create();
    if (ready_symbols == nullptr) {
        return false;
    }
    SourceLocation const loc{};
    Symbol* ready_type = symbol_table_define(ready_symbols, "Value", SYMBOL_TYPE, 0, loc);
    if (ready_type == nullptr) {
        return false;
    }
    symbol_set_type(ready_type, type_int(fixture->type_ctx));
    ASTProgram* ready_ast = static_cast<ASTProgram*>(arena_alloc(arena, sizeof(ASTProgram)));
    if (ready_ast == nullptr) {
        return false;
    }
    memset(ready_ast, 0, sizeof(ASTProgram));
    if (module_loader_register_cli_module(fixture->loader, module_path, ready_ast, ready_symbols, nullptr) ==
        nullptr) {
        return false;
    }

    Symbol* alias = symbol_table_define(
        fixture->symbols, "alias", SYMBOL_MODULE, SYMBOL_FLAG_IMPORTED, loc);
    if (alias == nullptr) {
        return false;
    }
    alias->data = stale_module;
    alias->module_path = alias_path;
    return true;
}

struct ReadyDirectionFixture {
    TypeContext* type_ctx;
    SymbolTable* symbols;
    VJModuleLoader* loader;
};

static bool create_ready_direction_fixture(Arena* arena, ReadyDirectionFixture* fixture) {
    if (arena == nullptr || fixture == nullptr) {
        return false;
    }
    fixture->type_ctx = static_cast<TypeContext*>(arena_alloc(arena, sizeof(TypeContext)));
    if (fixture->type_ctx == nullptr || !type_context_init(fixture->type_ctx, arena)) {
        return false;
    }
    fixture->symbols = symbol_table_create();
    if (fixture->symbols == nullptr) {
        return false;
    }
    VJModuleResolverConfig const config = {.search_paths = nullptr,
                                           .search_path_count = 0,
                                           .std_lib_path = nullptr,
                                           .project_root = "/project",
                                           .allow_relative = true,
                                           .allow_absolute = true};
    fixture->loader = module_loader_create(arena, &config);
    if (fixture->loader == nullptr) {
        return false;
    }
    const char* module_path = "/project/pkg.vj";
    ASTProgram* ready_program = parse_program_source(
        arena,
        "export enum Direction { North, South }\n"
        "impl Direction {\n"
        "    func code(self: Direction) -> int { return 7; }\n"
        "}\n");
    if (ready_program == nullptr) {
        return false;
    }
    SemanticAnalyzer* ready_analyzer = semantic_analyzer_create(nullptr, fixture->type_ctx, arena, fixture->loader);
    if (ready_analyzer == nullptr) {
        return false;
    }
    ready_analyzer->source_path = module_path;
    if (!semantic_analyze(ready_analyzer, ready_program)) {
        return false;
    }
    VJModule* ready_module = module_loader_register_cli_module(
        fixture->loader, module_path, ready_program, ready_analyzer->symbol_table, ready_analyzer);
    if (ready_module == nullptr) {
        return false;
    }
    SourceLocation const loc{};
    Symbol* alias = symbol_table_define(
        fixture->symbols, "alias", SYMBOL_MODULE, SYMBOL_FLAG_IMPORTED, loc);
    if (alias == nullptr) {
        return false;
    }
    alias->data = ready_module;
    alias->module_path = ready_module->resolved_path;
    return true;
}

static bool check_ready_direction_expression(Arena* arena, const ReadyDirectionFixture* fixture,
                                              const char* source, bool member_chain) {
    if (arena == nullptr || fixture == nullptr || source == nullptr) {
        return false;
    }
    ASTProgram const* program = parse_program_source(arena, source);
    if (program == nullptr || program->decl_count != 1) {
        return false;
    }
    ASTDecl const* func_decl = program->declarations[0];
    if (func_decl == nullptr || func_decl->type != DECL_FUNCTION || func_decl->as.func.body == nullptr) {
        return false;
    }
    ASTStmt const* body = func_decl->as.func.body;
    if (body->type != STMT_BLOCK || body->as.block.count != (member_chain ? 2U : 1U)) {
        return false;
    }
    ASTExpr const* callback_init = body->as.block.statements[0]->as.decl_stmt.decl->as.var.initializer;
    if (callback_init == nullptr ||
        callback_init->type != (member_chain ? EXPR_MEMBER : EXPR_SCOPE_ACCESS)) {
        return false;
    }
    TypeChecker checker{};
    if (!type_checker_init(&checker, fixture->type_ctx, fixture->symbols, arena)) {
        return false;
    }
    type_checker_set_module_loader(&checker, fixture->loader);
    type_checker_set_source_path(&checker, "/project/entry.vj");
    Type* callback_type = type_check_expr(&checker, callback_init);
    bool valid = callback_type != nullptr && type_resolve(callback_type)->kind == TYPE_FUNCTION;
    if (member_chain) {
        ASTExpr const* value_init =
            body->as.block.statements[1]->as.decl_stmt.decl->as.var.initializer;
        Type* value_type = value_init == nullptr ? nullptr : type_check_expr(&checker, value_init);
        valid = valid && value_type != nullptr && type_is_struct(type_resolve(value_type)) &&
                type_struct_name(type_resolve(value_type)) != nullptr &&
                strcmp(type_struct_name(type_resolve(value_type)), "Direction") == 0;
    }
    valid = valid && !type_checker_has_errors(&checker);
    type_checker_destroy(&checker);
    return valid;
}

static void assert_edge_case_semantic_error(SemanticAnalyzer* analyzer,
                                            bool analysis_ok,
                                            const char* expected_message,
                                            const char* alternate_message = nullptr) {
    ASSERT(!analysis_ok || analyzer->has_errors);
    const SemanticError* error = semantic_first_error(analyzer);
    ASSERT_NOT_NULL(error);
    ASSERT(error->message != nullptr);
    if (expected_message != nullptr) {
        ASSERT(strstr(error->message, expected_message) != nullptr ||
               (alternate_message != nullptr && strstr(error->message, alternate_message) != nullptr));
    } else {
        ASSERT(contains_semantic_failure_diagnostic(error->message));
    }
}

// ============================================================================
// Edge Case Tests
// ============================================================================

TEST(double_vj_extension) {
    // Test that "module.vj" doesn't become "module.vj.vj"
    VJModuleResolverConfig const config = {.search_paths = nullptr,
                                           .search_path_count = 0,
                                           .std_lib_path = nullptr,
                                           .project_root = "/test",
                                           .allow_relative = true,
                                           .allow_absolute = false};

    char out_path[512];
    bool const result =
        module_resolve_path(&config, "./mymodule.vj", nullptr, out_path, sizeof(out_path));

    ASSERT(result);
    // Should be /test/mymodule.vj, not /test/mymodule.vj.vj
    ASSERT(strstr(out_path, "mymodule.vj") != nullptr);
    ASSERT(strstr(out_path, ".vj.vj") == nullptr);
}

TEST(duplicate_slashes) {
    // Test that "std//math" is normalized properly using relative path
    const char* search_paths[] = {"/lib"}; // NOLINT(misc-const-correctness): resolver ABI uses a pointer array.
    VJModuleResolverConfig const config = {.search_paths = search_paths,
                                           .search_path_count = 1,
                                           .std_lib_path = "/usr/lib/vj/std",
                                           .project_root = "/project",
                                           .allow_relative = true,
                                           .allow_absolute = true};

    char out_path[512];
    // Use a relative path which will be normalized regardless of file existence
    bool const result =
        module_resolve_path(&config, ".//test//module", nullptr, out_path, sizeof(out_path));

    ASSERT(result);
    // Should not contain "//"
    ASSERT(strstr(out_path, "//") == nullptr);
}

TEST(dot_slash_path) {
    // Test that "./././math" is normalized properly using relative path
    const char* search_paths[] = {"/lib"}; // NOLINT(misc-const-correctness): resolver ABI uses a pointer array.
    VJModuleResolverConfig const config = {.search_paths = search_paths,
                                           .search_path_count = 1,
                                           .std_lib_path = "/usr/lib/vj/std",
                                           .project_root = "/project",
                                           .allow_relative = true,
                                           .allow_absolute = true};

    char out_path[512];
    // Use a relative path which will be normalized regardless of file existence
    bool const result =
        module_resolve_path(&config, "./././module", nullptr, out_path, sizeof(out_path));

    ASSERT(result);
    // Should not contain "/."
    ASSERT(strstr(out_path, "/.") == nullptr || strstr(out_path, "/.vj") != nullptr);
}

TEST(project_root_fallback_uses_normalized_import_text) {
    char temp_dir[256];
    ASSERT(make_temp_dir(temp_dir, sizeof(temp_dir)));

    char package_dir[512];
    snprintf(package_dir, sizeof(package_dir), "%s/pkg", temp_dir);
    ASSERT(mkdir(package_dir, 0700) == 0);

    char module_path[512];
    snprintf(module_path, sizeof(module_path), "%s/util.vj", package_dir);
    ASSERT(write_text_file(module_path, "export func utilValue() -> int { return 7; }\n"));

    VJModuleResolverConfig const config = {.search_paths = nullptr,
                                           .search_path_count = 0,
                                           .std_lib_path = nullptr,
                                           .project_root = temp_dir,
                                           .allow_relative = true,
                                           .allow_absolute = false};

    char out_path[512];
    bool const result =
        module_resolve_path(&config, "pkg.util", nullptr, out_path, sizeof(out_path));

    ASSERT(result);
    ASSERT_STR_EQ(out_path, module_path);

    cleanup_temp_module_dir(temp_dir);
}

TEST(relative_search_paths_are_anchored_to_project_root) {
    char temp_dir[256];
    ASSERT(make_temp_dir(temp_dir, sizeof(temp_dir)));

    char packages_dir[512];
    snprintf(packages_dir, sizeof(packages_dir), "%s/vj_packages", temp_dir);
    ASSERT(mkdir(packages_dir, 0700) == 0);

    char module_path[512];
    snprintf(module_path, sizeof(module_path), "%s/hello.vj", packages_dir);
    ASSERT(write_text_file(module_path, "export func hello() -> int { return 7; }\n"));

    const char* search_paths[] = {"vj_packages"}; // NOLINT(misc-const-correctness): resolver ABI uses a pointer array.
    VJModuleResolverConfig const config = {.search_paths = search_paths,
                                           .search_path_count = 1,
                                           .std_lib_path = nullptr,
                                           .project_root = temp_dir,
                                           .allow_relative = true,
                                           .allow_absolute = false};

    char out_path[512];
    ASSERT(module_resolve_path(&config, "hello", nullptr, out_path, sizeof(out_path)));
    ASSERT_STR_EQ(out_path, module_path);

    cleanup_temp_module_dir(temp_dir);
}

TEST(node_modules_search_path_is_anchored_to_project_root) {
    char temp_dir[256];
    ASSERT(make_temp_dir(temp_dir, sizeof(temp_dir)));

    char node_modules_dir[512];
    snprintf(node_modules_dir, sizeof(node_modules_dir), "%s/node_modules", temp_dir);
    ASSERT(mkdir(node_modules_dir, 0700) == 0);

    char package_dir[512];
    snprintf(package_dir, sizeof(package_dir), "%s/vj-express", node_modules_dir);
    ASSERT(mkdir(package_dir, 0700) == 0);

    char module_path[512];
    snprintf(module_path, sizeof(module_path), "%s/router.vj", package_dir);
    ASSERT(write_text_file(module_path, "export func route() -> int { return 7; }\n"));

    const char* search_paths[] = {"node_modules"}; // NOLINT(misc-const-correctness): resolver ABI uses a pointer array.
    VJModuleResolverConfig const config = {.search_paths = search_paths,
                                           .search_path_count = 1,
                                           .std_lib_path = nullptr,
                                           .project_root = temp_dir,
                                           .allow_relative = true,
                                           .allow_absolute = false};

    char out_path[512];
    ASSERT(module_resolve_path(&config, "vj-express/router", nullptr, out_path,
                               sizeof(out_path)));
    ASSERT_STR_EQ(out_path, module_path);

    cleanup_temp_module_dir(temp_dir);
}

TEST(package_manifest_main_resolves_bare_npm_package_name) {
    char temp_dir[256];
    ASSERT(make_temp_dir(temp_dir, sizeof(temp_dir)));

    char node_modules_dir[512];
    snprintf(node_modules_dir, sizeof(node_modules_dir), "%s/node_modules", temp_dir);
    ASSERT(mkdir(node_modules_dir, 0700) == 0);
    char package_dir[512];
    snprintf(package_dir, sizeof(package_dir), "%s/vjblog", node_modules_dir);
    ASSERT(mkdir(package_dir, 0700) == 0);
    char source_dir[512];
    snprintf(source_dir, sizeof(source_dir), "%s/src", package_dir);
    ASSERT(mkdir(source_dir, 0700) == 0);

    char manifest_path[512];
    snprintf(manifest_path, sizeof(manifest_path), "%s/vj.json", package_dir);
    ASSERT(write_text_file(manifest_path,
                           "{\"scripts\":{\"main\":\"wrong.vj\"},\"name\":\"vjblog\","
                           "\"main\":\"src/main.vj\"}\n"));
    char module_path[512];
    snprintf(module_path, sizeof(module_path), "%s/main.vj", source_dir);
    ASSERT(write_text_file(module_path, "export func start() -> int { return 7; }\n"));

    char manifest_entry[128];
    ASSERT(vj_package_manifest_read_entry(manifest_path, manifest_entry,
                                          sizeof(manifest_entry)));
    ASSERT_STR_EQ(manifest_entry, "src/main.vj");

    const char* search_paths[] = {"node_modules"}; // NOLINT(misc-const-correctness): resolver ABI uses a pointer array.
    VJModuleResolverConfig const config = {.search_paths = search_paths,
                                           .search_path_count = 1,
                                           .std_lib_path = nullptr,
                                           .project_root = temp_dir,
                                           .allow_relative = true,
                                           .allow_absolute = false};

    char out_path[512];
    ASSERT(module_resolve_path(&config, "vjblog", nullptr, out_path, sizeof(out_path)));
    ASSERT_STR_EQ(out_path, module_path);

    unlink(manifest_path);
    char npm_manifest_path[512];
    snprintf(npm_manifest_path, sizeof(npm_manifest_path), "%s/package.json", package_dir);
    ASSERT(write_text_file(npm_manifest_path,
                           "{\"name\":\"vjblog\",\"main\":\"src/main.vj\"}\n"));
    ASSERT(module_resolve_path(&config, "vjblog", nullptr, out_path, sizeof(out_path)));
    ASSERT_STR_EQ(out_path, module_path);
    unlink(npm_manifest_path);

    std::error_code cleanup_error;
    std::filesystem::remove_all(temp_dir, cleanup_error);
}

TEST(package_resolver_supports_scoped_subpath_and_nearest_dependency) {
    char temp_dir[256];
    ASSERT(make_temp_dir(temp_dir, sizeof(temp_dir)));

    char path[1024];
    snprintf(path, sizeof(path), "%s/node_modules", temp_dir);
    ASSERT(mkdir(path, 0700) == 0);
    char app_dir[1024];
    snprintf(app_dir, sizeof(app_dir), "%s/node_modules/app", temp_dir);
    ASSERT(mkdir(app_dir, 0700) == 0);
    char app_src_dir[1024];
    snprintf(app_src_dir, sizeof(app_src_dir), "%s/src", app_dir);
    ASSERT(mkdir(app_src_dir, 0700) == 0);
    char app_node_modules[1024];
    snprintf(app_node_modules, sizeof(app_node_modules), "%s/node_modules", app_dir);
    ASSERT(mkdir(app_node_modules, 0700) == 0);
    char scope_dir[1024];
    snprintf(scope_dir, sizeof(scope_dir), "%s/@vj", app_node_modules);
    ASSERT(mkdir(scope_dir, 0700) == 0);
    char package_dir[1024];
    snprintf(package_dir, sizeof(package_dir), "%s/vj-express", scope_dir);
    ASSERT(mkdir(package_dir, 0700) == 0);
    char package_src_dir[1024];
    snprintf(package_src_dir, sizeof(package_src_dir), "%s/src", package_dir);
    ASSERT(mkdir(package_src_dir, 0700) == 0);
    char package_lib_dir[1024];
    snprintf(package_lib_dir, sizeof(package_lib_dir), "%s/lib", package_dir);
    ASSERT(mkdir(package_lib_dir, 0700) == 0);

    char manifest_path[1024];
    snprintf(manifest_path, sizeof(manifest_path), "%s/vj.json", package_dir);
    ASSERT(write_text_file(manifest_path,
                           "{\"name\":\"@vj/vj-express\",\"main\":\"src/main.vj\"}\n"));
    char package_main[1024];
    snprintf(package_main, sizeof(package_main), "%s/main.vj", package_src_dir);
    ASSERT(write_text_file(package_main, "export func start() -> int { return 7; }\n"));
    char package_subpath[1024];
    snprintf(package_subpath, sizeof(package_subpath), "%s/router.vj", package_lib_dir);
    ASSERT(write_text_file(package_subpath, "export func route() -> int { return 8; }\n"));

    char app_entry[1024];
    snprintf(app_entry, sizeof(app_entry), "%s/main.vj", app_src_dir);
    ASSERT(write_text_file(app_entry, "import router from \"@vj/vj-express/lib/router\";\n"));

    const char* search_paths[] = {"node_modules"}; // NOLINT(misc-const-correctness): resolver ABI uses a pointer array.
    VJModuleResolverConfig const config = {.search_paths = search_paths,
                                           .search_path_count = 1,
                                           .std_lib_path = nullptr,
                                           .project_root = temp_dir,
                                           .allow_relative = true,
                                           .allow_absolute = false};

    char out_path[1024];
    ASSERT(module_resolve_path(&config, "@vj/vj-express", app_entry, out_path,
                               sizeof(out_path)));
    ASSERT_STR_EQ(out_path, package_main);
    ASSERT(module_resolve_path(&config, "@vj/vj-express/lib/router", app_entry, out_path,
                               sizeof(out_path)));
    ASSERT_STR_EQ(out_path, package_subpath);

    unlink(app_entry);
    unlink(package_subpath);
    unlink(package_main);
    unlink(manifest_path);
    rmdir(package_lib_dir);
    rmdir(package_src_dir);
    rmdir(package_dir);
    rmdir(scope_dir);
    rmdir(app_node_modules);
    unlink(app_entry);
    rmdir(app_src_dir);
    rmdir(app_dir);
    path[0] = '\0';
    snprintf(path, sizeof(path), "%s/node_modules", temp_dir);
    rmdir(path);
    rmdir(temp_dir);
}


TEST(empty_module_path) {
    // Test that empty module path is rejected
    VJModuleResolverConfig const config = {.search_paths = nullptr,
                                           .search_path_count = 0,
                                           .std_lib_path = nullptr,
                                           .project_root = nullptr,
                                           .allow_relative = true,
                                           .allow_absolute = false};

    char out_path[512];
    bool const result = module_resolve_path(&config, "", nullptr, out_path, sizeof(out_path));

    ASSERT(!result); // Should fail
}

TEST(very_long_module_path) {
    // Test that excessively long paths are rejected
    VJModuleResolverConfig const config = {.search_paths = nullptr,
                                           .search_path_count = 0,
                                           .std_lib_path = nullptr,
                                           .project_root = nullptr,
                                           .allow_relative = true,
                                           .allow_absolute = false};

    // Create a path > 512 characters
    char long_path[1024];
    memset(long_path, 'a', 600);
    long_path[600] = '\0';

    char out_path[512];
    bool const result =
        module_resolve_path(&config, long_path, nullptr, out_path, sizeof(out_path));

    ASSERT(!result); // Should fail
}

TEST(self_import_detection) {
    // Test that self-import is detected
    Arena* arena = arena_create(8192);
    ASSERT_NOT_NULL(arena);

    VJModuleResolverConfig const config = {.search_paths = nullptr,
                                           .search_path_count = 0,
                                           .std_lib_path = nullptr,
                                           .project_root = "/test",
                                           .allow_relative = true,
                                           .allow_absolute = false};

    VJModuleLoader* loader = module_loader_create(arena, &config);
    ASSERT_NOT_NULL(loader);

    // Try to load a module from itself
    const char* from_path = "/test/module.vj";
    // NOLINTNEXTLINE(misc-const-correctness): stored in Symbol::data as a mutable module handle.
    VJModule* module = module_loader_load(loader, "./module", from_path);

    // Should return nullptr due to self-import
    ASSERT_NULL(module);

    // Check error message
    const char* error = module_loader_get_error(loader);
    ASSERT_NOT_NULL(error);
    ASSERT(strstr(error, "cannot import itself") != nullptr);

    arena_destroy(arena);
}

TEST(circular_import_loader_error) {
    Arena* arena = arena_create(32768);
    ASSERT_NOT_NULL(arena);

    char temp_dir[1024];
    ASSERT(make_temp_dir(temp_dir, sizeof(temp_dir)));

    char a_path[1024];
    char b_path[1024];
    snprintf(a_path, sizeof(a_path), "%s/a.vj", temp_dir);
    snprintf(b_path, sizeof(b_path), "%s/b.vj", temp_dir);

    ASSERT(write_text_file(a_path, "import \"./b\";\nexport func fromA() -> int { return 1; }\n"));
    ASSERT(write_text_file(b_path, "import \"./a\";\nexport func fromB() -> int { return 2; }\n"));

    VJModuleResolverConfig const config = {.search_paths = nullptr,
                                           .search_path_count = 0,
                                           .std_lib_path = nullptr,
                                           .project_root = temp_dir,
                                           .allow_relative = true,
                                           .allow_absolute = true};

    VJModuleLoader* loader = module_loader_create(arena, &config);
    ASSERT_NOT_NULL(loader);

    // NOLINTNEXTLINE(misc-const-correctness): stored in Symbol::data as a mutable module handle.
    VJModule* module = module_loader_load(loader, "./a", nullptr);
    ASSERT_NULL(module);

    const char* error = module_loader_get_error(loader);
    ASSERT_NOT_NULL(error);
    ASSERT(error[0] != '\0');

    cleanup_temp_module_dir(temp_dir);
    arena_destroy(arena);
}

TEST(module_loader_checks_retained_syntax_without_shallow_publication) {
    Arena* arena = arena_create(131072);
    ASSERT_NOT_NULL(arena);

    char temp_dir[1024];
    ASSERT(make_temp_dir(temp_dir, sizeof(temp_dir)));
    char module_path[1024];
    snprintf(module_path, sizeof(module_path), "%s/promote.vj", temp_dir);

    VJModuleResolverConfig const config = {.search_paths = nullptr,
                                           .search_path_count = 0,
                                           .std_lib_path = nullptr,
                                           .project_root = temp_dir,
                                           .allow_relative = true,
                                           .allow_absolute = true};
    VJModuleLoader* loader = module_loader_create(arena, &config);
    ASSERT_NOT_NULL(loader);
    loader->parse_only = true;
    const char* source =
        "export func promotedValue() -> int { return 7; }\n";
    VJModule* shallow = module_loader_load_source(
        loader, source, strlen(source), module_path);
    ASSERT_NOT_NULL(shallow);
    ASSERT(!shallow->semantic_interface_only);
    ASSERT(shallow->compile_phase == MODULE_COMPILE_PHASE_PARSED);
    ASSERT(shallow->status == MODULE_STATUS_UNLOADED);
    ASSERT_NULL(shallow->semantic_symbol_table);
    ASSERT(shallow->symbol_count == 0);
    ASSERT(!shallow->semantic_signatures_validated);
    ASSERT_NOT_NULL(shallow->ast);
    ASTProgram* retained_ast = shallow->ast;

    loader->parse_only = false;
    loader->defer_function_bodies = false;
    VJModule* promoted = module_loader_load(loader, module_path, nullptr);
    ASSERT_NOT_NULL(promoted);
    ASSERT(promoted == shallow);
    ASSERT(promoted->ast == retained_ast);
    ASSERT(!promoted->semantic_interface_only);
    ASSERT(promoted->semantic_signatures_validated);
    ASSERT_NOT_NULL(promoted->semantic_analyzer);
    ASSERT(module_is_ready_for_ir_reuse(promoted));

    cleanup_temp_module_dir(temp_dir);
    arena_destroy(arena);
}

TEST(source_hydration_binds_to_promoted_semantic_interface) {
    Arena* arena = arena_create(4 * static_cast<size_t>(1024) * 1024);
    ASSERT_NOT_NULL(arena);
    char temp_dir[1024];
    ASSERT(make_temp_dir(temp_dir, sizeof(temp_dir)));
    char dependency_path[1200];
    char entry_path[1200];
    snprintf(dependency_path, sizeof(dependency_path), "%s/dependency.vj", temp_dir);
    snprintf(entry_path, sizeof(entry_path), "%s/entry.vj", temp_dir);
    ASSERT(write_text_file(dependency_path,
                           "export func promotedValue() -> int { return 7; }\n"));
    ASSERT(write_text_file(entry_path,
                           "import { promotedValue } from \"./dependency\";\n"
                           "export func entryValue() -> int { return promotedValue(); }\n"));

    VJModuleResolverConfig const config = {.search_paths = nullptr,
                                           .search_path_count = 0,
                                           .std_lib_path = nullptr,
                                           .project_root = temp_dir,
                                           .allow_relative = true,
                                           .allow_absolute = true};
    VJModuleLoader* interfaces = module_loader_create(arena, &config);
    ASSERT_NOT_NULL(interfaces);
    VJModule* promoted = module_loader_load(interfaces, dependency_path, nullptr);
    ASSERT_NOT_NULL(promoted);
    ASSERT(module_is_ready_for_semantic_reuse(promoted));
    ASSERT(!promoted->semantic_interface_only);

    VJModuleLoader* hydration = module_loader_create(arena, &config);
    ASSERT_NOT_NULL(hydration);
    hydration->interface_loader = interfaces;
    hydration->defer_function_bodies = true;
    VJModule* entry = module_loader_load(hydration, entry_path, nullptr);
    ASSERT_NOT_NULL(entry);
    ASSERT(module_is_ready_for_semantic_reuse(entry));

    VJModule* hydrated_dependency = module_loader_load(
        hydration, dependency_path, entry_path);
    ASSERT_NOT_NULL(hydrated_dependency);
    ASSERT(module_is_ready_for_semantic_reuse(hydrated_dependency));
    ASSERT_NOT_NULL(hydrated_dependency->ast);
    ASSERT_NOT_NULL(hydrated_dependency->semantic_symbol_table);
    ASSERT(hydrated_dependency->semantic_symbol_table != promoted->semantic_symbol_table);
    VJModuleSymbol const* exported = module_get_symbol(hydrated_dependency,
                                                       "promotedValue", 13);
    ASSERT_NOT_NULL(exported);
    ASSERT_NOT_NULL(exported->declaration);

    cleanup_temp_module_dir(temp_dir);
    arena_destroy(arena);
}

TEST(circular_import_semantic_error_surfaces_loader_message) {
    Arena* arena = arena_create(131072);
    ASSERT_NOT_NULL(arena);

    char temp_dir[1024];
    ASSERT(make_temp_dir(temp_dir, sizeof(temp_dir)));

    char a_path[1024];
    char b_path[1024];
    char entry_path[1024];
    snprintf(a_path, sizeof(a_path), "%s/a.vj", temp_dir);
    snprintf(b_path, sizeof(b_path), "%s/b.vj", temp_dir);
    snprintf(entry_path, sizeof(entry_path), "%s/entry.vj", temp_dir);

    ASSERT(write_text_file(a_path, "import \"./b\";\nexport func fromA() -> int { return 1; }\n"));
    ASSERT(write_text_file(b_path, "import \"./a\";\nexport func fromB() -> int { return 2; }\n"));
    ASSERT(write_text_file(entry_path, "import \"./a\";\nfunc main() -> void {}\n"));

    SemanticAnalyzer* analyzer =
        create_edge_case_semantic_analyzer(arena, temp_dir, entry_path);
    ASSERT_NOT_NULL(analyzer);

    ASTProgram* program = parse_program_source(arena, "import \"./a\";\nfunc main() -> void {}\n");
    ASSERT_NOT_NULL(program);

    bool const ok = semantic_analyze(analyzer, program);
    assert_edge_case_semantic_error(analyzer, ok, "Circular dependency detected");

    cleanup_temp_module_dir(temp_dir);
    arena_destroy(arena);
}

TEST(imported_module_semantic_error_surfaces_loader_message) {
    Arena* arena = arena_create(131072);
    ASSERT_NOT_NULL(arena);

    char temp_dir[1024];
    ASSERT(make_temp_dir(temp_dir, sizeof(temp_dir)));

    char a_path[1024];
    char entry_path[1024];
    snprintf(a_path, sizeof(a_path), "%s/a.vj", temp_dir);
    snprintf(entry_path, sizeof(entry_path), "%s/entry.vj", temp_dir);

    ASSERT(write_text_file(a_path,
                           "export func brokenValue() -> MissingType {\n"
                           "    return 0;\n"
                           "}\n"));
    ASSERT(write_text_file(entry_path,
                           "import { brokenValue } from \"./a\";\n"
                           "func main() -> int {\n"
                           "    return brokenValue();\n"
                           "}\n"));

    SemanticAnalyzer* analyzer =
        create_edge_case_semantic_analyzer(arena, temp_dir, entry_path);
    ASSERT_NOT_NULL(analyzer);

    ASTProgram* program = parse_program_source(
        arena,
        "import { brokenValue } from \"./a\";\n"
        "func main() -> int {\n"
        "    return brokenValue();\n"
        "}\n");
    ASSERT_NOT_NULL(program);

    bool const ok = semantic_analyze(analyzer, program);
    assert_edge_case_semantic_error(analyzer, ok, nullptr);

    cleanup_temp_module_dir(temp_dir);
    arena_destroy(arena);
}

TEST(imported_signature_transitive_semantic_error_surfaces_loader_message) {
    Arena* arena = arena_create(131072);
    ASSERT_NOT_NULL(arena);

    char temp_dir[1024];
    ASSERT(make_temp_dir(temp_dir, sizeof(temp_dir)));

    char a_path[1024];
    char c_path[1024];
    char entry_path[1024];
    snprintf(a_path, sizeof(a_path), "%s/a.vj", temp_dir);
    snprintf(c_path, sizeof(c_path), "%s/c.vj", temp_dir);
    snprintf(entry_path, sizeof(entry_path), "%s/entry.vj", temp_dir);

    ASSERT(write_text_file(a_path,
                           "import * as c from \"./c\";\n"
                           "export func useBroken(value: c.Broken) -> int {\n"
                           "    return 1;\n"
                           "}\n"));
    ASSERT(write_text_file(c_path,
                           "export struct Broken {\n"
                           "    value: MissingType,\n"
                           "}\n"));
    ASSERT(write_text_file(entry_path,
                           "import { useBroken } from \"./a\";\n"
                           "func main() -> int {\n"
                           "    return useBroken(0);\n"
                           "}\n"));

    SemanticAnalyzer* analyzer =
        create_edge_case_semantic_analyzer(arena, temp_dir, entry_path);
    ASSERT_NOT_NULL(analyzer);

    ASTProgram* program = parse_program_source(
        arena,
        "import { useBroken } from \"./a\";\n"
        "func main() -> int {\n"
        "    return useBroken(0);\n"
        "}\n");
    ASSERT_NOT_NULL(program);

    bool const ok = semantic_analyze(analyzer, program);
    assert_edge_case_semantic_error(analyzer, ok, "MissingType", "Semantic error");

    cleanup_temp_module_dir(temp_dir);
    arena_destroy(arena);
}

TEST(imported_signature_transitive_relative_module_lookup_uses_owner_module_path) {
    Arena* arena = arena_create(131072);
    ASSERT_NOT_NULL(arena);

    char temp_dir[1024];
    char types_path[1024];
    char api_path[1024];
    char entry_path[1024];
    ASSERT(create_relative_signature_fixture_files(
        temp_dir, sizeof(temp_dir), types_path, sizeof(types_path), api_path, sizeof(api_path),
        entry_path, sizeof(entry_path)));

    SemanticAnalyzer* analyzer =
        create_edge_case_semantic_analyzer(arena, temp_dir, entry_path);
    ASSERT_NOT_NULL(analyzer);
    ASSERT_NOT_NULL(analyzer->module_loader);

    ASTProgram* program = parse_program_source(
        arena,
        "import { readPayload } from \"./sub/api\";\n"
        "func main() -> int {\n"
        "    return 0;\n"
        "}\n");
    ASSERT_NOT_NULL(program);

    bool const ok = semantic_analyze(analyzer, program);
    if (!ok || analyzer->has_errors) {
        const SemanticError* error = semantic_first_error(analyzer);
        if (error && error->message) {
            fprintf(stderr, "semantic error: %s\n", error->message);
        }
    }
    ASSERT(ok);
    ASSERT(!analyzer->has_errors);

    cleanup_temp_module_dir(temp_dir);
    arena_destroy(arena);
}

TEST(qualified_type_lookup_rejects_unfinalized_module_symbol_data) {
    Arena* arena = arena_create(131072);
    ASSERT_NOT_NULL(arena);

    TypeContext* type_ctx = static_cast<TypeContext*>(arena_alloc(arena, sizeof(TypeContext)));
    ASSERT_NOT_NULL(type_ctx);
    ASSERT(type_context_init(type_ctx, arena));

    SymbolTable* symbols = symbol_table_create();
    ASSERT_NOT_NULL(symbols);

    VJModule* stale_module = create_unfinalized_type_module(arena, type_ctx);
    ASSERT_NOT_NULL(stale_module);

    SourceLocation const loc{};

    Symbol* alias = symbol_table_define(symbols, "alias", SYMBOL_MODULE, SYMBOL_FLAG_IMPORTED, loc);
    ASSERT_NOT_NULL(alias);
    alias->data = stale_module;
    alias->module_path = stale_module->resolved_path;

    TypeChecker checker{};
    ASSERT(type_checker_init(&checker, type_ctx, symbols, arena));

    Type const* resolved =
        type_checker_resolve_type(&checker, "alias.Value", strlen("alias.Value"));
    ASSERT_NOT_NULL(resolved);
    ASSERT(resolved->kind == TYPE_ERROR);

    type_checker_destroy(&checker);
    arena_destroy(arena);
}

TEST(qualified_type_lookup_prefers_ready_loader_module_over_stale_symbol_data) {
    Arena* arena = arena_create(131072);
    ASSERT_NOT_NULL(arena);

    QualifiedTypeReadyFixture fixture{};
    ASSERT(create_qualified_type_ready_fixture(
        arena, "/project/pkg.vj", "/project/pkg.vj", &fixture));

    TypeChecker checker{};
    ASSERT(type_checker_init(&checker, fixture.type_ctx, fixture.symbols, arena));
    type_checker_set_module_loader(&checker, fixture.loader);

    Type const* resolved =
        type_checker_resolve_type(&checker, "alias.Value", strlen("alias.Value"));
    ASSERT_NOT_NULL(resolved);
    ASSERT(resolved->kind == TYPE_INT);

    type_checker_destroy(&checker);
    arena_destroy(arena);
}

TEST(qualified_type_lookup_uses_source_path_for_relative_ready_module_recovery) {
    Arena* arena = arena_create(131072);
    ASSERT_NOT_NULL(arena);

    QualifiedTypeReadyFixture fixture{};
    ASSERT(create_qualified_type_ready_fixture(
        arena, "/project/sub/pkg.vj", "./pkg", &fixture));

    TypeChecker checker{};
    ASSERT(type_checker_init(&checker, fixture.type_ctx, fixture.symbols, arena));
    type_checker_set_module_loader(&checker, fixture.loader);
    type_checker_set_source_path(&checker, "/project/sub/entry.vj");

    Type const* resolved =
        type_checker_resolve_type(&checker, "alias.Value", strlen("alias.Value"));
    ASSERT_NOT_NULL(resolved);
    ASSERT(resolved->kind == TYPE_INT);

    type_checker_destroy(&checker);
    arena_destroy(arena);
}

TEST(module_member_access_surfaces_loader_owned_semantic_failure) {
    Arena* arena = arena_create(131072);
    ASSERT_NOT_NULL(arena);
    ModuleAccessTypeCheckFixture fixture{};
    ASSERT(create_module_access_typecheck_fixture(
        arena, "func main() { let value = alias.value; }", "value", SYMBOL_VARIABLE, true, &fixture));
    ASSERT(fixture.expression->type == EXPR_MEMBER);

    TypeChecker checker{};
    ASSERT(type_checker_init(&checker, fixture.type_ctx, fixture.symbols, arena));
    type_checker_set_module_loader(&checker, fixture.loader);
    type_checker_set_source_path(&checker, "/project/entry.vj");
    ASSERT(typecheck_reports_loader_owned_failure(&checker, fixture.expression, "alias.value",
                                                  "alias::value"));

    type_checker_destroy(&checker);
    arena_destroy(arena);
}

TEST(module_scope_access_surfaces_loader_owned_semantic_failure) {
    Arena* arena = arena_create(131072);
    ASSERT_NOT_NULL(arena);
    ModuleAccessTypeCheckFixture fixture{};
    ASSERT(create_module_access_typecheck_fixture(
        arena, "func main() { let callback = alias::foo; }", "foo", SYMBOL_FUNCTION, false, &fixture));
    ASSERT(fixture.expression->type == EXPR_SCOPE_ACCESS);

    TypeChecker checker{};
    ASSERT(type_checker_init(&checker, fixture.type_ctx, fixture.symbols, arena));
    type_checker_set_module_loader(&checker, fixture.loader);
    type_checker_set_source_path(&checker, "/project/entry.vj");
    ASSERT(typecheck_reports_loader_owned_failure(&checker, fixture.expression, "alias::foo"));

    type_checker_destroy(&checker);
    arena_destroy(arena);
}

TEST(module_scope_access_prefers_loader_owned_error_over_stale_imported_qualified_symbol_type) {
    Arena* arena = arena_create(131072);
    ASSERT_NOT_NULL(arena);

    ModuleAccessTypeCheckFixture fixture{};
    ASSERT(create_scope_access_failure_fixture(arena, true, &fixture));

    TypeChecker checker{};
    ASSERT(type_checker_init(&checker, fixture.type_ctx, fixture.symbols, arena));
    type_checker_set_module_loader(&checker, fixture.loader);
    type_checker_set_source_path(&checker, "/project/entry.vj");

    ASSERT(typecheck_reports_loader_owned_failure(&checker, fixture.expression, "alias::foo"));

    type_checker_destroy(&checker);
    arena_destroy(arena);
}

TEST(module_scope_access_prefers_loader_owned_error_when_alias_has_only_module_path) {
    Arena* arena = arena_create(131072);
    ASSERT_NOT_NULL(arena);

    ModuleAccessTypeCheckFixture fixture{};
    ASSERT(create_scope_access_failure_fixture(arena, false, &fixture));

    TypeChecker checker{};
    ASSERT(type_checker_init(&checker, fixture.type_ctx, fixture.symbols, arena));
    type_checker_set_module_loader(&checker, fixture.loader);
    type_checker_set_source_path(&checker, "/project/entry.vj");

    ASSERT(typecheck_reports_loader_owned_failure(&checker, fixture.expression, "alias::foo"));

    type_checker_destroy(&checker);
    arena_destroy(arena);
}

TEST(module_scope_access_prefers_loader_owned_ready_function_type_over_stale_qualified_symbol) {
    Arena* arena = arena_create(131072);
    ASSERT_NOT_NULL(arena);
    ModuleAccessTypeCheckFixture fixture{};
    ASSERT(create_ready_module_access_fixture(
        arena, "export func foo() -> int { return 7; }",
        "func main() { let callback = alias::foo; }", &fixture));
    Symbol* stale_func = symbol_table_define(
        fixture.symbols, "alias::foo", SYMBOL_FUNCTION, SYMBOL_FLAG_IMPORTED, SourceLocation{});
    ASSERT_NOT_NULL(stale_func);
    stale_func->type = type_function(fixture.type_ctx, nullptr, 0,
                                     type_string(fixture.type_ctx), false);

    TypeChecker checker{};
    ASSERT(type_checker_init(&checker, fixture.type_ctx, fixture.symbols, arena));
    type_checker_set_module_loader(&checker, fixture.loader);
    type_checker_set_source_path(&checker, "/project/entry.vj");

    Type* resolved = type_check_expr(&checker, fixture.expression);
    ASSERT_NOT_NULL(resolved);
    Type const* function_type = type_resolve(resolved);
    ASSERT_NOT_NULL(function_type);
    ASSERT(function_type->kind == TYPE_FUNCTION);
    ASSERT(type_resolve(function_type->as.function.return_type) == type_int(fixture.type_ctx));
    ASSERT(!type_checker_has_errors(&checker));

    type_checker_destroy(&checker);
    arena_destroy(arena);
}

TEST(module_scope_access_does_not_fall_back_to_conflicting_stale_raw_module_path) {
    Arena* arena = arena_create(131072);
    ASSERT_NOT_NULL(arena);
    ModuleAccessTypeCheckFixture fixture{};
    ASSERT(create_conflicting_stale_raw_path_fixture(arena, &fixture));
    assert_conflicting_stale_raw_path_error(fixture.type_ctx, fixture.symbols, fixture.loader,
                                            arena, fixture.expression);
    arena_destroy(arena);
}

TEST(module_scope_access_value_uses_exported_variable_type) {
    Arena* arena = arena_create(131072);
    ASSERT_NOT_NULL(arena);

    ModuleAccessTypeCheckFixture fixture{};
    ASSERT(create_ready_module_access_fixture(
        arena, "export let value: int = 7;", "func main() { let value = alias::value; }",
        &fixture));

    TypeChecker checker{};
    ASSERT(type_checker_init(&checker, fixture.type_ctx, fixture.symbols, arena));
    type_checker_set_module_loader(&checker, fixture.loader);
    type_checker_set_source_path(&checker, "/project/entry.vj");

    Type* resolved = type_check_expr(&checker, fixture.expression);
    ASSERT_NOT_NULL(resolved);
    ASSERT(type_resolve(resolved) == type_int(fixture.type_ctx));
    ASSERT(!type_checker_has_errors(&checker));

    type_checker_destroy(&checker);
    arena_destroy(arena);
}

TEST(module_scope_access_chain_reports_missing_imported_member) {
    Arena* arena = arena_create(131072);
    ASSERT_NOT_NULL(arena);
    ModuleAccessTypeCheckFixture fixture{};
    ASSERT(create_ready_module_access_fixture(
        arena, "export enum Status { Active, Inactive }",
        "func main() { let status = alias::Status::Missing; }", &fixture));

    TypeChecker checker{};
    ASSERT(type_checker_init(&checker, fixture.type_ctx, fixture.symbols, arena));
    type_checker_set_module_loader(&checker, fixture.loader);
    type_checker_set_source_path(&checker, "/project/entry.vj");

    Type const* resolved = type_check_expr(&checker, fixture.expression);
    ASSERT_NOT_NULL(resolved);
    ASSERT(resolved->kind == TYPE_ERROR);
    ASSERT(type_checker_has_errors(&checker));

    const TypeError* error = type_checker_get_error(&checker, 0);
    ASSERT_NOT_NULL(error);
    ASSERT(error->message != nullptr);
    ASSERT(strstr(error->message, "Status") != nullptr);
    ASSERT(strstr(error->message, "Missing") != nullptr);

    type_checker_destroy(&checker);
    arena_destroy(arena);
}

TEST(module_scope_access_chain_uses_imported_enum_variant_type) {
    Arena* arena = arena_create(131072);
    ASSERT_NOT_NULL(arena);
    ModuleAccessTypeCheckFixture fixture{};
    ASSERT(create_ready_module_access_fixture(
        arena, "export enum Status { Active, Inactive }",
        "func main() { let status = alias::Status::Active; }", &fixture));

    TypeChecker checker{};
    ASSERT(type_checker_init(&checker, fixture.type_ctx, fixture.symbols, arena));
    type_checker_set_module_loader(&checker, fixture.loader);
    type_checker_set_source_path(&checker, "/project/entry.vj");

    Type* resolved = type_check_expr(&checker, fixture.expression);
    ASSERT_NOT_NULL(resolved);
    ASSERT(type_is_struct(type_resolve(resolved)));
    ASSERT(type_struct_name(type_resolve(resolved)) != nullptr);
    ASSERT(strcmp(type_struct_name(type_resolve(resolved)), "Status") == 0);
    ASSERT(!type_checker_has_errors(&checker));

    type_checker_destroy(&checker);
    arena_destroy(arena);
}

TEST(module_scope_access_chain_uses_imported_method_type) {
    Arena* arena = arena_create(131072);
    ASSERT_NOT_NULL(arena);

    ReadyDirectionFixture fixture{};
    ASSERT(create_ready_direction_fixture(arena, &fixture));
    ASSERT(check_ready_direction_expression(
        arena, &fixture, "func main() { let callback = alias::Direction::code; }", false));
    arena_destroy(arena);
}

TEST(module_member_chain_uses_imported_method_type) {
    Arena* arena = arena_create(131072);
    ASSERT_NOT_NULL(arena);

    ReadyDirectionFixture fixture{};
    ASSERT(create_ready_direction_fixture(arena, &fixture));
    ASSERT(check_ready_direction_expression(
        arena, &fixture,
        "func main() { let callback = alias.Direction.code; let value = alias.Direction.South; }",
        true));
    arena_destroy(arena);
}

TEST(module_member_chain_prefers_loader_owned_semantic_failure) {
    Arena* arena = arena_create(131072);
    ASSERT_NOT_NULL(arena);
    ModuleAccessTypeCheckFixture fixture{};
    ASSERT(create_member_chain_failure_fixture(arena, &fixture));
    assert_member_chain_loader_failure(&fixture, arena);
    arena_destroy(arena);
}

TEST(module_member_chain_reports_missing_member_precisely) {
    Arena* arena = arena_create(131072);
    ASSERT_NOT_NULL(arena);
    ModuleAccessTypeCheckFixture fixture{};
    ASSERT(create_ready_module_access_fixture(
        arena, "export enum Direction { North, South }\n",
        "func main() { let value = alias.Direction.Missing; }", &fixture));

    TypeChecker checker{};
    ASSERT(type_checker_init(&checker, fixture.type_ctx, fixture.symbols, arena));
    type_checker_set_module_loader(&checker, fixture.loader);
    type_checker_set_source_path(&checker, "/project/entry.vj");

    Type* resolved = type_check_expr(&checker, fixture.expression);
    ASSERT_NOT_NULL(resolved);
    ASSERT(type_resolve(resolved)->kind == TYPE_ERROR);
    ASSERT(type_checker_has_errors(&checker));
    ASSERT(checker.error_count > 0);
    ASSERT(strstr(checker.errors[0].message, "alias.Direction.Missing") != nullptr);
    ASSERT(strstr(checker.errors[0].message, "Struct 'Direction' has no member or method") ==
           nullptr);

    type_checker_destroy(&checker);
    arena_destroy(arena);
}

TEST(extension_in_middle_of_path) {
    // Test that ".vj" in the middle of path doesn't prevent extension
    // e.g., "my.vj.old/module" should become "my.vj.old/module.vj"
    VJModuleResolverConfig const config = {.search_paths = nullptr,
                                           .search_path_count = 0,
                                           .std_lib_path = nullptr,
                                           .project_root = "/test",
                                           .allow_relative = true,
                                           .allow_absolute = false};

    char out_path[512];
    bool const result =
        module_resolve_path(&config, "./my.vj.old/module", nullptr, out_path, sizeof(out_path));

    ASSERT(result);
    // Should end with ".vj"
    size_t const len = strlen(out_path);
    ASSERT(len >= 3);
    ASSERT_STR_EQ(out_path + len - 3, ".vj");
}

TEST(trailing_slashes) {
    // Test that trailing slashes are removed
    VJModuleResolverConfig const config = {.search_paths = nullptr,
                                           .search_path_count = 0,
                                           .std_lib_path = nullptr,
                                           .project_root = "/test",
                                           .allow_relative = true,
                                           .allow_absolute = false};

    char out_path[512];
    bool const result =
        module_resolve_path(&config, "./mymodule/", nullptr, out_path, sizeof(out_path));

    ASSERT(result);
    // Should not have double slash before .vj
    ASSERT(strstr(out_path, "//.vj") == nullptr);
    ASSERT(strstr(out_path, "/.vj") != nullptr || strstr(out_path, ".vj") != nullptr);
}

TEST(null_parameters) {
    // Test that nullptr parameters are handled safely
    VJModuleResolverConfig const config = {.search_paths = nullptr,
                                           .search_path_count = 0,
                                           .std_lib_path = nullptr,
                                           .project_root = nullptr,
                                           .allow_relative = true,
                                           .allow_absolute = false};
    char out_path[512];

    // nullptr config
    bool const result1 =
        module_resolve_path(nullptr, "module", nullptr, out_path, sizeof(out_path));
    ASSERT(!result1);

    // nullptr module_path
    bool const result2 = module_resolve_path(&config, nullptr, nullptr, out_path, sizeof(out_path));
    ASSERT(!result2);

    // nullptr out_path
    bool const result3 = module_resolve_path(&config, "module", nullptr, nullptr, sizeof(out_path));
    ASSERT(!result3);

    // Zero out_path_size
    bool const result4 = module_resolve_path(&config, "module", nullptr, out_path, 0);
    ASSERT(!result4);
}

// ============================================================================
// Test Runner
// ============================================================================

static void run_module_path_tests() {
    RUN_TEST(double_vj_extension);
    RUN_TEST(duplicate_slashes);
    RUN_TEST(dot_slash_path);
    RUN_TEST(project_root_fallback_uses_normalized_import_text);
    RUN_TEST(relative_search_paths_are_anchored_to_project_root);
    RUN_TEST(node_modules_search_path_is_anchored_to_project_root);
    RUN_TEST(package_manifest_main_resolves_bare_npm_package_name);
    RUN_TEST(package_resolver_supports_scoped_subpath_and_nearest_dependency);
    RUN_TEST(empty_module_path);
    RUN_TEST(very_long_module_path);
    RUN_TEST(self_import_detection);
    RUN_TEST(circular_import_loader_error);
    RUN_TEST(module_loader_checks_retained_syntax_without_shallow_publication);
    RUN_TEST(source_hydration_binds_to_promoted_semantic_interface);
    RUN_TEST(circular_import_semantic_error_surfaces_loader_message);
    RUN_TEST(imported_module_semantic_error_surfaces_loader_message);
}

static void run_module_transitive_error_tests() {
    RUN_TEST(imported_signature_transitive_semantic_error_surfaces_loader_message);
    RUN_TEST(imported_signature_transitive_relative_module_lookup_uses_owner_module_path);
    RUN_TEST(qualified_type_lookup_rejects_unfinalized_module_symbol_data);
    RUN_TEST(qualified_type_lookup_prefers_ready_loader_module_over_stale_symbol_data);
    RUN_TEST(qualified_type_lookup_uses_source_path_for_relative_ready_module_recovery);
    RUN_TEST(module_member_access_surfaces_loader_owned_semantic_failure);
    RUN_TEST(module_scope_access_surfaces_loader_owned_semantic_failure);
    RUN_TEST(module_scope_access_prefers_loader_owned_error_over_stale_imported_qualified_symbol_type);
    RUN_TEST(module_scope_access_prefers_loader_owned_error_when_alias_has_only_module_path);
    RUN_TEST(module_scope_access_prefers_loader_owned_ready_function_type_over_stale_qualified_symbol);
}

static void run_module_scope_chain_tests() {
    RUN_TEST(module_scope_access_does_not_fall_back_to_conflicting_stale_raw_module_path);
    RUN_TEST(module_scope_access_value_uses_exported_variable_type);
    RUN_TEST(module_scope_access_chain_reports_missing_imported_member);
    RUN_TEST(module_scope_access_chain_uses_imported_enum_variant_type);
    RUN_TEST(module_scope_access_chain_uses_imported_method_type);
    RUN_TEST(module_member_chain_uses_imported_method_type);
    RUN_TEST(module_member_chain_prefers_loader_owned_semantic_failure);
    RUN_TEST(module_member_chain_reports_missing_member_precisely);
    RUN_TEST(extension_in_middle_of_path);
    RUN_TEST(trailing_slashes);
}

static void run_module_invalid_argument_tests() {
    RUN_TEST(null_parameters);
}

int main(void) {
    printf("=== Module System Edge Case Tests ===\n\n");
    run_module_path_tests();
    run_module_transitive_error_tests();
    run_module_scope_chain_tests();
    run_module_invalid_argument_tests();

    printf("\n=== Test Summary ===\n");
    printf("Tests run:    %d\n", tests_run);
    printf("Tests passed: %d\n", tests_passed);
    printf("Tests failed: %d\n", tests_failed);

    return tests_failed > 0 ? 1 : 0;
}
