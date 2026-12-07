/**
 * @file test_semantic_analyzer.cpp
 * @brief Integration Tests for Multi-Pass Semantic Analyzer
 * @author vjlanguage Team
 * @version 0.1.0
 * @date 2026
 */

#include "semantic/builtin_contract_types.hpp"
#include "test.h"
#include "vj/ast.hpp"
#include "vj/llstar_parser.hpp"
#include "vj/semantic_analyzer.hpp"
#include "vj/scope.hpp"
#include "vj/symbol_table.hpp"
#include "vj/arena.hpp"
#include "vj/type.hpp"
#include "vj/type_checker.hpp"
#include "vj/resolver.hpp"
#include "vj/token.hpp"
#ifdef VJ_CPP_PRODUCT_EXECUTION
#include "vj/compiler_host_contract.hpp"
#include "vj/checked_compilation_graph.hpp"
#include "vj/checked_module_function.hpp"
#include "vj/accepted_declaration_index.hpp"
#endif
using enum TypeKind;
#include "vj/module.hpp"


#include "../parser/llstar_test_helpers.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <string>
#include <unistd.h>

#include "../../src/semantic/fs_builtin_contracts.hpp"
#include "../../src/semantic/net_http_builtin_contracts.hpp"
#include "../../src/semantic/json_builtin_contracts.hpp"

static TypeKind contract_param_kind_to_type_kind(VJBuiltinContractParamKind kind) {
    switch (kind) {
        case VJ_BUILTIN_PARAM_ANY:
            return TYPE_ANY;
        case VJ_BUILTIN_PARAM_BOOL:
            return TYPE_BOOL;
        case VJ_BUILTIN_PARAM_INT:
            return TYPE_INT;
        case VJ_BUILTIN_PARAM_FLOAT:
            return TYPE_FLOAT;
        case VJ_BUILTIN_PARAM_STRING:
            return TYPE_STRING;
        default:
            return TYPE_ERROR;
    }
}

static void assert_contract_param_types(Symbol* sym, const VJBuiltinContractSpec* expected,
                                        const char* message_prefix) {
    TEST_ASSERT(sym != nullptr, "builtin symbol should exist");
    TEST_ASSERT(expected != nullptr, "builtin contract should exist");
    TEST_ASSERT(sym->type != nullptr, "builtin symbol type should exist");
    TEST_ASSERT(sym->type->kind == TYPE_FUNCTION, "builtin symbol type should be function");
    TEST_ASSERT((int)type_function_param_count(sym->type) == expected->param_count,
                "builtin parameter count should match contract table");

    for (int i = 0; i < expected->param_count; ++i) {
        Type const* param_type = type_function_param(sym->type, (size_t)i);
        TEST_ASSERT(param_type != nullptr, "builtin parameter type should be materialized");
        TEST_ASSERT(param_type->kind == contract_param_kind_to_type_kind(expected->semantic_param_kinds[i]),
                    message_prefix);
    }
}

static void assert_resolved_builtin_type(SemanticAnalyzer* analyzer, const char* name,
                                         size_t name_length, TypeKind expected_kind) {
    Type const* resolved = semantic_resolve_type(analyzer, name, name_length);
    TEST_ASSERT(resolved != nullptr, "builtin type should resolve");
    TEST_ASSERT(resolved->kind == expected_kind, "builtin type should have expected kind");
}


// ============================================================================
// Test Setup
// ============================================================================

static Arena* g_arena = nullptr;
static TypeContext* g_type_ctx = nullptr;

static void test_setup(void) {
    g_arena = arena_create(4096);
    TEST_ASSERT(g_arena != nullptr, "Arena should be created");

    g_type_ctx = static_cast<TypeContext*>(arena_alloc(g_arena, sizeof(TypeContext)));
    TEST_ASSERT(g_type_ctx != nullptr, "Type context should be allocated");
    TEST_ASSERT(type_context_init(g_type_ctx, g_arena) == true,
                "Type context should be initialized");
}

static void test_teardown(void) {
    if (g_arena) {
        arena_destroy(g_arena);
        g_arena = nullptr;
    }
    g_type_ctx = nullptr;
}

// Helper: Create AST program from source
static ASTProgram* parse_source(const char* source) {
    return test_parse_program_llstar(source, g_arena);
}

static bool make_temp_dir(char* buffer, size_t buffer_size) {
    if (!buffer || buffer_size < 32) {
        return false;
    }

    snprintf(buffer, buffer_size, "/tmp/vj-semantic-%d-XXXXXX", getpid());
    return mkdtemp(buffer) != nullptr;
}

static bool write_text_file(const char* path, const char* content) {
    if (!path || !content) {
        return false;
    }

    FILE* file = fopen(path, "w");
    if (!file) {
        return false;
    }

    size_t const len = strlen(content);
    bool const ok = fwrite(content, 1, len, file) == len;
    fclose(file);
    return ok;
}

static char* read_text_file_alloc(const char* path, size_t* out_len) {
    if (!path) {
        return nullptr;
    }

    FILE* file = fopen(path, "rb");
    if (!file) {
        return nullptr;
    }

    if (fseek(file, 0, SEEK_END) != 0) {
        fclose(file);
        return nullptr;
    }
    long const size = ftell(file);
    if (size < 0) {
        fclose(file);
        return nullptr;
    }
    if (fseek(file, 0, SEEK_SET) != 0) std::abort();

    char* buffer = new char[(size_t)size + 1];
    if (!buffer) {
        fclose(file);
        return nullptr;
    }

    size_t const read_len = fread(buffer, 1, (size_t)size, file);
    fclose(file);
    buffer[read_len] = '\0';
    if (out_len) {
        *out_len = read_len;
    }
    return buffer;
}

static void cleanup_temp_file(const char* path) {
    if (path) {
        unlink(path);
    }
}

static void cleanup_temp_dir(const char* path) {
    if (path) {
        rmdir(path);
    }
}

struct ImportedSemanticFixture {
    char temp_dir[1024];
    char support_path[1200];
    char entry_path[1200];
    SemanticAnalyzer* analyzer;
    ASTProgram* program;
};

static bool create_imported_semantic_fixture(const char* support_source,
                                             const char* entry_source,
                                             ImportedSemanticFixture* fixture) {
    if (support_source == nullptr || entry_source == nullptr || fixture == nullptr) return false;
    if (!make_temp_dir(fixture->temp_dir, sizeof(fixture->temp_dir))) return false;
    snprintf(fixture->support_path, sizeof(fixture->support_path), "%s/support.vj",
             fixture->temp_dir);
    snprintf(fixture->entry_path, sizeof(fixture->entry_path), "%s/entry.vj",
             fixture->temp_dir);
    if (!write_text_file(fixture->support_path, support_source) ||
        !write_text_file(fixture->entry_path, entry_source)) return false;
    VJModuleResolverConfig const config = {
        .search_paths = nullptr,
        .search_path_count = 0,
        .std_lib_path = nullptr,
        .project_root = fixture->temp_dir,
        .allow_relative = true,
        .allow_absolute = true,
    };
    fixture->analyzer = semantic_analyzer_create(nullptr, g_type_ctx, g_arena);
    if (fixture->analyzer == nullptr) return false;
    fixture->analyzer->source_path = fixture->entry_path;
    module_loader_free(fixture->analyzer->module_loader);
    fixture->analyzer->module_loader = module_loader_create(g_arena, &config);
    fixture->analyzer->canonical_stdlib_path = config.std_lib_path;
    if (fixture->analyzer->module_loader == nullptr) return false;
    semantic_register_builtins(fixture->analyzer);
    fixture->program = parse_source(entry_source);
    if (fixture->program == nullptr) return false;
    const bool checked = semantic_analyze(fixture->analyzer, fixture->program);
    if (!checked) semantic_print_errors(fixture->analyzer);
    return checked;
}

static void destroy_imported_semantic_fixture(ImportedSemanticFixture* fixture) {
    if (fixture == nullptr) return;
    cleanup_temp_file(fixture->support_path);
    cleanup_temp_file(fixture->entry_path);
    cleanup_temp_dir(fixture->temp_dir);
}

static void assert_imported_type_alias_shape(Symbol const* public_app) {
    TEST_ASSERT(public_app != nullptr, "imported type alias should exist");
    TEST_ASSERT(public_app->kind == SYMBOL_TYPE_ALIAS, "imported type alias should keep alias kind");
    TEST_ASSERT(public_app->type != nullptr, "imported type alias should have a type");
    TEST_ASSERT(public_app->type->kind == TYPE_ALIAS,
                "imported type alias should preserve alias type");
    TEST_ASSERT(public_app->type->as.alias.is_resolved == true,
                "imported type alias should resolve underlying type");
    Type const* resolved = type_resolve(public_app->type);
    TEST_ASSERT(resolved != nullptr, "resolved imported alias should exist");
    TEST_ASSERT(resolved->kind == TYPE_STRUCT,
                "imported type alias should resolve to struct type");
    TEST_ASSERT(resolved->as.structure.field_count == 1,
                "resolved imported alias should preserve struct fields");
    TEST_ASSERT(resolved->as.structure.fields != nullptr,
                "resolved imported alias should preserve field metadata");
    TEST_ASSERT(strncmp(resolved->as.structure.fields[0].name, "port", 4) == 0,
                "resolved imported alias should keep field names");
}

static bool discover_builtin_names(const char* const* audit_files, size_t file_count,
                                   char discovered[][64], size_t* discovered_count) {
    if (audit_files == nullptr || discovered == nullptr || discovered_count == nullptr) {
        return false;
    }
    *discovered_count = 0;
    for (size_t file_index = 0; file_index < file_count; ++file_index) {
        size_t source_len = 0;
        char const* source = read_text_file_alloc(audit_files[file_index], &source_len);
        if (source == nullptr) return false;
        for (size_t i = 0; i + 4 < source_len; ++i) {
            bool const is_net = strncmp(source + i, "_net_", 5) == 0;
            bool const is_mw = strncmp(source + i, "_mw_", 4) == 0;
            if (!is_net && !is_mw) continue;
            size_t const start = i;
            size_t end = start;
            while (end < source_len) {
                char const ch = source[end];
                bool const is_name_char = (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') ||
                                          (ch >= '0' && ch <= '9') || ch == '_';
                if (!is_name_char) break;
                ++end;
            }
            size_t const token_len = end - start;
            if (token_len == 0 || token_len >= sizeof(discovered[0])) {
                i = end;
                continue;
            }
            bool seen = false;
            for (size_t existing = 0; existing < *discovered_count; ++existing) {
                if (strncmp(discovered[existing], source + start, token_len) == 0 &&
                    discovered[existing][token_len] == '\0') {
                    seen = true;
                    break;
                }
            }
            if (!seen) {
                if (*discovered_count >= 128) {
                    delete[] source;
                    return false;
                }
                memcpy(discovered[*discovered_count], source + start, token_len);
                discovered[*discovered_count][token_len] = '\0';
                ++*discovered_count;
            }
            i = end;
        }
        delete[] source;
    }
    return *discovered_count > 0;
}

static bool has_semantic_error_code(SemanticAnalyzer const* analyzer, SemanticErrorCode code) {
    if (analyzer == nullptr) return false;
    for (const SemanticError* error = semantic_first_error(analyzer); error; error = error->next) {
        if (error->code == code) return true;
    }
    return false;
}

static void assert_import_binding_error(const char* entry_source, SemanticErrorCode code,
                                        const char* message) {
    ImportedSemanticFixture fixture{};
    create_imported_semantic_fixture("export func exportedValue() -> int { return 7; }\n",
                                     entry_source, &fixture);
    TEST_ASSERT(fixture.analyzer != nullptr, "import binding analyzer should be created");
    TEST_ASSERT(fixture.program != nullptr, "import binding program should parse");
    TEST_ASSERT(has_semantic_error_code(fixture.analyzer, code), message);
    destroy_imported_semantic_fixture(&fixture);
}

// ============================================================================
// Configuration Tests
// ============================================================================

static void test_config_default(void) {
    SemanticConfig const config = semantic_config_default();

    TEST_ASSERT(config.run_declaration_collection == true,
                "Declaration collection should be enabled");
    TEST_ASSERT(config.run_type_resolution == true,
                "Type resolution should be enabled");
    TEST_ASSERT(config.run_validation == true,
                "Validation should be enabled");
    TEST_ASSERT(config.stop_on_first_error == false,
                "Should not stop on first error");
    TEST_ASSERT(config.enable_profiling == true,
                "Profiling should be enabled");
}

static void test_stdlib_root_uses_core_modules_not_math(void) {
    test_setup();

    char directory[] = "/tmp/vj-semantic-stdlib-XXXXXX";
    const bool directory_created = mkdtemp(directory) != nullptr;
    bool files_created = false;
    bool override_set = false;
    SemanticAnalyzer* analyzer = nullptr;
    bool selected_directory = false;
    bool selected_legacy_directory = false;
    const char* previous_override = getenv("VJ_STDLIB_PATH");
    const std::string saved_override = previous_override ? previous_override : "";

    if (directory_created) {
        char io_path[1024];
        char string_path[1024];
        snprintf(io_path, sizeof(io_path), "%s/io.vj", directory);
        snprintf(string_path, sizeof(string_path), "%s/string.vj", directory);
        FILE* io_file = fopen(io_path, "w");
        FILE* string_file = fopen(string_path, "w");
        files_created = io_file != nullptr && string_file != nullptr;
        if (io_file) fclose(io_file);
        if (string_file) fclose(string_file);

        if (files_created && setenv("VJ_STDLIB_PATH", directory, 1) == 0) {
            override_set = true;
            analyzer = semantic_analyzer_create(nullptr, g_type_ctx, g_arena);
            selected_directory = analyzer != nullptr &&
                analyzer->canonical_stdlib_path != nullptr &&
                std::filesystem::path(analyzer->canonical_stdlib_path) ==
                    std::filesystem::weakly_canonical(directory);
        }
        semantic_analyzer_destroy(analyzer);
        analyzer = nullptr;
        unlink(io_path);
        char math_path[1024];
        snprintf(math_path, sizeof(math_path), "%s/math.vj", directory);
        FILE* math_file = fopen(math_path, "w");
        if (math_file) {
            fclose(math_file);
            analyzer = semantic_analyzer_create(nullptr, g_type_ctx, g_arena);
            selected_legacy_directory = analyzer && analyzer->canonical_stdlib_path &&
                std::filesystem::path(analyzer->canonical_stdlib_path) ==
                    std::filesystem::weakly_canonical(directory);
            semantic_analyzer_destroy(analyzer);
            unlink(math_path);
        }
        unlink(string_path);
        rmdir(directory);
    }

    if (previous_override) setenv("VJ_STDLIB_PATH", saved_override.c_str(), 1);
    else unsetenv("VJ_STDLIB_PATH");
    test_teardown();

    TEST_ASSERT(directory_created, "temporary stdlib directory should be created");
    TEST_ASSERT(files_created, "core stdlib module markers should be created");
    TEST_ASSERT(override_set, "stdlib path override should be accepted by the environment");
    TEST_ASSERT(selected_legacy_directory, "legacy math/string stdlib root should remain detectable");
    TEST_ASSERT(selected_directory,
                "stdlib root should be accepted without a math module");
}

// ============================================================================
// Analyzer Lifecycle Tests
// ============================================================================

static void test_analyzer_create(void) {
    test_setup();

    SemanticAnalyzer const* analyzer = semantic_analyzer_create(nullptr, g_type_ctx, g_arena);
    TEST_ASSERT(analyzer != nullptr, "Analyzer should be created");
    TEST_ASSERT(analyzer->type_ctx == g_type_ctx, "Type context should be set");
    TEST_ASSERT(analyzer->symbol_table != nullptr, "Symbol table should exist");
    TEST_ASSERT(analyzer->has_errors == false, "No errors initially");

    test_teardown();
}

static void test_analyzer_reset(void) {
    test_setup();

    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, g_type_ctx, g_arena);

    // Add an error
    semantic_add_error(analyzer, SEMANTIC_ERR_UNDEFINED_SYMBOL,
                      SEMANTIC_SEVERITY_ERROR, "Test error", 1, 1);

    TEST_ASSERT(analyzer->has_errors == true, "Should have errors");

    // Reset
    semantic_analyzer_reset(analyzer);

    TEST_ASSERT(analyzer->has_errors == false, "No errors after reset");
    TEST_ASSERT(semantic_analyzer_error_count(analyzer) == 0, "Error count is 0");
    TEST_ASSERT(analyzer->pass_results[0].status == PASS_STATUS_NOT_STARTED,
                "Pass 1 should be reset");

    test_teardown();
}

// ============================================================================
// Error Handling Tests
// ============================================================================

static void test_error_tracking(void) {
    test_setup();

    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, g_type_ctx, g_arena);

    semantic_add_error(analyzer, SEMANTIC_ERR_UNDEFINED_SYMBOL,
                      SEMANTIC_SEVERITY_ERROR, "Error 1", 1, 1);
    semantic_add_error(analyzer, SEMANTIC_ERR_TYPE_MISMATCH,
                      SEMANTIC_SEVERITY_ERROR, "Error 2", 2, 2);
    semantic_add_error(analyzer, SEMANTIC_ERR_INVALID_OPERATION,
                      SEMANTIC_SEVERITY_WARNING, "Warning 1", 3, 3);

    TEST_ASSERT(semantic_has_errors(analyzer) == true, "Should have errors");
    TEST_ASSERT(semantic_analyzer_error_count(analyzer) == 2, "Should have 2 errors");
    TEST_ASSERT(semantic_warning_count(analyzer) == 1, "Should have 1 warning");

    test_teardown();
}

static void test_error_with_symbol(void) {
    test_setup();

    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, g_type_ctx, g_arena);

    semantic_add_error_symbol(analyzer, SEMANTIC_ERR_UNDEFINED_SYMBOL,
                             SEMANTIC_SEVERITY_ERROR,
                             "myVar",
                             "Undefined variable",
                             10, 5);

    const SemanticError* error = semantic_first_error(analyzer);
    TEST_ASSERT(error != nullptr, "Should have error");
    TEST_ASSERT(error->symbol_name != nullptr, "Should have symbol name");
    TEST_ASSERT(strcmp(error->symbol_name, "myVar") == 0,
                "Symbol name should match");

    test_teardown();
}

// ============================================================================
// Type Resolution Tests
// ============================================================================

static void test_resolve_builtin_types(void) {
    test_setup();

    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, g_type_ctx, g_arena);
    TEST_ASSERT(semantic_register_builtins(analyzer), "Builtin registration should succeed");
    semantic_enter_scope(analyzer, SCOPE_GLOBAL, "global");

    assert_resolved_builtin_type(analyzer, "int", 3, TYPE_INT);
    assert_resolved_builtin_type(analyzer, "float", 5, TYPE_FLOAT);
    assert_resolved_builtin_type(analyzer, "bool", 4, TYPE_BOOL);
    assert_resolved_builtin_type(analyzer, "string", 6, TYPE_STRING);
    assert_resolved_builtin_type(analyzer, "void", 4, TYPE_VOID);

    semantic_exit_scope(analyzer);

    test_teardown();
}

static void test_resolve_undefined_type(void) {
    test_setup();

    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, g_type_ctx, g_arena);
    semantic_enter_scope(analyzer, SCOPE_GLOBAL, "global");

    Type const* bad_type = semantic_resolve_type(analyzer, "NonExistentType", 13);
    TEST_ASSERT(bad_type != nullptr, "Should return a type");
    TEST_ASSERT(bad_type->kind == TYPE_ERROR, "Should be error type");

    semantic_exit_scope(analyzer);

    test_teardown();
}

static void test_removed_numeric_width_aliases(void) {
    test_setup();

    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, g_type_ctx, g_arena);
    TEST_ASSERT(semantic_register_builtins(analyzer), "Builtin registration should succeed");
    semantic_enter_scope(analyzer, SCOPE_GLOBAL, "global");

    const char* removed_types[] = {
        "i8", "i16", "i32", "i64", "u8", "u16", "u32", "u64", "f32", "f64",
    };
    for (const char* name : removed_types) {
        Type const* resolved = semantic_resolve_type(analyzer, name, strlen(name));
        TEST_ASSERT(resolved != nullptr, "Removed width alias should produce an error type");
        TEST_ASSERT(resolved->kind == TYPE_ERROR,
                    "Removed width alias must not silently collapse to int or float");
    }

    semantic_exit_scope(analyzer);
    test_teardown();
}

// ============================================================================
// Scope Management Tests
// ============================================================================

static void test_scope_management(void) {
    test_setup();

    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, g_type_ctx, g_arena);

    // Enter global scope
    Scope const* global = semantic_enter_scope(analyzer, SCOPE_GLOBAL, "global");
    TEST_ASSERT(global != nullptr, "Should enter global scope");
    TEST_ASSERT(semantic_current_scope(analyzer) != nullptr, "Should have current scope");

    // Enter function scope
    Scope const* func = semantic_enter_scope(analyzer, SCOPE_FUNCTION, "test");
    TEST_ASSERT(func != nullptr, "Should enter function scope");

    // Exit function scope
    semantic_exit_scope(analyzer);
    TEST_ASSERT(semantic_current_scope(analyzer) == global, "Should return to global");

    // Exit global scope
    semantic_exit_scope(analyzer);

    test_teardown();
}

// ============================================================================
// Utility Function Tests
// ============================================================================

static void test_utility_functions(void) {
    TEST_ASSERT(strcmp(semantic_pass_status_name(PASS_STATUS_NOT_STARTED),
                       "NOT_STARTED") == 0, "Status name match");
    TEST_ASSERT(strcmp(semantic_pass_status_name(PASS_STATUS_COMPLETED),
                       "COMPLETED") == 0, "Status name match");

    TEST_ASSERT(strcmp(semantic_pass_type_name(SEMANTIC_PASS_DECL_COLLECTION),
                       "DeclCollection") == 0, "Pass name match");
    TEST_ASSERT(strcmp(semantic_pass_type_name(SEMANTIC_PASS_TYPE_RESOLUTION),
                       "TypeResolution") == 0, "Pass name match");
    TEST_ASSERT(strcmp(semantic_pass_type_name(SEMANTIC_PASS_VALIDATION),
                       "Validation") == 0, "Pass name match");
}

static void test_pass_enabled_check(void) {
    test_setup();

    SemanticAnalyzer const* analyzer = semantic_analyzer_create(nullptr, g_type_ctx, g_arena);

    TEST_ASSERT(semantic_is_pass_enabled(analyzer, SEMANTIC_PASS_DECL_COLLECTION),
                "Pass 1 enabled");
    TEST_ASSERT(semantic_is_pass_enabled(analyzer, SEMANTIC_PASS_TYPE_RESOLUTION),
                "Pass 2 enabled");
    TEST_ASSERT(semantic_is_pass_enabled(analyzer, SEMANTIC_PASS_VALIDATION),
                "Pass 3 enabled");

    test_teardown();
}

static void test_stop_on_first_error(void) {
    test_setup();

    SemanticConfig config = semantic_config_default();
    config.stop_on_first_error = true;

    SemanticAnalyzer* analyzer = semantic_analyzer_create(&config, g_type_ctx, g_arena);

    TEST_ASSERT(semantic_should_stop(analyzer) == false, "Should not stop initially");

    semantic_add_error(analyzer, SEMANTIC_ERR_UNDEFINED_SYMBOL,
                      SEMANTIC_SEVERITY_ERROR, "Test", 1, 1);

    TEST_ASSERT(semantic_should_stop(analyzer) == true, "Should stop after error");

    test_teardown();
}

// ============================================================================
// Pass 1: Declaration Collection Tests
// ============================================================================

static void test_pass1_single_function(void) {
    test_setup();

    const char* source = "func main() { return 0 }";
    ASTProgram* program = parse_source(source);
    TEST_ASSERT(program != nullptr, "Program should parse");

    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, g_type_ctx, g_arena);
    bool const success = semantic_pass_decl_collection(analyzer, program);

    TEST_ASSERT(success == true, "Pass 1 should succeed");
    TEST_ASSERT(semantic_analyzer_error_count(analyzer) == 0, "Should have no errors");

    // Verify function was collected
    Symbol const* sym = symbol_table_lookup(analyzer->symbol_table, "main");
    TEST_ASSERT(sym != nullptr, "Function should be in symbol table");
    TEST_ASSERT(sym->kind == SYMBOL_FUNCTION, "Should be function symbol");

    test_teardown();
}

static void test_pass1_duplicate_function(void) {
    test_setup();

    const char* source = "func test() { return 1 } func test() { return 2 }";
    ASTProgram* program = parse_source(source);
    TEST_ASSERT(program != nullptr, "Program should parse");

    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, g_type_ctx, g_arena);
    semantic_pass_decl_collection(analyzer, program);

    // Same-name functions form an overload set in the current language
    // contract; declaration collection must retain both declarations.
    TEST_ASSERT(semantic_analyzer_error_count(analyzer) == 0,
                "Overloaded functions should not produce declaration errors");
    Symbol* first = symbol_table_lookup(analyzer->symbol_table, "test");
    TEST_ASSERT(first != nullptr, "First overload should be in the symbol table");
    TEST_ASSERT(symbol_table_overload_next(first) != nullptr,
                "Second overload should be linked into the overload set");

    test_teardown();
}

static void test_pass1_multiple_declarations(void) {
    test_setup();

    const char* source = "func a() { return 1 } func b() { return 2 } func c() { return 3 }";
    ASTProgram* program = parse_source(source);
    TEST_ASSERT(program != nullptr, "Program should parse");

    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, g_type_ctx, g_arena);
    bool const success = semantic_pass_decl_collection(analyzer, program);

    TEST_ASSERT(success == true, "Pass 1 should succeed");
    TEST_ASSERT(semantic_analyzer_error_count(analyzer) == 0, "Should have no errors");

    Symbol const* a = symbol_table_lookup(analyzer->symbol_table, "a");
    Symbol const* b = symbol_table_lookup(analyzer->symbol_table, "b");
    Symbol const* c = symbol_table_lookup(analyzer->symbol_table, "c");

    TEST_ASSERT(a != nullptr, "Function 'a' should be collected");
    TEST_ASSERT(b != nullptr, "Function 'b' should be collected");
    TEST_ASSERT(c != nullptr, "Function 'c' should be collected");

    test_teardown();
}

// ============================================================================
// Pass 2: Type Resolution Tests
// ============================================================================

static void test_pass2_builtin_types(void) {
    test_setup();

    const char* source = "func test() -> int { return 42 }";
    ASTProgram* program = parse_source(source);
    TEST_ASSERT(program != nullptr, "Program should parse");

    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, g_type_ctx, g_arena);

    // Run Pass 1
    semantic_pass_decl_collection(analyzer, program);

    // Run Pass 2
    bool const success = semantic_pass_type_resolution(analyzer, program);

    TEST_ASSERT(success == true, "Pass 2 should succeed");
    TEST_ASSERT(semantic_analyzer_error_count(analyzer) == 0, "Should have no errors");

    test_teardown();
}

static void test_pass2_undefined_type(void) {
    test_setup();

    const char* source = "func test() -> NonExistentType { return 42 }";
    ASTProgram* program = parse_source(source);
    TEST_ASSERT(program != nullptr, "Program should parse");

    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, g_type_ctx, g_arena);

    semantic_pass_decl_collection(analyzer, program);
    semantic_pass_type_resolution(analyzer, program);

    TEST_ASSERT(semantic_analyzer_error_count(analyzer) > 0, "Should have errors");

    const SemanticError* error = semantic_first_error(analyzer);
    TEST_ASSERT(error != nullptr, "Should have error");
    TEST_ASSERT(error->code == SEMANTIC_ERR_UNDEFINED_TYPE,
                "Should be undefined type error");

    test_teardown();
}

// ============================================================================
// Pass 3: Validation Tests
// ============================================================================

static void test_pass3_simple_validation(void) {
    test_setup();

    const char* source = "func main() -> int { return 0 }";
    ASTProgram* program = parse_source(source);
    TEST_ASSERT(program != nullptr, "Program should parse");

    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, g_type_ctx, g_arena);
    bool const success = semantic_analyze(analyzer, program);

    TEST_ASSERT(success == true, "Analysis should succeed");
    TEST_ASSERT(semantic_analyzer_error_count(analyzer) == 0, "Should have no errors");

    test_teardown();
}

static void test_pass3_undefined_variable(void) {
    test_setup();

    const char* source = "func test() { x = 5 }";
    ASTProgram* program = parse_source(source);
    TEST_ASSERT(program != nullptr, "Program should parse");

    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, g_type_ctx, g_arena);
    semantic_analyze(analyzer, program);

    // Should have undefined variable error
    bool has_undefined_error = false;
    const SemanticError* error = semantic_first_error(analyzer);
    while (error) {
        if (error->code == SEMANTIC_ERR_UNDEFINED_SYMBOL) {
            has_undefined_error = true;
            break;
        }
        error = error->next;
    }

    TEST_ASSERT(has_undefined_error, "Should detect undefined variable");

    test_teardown();
}

static void test_operator_operand_type_contract(void) {
    const char* invalid_sources[] = {
        "func main() -> int { return true + 1; }",
        "func main() -> int { return \"value\" - 1; }",
        "func main() -> bool { return 1 && true; }",
        "func main() -> int { return 1.5 & 1; }",
        "func main() -> bool { return \"value\" < 1; }",
        "func main() -> int { return ~true; }",
        "func main() -> int { return -false; }",
        "func main() -> int { return 1 ? 2 : 3; }",
        "func main() -> int { let mut value: int = 1; value += \"bad\"; return value; }",
        "func main() -> bool { let mut value = true; return ++value; }",
    };

    for (const char* source : invalid_sources) {
        test_setup();
        ASTProgram* program = parse_source(source);
        TEST_ASSERT(program != nullptr, "invalid operator program should still parse");
        SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, g_type_ctx, g_arena);
        semantic_analyze(analyzer, program);
        TEST_ASSERT(semantic_analyzer_error_count(analyzer) > 0,
                    "invalid operator operand types must be rejected");
        test_teardown();
    }
}

static void test_workflow_control_semantic_contract(void) {
    test_setup();

    const char* source =
        "func prepare() {}\n"
        "func publish() {}\n"
        "func invalidWorkflow() {\n"
        "  parallel:\n"
        "    prepare\n"
        "}\n";
    ASTProgram* program = parse_source(source);
    TEST_ASSERT(program != nullptr, "workflow program should parse");

    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, g_type_ctx, g_arena);
    TEST_ASSERT(semantic_analyze(analyzer, program) == false,
                "one-child native parallel must fail semantic analysis");

    bool found_workflow_error = false;
    for (const SemanticError* error = semantic_first_error(analyzer); error; error = error->next) {
        if (error->code == SEMANTIC_ERR_INVALID_OPERATION && error->line == 4 &&
            error->message && std::strstr(error->message, "require at least two child scopes")) {
            found_workflow_error = true;
            break;
        }
    }
    TEST_ASSERT(found_workflow_error,
                "semantic validation should report the native control source span");

    test_teardown();
}

static void test_workflow_choose_semantic_contract(void) {
    test_setup();

    const char* valid_source =
        "func isApproved() -> bool { return true; }\n"
        "activity accepted() effect local {}\n"
        "activity fallback() effect local {}\n"
        "func workflow() {\n"
        "  choose:\n"
        "    when isApproved():\n"
        "      accepted\n"
        "    else:\n"
        "      fallback\n"
        "}\n";
    ASTProgram* valid_program = parse_source(valid_source);
    TEST_ASSERT(valid_program != nullptr, "valid choose program should parse");
    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, g_type_ctx, g_arena);
    TEST_ASSERT(semantic_analyze(analyzer, valid_program) == true,
                "zero-argument decision function choose condition must pass semantic analysis");
    semantic_analyzer_destroy(analyzer);
    test_teardown();

    test_setup();
    const char* invalid_source =
        "func decisionCount() -> int { return 1; }\n"
        "activity accepted() effect local {}\n"
        "func invalidWorkflow() {\n"
        "  choose:\n"
        "    when decisionCount():\n"
        "      accepted\n"
        "}\n";
    ASTProgram* invalid_program = parse_source(invalid_source);
    TEST_ASSERT(invalid_program != nullptr, "invalid choose program should still parse");
    analyzer = semantic_analyzer_create(nullptr, g_type_ctx, g_arena);
    TEST_ASSERT(semantic_analyze(analyzer, invalid_program) == false,
                "non-bool choose decision must fail semantic analysis");
    bool found_choose_error = false;
    for (const SemanticError* error = semantic_first_error(analyzer); error; error = error->next) {
        if (error->code == SEMANTIC_ERR_INVALID_OPERATION && error->message &&
            std::strstr(error->message, "zero-argument bool decision function")) {
            found_choose_error = true;
            break;
        }
    }
    TEST_ASSERT(found_choose_error, "semantic validation should name the choose decision contract");
    semantic_analyzer_destroy(analyzer);
    test_teardown();
}

// ============================================================================
// Multi-Pass Coordination Tests
// ============================================================================

static void test_all_passes_complete(void) {
    test_setup();

    const char* source = "func main() -> int { return 0 }";
    ASTProgram* program = parse_source(source);
    TEST_ASSERT(program != nullptr, "Program should parse");

    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, g_type_ctx, g_arena);
    semantic_analyze(analyzer, program);

    TEST_ASSERT(analyzer->pass_results[SEMANTIC_PASS_DECL_COLLECTION].status
                == PASS_STATUS_COMPLETED, "Pass 1 complete");
    TEST_ASSERT(analyzer->pass_results[SEMANTIC_PASS_TYPE_RESOLUTION].status
                == PASS_STATUS_COMPLETED, "Pass 2 complete");
    TEST_ASSERT(analyzer->pass_results[SEMANTIC_PASS_VALIDATION].status
                == PASS_STATUS_COMPLETED, "Pass 3 complete");

    test_teardown();
}

static void test_pass_skip_on_failure(void) {
    test_setup();

    SemanticConfig const config = semantic_config_default();
    SemanticAnalyzer* analyzer = semantic_analyzer_create(&config, g_type_ctx, g_arena);

    // Simulate Pass 1 failure
    analyzer->pass_results[SEMANTIC_PASS_DECL_COLLECTION].status = PASS_STATUS_FAILED;

    const char* source = "func test() { return 1 }";
    ASTProgram* program = parse_source(source);
    TEST_ASSERT(program != nullptr, "Program should parse");

    semantic_run_pass(analyzer, program, SEMANTIC_PASS_TYPE_RESOLUTION);

    TEST_ASSERT(analyzer->pass_results[SEMANTIC_PASS_TYPE_RESOLUTION].status
                == PASS_STATUS_SKIPPED, "Pass 2 should be skipped");

    test_teardown();
}

// ============================================================================
// Integration Tests
// ============================================================================

static void test_complex_program(void) {
    test_setup();

    const char* source =
        "func add(a: int, b: int) -> int {\n"
        "    return a + b\n"
        "}\n"
        "func main() -> int {\n"
        "    return add(5, 10)\n"
        "}";

    ASTProgram* program = parse_source(source);
    TEST_ASSERT(program != nullptr, "Program should parse");

    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, g_type_ctx, g_arena);
    semantic_analyze(analyzer, program);

    // Check symbols were collected
    Symbol const* add = symbol_table_lookup(analyzer->symbol_table, "add");
    Symbol const* main = symbol_table_lookup(analyzer->symbol_table, "main");

    TEST_ASSERT(add != nullptr, "Function 'add' should be collected");
    TEST_ASSERT(main != nullptr, "Function 'main' should be collected");

    // Check that there are no duplicate or undefined errors
    bool no_duplicate_or_undefined = true;
    const SemanticError* error = semantic_first_error(analyzer);
    while (error) {
        if (error->code == SEMANTIC_ERR_DUPLICATE_DECLARATION ||
            error->code == SEMANTIC_ERR_UNDEFINED_SYMBOL) {
            no_duplicate_or_undefined = false;
            break;
        }
        error = error->next;
    }

    TEST_ASSERT(no_duplicate_or_undefined, "Should have no duplicate/undefined errors");

    test_teardown();
}

static void test_variadic_call_checks_nested_argument_expression(void) {
    test_setup();
    const char* source =
        "func main() -> int {\n"
        "    print(\"value=\" + 1)\n"
        "    return 0\n"
        "}\n"
        "main()\n";
    ASTProgram* program = parse_source(source);
    TEST_ASSERT(program != nullptr, "variadic argument program should parse");
    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, g_type_ctx, g_arena);
    TEST_ASSERT(analyzer != nullptr, "semantic analyzer should be created");
    TEST_ASSERT(semantic_register_builtins(analyzer), "print builtin should register");
    TEST_ASSERT(!semantic_analyze(analyzer, program),
                "invalid nested addition must reject a variadic call");
    bool found_binary_error = false;
    for (const SemanticError* error = semantic_first_error(analyzer); error; error = error->next) {
        if (error->message && std::strstr(error->message,
                                          "Invalid operand types for binary operator")) {
            found_binary_error = true;
            break;
        }
    }
    TEST_ASSERT(found_binary_error, "diagnostic should identify the invalid binary expression");
    semantic_analyzer_destroy(analyzer);
    test_teardown();
}

static void test_forward_reference(void) {
    test_setup();

    // Functions can reference each other regardless of order
    const char* source =
        "func a() -> int {\n"
        "    return b()\n"
        "}\n"
        "func b() -> int {\n"
        "    return 42\n"
        "}";

    ASTProgram* program = parse_source(source);
    TEST_ASSERT(program != nullptr, "Program should parse");

    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, g_type_ctx, g_arena);
    semantic_analyze(analyzer, program);

    // Both functions should be collected
    Symbol const* a = symbol_table_lookup(analyzer->symbol_table, "a");
    Symbol const* b = symbol_table_lookup(analyzer->symbol_table, "b");

    TEST_ASSERT(a != nullptr, "Function 'a' should be collected");
    TEST_ASSERT(b != nullptr, "Function 'b' should be collected");

    test_teardown();
}

static void test_named_import_alias_preserves_link_name(void) {
    test_setup();
    ImportedSemanticFixture fixture{};
    TEST_ASSERT(create_imported_semantic_fixture(
                    "export func createApp() -> int { return 1; }\n"
                    "export func getRoute() -> int { return 2; }\n",
                    "import { createApp as makeApp, getRoute } from \"./support\";\n"
                    "func main() -> int { return makeApp() + getRoute(); }\n",
                    &fixture),
                "imported semantic fixture should analyze");
    SemanticAnalyzer* analyzer = fixture.analyzer;

    Symbol const* make_app = symbol_table_lookup(analyzer->symbol_table, "makeApp");
    TEST_ASSERT(make_app != nullptr, "aliased import should be present");
    TEST_ASSERT(make_app->kind == SYMBOL_FUNCTION, "aliased import should be function");
    TEST_ASSERT(make_app->flags & SYMBOL_FLAG_IMPORTED, "aliased import should be imported");
    TEST_ASSERT(make_app->link_name != nullptr, "aliased import should preserve canonical link name");
    TEST_ASSERT(strcmp(make_app->link_name, "createApp") == 0,
                "aliased import should keep exported function name as link_name");

    Symbol const* get_route = symbol_table_lookup(analyzer->symbol_table, "getRoute");
    TEST_ASSERT(get_route != nullptr, "direct import should be present");
    TEST_ASSERT(get_route->link_name != nullptr, "direct import should also store link_name");
    TEST_ASSERT(strcmp(get_route->link_name, "getRoute") == 0,
                "direct import link_name should match export name");

    destroy_imported_semantic_fixture(&fixture);
    test_teardown();
}

static void test_import_binding_collisions_and_bare_visibility(void) {
    test_setup();

    assert_import_binding_error(
        "import support;\n"
        "func main() -> int { return exportedValue(); }\n",
        SEMANTIC_ERR_UNDEFINED_SYMBOL,
        "bare import must not inject exported names");
    assert_import_binding_error(
        "import * as support from \"./support\";\n"
        "func support() -> int { return 1; }\n",
        SEMANTIC_ERR_DUPLICATE_DECLARATION,
        "namespace alias must conflict with a same-name local declaration");
    assert_import_binding_error(
        "import support from \"./support\";\n"
        "func support() -> int { return 1; }\n",
        SEMANTIC_ERR_DUPLICATE_DECLARATION,
        "module alias must conflict with a same-name local declaration");

    test_teardown();
}

static void test_imported_type_alias_preserves_struct_shape(void) {
    test_setup();
    ImportedSemanticFixture fixture{};
    TEST_ASSERT(create_imported_semantic_fixture(
                    "export struct App { port: int }\n"
                    "export type PublicApp = App;\n",
                    "import { PublicApp } from \"./support\";\n"
                    "func identity(app: PublicApp) -> PublicApp { return app; }\n",
                    &fixture),
                "imported type semantic fixture should analyze");
    SemanticAnalyzer* analyzer = fixture.analyzer;

    Symbol const* public_app = symbol_table_lookup(analyzer->symbol_table, "PublicApp");
    assert_imported_type_alias_shape(public_app);

    destroy_imported_semantic_fixture(&fixture);
    test_teardown();
}

static void test_imported_interface_keeps_defining_origin(void) {
    test_setup();
    ImportedSemanticFixture fixture{};
    TEST_ASSERT(create_imported_semantic_fixture(
                    "export interface Service { func value() -> int; }\n",
                    "import { Service } from \"./support\";\n"
                    "func useService(value: Service) -> int { return value.value(); }\n",
                    &fixture),
                "imported interface fixture should analyze");
    Symbol const* imported = symbol_table_lookup(fixture.analyzer->symbol_table, "Service");
    TEST_ASSERT(imported && imported->type && imported->type->kind == TYPE_INTERFACE,
                "imported interface should retain a semantic type");
    TypeInterface const& interface_type = imported->type->as.interface_type;
    char* canonical_support_path = realpath(fixture.support_path, nullptr);
    TEST_ASSERT(canonical_support_path, "support path should resolve");
    TEST_ASSERT(interface_type.defining_module_path &&
                    strcmp(interface_type.defining_module_path, canonical_support_path) == 0,
                "imported interface should retain its defining module");
    TEST_ASSERT(interface_type.has_declaration_offset,
                "imported interface should retain its defining declaration offset");
    free(canonical_support_path);
    destroy_imported_semantic_fixture(&fixture);
    test_teardown();
}

static void test_generic_type_alias_preserves_parameter_metadata(void) {
    test_setup();

    ASTProgram* program = parse_source("type Alias<T: any = int> = T;");
    TEST_ASSERT(program != nullptr, "generic alias program should parse");

    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, g_type_ctx, g_arena);
    TEST_ASSERT(analyzer != nullptr, "analyzer should be created");
    TEST_ASSERT(semantic_analyze(analyzer, program),
                "generic alias metadata should resolve without semantic errors");

    Symbol const* symbol = symbol_table_lookup(analyzer->symbol_table, "Alias");
    TEST_ASSERT(symbol != nullptr && symbol->type != nullptr && symbol->type->kind == TYPE_ALIAS,
                "generic alias should be registered with a semantic type");
    Type const* alias_type = symbol->type;
    TEST_ASSERT(alias_type->as.alias.type_param_count == 1 &&
                    alias_type->as.alias.type_params != nullptr,
                "generic alias should preserve its TypeParam array");
    TEST_ASSERT(alias_type->as.alias.type_params[0].constraint != nullptr &&
                    alias_type->as.alias.type_params[0].constraint->kind == TYPE_ANY,
                "generic alias constraint should survive semantic resolution");
    TEST_ASSERT(alias_type->as.alias.type_params[0].default_type != nullptr &&
                    alias_type->as.alias.type_params[0].default_type->kind == TYPE_INT,
                "generic alias default should survive semantic resolution");

    test_teardown();
}

static void test_generic_type_alias_application_resolves_underlying_type(void) {
    test_setup();

    ASTProgram* program = parse_source(
        "type Alias<T> = [T];\n"
        "func consumeAlias(value: Alias<string>) -> Alias<string> { return value; }\n");
    TEST_ASSERT(program != nullptr, "generic alias application program should parse");

    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, g_type_ctx, g_arena);
    TEST_ASSERT(analyzer != nullptr, "analyzer should be created");
    TEST_ASSERT(semantic_analyze(analyzer, program),
                "generic alias application should resolve without semantic errors");

    Symbol const* use_symbol = symbol_table_lookup(analyzer->symbol_table, "consumeAlias");
    TEST_ASSERT(use_symbol != nullptr && use_symbol->type != nullptr &&
                    use_symbol->type->kind == TYPE_FUNCTION,
                "generic alias consumer should have a function type");
    Type const* parameter_type = type_function_param(use_symbol->type, 0);
    TEST_ASSERT(parameter_type != nullptr && parameter_type->kind == TYPE_ARRAY,
                "generic alias application should resolve to its underlying array type");
    TEST_ASSERT(type_array_element(parameter_type)->kind == TYPE_STRING,
                "generic alias application should substitute string into the array element");

    test_teardown();
}

#ifndef VJ_CPP_PRODUCT_EXECUTION
static void test_net_builtins_cover_express_surface(void) {
    test_setup();

    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, g_type_ctx, g_arena);
    TEST_ASSERT(analyzer != nullptr, "analyzer should be created");

    semantic_register_builtins(analyzer);

    for (size_t i = 0; i < vj_net_http_builtin_contract_count; i++) {
        const VJBuiltinContractSpec* expected = &vj_net_http_builtin_contracts[i];
        Symbol* sym = symbol_table_lookup(analyzer->symbol_table, expected->name);
        TEST_ASSERT(sym != nullptr, "builtin should be registered");
        TEST_ASSERT(sym->kind == SYMBOL_FUNCTION, "builtin should be a function");
        TEST_ASSERT(sym->type != nullptr, "builtin should have a function type");
        TEST_ASSERT(sym->type->kind == TYPE_FUNCTION, "builtin type should stay function");
        TEST_ASSERT(type_function_return(sym->type) != nullptr,
                    "builtin function should have return type");
        TypeKind expected_return_kind = TYPE_ERROR;
        switch (expected->return_kind) {
            case VJ_BUILTIN_RET_BOOL:
                expected_return_kind = TYPE_BOOL;
                break;
            case VJ_BUILTIN_RET_INT:
                expected_return_kind = TYPE_INT;
                break;
            case VJ_BUILTIN_RET_STRING:
                expected_return_kind = TYPE_STRING;
                break;
            case VJ_BUILTIN_RET_ANY:
                expected_return_kind = TYPE_ANY;
                break;
            case VJ_BUILTIN_RET_OBJECT:
                expected_return_kind = TYPE_OBJECT;
                break;
            case VJ_BUILTIN_RET_ANY_ARRAY:
            case VJ_BUILTIN_RET_STRING_ARRAY:
                expected_return_kind = TYPE_ARRAY;
                break;
            default:
                break;
        }
        TEST_ASSERT(type_function_return(sym->type)->kind == expected_return_kind,
                    "builtin return type should match contract table");
        assert_contract_param_types(sym, expected,
                                    "builtin parameter types should match contract table");
    }

    test_teardown();
}

static void test_net_and_mw_builtins_match_stdlib_usage(void) {
    test_setup();

    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, g_type_ctx, g_arena);
    TEST_ASSERT(analyzer != nullptr, "analyzer should be created");
    semantic_register_builtins(analyzer);

    const char* const audit_files[] = {
        "engine/vj/cpp/std/net.vj",
        "engine/vj/cpp/std/http.vj",
        "engine/vj/cpp/std/ws.vj",
        "stdlib/express/middlewareCore.vj",
        "stdlib/express/appServer.vj",
        "stdlib/express/responseCore.vj",
        "stdlib/express/responseModelCore.vj",
        "stdlib/express/request.vj",
    };

    char discovered[128][64];
    size_t discovered_count = 0;
    TEST_ASSERT(discover_builtin_names(audit_files, sizeof(audit_files) / sizeof(audit_files[0]),
                                       discovered, &discovered_count),
                "audit should discover builtin usage");

    for (size_t i = 0; i < discovered_count; ++i) {
        Symbol const* sym = symbol_table_lookup(analyzer->symbol_table, discovered[i]);
        TEST_ASSERT(sym != nullptr, "every used net/mw builtin should be registered");
        TEST_ASSERT(sym->kind == SYMBOL_FUNCTION, "used net/mw builtin should be a function");
        TEST_ASSERT(sym->type != nullptr, "used net/mw builtin should have a type");
        TEST_ASSERT(sym->type->kind == TYPE_FUNCTION, "used net/mw builtin type should stay function");
    }

    test_teardown();
}

static void test_json_builtins_cover_std_surface(void) {
    test_setup();

    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, g_type_ctx, g_arena);
    TEST_ASSERT(analyzer != nullptr, "analyzer should be created");

    semantic_register_builtins(analyzer);

    for (size_t i = 0; i < vj_json_builtin_contract_count; i++) {
        const VJBuiltinContractSpec* expected = &vj_json_builtin_contracts[i];
        Symbol* sym = symbol_table_lookup(analyzer->symbol_table, expected->name);
        TEST_ASSERT(sym != nullptr, "json builtin should be registered");
        TEST_ASSERT(sym->kind == SYMBOL_FUNCTION, "json builtin should be a function");
        TEST_ASSERT(sym->type != nullptr, "json builtin should have a function type");
        TEST_ASSERT(sym->type->kind == TYPE_FUNCTION, "json builtin type should stay function");
        TEST_ASSERT(type_function_return(sym->type) != nullptr,
                    "json builtin function should have return type");

        TypeKind expected_return_kind = TYPE_ERROR;
        switch (expected->return_kind) {
            case VJ_BUILTIN_RET_BOOL:
                expected_return_kind = TYPE_BOOL;
                break;
            case VJ_BUILTIN_RET_INT:
                expected_return_kind = TYPE_INT;
                break;
            case VJ_BUILTIN_RET_STRING:
                expected_return_kind = TYPE_STRING;
                break;
            case VJ_BUILTIN_RET_ANY:
                expected_return_kind = TYPE_ANY;
                break;
            case VJ_BUILTIN_RET_OBJECT:
                expected_return_kind = TYPE_OBJECT;
                break;
            case VJ_BUILTIN_RET_ANY_ARRAY:
            case VJ_BUILTIN_RET_STRING_ARRAY:
                expected_return_kind = TYPE_ARRAY;
                break;
            default:
                break;
        }

        TEST_ASSERT(type_function_return(sym->type)->kind == expected_return_kind,
                    "json builtin return type should match contract table");
        assert_contract_param_types(sym, expected,
                                    "json builtin parameter types should match contract table");
    }

    test_teardown();
}

static void test_json_builtins_match_stdlib_usage(void) {
    test_setup();

    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, g_type_ctx, g_arena);
    TEST_ASSERT(analyzer != nullptr, "analyzer should be created");
    semantic_register_builtins(analyzer);

    const char* const audit_files[] = {
        "engine/vj/cpp/std/json.vj",
        "stdlib/express/routerCore.vj",
        "stdlib/express/middlewareChainCore.vj",
        "stdlib/express/appServer.vj",
        "stdlib/express/responseCore.vj",
        "stdlib/express/request.vj",
    };

    char discovered[128][64];
    size_t discovered_count = 0;

    auto is_json_contract_name = [](const char* name) -> bool {
        for (size_t i = 0; i < vj_json_builtin_contract_count; ++i) {
            if (strcmp(vj_json_builtin_contracts[i].name, name) == 0) {
                return true;
            }
        }
        return false;
    };

    for (size_t file_index = 0; file_index < sizeof(audit_files) / sizeof(audit_files[0]); ++file_index) {
        size_t source_len = 0;
        char const* source = read_text_file_alloc(audit_files[file_index], &source_len);
        TEST_ASSERT(source != nullptr, "json audit source file should load");

        for (size_t i = 0; i + 5 < source_len; ++i) {
            if (strncmp(source + i, "_json_", 6) != 0) {
                continue;
            }

            size_t cursor = i;
            while (cursor < source_len &&
                   ((source[cursor] >= 'a' && source[cursor] <= 'z') ||
                    (source[cursor] >= 'A' && source[cursor] <= 'Z') ||
                    (source[cursor] >= '0' && source[cursor] <= '9') ||
                    source[cursor] == '_' )) {
                ++cursor;
            }

            size_t const token_len = cursor - i;
            if (token_len == 0 || token_len >= sizeof(discovered[0])) {
                continue;
            }

            char token[64];
            memcpy(token, source + i, token_len);
            token[token_len] = '\0';

            if (!is_json_contract_name(token)) {
                continue;
            }

            bool seen = false;
            for (size_t existing = 0; existing < discovered_count; ++existing) {
                if (strcmp(discovered[existing], token) == 0) {
                    seen = true;
                    break;
                }
            }
            if (!seen) {
                memcpy(discovered[discovered_count], token, token_len + 1);
                ++discovered_count;
            }
            i = cursor;
        }

        delete[] source;
    }

    for (size_t i = 0; i < discovered_count; ++i) {
        Symbol const* sym = symbol_table_lookup(analyzer->symbol_table, discovered[i]);
        TEST_ASSERT(sym != nullptr, "used json builtin should be registered");
        TEST_ASSERT(sym->kind == SYMBOL_FUNCTION, "used json builtin should stay a function");
    }

    test_teardown();
}

static void test_fs_builtins_cover_std_surface(void) {
    test_setup();

    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, g_type_ctx, g_arena);
    TEST_ASSERT(analyzer != nullptr, "analyzer should be created");

    semantic_register_builtins(analyzer);

    for (size_t i = 0; i < vj_fs_builtin_contract_count; i++) {
        const VJBuiltinContractSpec* expected = &vj_fs_builtin_contracts[i];
        Symbol* sym = symbol_table_lookup(analyzer->symbol_table, expected->name);
        TEST_ASSERT(sym != nullptr, "fs builtin should be registered");
        TEST_ASSERT(sym->kind == SYMBOL_FUNCTION, "fs builtin should be a function");
        TEST_ASSERT(sym->type != nullptr, "fs builtin should have a function type");
        TEST_ASSERT(sym->type->kind == TYPE_FUNCTION, "fs builtin type should stay function");
        TEST_ASSERT(type_function_return(sym->type) != nullptr,
                    "fs builtin function should have return type");

        TypeKind expected_return_kind = TYPE_ERROR;
        switch (expected->return_kind) {
            case VJ_BUILTIN_RET_BOOL:
                expected_return_kind = TYPE_BOOL;
                break;
            case VJ_BUILTIN_RET_INT:
                expected_return_kind = TYPE_INT;
                break;
            case VJ_BUILTIN_RET_STRING:
                expected_return_kind = TYPE_STRING;
                break;
            case VJ_BUILTIN_RET_ANY:
                expected_return_kind = TYPE_ANY;
                break;
            case VJ_BUILTIN_RET_OBJECT:
                expected_return_kind = TYPE_OBJECT;
                break;
            case VJ_BUILTIN_RET_ANY_ARRAY:
            case VJ_BUILTIN_RET_STRING_ARRAY:
                expected_return_kind = TYPE_ARRAY;
                break;
            default:
                break;
        }

        TEST_ASSERT(type_function_return(sym->type)->kind == expected_return_kind,
                    "fs builtin return type should match contract table");
        assert_contract_param_types(sym, expected,
                                    "fs builtin parameter types should match contract table");
    }

    test_teardown();
}

static void test_fs_builtins_match_stdlib_usage(void) {
    test_setup();

    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, g_type_ctx, g_arena);
    TEST_ASSERT(analyzer != nullptr, "analyzer should be created");
    semantic_register_builtins(analyzer);

    const char* const audit_files[] = {
        "engine/vj/cpp/std/fs.vj",
        "stdlib/express/appSupport.vj",
        "stdlib/express/responseCore.vj",
        "stdlib/express/viewSupport.vj",
    };

    char discovered[128][64];
    size_t discovered_count = 0;

    auto is_fs_contract_name = [](const char* name) -> bool {
        for (size_t i = 0; i < vj_fs_builtin_contract_count; ++i) {
            if (strcmp(vj_fs_builtin_contracts[i].name, name) == 0) {
                return true;
            }
        }
        return false;
    };

    for (size_t file_index = 0; file_index < sizeof(audit_files) / sizeof(audit_files[0]); ++file_index) {
        size_t source_len = 0;
        char const* source = read_text_file_alloc(audit_files[file_index], &source_len);
        TEST_ASSERT(source != nullptr, "fs audit source file should load");

        for (size_t i = 0; i + 3 < source_len; ++i) {
            if (strncmp(source + i, "_fs_", 4) != 0) {
                continue;
            }

            size_t cursor = i;
            while (cursor < source_len &&
                   ((source[cursor] >= 'a' && source[cursor] <= 'z') ||
                    (source[cursor] >= 'A' && source[cursor] <= 'Z') ||
                    (source[cursor] >= '0' && source[cursor] <= '9') ||
                    source[cursor] == '_')) {
                ++cursor;
            }

            size_t const token_len = cursor - i;
            if (token_len == 0 || token_len >= sizeof(discovered[0])) {
                continue;
            }

            char token[64];
            memcpy(token, source + i, token_len);
            token[token_len] = '\0';

            if (!is_fs_contract_name(token)) {
                continue;
            }

            bool seen = false;
            for (size_t existing = 0; existing < discovered_count; ++existing) {
                if (strcmp(discovered[existing], token) == 0) {
                    seen = true;
                    break;
                }
            }
            if (!seen) {
                memcpy(discovered[discovered_count], token, token_len + 1);
                ++discovered_count;
            }
            i = cursor;
        }

        delete[] source;
    }

    for (size_t i = 0; i < discovered_count; ++i) {
        Symbol const* sym = symbol_table_lookup(analyzer->symbol_table, discovered[i]);
        TEST_ASSERT(sym != nullptr, "used fs builtin should be registered");
        TEST_ASSERT(sym->kind == SYMBOL_FUNCTION, "used fs builtin should stay a function");
    }

    test_teardown();
}

#else
static bool matches_compiler_host_type(SemanticAnalyzer* analyzer,
                                       const Type* type, VJCompilerHostType identity) {
    const auto* shape = vj_compiler_host_type_node(identity);
    type = type_resolve(const_cast<Type*>(type));
    if (!type || !shape) return false;
    if (shape->kind == VJCompilerHostTypeKind::Nullable) {
        if (!type_is_nullable(type)) return false;
        Type inner = *type;
        inner.flags &= ~TypeFlags::TYPE_FLAG_NULLABLE;
        return matches_compiler_host_type(analyzer, &inner, shape->child);
    }
    if (type_is_nullable(type)) return false;
    switch (shape->kind) {
        case VJCompilerHostTypeKind::String: return type->kind == TYPE_STRING;
        case VJCompilerHostTypeKind::Bool: return type->kind == TYPE_BOOL;
        case VJCompilerHostTypeKind::Void: return type->kind == TYPE_VOID;
        case VJCompilerHostTypeKind::Int: return type->kind == TYPE_INT;
        case VJCompilerHostTypeKind::Bytes: return type->kind == TYPE_BYTES;
        case VJCompilerHostTypeKind::Any: return type->kind == TYPE_ANY;
        case VJCompilerHostTypeKind::Array:
            return type->kind == TYPE_ARRAY && type->as.array.size == -1 &&
                matches_compiler_host_type(analyzer, type->as.array.element_type, shape->child);
        case VJCompilerHostTypeKind::Task:
            return type->kind == TYPE_TASK &&
                matches_compiler_host_type(analyzer, type->as.task.result_type, shape->child);
        case VJCompilerHostTypeKind::Function: {
            if (type->kind != TYPE_FUNCTION || type->as.function.is_variadic ||
                type->as.function.param_count != shape->parameters.size() ||
                type->as.function.min_arity != shape->parameters.size() ||
                type->as.function.type_param_count != 0 ||
                !matches_compiler_host_type(analyzer, type->as.function.return_type, shape->child))
                return false;
            size_t index = 0;
            for (auto parameter : shape->parameters)
                if (!matches_compiler_host_type(analyzer, type->as.function.param_types[index++], parameter))
                    return false;
            return true;
        }
        case VJCompilerHostTypeKind::Nominal:
        case VJCompilerHostTypeKind::Enum: {
            const Type* expected = vj::semantic::resolve_compiler_host_nominal_type(
                analyzer->module_loader, identity);
            return expected && type_equal(type, expected);
        }
        case VJCompilerHostTypeKind::Nullable: return false;
    }
    return false;
}

static void check_selected_host_contracts(uint32_t module) {
    test_setup();
    SemanticConfig config = semantic_config_default();
    config.defer_function_bodies = false;
    SemanticAnalyzer* analyzer = semantic_analyzer_create(&config, g_type_ctx, g_arena);
    TEST_ASSERT(analyzer != nullptr, "Selected analyzer should exist");
    ASTProgram* program = parse_source(
        "import { serve } from \"std.http\"\n"
        "import { exists } from \"std.fs\"\n"
        "import { parseValue } from \"std.json\"\n"
        "func main() -> int { return 0; }\n");
    TEST_ASSERT(program != nullptr, "Selected public imports should parse");
    if (!semantic_analyze(analyzer, program)) semantic_print_errors(analyzer);
    TEST_ASSERT(!semantic_has_errors(analyzer), "Selected public imports must check completely");
    std::string error;
    auto graph = vj::semantic::CheckedCompilationGraph::admit(*analyzer, error);
    if (!graph) fprintf(stderr, "Selected import graph admission: %s\n", error.c_str());
    TEST_ASSERT(graph.has_value(), "The transitive graph, including uncalled bodies, must admit");
    size_t checked = 0;
    const char* source_owner = vj_compiler_host_source_owner(module);
    TEST_ASSERT(source_owner != nullptr, "Selected host family must have a source owner");
    for (const auto& contract : vj_compiler_host_contracts()) {
        const char* contract_owner = vj_compiler_host_source_owner(contract.module);
        if (contract.publication != VJCompilerHostPublication::SourceIntrinsic || !contract_owner ||
            strcmp(contract_owner, source_owner) != 0) continue;
        const Symbol* binding = symbol_table_lookup(analyzer->symbol_table, contract.name);
        TEST_ASSERT(binding && binding->kind == SYMBOL_FUNCTION && binding->type &&
                    binding->type->kind == TYPE_FUNCTION, "Selected host must own a callable signature");
        TEST_ASSERT(binding->compiler_host_identity == static_cast<uint32_t>(contract.identity) &&
                    symbol_has_flags(binding, SYMBOL_FLAG_BUILTIN) && binding->module_path &&
                    strcmp(binding->module_path, vj_compiler_host_source_owner(contract.module)) == 0,
                    "Host identity and source authority must match the compiler contract");
        const auto& signature = binding->type->as.function;
        TEST_ASSERT(signature.param_count == contract.parameters.size() &&
                    signature.min_arity == contract.arity && !signature.is_variadic &&
                    signature.type_param_count == 0,
                    "Host arity must match its exact selected contract");
        TEST_ASSERT(matches_compiler_host_type(analyzer, signature.return_type, contract.result),
                    "Host result must preserve its concrete Task/nominal/storage shape");
        size_t index = 0;
        for (auto parameter : contract.parameters)
            TEST_ASSERT(matches_compiler_host_type(analyzer, signature.param_types[index++], parameter),
                        "Host parameters must match the selected contract recursively");
        ++checked;
    }
    TEST_ASSERT(checked > 0, "Each selected host family must exercise contracts");
    semantic_analyzer_destroy(analyzer);
    test_teardown();
}

static void test_selected_http_host_contracts(void) { check_selected_host_contracts(vj_http_host_module); }
static void test_selected_json_host_contracts(void) { check_selected_host_contracts(vj_json_host_module); }
static void test_selected_fs_host_contracts(void) { check_selected_host_contracts(vj_fs_host_module); }
#endif

// ============================================================================
// Statistics Tests
// ============================================================================

static void test_statistics_collection(void) {
    test_setup();

    SemanticConfig config = semantic_config_default();
    config.enable_profiling = true;

    const char* source = "func test() { return 1 }";
    ASTProgram* program = parse_source(source);
    TEST_ASSERT(program != nullptr, "Program should parse");

    SemanticAnalyzer* analyzer = semantic_analyzer_create(&config, g_type_ctx, g_arena);
    semantic_analyze(analyzer, program);

    const AnalysisStats* stats = semantic_get_stats(analyzer);
    TEST_ASSERT(stats != nullptr, "Should have statistics");

    // Check that we processed some declarations
    bool processed_decls = false;
    for (int i = 0; i < SEMANTIC_PASS_COUNT; i++) {
        if (stats->pass_stats[i].declarations_processed > 0) {
            processed_decls = true;
        }
    }

    TEST_ASSERT(processed_decls, "Should process declarations");

    test_teardown();
}

// ============================================================================
// Profiling Tests
// ============================================================================

static void test_profiling_enabled(void) {
    test_setup();

    SemanticConfig config = semantic_config_default();
    config.enable_profiling = true;

    SemanticAnalyzer* analyzer = semantic_analyzer_create(&config, g_type_ctx, g_arena);
    TEST_ASSERT(analyzer != nullptr, "Analyzer should be created");

    const char* source =
        "func test() -> int {\n"
        "    return 42\n"
        "}";

    ASTProgram* program = parse_source(source);
    TEST_ASSERT(program != nullptr, "Program should parse");

    semantic_analyze(analyzer, program);

    // Check that timing was recorded
    double const total_time = semantic_get_total_time_ms(analyzer);
    TEST_ASSERT(total_time >= 0, "Total time should be non-negative");

    double const pass1_time = semantic_get_pass_time_ms(analyzer, SEMANTIC_PASS_DECL_COLLECTION);
    TEST_ASSERT(pass1_time >= 0, "Pass 1 time should be non-negative");

    // Print profiling report for manual verification
    printf("\n");
    semantic_print_profiling_report(analyzer);

    test_teardown();
}

static void test_profiling_report_buffer(void) {
    test_setup();

    SemanticConfig config = semantic_config_default();
    config.enable_profiling = true;

    SemanticAnalyzer* analyzer = semantic_analyzer_create(&config, g_type_ctx, g_arena);

    const char* source = "func test() -> void {}";
    ASTProgram* program = parse_source(source);
    semantic_analyze(analyzer, program);

    char buffer[1024];
    size_t const written = semantic_get_profiling_report(analyzer, buffer, sizeof(buffer));

    TEST_ASSERT(written > 0, "Should write profiling data");
    TEST_ASSERT(written < sizeof(buffer), "Should not overflow buffer");
    TEST_ASSERT(strstr(buffer, "Total:") != nullptr, "Should contain total time");

    test_teardown();
}

static void test_profiling_disabled(void) {
    test_setup();

    SemanticConfig config = semantic_config_default();
    config.enable_profiling = false;

    SemanticAnalyzer* analyzer = semantic_analyzer_create(&config, g_type_ctx, g_arena);

    const char* source = "func test() -> void {}";
    ASTProgram* program = parse_source(source);
    semantic_analyze(analyzer, program);

    double const total_time = semantic_get_total_time_ms(analyzer);
    TEST_ASSERT(total_time == 0.0, "Time should be 0 when profiling disabled");

    test_teardown();
}

static void test_or_pattern_binding_contract(void) {
    test_setup();

    SemanticAnalyzer* valid_analyzer =
        semantic_analyzer_create(nullptr, g_type_ctx, g_arena);
    TEST_ASSERT(valid_analyzer != nullptr, "valid analyzer should be created");
    ASTProgram* valid_program = parse_source(
        "func classify(value: any) -> any {\n"
        "    return match value {\n"
        "        left | left => left,\n"
        "        _ => 0\n"
        "    };\n"
        "}\n");
    TEST_ASSERT(valid_program != nullptr, "valid OR-pattern program should parse");
    semantic_analyze(valid_analyzer, valid_program);
    TEST_ASSERT(semantic_analyzer_error_count(valid_analyzer) == 0,
                "same OR-pattern bindings should be accepted");

    SemanticAnalyzer* invalid_analyzer =
        semantic_analyzer_create(nullptr, g_type_ctx, g_arena);
    TEST_ASSERT(invalid_analyzer != nullptr, "invalid analyzer should be created");
    ASTProgram* invalid_program = parse_source(
        "func classify(value: any) -> int {\n"
        "    return match value {\n"
        "        left | right => 1,\n"
        "        _ => 0\n"
        "    };\n"
        "}\n");
    TEST_ASSERT(invalid_program != nullptr, "invalid OR-pattern program should parse");
    semantic_analyze(invalid_analyzer, invalid_program);
    TEST_ASSERT(semantic_analyzer_error_count(invalid_analyzer) > 0,
                "different OR-pattern bindings should be rejected");

    test_teardown();
}

static void test_enum_payload_constructor_contract(void) {
    test_setup();

    SemanticAnalyzer* valid_analyzer =
        semantic_analyzer_create(nullptr, g_type_ctx, g_arena);
    ASTProgram* valid_program = parse_source(
        "enum Payload { Single(int), Pair(int, string), Empty }\n"
        "func main() {\n"
        "    let single = Payload::Single(41);\n"
        "    let pair = Payload::Pair(7, \"vj\");\n"
        "}\n");
    TEST_ASSERT(valid_program != nullptr, "valid enum payload program should parse");
    semantic_analyze(valid_analyzer, valid_program);
    if (semantic_analyzer_error_count(valid_analyzer) != 0) {
        semantic_print_errors(valid_analyzer);
    }
    TEST_ASSERT(semantic_analyzer_error_count(valid_analyzer) == 0,
                "payload constructors should use their declared signatures");

    SemanticAnalyzer* arity_analyzer =
        semantic_analyzer_create(nullptr, g_type_ctx, g_arena);
    ASTProgram* arity_program = parse_source(
        "enum Payload { Single(int) }\n"
        "func main() { let value = Payload::Single(); }\n");
    TEST_ASSERT(arity_program != nullptr, "invalid arity program should parse");
    semantic_analyze(arity_analyzer, arity_program);
    TEST_ASSERT(semantic_analyzer_error_count(arity_analyzer) > 0,
                "payload constructor arity mismatch should be rejected");

    SemanticAnalyzer* type_analyzer =
        semantic_analyzer_create(nullptr, g_type_ctx, g_arena);
    ASTProgram* type_program = parse_source(
        "enum Payload { Single(int) }\n"
        "func main() { let value = Payload::Single(\"wrong\"); }\n");
    TEST_ASSERT(type_program != nullptr, "invalid payload type program should parse");
    semantic_analyze(type_analyzer, type_program);
    TEST_ASSERT(semantic_analyzer_error_count(type_analyzer) > 0,
                "payload constructor type mismatch should be rejected");

    test_teardown();
}

static void test_enum_payload_exhaustiveness_contract(void) {
    test_setup();

    SemanticAnalyzer* partial_analyzer =
        semantic_analyzer_create(nullptr, g_type_ctx, g_arena);
    ASTProgram* partial_program = parse_source(
        "enum Payload { Single(int), Empty }\n"
        "func classify(value: Payload) -> int {\n"
        "    return match value {\n"
        "        Payload::Single(1) => 1,\n"
        "        Payload::Empty => 0\n"
        "    };\n"
        "}\n");
    TEST_ASSERT(partial_program != nullptr, "partial payload match should parse");
    semantic_analyze(partial_analyzer, partial_program);
    TEST_ASSERT(semantic_analyzer_error_count(partial_analyzer) > 0,
                "literal payload pattern should reject an incomplete closed enum match");
    TEST_ASSERT(semantic_warning_count(partial_analyzer) == 0,
                "closed enum incompleteness should not be downgraded to a warning");
    bool mentions_single = false;
    for (const SemanticError* error = semantic_first_error(partial_analyzer); error;
         error = error->next) {
        if (error->message && strstr(error->message, "Payload::Single")) {
            mentions_single = true;
            break;
        }
    }
    TEST_ASSERT(mentions_single, "diagnostic should name the partially covered variant");

    SemanticAnalyzer* exhaustive_analyzer =
        semantic_analyzer_create(nullptr, g_type_ctx, g_arena);
    ASTProgram* exhaustive_program = parse_source(
        "enum Payload { Single(int), Empty }\n"
        "func classify(value: Payload) -> int {\n"
        "    return match value {\n"
        "        Payload::Single(_) => 1,\n"
        "        Payload::Empty => 0\n"
        "    };\n"
        "}\n");
    TEST_ASSERT(exhaustive_program != nullptr, "exhaustive payload match should parse");
    semantic_analyze(exhaustive_analyzer, exhaustive_program);
    TEST_ASSERT(semantic_warning_count(exhaustive_analyzer) == 0,
                "irrefutable payload plus every unit variant should be exhaustive");

    test_teardown();
}

// ============================================================================
// Main Test Runner
// ============================================================================

static void run_semantic_setup_tests(void) {
    // Configuration
    TEST_RUN(test_config_default);
    TEST_RUN(test_stdlib_root_uses_core_modules_not_math);
}

static void run_semantic_lifecycle_tests(void) {
    // Lifecycle
    TEST_RUN(test_analyzer_create);
    TEST_RUN(test_analyzer_reset);
}

static void run_semantic_error_tests(void) {
    // Error handling
    TEST_RUN(test_error_tracking);
    TEST_RUN(test_error_with_symbol);
}

static void run_semantic_type_resolution_tests(void) {
    // Type resolution
    TEST_RUN(test_resolve_builtin_types);
    TEST_RUN(test_resolve_undefined_type);
    TEST_RUN(test_removed_numeric_width_aliases);
}

// Exercise the real resolver/checker against declarations owned by an earlier
// complete analysis. The borrowed parent is a fixture, not product admission.
static void test_reference_analysis_preserves_declarations(void) {
    test_setup();
    ASTProgram* program = parse_source(
        "let mut savedValue: int = 7;\n"
        "func readSaved() -> int { return savedValue; }\n");
    TEST_ASSERT(program != nullptr, "Accepted source should parse");
    SemanticConfig config = semantic_config_default();
    config.defer_function_bodies = false;
    SemanticAnalyzer* accepted = semantic_analyzer_create(&config, g_type_ctx, g_arena);
    TEST_ASSERT(accepted != nullptr && semantic_analyze(accepted, program),
                "Every accepted body should pass complete analysis");
    const Symbol* value = symbol_table_lookup(accepted->symbol_table, "savedValue");
    const Symbol* function = symbol_table_lookup(accepted->symbol_table, "readSaved");
    TEST_ASSERT(value && function && value->type && function->type,
                "Accepted bindings should retain concrete types");
    unsigned char value_before[sizeof(Symbol)], function_before[sizeof(Symbol)];
    memcpy(value_before, value, sizeof(Symbol));
    memcpy(function_before, function, sizeof(Symbol));

    for (bool rejected : {false, true}) {
        Arena* candidate_arena = arena_create(4096);
        TEST_ASSERT(candidate_arena != nullptr, "Candidate arena should exist");
        TypeContext candidate_types{};
        TEST_ASSERT(type_context_init(&candidate_types, candidate_arena),
                    "Candidate types should initialize independently");
        SymbolTable* candidate = symbol_table_create();
        TEST_ASSERT(candidate != nullptr, "Candidate symbols should exist");
        candidate->global_scope->parent = accepted->symbol_table->global_scope;
        Resolver resolver{};
        TEST_ASSERT(resolver_init(&resolver, candidate, &candidate_types, candidate_arena),
                    "Candidate resolver should initialize");
        TEST_ASSERT(resolver_resolve_variable(&resolver, "savedValue").symbol == value,
                    "Variable lookup should preserve the accepted identity");
        TEST_ASSERT(resolver_resolve_function(&resolver, "readSaved").symbol == function,
                    "Function lookup should preserve the accepted identity");
        TEST_ASSERT(resolver_resolve_identifier(&resolver, "savedValue").symbol == value,
                    "General lookup should preserve the accepted identity");
        TypeChecker checker{};
        TEST_ASSERT(type_checker_init(&checker, &candidate_types, candidate, candidate_arena),
                    "Candidate checker should initialize");
        ASTExpr* reference = ast_identifier(candidate_arena, "savedValue", 10, {1, 1, 0});
        ASTExpr* function_reference = ast_identifier(candidate_arena, "readSaved", 9, {1, 1, 0});
        TEST_ASSERT(reference && function_reference, "Candidate references should allocate");
        TEST_ASSERT(type_check_identifier(&checker, function_reference) == function->type,
                    "Function reference should read its accepted signature");
        if (rejected) {
            ASTExpr* invalid = ast_binary_expr(candidate_arena, reference, TOKEN_PLUS,
                ast_bool_lit(candidate_arena, true, {1, 14, 13}), {1, 1, 0});
            TEST_ASSERT(invalid != nullptr, "Rejected expression should allocate");
            type_check_expr(&checker, invalid);
            TEST_ASSERT(type_checker_has_errors(&checker), "Invalid operand must be rejected");
        } else {
            TEST_ASSERT(type_check_identifier(&checker, reference) == value->type &&
                        !type_checker_has_errors(&checker), "Valid reference should type check");
        }
        TEST_ASSERT(reference->as.identifier.checked_binding == value &&
                    function_reference->as.identifier.checked_binding == function,
                    "Reference evidence belongs to the candidate AST");
        TEST_ASSERT(memcmp(value_before, value, sizeof(Symbol)) == 0 &&
                    memcmp(function_before, function, sizeof(Symbol)) == 0,
                    "Valid and rejected references must not write accepted declaration metadata");
        type_checker_destroy(&checker);
        resolver_destroy(&resolver);
        candidate->global_scope->parent = nullptr;
        symbol_table_destroy(candidate);
        type_context_destroy(&candidate_types);
        arena_destroy(candidate_arena);
        TEST_ASSERT(memcmp(value_before, value, sizeof(Symbol)) == 0 &&
                    memcmp(function_before, function, sizeof(Symbol)) == 0,
                    "Candidate retirement must preserve accepted declaration metadata");
    }
    semantic_analyzer_destroy(accepted);
    test_teardown();
}

#ifdef VJ_CPP_PRODUCT_EXECUTION
static void test_interface_relation_arena_ownership(void) {
    Arena* accepted_arena = arena_create(4096);
    Arena* candidate_arena = arena_create(4096);
    TEST_ASSERT(accepted_arena && candidate_arena, "Both type owners must allocate");
    TypeContext accepted{};
    TypeContext candidate{};
    TEST_ASSERT(type_context_init(&accepted, accepted_arena) &&
                type_context_init(&candidate, candidate_arena), "Both type contexts must initialize");
    Type* structure = type_struct(&accepted, "Accepted", 8, nullptr, 0);
    Type* interface = type_interface(&accepted, "Marker", 6, nullptr, 0,
                                     nullptr, 0, nullptr, 0, nullptr);
    Type* extra_interface = type_interface(&candidate, "Extra", 5, nullptr, 0,
                                           nullptr, 0, nullptr, 0, nullptr);
    TEST_ASSERT(structure && interface && extra_interface, "Relation fixtures must allocate");
    unsigned char snapshot[sizeof(Type)];
    memcpy(snapshot, structure, sizeof(Type));
    TEST_ASSERT(!type_struct_add_interface(&candidate, structure, extra_interface),
                "A foreign context cannot publish relation storage into an accepted Type");
    TEST_ASSERT(memcmp(snapshot, structure, sizeof(Type)) == 0,
                "Cross-owner rejection must preserve the complete target Type");
    TEST_ASSERT(type_struct_add_interface(&accepted, structure, interface),
                "The defining context must publish its own relation");
    memcpy(snapshot, structure, sizeof(Type));
    TEST_ASSERT(type_struct_add_interface(&candidate, structure, interface),
                "An existing identical relation needs no owner mutation");
    TEST_ASSERT(memcmp(snapshot, structure, sizeof(Type)) == 0,
                "Borrowing an existing relation must not write metadata");
    type_context_destroy(&candidate);
    arena_destroy(candidate_arena);
    TEST_ASSERT(type_struct_implements(structure, interface),
                "Candidate retirement must preserve the accepted relation");
    type_context_destroy(&accepted);
    arena_destroy(accepted_arena);

    std::string error;
    auto local = vj::semantic::CheckedSourceOwner::check(
        "interface Marker {} struct Local { value: int; } type Alias = Local; "
        "impl Marker for Local {} func consume(value: Marker) -> int { return 1; } "
        "func useAlias() -> int { return consume(Alias { value: 3 }); }",
        "/tmp/localAliasRelation.vj", error);
    if (!local) fprintf(stderr, "Local alias relation: %s\n", error.c_str());
    TEST_ASSERT(local, "A local alias literal must preserve the local implementation relation");
}

static void test_session_declaration_identity_publication(void) {
    using vj::semantic::AcceptedDeclarationIndex;
    using vj::semantic::CheckedSourceOwner;
    std::string error;
    auto index = std::make_unique<AcceptedDeclarationIndex>();
    auto source = CheckedSourceOwner::check(
        "struct Counter { value: int; func read(self: Counter) -> int { return self.value; } } "
        "impl Counter { func extra(self: Counter) -> int { return self.value; } } "
        "func first() -> int { return 7; }", "/tmp/identityFirst.vj", error);
    if (!source) fprintf(stderr, "Declaration identity source: %s\n", error.c_str());
    TEST_ASSERT(source, "Identity source and methods must completely check");
    std::weak_ptr<const CheckedSourceOwner> lifetime = source;
    const auto* first = symbol_table_lookup(source->graph().nodes()[0].analyzer->symbol_table, "first");
    const ASTDecl* first_decl = first ? first->declaration : nullptr;
    TEST_ASSERT(first_decl, "First function must have a canonical declaration");
    const ASTDecl* method = nullptr;
    const ASTDecl* impl_method = nullptr;
    for (const auto& record : source->graph().declarations()) {
        if (record.declaration->type == ASTDeclType::DECL_FUNCTION && record.declaration != first_decl)
            method = record.declaration;
        if (record.declaration->type == ASTDeclType::DECL_IMPL && record.declaration->as.impl.method_count)
            impl_method = record.declaration->as.impl.methods[0];
    }
    TEST_ASSERT(impl_method && source->graph().declaration_owner(impl_method),
                "Implementation methods must have exact checked owner membership");
    TEST_ASSERT(method && source->graph().declaration_owner(method),
                "Contained methods must have exact checked owner membership");
    auto prepared = index->prepare(source, error);
    TEST_ASSERT(prepared && prepared->declaration_identity(first_decl) &&
                prepared->declaration_identity(method) && prepared->declaration_identity(impl_method) &&
                !index->declaration_identity(first_decl),
                "Prepared IDs must be available only to the private transaction");
    const auto initial_id = prepared->declaration_identity(first_decl);
    prepared.reset();
    TEST_ASSERT(index->declaration_count() == 0 && !index->lookup("first"),
                "Abandonment must publish no IDs or names");
    prepared = index->prepare(source, error);
    TEST_ASSERT(prepared && prepared->declaration_identity(first_decl) == initial_id &&
                prepared->commit(), "Unpublished IDs may be reused by the next candidate");
    prepared.reset();
    const auto first_id = index->declaration_identity(first_decl);
    const auto method_id = index->declaration_identity(method);
    TEST_ASSERT(first_id && method_id && *first_id && *method_id && first_id != method_id,
                "Accepted declarations must have distinct nonzero IDs");
    TEST_ASSERT(!index->prepare(source, error), "An accepted source owner cannot publish twice");
    auto view = index->read_view();
    TEST_ASSERT(view->lookup("first") && view->declaration_identity(first_decl) == first_id &&
                view->declaration_identity(method) == method_id,
                "One referenced source batch must retain all of its declaration identities");
    const auto count = index->declaration_count();
    auto duplicate = CheckedSourceOwner::check(
        "func first() -> int { return 8; } func hidden() -> int { return 9; }",
        "/tmp/identityDuplicate.vj", error);
    TEST_ASSERT(duplicate && !index->prepare(duplicate, error) &&
                index->declaration_count() == count && !index->lookup("hidden") &&
                index->declaration_identity(first_decl) == first_id,
                "Name rejection after ID preparation must publish no new identity records");
    auto next = CheckedSourceOwner::check("type AliasCounter = Counter; func next() -> int { return first(); }",
                                          "/tmp/identityNext.vj", error, view);
    TEST_ASSERT(next, "The next source must read the accepted function");
    AcceptedDeclarationIndex foreign;
    TEST_ASSERT(!foreign.prepare(next, error) && foreign.size() == 0 && foreign.declaration_count() == 0,
                "A checked candidate cannot transfer retained IDs into another frontend session");
    prepared = index->prepare(next, error);
    TEST_ASSERT(prepared && prepared->commit(), "Next identities and names must publish jointly");
    prepared.reset();
    auto next_reference = index->lookup("next");
    TEST_ASSERT(next_reference, "Next published binding must exist");
    const auto* next_decl = next_reference->binding().declaration;
    const auto next_id = index->declaration_identity(next_decl);
    TEST_ASSERT(next_id && *next_id > count && index->declaration_identity(first_decl) == first_id &&
                !view->lookup("next") && !view->declaration_identity(next_decl),
                "Publication must append IDs, preserve earlier IDs and freeze older read views");
    auto alias_view = index->read_view();
    const auto* alias = alias_view->lookup("AliasCounter");
    const auto* underlying = alias && alias->type ? type_resolve(alias->type) : nullptr;
    const auto* underlying_decl = underlying && type_is_struct(underlying)
        ? underlying->as.structure.definition_declaration : nullptr;
    const auto underlying_id = index->declaration_identity(underlying_decl);
    TEST_ASSERT(underlying_decl && underlying_id && alias_view->declaration_identity(underlying_decl) == underlying_id,
                "An alias-only read must preserve its earlier nominal declaration identity");
    next_reference.reset();
    source.reset();
    next.reset();
    index.reset();
    TEST_ASSERT(alias_view->declaration_identity(underlying_decl) == underlying_id,
                "Transitive alias identities must survive central index closure");
    alias_view.reset();
    TEST_ASSERT(!lifetime.expired() && view->declaration_identity(first_decl) == first_id &&
                view->declaration_identity(method) == method_id,
                "Retained source identities must survive central index closure");
    view.reset();
    TEST_ASSERT(lifetime.expired(), "Final read-view release must retire its source owner");

    index = std::make_unique<AcceptedDeclarationIndex>();
    auto empty = CheckedSourceOwner::check("", "/tmp/identityEmpty.vj", error);
    if (!empty) fprintf(stderr, "Empty source admission: %s\n", error.c_str());
    TEST_ASSERT(empty, "An empty source must complete the ordinary semantic pass and seal contract");
    lifetime = empty;
    prepared = index->prepare(empty, error);
    TEST_ASSERT(prepared && prepared->size() == 0 && prepared->commit(),
                "A no-name generation must still publish its source owner");
    prepared.reset();
    empty.reset();
    TEST_ASSERT(!lifetime.expired(), "The index must retain accepted sources without global names");
    index.reset();
    TEST_ASSERT(lifetime.expired(), "Closing an unreferenced index must release no-name sources");
}

static void test_accepted_source_candidate_checking(void) {
    using vj::semantic::AcceptedDeclarationIndex;
    using vj::semantic::CheckedSourceOwner;
    std::string error;
    auto index = std::make_unique<AcceptedDeclarationIndex>();
    auto source = CheckedSourceOwner::check(
        "type Count = int; struct Box { value: int; } let base: Count = 7; "
        "func add(value: Count) -> Count { return base + value; } "
        "func identity<T>(value: T) -> T { return value; }",
        "/tmp/acceptedDefinitions.vj", error);
    if (!source) fprintf(stderr, "Accepted definitions: %s\n", error.c_str());
    TEST_ASSERT(source, "Accepted definitions must completely check");
    std::weak_ptr<const CheckedSourceOwner> lifetime = source;
    auto prepared = index->prepare(source, error);
    TEST_ASSERT(prepared && prepared->commit(), "Definition batch must publish");
    prepared.reset();
    auto function = index->lookup("add");
    TEST_ASSERT(function, "Function must retain its canonical binding");
    const auto* declaration = function->binding().declaration;
    const auto* owner = source->graph().declaration_owner(declaration);
    std::vector<std::pair<const Symbol*, std::vector<unsigned char>>> symbols;
    std::vector<std::pair<const Type*, std::vector<unsigned char>>> types;
    for (const auto* symbol : source->globals()) {
        symbols.emplace_back(symbol, std::vector<unsigned char>(sizeof(Symbol)));
        memcpy(symbols.back().second.data(), symbol, sizeof(Symbol));
        if (symbol->type) {
            types.emplace_back(symbol->type, std::vector<unsigned char>(sizeof(Type)));
            memcpy(types.back().second.data(), symbol->type, sizeof(Type));
        }
    }
    auto view = index->read_view();
    auto candidate = CheckedSourceOwner::check(
        "func compute() -> Count { let box = Box { value: add(identity(3)) }; return box.value; }",
        "/tmp/candidateBody.vj", error, view);
    if (!candidate) fprintf(stderr, "Candidate checking: %s\n", error.c_str());
    TEST_ASSERT(candidate && error.empty(), "Candidate must read accepted alias, nominal and generic bindings");
    TEST_ASSERT(candidate->graph().declaration_owner(declaration) == owner,
                "Candidate graph must retain the exact earlier function owner");
    TEST_ASSERT(candidate->graph().initialization_sessions().size() == 1,
                "Earlier source must not enter the candidate initialization list");
    TEST_ASSERT(!CheckedSourceOwner::check(
        "func neverCalled() -> int { return true; } func valid() -> int { return add(1); }",
        "/tmp/rejectedBody.vj", error, index->read_view()),
        "An invalid uncalled body must reject before publication");
    TEST_ASSERT(!index->lookup("compute") && !index->lookup("valid") &&
                !index->lookup("neverCalled"), "Checking must not publish candidate names");
    for (const auto& snapshot : symbols)
        TEST_ASSERT(memcmp(snapshot.first, snapshot.second.data(), sizeof(Symbol)) == 0,
                    "Accepted Symbol metadata must not change during candidate checking");
    for (const auto& snapshot : types)
        TEST_ASSERT(memcmp(snapshot.first, snapshot.second.data(), sizeof(Type)) == 0,
                    "Accepted Type metadata must not change during candidate checking");
    auto later = CheckedSourceOwner::check("let laterValue: int = 9;", "/tmp/laterBody.vj", error);
    TEST_ASSERT(later, "Later source must check");
    prepared = index->prepare(later, error);
    TEST_ASSERT(prepared && prepared->commit(), "Later batch must publish");
    prepared.reset();
    TEST_ASSERT(!view->lookup("laterValue") && index->read_view()->lookup("laterValue"),
                "Read view must freeze publication frontier without copying prior names");
    const auto* binding = &function->binding();
    function.reset();
    source.reset();
    index.reset();
    TEST_ASSERT(!lifetime.expired() && view->lookup("add") == binding,
                "Used references must retain their owners after index closure");
    TEST_ASSERT(candidate->graph().declaration_owner(declaration) == owner,
                "Owner lookup must remain valid after index closure");
    candidate.reset();
    view.reset();
    TEST_ASSERT(lifetime.expired(), "Retiring candidate and read view must release the accepted owner");
}

static void test_accepted_declaration_index_publication(void) {
    using vj::semantic::AcceptedDeclarationIndex;
    using vj::semantic::CheckedSourceOwner;
    std::string error;
    auto source = CheckedSourceOwner::check(
        "let firstValue: int = 7;\nfunc readFirst() -> int { return firstValue; }\n",
        "/tmp/acceptedCell.vj", error);
    if (!source) fprintf(stderr, "Checked source owner: %s\n", error.c_str());
    TEST_ASSERT(source && error.empty(), "Complete source owner must retain its checked graph");
    std::weak_ptr<const CheckedSourceOwner> first_lifetime = source;
    auto index = std::make_unique<AcceptedDeclarationIndex>();
    auto first = index->prepare(source, error);
    TEST_ASSERT(first && first->size() == 2 && index->size() == 0 &&
                !index->lookup("firstValue") && !index->lookup("readFirst"),
                "Preparation must not expose candidate names or compiler builtins");
    TEST_ASSERT(!index->prepare(source, error), "One source publication lease must exclude another");
    source.reset();
    TEST_ASSERT(!first_lifetime.expired(), "Preparation must retain the source owner");
    TEST_ASSERT(first->commit() && first->commit() && index->size() == 2,
                "Publication must transfer its complete batch and be idempotent");
    first.reset();
    auto retained = index->lookup("firstValue");
    auto function = index->lookup("readFirst");
    TEST_ASSERT(retained && function && retained->binding().type->kind == TYPE_INT &&
                function->binding().type->kind == TYPE_FUNCTION,
                "Accepted names must expose definition-owned checked bindings");
    const Symbol* identity = &retained->binding();

    auto candidate = CheckedSourceOwner::check("let abandonedValue: int = 9;",
                                              "/tmp/abandonedCell.vj", error);
    TEST_ASSERT(candidate != nullptr, "Independent candidate owner should check");
    std::weak_ptr<const CheckedSourceOwner> abandoned_lifetime = candidate;
    auto abandoned = index->prepare(candidate, error);
    TEST_ASSERT(abandoned && !index->lookup("abandonedValue"), "Candidate must stay private");
    candidate.reset();
    TEST_ASSERT(!abandoned_lifetime.expired(), "Private publication must pin its own source");
    abandoned.reset();
    TEST_ASSERT(abandoned_lifetime.expired() && index->size() == 2 &&
                !index->lookup("abandonedValue") && &index->lookup("firstValue")->binding() == identity,
                "Abandonment must retire only candidate ownership and preserve accepted identity");

    auto duplicate = CheckedSourceOwner::check(
        "let firstValue: int = 11;\nlet newValue: int = 12;\n", "/tmp/duplicateCell.vj", error);
    TEST_ASSERT(duplicate && !index->prepare(duplicate, error) && !error.empty() &&
                !index->lookup("newValue") && &index->lookup("firstValue")->binding() == identity,
                "Duplicate-name rejection must preserve the entire accepted index");
    TEST_ASSERT(!CheckedSourceOwner::check(
        "func uncalled() -> int { return true; }\nfunc main() -> int { return 0; }\n",
        "/tmp/rejectedCell.vj", error) && !error.empty() && index->size() == 2,
        "Uncalled body errors must reject before source ownership is published");
    TEST_ASSERT(!CheckedSourceOwner::check(std::string("let x = 1;\0garbage", 18),
                                          "/tmp/binaryCell.vj", error),
                "Embedded NUL must not truncate a candidate's checking workload");

    auto tail = CheckedSourceOwner::check("let secondValue: int = 9;",
                                         "/tmp/secondCell.vj", error);
    TEST_ASSERT(tail != nullptr, "A second source batch should check");
    auto second = index->prepare(tail, error);
    TEST_ASSERT(second != nullptr, "A new name batch should prepare");
    bool foreign_rejected = false;
    std::thread foreign([&] {
        std::string foreign_error;
        foreign_rejected = !index->lookup("firstValue") &&
            !index->prepare(tail, foreign_error) && !foreign_error.empty() && !second->commit();
    });
    foreign.join();
    TEST_ASSERT(foreign_rejected && index->size() == 2 && !index->lookup("secondValue"),
                "A foreign thread must not read or publish the serialized frontend index");
    TEST_ASSERT(second->commit() && index->size() == 3 &&
                &index->lookup("firstValue")->binding() == identity,
                "Appending a new batch must preserve the old binding address");
    second.reset();
    auto pending = index->prepare(CheckedSourceOwner::check("let pendingValue: int = 2;",
                                                           "/tmp/pendingCell.vj", error), error);
    TEST_ASSERT(pending != nullptr, "Close fixture should own a prepared source");
    function.reset();
    index.reset();
    TEST_ASSERT(!pending->commit() && retained->binding().type->kind == TYPE_INT &&
                retained->source_owner().source().find("firstValue") != std::string_view::npos,
                "Index close must reject publication and keep retained references alive");
    pending.reset();
    TEST_ASSERT(!first_lifetime.expired(), "A retained reference must pin its full source generation");
    retained.reset();
    TEST_ASSERT(first_lifetime.expired(), "The source must retire after its final reference");
}

static void test_imported_function_signatures_are_definition_owned(void) {
    test_setup();
    ImportedSemanticFixture fixture{};
    TEST_ASSERT(create_imported_semantic_fixture(
        "export func inferred() { return 7; }\n"
        "export func dynamic(value: any) -> any { return value; }\n"
        "export func identity<T>(value: T) -> T { return value; }\n",
        "import { inferred as readValue, dynamic, identity } from \"./support\";\n"
        "func main() -> int { return readValue(); }\n", &fixture),
        "Inferred, Any and generic functions must pass complete imported checking");
    const char* names[] = {"readValue", "dynamic", "identity"};
    for (const char* name : names) {
        const Symbol* imported = symbol_table_lookup(fixture.analyzer->symbol_table, name);
        TEST_ASSERT(imported && imported->declaration && imported->definition_owner,
                    "Each imported function must retain its defining owner");
        const ASTDecl* declaration = imported->declaration;
        if (declaration->type == ASTDeclType::DECL_EXPORT)
            declaration = declaration->as.export_decl->as.decl.declaration;
        TEST_ASSERT(declaration && declaration->type == ASTDeclType::DECL_FUNCTION,
                    "The imported declaration must be a canonical function");
        const Symbol* definition = vj::semantic::checked_module_function(
            imported->definition_owner, &declaration->as.func);
        TEST_ASSERT(definition && definition->type == imported->type,
                    "Imports must borrow the exact definition-owned signature");
        unsigned char symbol_before[sizeof(Symbol)], type_before[sizeof(Type)];
        memcpy(symbol_before, imported, sizeof(Symbol));
        memcpy(type_before, imported->type, sizeof(Type));
        const auto& signature = imported->type->as.function;
        unsigned char return_before[sizeof(Type)], parameter_before[sizeof(Type)];
        TEST_ASSERT(signature.return_type && signature.param_count <= 1,
                    "Fixture signatures must expose their declared children");
        memcpy(return_before, signature.return_type, sizeof(Type));
        if (signature.param_count)
            memcpy(parameter_before, signature.param_types[0], sizeof(Type));
        for (bool rejected : {false, true}) {
            Arena* arena = arena_create(4096);
            TEST_ASSERT(arena != nullptr, "Candidate reference arena should exist");
            TypeContext types{};
            TEST_ASSERT(type_context_init(&types, arena), "Candidate type context should initialize");
            SymbolTable* symbols = symbol_table_create();
            TEST_ASSERT(symbols != nullptr, "Candidate symbol table should exist");
            symbols->global_scope->parent = fixture.analyzer->symbol_table->global_scope;
            TypeChecker checker{};
            TEST_ASSERT(type_checker_init(&checker, &types, symbols, arena),
                        "Candidate checker should initialize");
            ASTExpr* reference = ast_identifier(arena, name, strlen(name), {1, 1, 0});
            TEST_ASSERT(reference && type_check_identifier(&checker, reference) == definition->type,
                        "References must retain Any/generic/inferred signature identity");
            ASTExpr* argument = ast_integer_lit(arena, 7, {1, 20, 19});
            TEST_ASSERT(argument != nullptr, "Candidate call argument should allocate");
            ASTExpr* call = ast_call_expr(arena, reference,
                signature.param_count ? &argument : nullptr, signature.param_count, {1, 1, 0});
            TEST_ASSERT(call != nullptr, "Candidate call should allocate");
            Type* result = type_check_expr(&checker, call);
            TEST_ASSERT(result && !type_is_error(result) && !type_checker_has_errors(&checker) &&
                        type_resolve(result)->kind == (strcmp(name, "dynamic") == 0 ? TYPE_ANY : TYPE_INT),
                        "Candidate calls must retain inferred/Any results and instantiate generic results");
            if (rejected) {
                ASTExpr* invalid = ast_binary_expr(arena, reference, TOKEN_PLUS,
                    ast_bool_lit(arena, true, {1, 20, 19}), {1, 1, 0});
                TEST_ASSERT(invalid != nullptr, "Rejected expression should allocate");
                type_check_expr(&checker, invalid);
                TEST_ASSERT(type_checker_has_errors(&checker), "Invalid function operands must reject");
            } else {
                TEST_ASSERT(!type_checker_has_errors(&checker), "Valid signature reference must check");
            }
            TEST_ASSERT(reference->as.identifier.checked_binding == imported,
                        "Candidate reference evidence must retain accepted binding identity");
            type_checker_destroy(&checker);
            symbols->global_scope->parent = nullptr;
            symbol_table_destroy(symbols);
            type_context_destroy(&types);
            arena_destroy(arena);
            TEST_ASSERT(memcmp(symbol_before, imported, sizeof(Symbol)) == 0 &&
                        memcmp(type_before, imported->type, sizeof(Type)) == 0 &&
                        imported->type == definition->type,
                        "Candidate checking and retirement must preserve the owner signature");
            TEST_ASSERT(memcmp(return_before, signature.return_type, sizeof(Type)) == 0 &&
                        (!signature.param_count ||
                         memcmp(parameter_before, signature.param_types[0], sizeof(Type)) == 0),
                        "Candidate call inference must not mutate accepted signature children");
        }
        VJModule incomplete = *imported->definition_owner;
        incomplete.status = MODULE_STATUS_LOADING;
        TEST_ASSERT(!vj::semantic::checked_module_function(&incomplete, &declaration->as.func),
                    "An unpublished source signature must not be exposed");
        ASTFuncDecl foreign{};
        TEST_ASSERT(!vj::semantic::checked_module_function(imported->definition_owner, &foreign),
                    "A declaration outside the defining catalogue must reject");
        Arena* rejected_arena = arena_create(4096);
        TEST_ASSERT(rejected_arena != nullptr, "Missing-owner candidate arena should exist");
        TypeContext rejected_types{};
        TEST_ASSERT(type_context_init(&rejected_types, rejected_arena),
                    "Missing-owner candidate types should initialize");
        SymbolTable* rejected_symbols = symbol_table_create();
        TEST_ASSERT(rejected_symbols != nullptr, "Missing-owner candidate symbols should exist");
        Symbol* broken = symbol_table_define(rejected_symbols, "unready", SYMBOL_FUNCTION,
            SYMBOL_FLAG_IMPORTED, source_location_create(nullptr, 1, 1, 0));
        TEST_ASSERT(broken != nullptr, "Missing-owner fixture binding should allocate");
        broken->type = imported->type;
        broken->declaration = imported->declaration;
        TypeChecker rejected_checker{};
        TEST_ASSERT(type_checker_init(&rejected_checker, &rejected_types, rejected_symbols, rejected_arena),
                    "Missing-owner candidate checker should initialize");
        ASTExpr* missing_reference = ast_identifier(rejected_arena, "unready", 7, {1, 1, 0});
        TEST_ASSERT(missing_reference && type_is_error(type_check_identifier(&rejected_checker, missing_reference)) &&
                    type_checker_has_errors(&rejected_checker),
                    "An existing type must not bypass missing defining-owner rejection");
        const size_t errors_before = rejected_checker.error_count;
        broken->definition_owner = &incomplete;
        TEST_ASSERT(type_is_error(type_check_identifier(&rejected_checker, missing_reference)) &&
                    rejected_checker.error_count > errors_before,
                    "An existing type must not bypass incomplete defining-owner rejection");
        type_checker_destroy(&rejected_checker);
        symbol_table_destroy(rejected_symbols);
        type_context_destroy(&rejected_types);
        arena_destroy(rejected_arena);
    }
    semantic_analyzer_destroy(fixture.analyzer);
    destroy_imported_semantic_fixture(&fixture);
    test_teardown();
}
#endif

static void run_semantic_scope_tests(void) {
    // Scope management
    TEST_RUN(test_scope_management);
    TEST_RUN(test_reference_analysis_preserves_declarations);
#ifdef VJ_CPP_PRODUCT_EXECUTION
    TEST_RUN(test_imported_function_signatures_are_definition_owned);
    TEST_RUN(test_accepted_declaration_index_publication);
    TEST_RUN(test_accepted_source_candidate_checking);
    TEST_RUN(test_interface_relation_arena_ownership);
    TEST_RUN(test_session_declaration_identity_publication);
#endif
}

static void run_semantic_utility_tests(void) {
    // Utilities
    TEST_RUN(test_utility_functions);
    TEST_RUN(test_pass_enabled_check);
    TEST_RUN(test_stop_on_first_error);
}

static void run_semantic_pass1_tests(void) {
    // Pass 1: Declaration Collection
    TEST_RUN(test_pass1_single_function);
    TEST_RUN(test_pass1_duplicate_function);
    TEST_RUN(test_pass1_multiple_declarations);
}

static void run_semantic_pass2_tests(void) {
    // Pass 2: Type Resolution
    TEST_RUN(test_pass2_builtin_types);
    TEST_RUN(test_pass2_undefined_type);
}

static void run_semantic_pass3_tests(void) {
    // Pass 3: Validation
    TEST_RUN(test_pass3_simple_validation);
    TEST_RUN(test_pass3_undefined_variable);
    TEST_RUN(test_operator_operand_type_contract);
    TEST_RUN(test_workflow_control_semantic_contract);
    TEST_RUN(test_workflow_choose_semantic_contract);
}

static void run_semantic_coordination_tests(void) {
    // Multi-pass coordination
    TEST_RUN(test_all_passes_complete);
    TEST_RUN(test_pass_skip_on_failure);
}

static void run_semantic_core_basic_tests(void) {
    TEST_RUN(test_complex_program);
    TEST_RUN(test_variadic_call_checks_nested_argument_expression);
    TEST_RUN(test_forward_reference);
    TEST_RUN(test_or_pattern_binding_contract);
    TEST_RUN(test_enum_payload_constructor_contract);
    TEST_RUN(test_enum_payload_exhaustiveness_contract);
    TEST_RUN(test_generic_type_alias_preserves_parameter_metadata);
    TEST_RUN(test_generic_type_alias_application_resolves_underlying_type);
}

static void run_semantic_import_integration_tests(void) {
    TEST_RUN(test_named_import_alias_preserves_link_name);
    TEST_RUN(test_import_binding_collisions_and_bare_visibility);
    TEST_RUN(test_imported_type_alias_preserves_struct_shape);
    TEST_RUN(test_imported_interface_keeps_defining_origin);
}

static void run_semantic_core_integration_tests(void) {
    run_semantic_core_basic_tests();
    run_semantic_import_integration_tests();
}

static void run_semantic_stdlib_integration_tests(void) {
    // Each frontend owner validates its actual host declaration contract.
#ifdef VJ_CPP_PRODUCT_EXECUTION
    TEST_RUN(test_selected_http_host_contracts);
    TEST_RUN(test_selected_json_host_contracts);
    TEST_RUN(test_selected_fs_host_contracts);
#else
    TEST_RUN(test_net_builtins_cover_express_surface);
    TEST_RUN(test_net_and_mw_builtins_match_stdlib_usage);
    TEST_RUN(test_json_builtins_cover_std_surface);
    TEST_RUN(test_json_builtins_match_stdlib_usage);
    TEST_RUN(test_fs_builtins_cover_std_surface);
    TEST_RUN(test_fs_builtins_match_stdlib_usage);
#endif
}

static void run_semantic_statistics_tests(void) {
    // Statistics
    TEST_RUN(test_statistics_collection);
}

static void run_semantic_profiling_tests(void) {
    // Profiling
    TEST_RUN(test_profiling_enabled);
    TEST_RUN(test_profiling_report_buffer);
    TEST_RUN(test_profiling_disabled);
}

int main(void) {
    TEST_BEGIN();
    printf("Semantic analyzer Tests\n\n");
    run_semantic_setup_tests();
    run_semantic_lifecycle_tests();
    run_semantic_error_tests();
    run_semantic_type_resolution_tests();
    run_semantic_scope_tests();
    run_semantic_utility_tests();
    run_semantic_pass1_tests();
    run_semantic_pass2_tests();
    run_semantic_pass3_tests();
    run_semantic_coordination_tests();
    run_semantic_core_integration_tests();
    run_semantic_stdlib_integration_tests();
    run_semantic_statistics_tests();
    run_semantic_profiling_tests();

    TEST_END();
    return test_stats.failed;
}
