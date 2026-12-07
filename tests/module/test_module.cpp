/**
 * @file test_module.cpp
 * @brief Tests for the vjlanguage module system
 */

#include "vj/ast.hpp"
#include "vj/token.hpp"
#include <cstdlib>
#include "vj/hashtable.hpp"
#include "vj/arena.hpp"
#include "vj/module.hpp"
#include "vj/symbol_table.hpp"
#include "vj/llstar_parser.hpp"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cassert>
#include <array>
#include <atomic>
#include <string>
#include <limits.h>
#include <sys/stat.h>
#include <thread>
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

#define ASSERT_EQ(a, b) ASSERT((a) == (b))
#define ASSERT_STR_EQ(a, b) ASSERT(strcmp((a), (b)) == 0)
#define ASSERT_NOT_NULL(x) ASSERT((x) != nullptr)
#define ASSERT_NULL(x) ASSERT((x) == nullptr)

static ASTProgram* parse_program(Arena* arena, const char* source) {
    if (!arena || !source) {
        return nullptr;
    }

    LLStarParser* parser = llstar_parser_create(source, arena);
    ASTProgram* ast = parser ? reinterpret_cast<ASTProgram*>(llstar_parse_program(parser)) : nullptr;
    bool const has_errors = parser == nullptr || llstar_has_errors(parser);
    if (!ast || has_errors) {
        if (parser) llstar_parser_destroy(parser);
        return nullptr;
    }
    llstar_parser_destroy(parser);
    return ast;
}

static VJModule const* register_cli_entry_fixture(VJModuleLoader* loader, Arena* arena,
                                                  const char* path, const char* source,
                                                  void* semantic_symbols) {
    if (loader == nullptr || arena == nullptr || path == nullptr || source == nullptr) {
        return nullptr;
    }
    ASTProgram* ast = parse_program(arena, source);
    if (ast == nullptr) {
        return nullptr;
    }
    return module_loader_register_cli_module(loader, path, ast, semantic_symbols, nullptr);
}

static VJModule const* register_empty_module_fixture(VJModuleLoader* loader, Arena* arena,
                                                     const char* path, void* semantic_symbols) {
    if (loader == nullptr || arena == nullptr || path == nullptr) {
        return nullptr;
    }
    ASTProgram* ast = static_cast<ASTProgram*>(arena_alloc(arena, sizeof(ASTProgram)));
    if (ast == nullptr) {
        return nullptr;
    }
    memset(ast, 0, sizeof(ASTProgram));
    return module_loader_register_cli_module(loader, path, ast, semantic_symbols, nullptr);
}

static VJModule* create_module_state_fixture(Arena* arena, const char* name, const char* path,
                                              VJModuleStatus status, VJModuleCompilePhase phase,
                                              void* semantic_symbols, bool with_ast);

static bool add_incomplete_module_entries(VJModuleLoader* loader, Arena* arena) {
    if (loader == nullptr || arena == nullptr) {
        return false;
    }
    struct ModuleStateSpec {
        const char* name;
        const char* path;
        VJModuleStatus status;
        VJModuleCompilePhase phase;
        void* symbols;
        bool with_ast;
    };
    const ModuleStateSpec specs[] = {
        {"loading", "/project/loading.vj", MODULE_STATUS_LOADING, MODULE_COMPILE_PHASE_NONE,
         nullptr, false},
        {"errored", "/project/errored.vj", MODULE_STATUS_ERROR,
         MODULE_COMPILE_PHASE_SEMANTIC_BOUND, nullptr, false},
        {"nosyms", "/project/no_symbols.vj", MODULE_STATUS_LOADED,
         MODULE_COMPILE_PHASE_PARSED, nullptr, true},
        {"prefinalized", "/project/prefinalized.vj", MODULE_STATUS_LOADED,
         MODULE_COMPILE_PHASE_SEMANTIC_BOUND, reinterpret_cast<void*>(0x9999), true},
    };
    for (const ModuleStateSpec& spec : specs) {
        VJModule* module = create_module_state_fixture(
            arena, spec.name, spec.path, spec.status, spec.phase, spec.symbols, spec.with_ast);
        if (module == nullptr) {
            return false;
        }
        module_cache_add(loader->cache, module);
    }
    VJModule* semantic_ready_no_ir = create_module_state_fixture(
        arena, "semantic_no_ir", "/project/semantic_no_ir.vj", MODULE_STATUS_LOADED,
        MODULE_COMPILE_PHASE_FINALIZED, reinterpret_cast<void*>(0x2468), true);
    if (semantic_ready_no_ir == nullptr) {
        return false;
    }
    semantic_ready_no_ir->symbol_table = nullptr;
    module_cache_add(loader->cache, semantic_ready_no_ir);
    return true;
}

static bool reloaded_module_is_ready(VJModuleLoader* loader, const char* module_path,
                                     VJModule* reloaded, const VJModule* stale,
                                     const char* symbol_name, bool error_cleared) {
    if (loader == nullptr || module_path == nullptr || reloaded == nullptr ||
        reloaded == stale || reloaded->status != MODULE_STATUS_LOADED ||
        reloaded->compile_phase != MODULE_COMPILE_PHASE_FINALIZED || reloaded->ast == nullptr ||
        reloaded->semantic_symbol_table == nullptr ||
        module_get_symbol(reloaded, symbol_name, strlen(symbol_name)) == nullptr ||
        module_loader_get_cached(loader, module_path) != reloaded) {
        return false;
    }
    return !error_cleared || module_loader_get_error(loader) == nullptr;
}

static bool source_reload_preserves_only_current_module(VJModuleLoader* loader,
                                                        const char* module_path,
                                                        const VJModule* first, VJModule* current,
                                                        const char* required_symbol,
                                                        const char* removed_symbol) {
    if (loader == nullptr || module_path == nullptr || first == nullptr || current == nullptr ||
        current == first || current->status != MODULE_STATUS_LOADED ||
        current->compile_phase != MODULE_COMPILE_PHASE_FINALIZED ||
        module_loader_get_cached(loader, module_path) != current ||
        module_get_symbol(current, required_symbol, strlen(required_symbol)) == nullptr ||
        module_get_symbol(current, removed_symbol, strlen(removed_symbol)) != nullptr) {
        return false;
    }
    VJModule* ready_modules[4] = {nullptr};
    return module_loader_collect_ready_modules(loader, ready_modules, 4) == 1 &&
           ready_modules[0] == current;
}

static VJModule* create_errored_module_fixture(Arena* arena, const char* name,
                                                const char* path, void* semantic_symbols,
                                                const char* error_message, bool with_ast) {
    if (arena == nullptr || name == nullptr || path == nullptr || error_message == nullptr) {
        return nullptr;
    }
    VJModule* module = module_create(arena, name, strlen(name), path, strlen(path));
    if (module == nullptr) {
        return nullptr;
    }
    module->resolved_path = const_cast<char*>(path);
    module->resolved_path_length = strlen(path);
    if (with_ast) {
        module->ast = static_cast<ASTProgram*>(arena_alloc(arena, sizeof(ASTProgram)));
        if (module->ast == nullptr) {
            return nullptr;
        }
        memset(module->ast, 0, sizeof(ASTProgram));
    }
    module->semantic_symbol_table = semantic_symbols;
    module->status = MODULE_STATUS_ERROR;
    module->compile_phase = MODULE_COMPILE_PHASE_SEMANTIC_BOUND;
    module->error_message = const_cast<char*>(error_message);
    return module;
}

static bool write_text_file(const char* path, const char* content);
static bool make_temp_dir(char* buffer, size_t size);

static bool create_import_error_fixture_files(char* temp_dir, size_t temp_dir_size,
                                              char* module_path, size_t module_path_size,
                                              char* importer_path, size_t importer_path_size) {
    if (!make_temp_dir(temp_dir, temp_dir_size) || module_path == nullptr ||
        importer_path == nullptr) {
        return false;
    }
    snprintf(module_path, module_path_size, "%s/recovered_error.vj", temp_dir);
    if (!write_text_file(module_path, "export func recoveredValue() -> int {\n    return 11\n}\n")) {
        return false;
    }
    snprintf(importer_path, importer_path_size, "%s/importer.vj", temp_dir);
    return write_text_file(importer_path, "import \"recovered_error\"\n");
}

static bool write_text_file(const char* path, const char* content) {
    FILE* file = fopen(path, "wb");
    if (!file) {
        return false;
    }

    size_t const length = strlen(content);
    size_t const written = fwrite(content, 1, length, file);
    fclose(file);
    return written == length;
}

static bool make_temp_dir(char* buffer, size_t size) {
    if (!buffer || size < 32) {
        return false;
    }

    snprintf(buffer, size, "/tmp/vj-module-self-import-XXXXXX");
    return mkdtemp(buffer) != nullptr;
}

static std::string make_padded_module_source(size_t comment_padding) {
    const char* suffix = "\nexport func paddedValue() -> int {\n    return 41\n}\n";
    return std::string("//") + std::string(comment_padding, 'a') + suffix;
}

static VJModuleLoader* create_project_module_loader(Arena* arena,
                                                    const char* project_root = "/project") {
    if (arena == nullptr || project_root == nullptr) {
        return nullptr;
    }
    VJModuleResolverConfig const config = {.search_paths = nullptr,
                                           .search_path_count = 0,
                                           .std_lib_path = nullptr,
                                           .project_root = project_root,
                                           .allow_relative = true,
                                           .allow_absolute = true};
    return module_loader_create(arena, &config);
}

struct CliEntryIdentityFixture {
    VJModuleLoader* loader;
    ASTProgram* imported_ast;
    void* imported_symbols;
    VJModule const* imported;
    ASTProgram* cli_ast;
    void* cli_symbols;
    VJModule const* registered;
};

static bool create_cli_entry_identity_fixture(Arena* arena, CliEntryIdentityFixture* fixture) {
    if (arena == nullptr || fixture == nullptr) {
        return false;
    }
    fixture->loader = create_project_module_loader(arena);
    if (fixture->loader == nullptr) {
        return false;
    }
    fixture->imported_ast = static_cast<ASTProgram*>(arena_alloc(arena, sizeof(ASTProgram)));
    fixture->cli_ast = static_cast<ASTProgram*>(arena_alloc(arena, sizeof(ASTProgram)));
    if (fixture->imported_ast == nullptr || fixture->cli_ast == nullptr) {
        return false;
    }
    memset(fixture->imported_ast, 0, sizeof(ASTProgram));
    memset(fixture->cli_ast, 0, sizeof(ASTProgram));
    fixture->imported_symbols = reinterpret_cast<void*>(0x1111);
    fixture->cli_symbols = reinterpret_cast<void*>(0x2222);
    fixture->imported = module_loader_register_cli_module(
        fixture->loader, "/project/shared.vj", fixture->imported_ast, fixture->imported_symbols, nullptr);
    fixture->registered = module_loader_register_cli_module(
        fixture->loader, "/project/shared.vj", fixture->cli_ast, fixture->cli_symbols, nullptr);
    return fixture->imported != nullptr && fixture->registered != nullptr;
}

struct CliReplacementFixture {
    VJModuleLoader* loader;
    VJModule* stale;
    ASTProgram* cli_ast;
    void* cli_symbols;
};

struct MissingSymbolTableFixture {
    VJModuleLoader* loader;
    VJModule* stale;
    ASTProgram* cli_ast;
    void* cli_symbols;
};

static bool create_missing_symbol_table_fixture(Arena* arena,
                                                MissingSymbolTableFixture* fixture) {
    if (arena == nullptr || fixture == nullptr) {
        return false;
    }
    fixture->loader = create_project_module_loader(arena);
    if (fixture->loader == nullptr) {
        return false;
    }
    ASTProgram* stale_ast = parse_program(
        arena, "export func staleValue() -> int {\n    return 1\n}\n");
    fixture->cli_ast = parse_program(
        arena, "export func freshValue() -> int {\n    return 9\n}\n");
    if (stale_ast == nullptr || fixture->cli_ast == nullptr) {
        return false;
    }
    fixture->stale = module_create(arena, "entry", 5, "/project/entry.vj", strlen("/project/entry.vj"));
    if (fixture->stale == nullptr) {
        return false;
    }
    if (fixture->stale->symbol_table != nullptr) {
        hashtable_destroy(fixture->stale->symbol_table);
        fixture->stale->symbol_table = nullptr;
    }
    fixture->stale->resolved_path = "/project/entry.vj";
    fixture->stale->resolved_path_length = strlen(fixture->stale->resolved_path);
    fixture->stale->ast = stale_ast;
    fixture->stale->semantic_symbol_table = reinterpret_cast<void*>(0xaaaa);
    fixture->stale->status = MODULE_STATUS_LOADED;
    fixture->stale->compile_phase = MODULE_COMPILE_PHASE_SEMANTIC_BOUND;
    module_cache_add(fixture->loader->cache, fixture->stale);
    fixture->cli_symbols = reinterpret_cast<void*>(0xbbbb);
    return true;
}

static bool create_cli_replacement_fixture(Arena* arena, CliReplacementFixture* fixture,
                                           VJModuleStatus stale_status,
                                           VJModuleCompilePhase stale_phase,
                                           bool reuse_cli_ast, bool add_stale_residue,
                                           const char* stale_error, int value) {
    if (arena == nullptr || fixture == nullptr) {
        return false;
    }
    fixture->loader = create_project_module_loader(arena);
    if (fixture->loader == nullptr) {
        return false;
    }
    char const* const stale_source =
        "export func staleValue() -> int {\n    return 1\n}\n";
    char const* const cli_source = value == 2
                                       ? "export func freshValue() -> int {\n    return 2\n}\n"
                                       : "export func freshValue() -> int {\n    return 3\n}\n";
    ASTProgram* stale_ast = parse_program(arena, stale_source);
    fixture->cli_ast = parse_program(arena, cli_source);
    if (stale_ast == nullptr || fixture->cli_ast == nullptr) {
        return false;
    }
    static int cli_symbols_two = 0;
    static int cli_symbols_three = 0;
    fixture->cli_symbols = value == 2 ? static_cast<void*>(&cli_symbols_two)
                                      : static_cast<void*>(&cli_symbols_three);
    fixture->stale = module_create(arena, "entry", 5, "/project/entry.vj",
                                   strlen("/project/entry.vj"));
    if (fixture->stale == nullptr) {
        return false;
    }
    fixture->stale->resolved_path = "/project/entry.vj";
    fixture->stale->resolved_path_length = strlen(fixture->stale->resolved_path);
    fixture->stale->ast = reuse_cli_ast ? fixture->cli_ast : stale_ast;
    fixture->stale->semantic_symbol_table = reinterpret_cast<void*>(0x1111);
    fixture->stale->status = stale_status;
    fixture->stale->compile_phase = stale_phase;
    fixture->stale->error_message = stale_error;
    if (add_stale_residue) {
        fixture->stale->source = "stale source";
        fixture->stale->source_length = strlen(fixture->stale->source);
        fixture->stale->imports = reinterpret_cast<VJImportDecl*>(0x1111);
        fixture->stale->import_count = 1;
        fixture->stale->dependencies = reinterpret_cast<VJModule**>(0x2222);
        fixture->stale->dependency_count = 1;
    }
    module_cache_add(fixture->loader->cache, fixture->stale);
    return true;
}

static void assert_clean_cli_replacement_core(const CliReplacementFixture& fixture,
                                              VJModule* registered) {
    ASSERT_NOT_NULL(registered);
    ASSERT_EQ(registered, fixture.stale);
    ASSERT_EQ(registered->status, MODULE_STATUS_LOADED);
    ASSERT_EQ(registered->compile_phase, MODULE_COMPILE_PHASE_FINALIZED);
    ASSERT_EQ(registered->ast, fixture.cli_ast);
    ASSERT_EQ(registered->semantic_symbol_table, fixture.cli_symbols);
}

static void assert_clean_cli_replacement_residue(const CliReplacementFixture& fixture,
                                                 VJModule* registered) {
    ASSERT_NULL(registered->source);
    ASSERT_EQ(registered->source_length, 0);
    ASSERT_NULL(registered->imports);
    ASSERT_EQ(registered->import_count, 0);
    ASSERT_NULL(registered->dependencies);
    ASSERT_EQ(registered->dependency_count, 0);
    ASSERT_NULL(module_loader_get_error(fixture.loader));
}

static void assert_clean_cli_replacement_state(const CliReplacementFixture& fixture,
                                               VJModule* registered) {
    assert_clean_cli_replacement_core(fixture, registered);
    assert_clean_cli_replacement_residue(fixture, registered);
}

static void assert_clean_cli_replacement(const CliReplacementFixture& fixture,
                                         VJModule* registered, const char* expected_symbol,
                                         size_t expected_symbol_length) {
    assert_clean_cli_replacement_state(fixture, registered);
    ASSERT_NOT_NULL(module_get_symbol(registered, expected_symbol, expected_symbol_length));
}

// ============================================================================
// Module Creation Tests
// ============================================================================

TEST(module_create_basic) {
    Arena* arena = arena_create(4096);
    ASSERT_NOT_NULL(arena);

    VJModule const* module = module_create(arena, "test", 4, "test.vj", 7);
    ASSERT_NOT_NULL(module);
    ASSERT_EQ(module->name_length, 4);
    ASSERT_EQ(module->status, MODULE_STATUS_UNLOADED);
    ASSERT_EQ(module->compile_phase, MODULE_COMPILE_PHASE_NONE);
    ASSERT_NOT_NULL(module->symbol_table);

    arena_destroy(arena);
}

TEST(module_create_with_path) {
    Arena* arena = arena_create(4096);
    ASSERT_NOT_NULL(arena);

    VJModule const* module = module_create(arena, "mymodule", 8, "/path/to/mymodule.vj", 20);
    ASSERT_NOT_NULL(module);
    ASSERT_EQ(module->name_length, 8);
    ASSERT_EQ(module->path_length, 20);

    arena_destroy(arena);
}

TEST(module_canonical_phase_table_covers_loader_and_ir_lifecycle) {
    size_t count = 0;
    const VJCanonicalModulePhaseInfo* table = module_get_canonical_phase_table(&count);
    ASSERT_NOT_NULL(table);
    ASSERT_EQ(count, MODULE_CANONICAL_PHASE_COUNT);

    const char* const phase_keys[] = {
        "loader.parse", "loader.semantic_bind", "loader.finalize", "ir.globals",
        "ir.local_helpers", "ir.exported_functions", "ir.entry_points",
    };
    const char* const owner_lanes[] = {
        "src/module/module.cpp", "src/module/module.cpp", "src/module/module.cpp",
        "src/ir/ir_builder.cpp", "src/ir/ir_builder.cpp", "src/ir/ir_builder.cpp",
        "src/ir/ir_builder.cpp",
    };
    for (size_t index = 0; index < count; ++index) {
        ASSERT_EQ(table[index].phase, static_cast<VJCanonicalModulePhase>(index));
        ASSERT_STR_EQ(table[index].phase_key, phase_keys[index]);
        ASSERT_STR_EQ(table[index].owner_lane, owner_lanes[index]);
    }

    ASSERT_EQ(module_loader_phase_to_canonical(MODULE_COMPILE_PHASE_PARSED),
              MODULE_CANONICAL_PHASE_LOADER_PARSE);
    ASSERT_EQ(module_loader_phase_to_canonical(MODULE_COMPILE_PHASE_SEMANTIC_BOUND),
              MODULE_CANONICAL_PHASE_LOADER_SEMANTIC_BIND);
    ASSERT_EQ(module_loader_phase_to_canonical(MODULE_COMPILE_PHASE_FINALIZED),
              MODULE_CANONICAL_PHASE_LOADER_FINALIZE);
    ASSERT(module_canonical_phase_is_ordered(MODULE_CANONICAL_PHASE_LOADER_PARSE,
                                             MODULE_CANONICAL_PHASE_IR_ENTRY_POINTS));
    ASSERT(!module_canonical_phase_is_ordered(MODULE_CANONICAL_PHASE_IR_ENTRY_POINTS,
                                              MODULE_CANONICAL_PHASE_IR_GLOBALS));
}

static void validate_module_public_phase_mappings(void);

TEST(module_public_compile_phase_table_aligns_owner_phase_naming) {
    size_t count = 0;
    const VJPublicModuleCompilePhaseInfo* table = module_get_public_compile_phase_table(&count);
    ASSERT_NOT_NULL(table);
    ASSERT_EQ(count, MODULE_PUBLIC_COMPILE_PHASE_COUNT);

    const char* const phase_keys[] = {
        "parse", "semantic_bind", "globals", "local_helper_ir", "exported_function_ir",
        "finalize",
    };
    const char* const owner_keys[] = {
        "loader.parse", "loader.semantic_bind", "ir.globals", "ir.local_helpers",
        "ir.exported_functions", "loader.finalize | ir.entry_points | ir.runtime_init",
    };
    for (size_t index = 0; index < count; ++index) {
        ASSERT_EQ(table[index].phase, static_cast<VJPublicModuleCompilePhase>(index));
        ASSERT_STR_EQ(table[index].phase_key, phase_keys[index]);
        ASSERT_STR_EQ(table[index].owner_phase_keys, owner_keys[index]);
    }

    validate_module_public_phase_mappings();
}

static void validate_module_public_phase_mappings(void) {
    ASSERT_EQ(module_canonical_phase_to_public(MODULE_CANONICAL_PHASE_LOADER_PARSE),
              MODULE_PUBLIC_COMPILE_PHASE_PARSE);
    ASSERT_EQ(module_canonical_phase_to_public(MODULE_CANONICAL_PHASE_LOADER_SEMANTIC_BIND),
              MODULE_PUBLIC_COMPILE_PHASE_SEMANTIC_BIND);
    ASSERT_EQ(module_canonical_phase_to_public(MODULE_CANONICAL_PHASE_IR_GLOBALS),
              MODULE_PUBLIC_COMPILE_PHASE_GLOBALS);
    ASSERT_EQ(module_canonical_phase_to_public(MODULE_CANONICAL_PHASE_IR_LOCAL_HELPERS),
              MODULE_PUBLIC_COMPILE_PHASE_LOCAL_HELPER_IR);
    ASSERT_EQ(module_canonical_phase_to_public(MODULE_CANONICAL_PHASE_IR_EXPORTED_FUNCTIONS),
              MODULE_PUBLIC_COMPILE_PHASE_EXPORTED_FUNCTION_IR);
    ASSERT_EQ(module_canonical_phase_to_public(MODULE_CANONICAL_PHASE_LOADER_FINALIZE),
              MODULE_PUBLIC_COMPILE_PHASE_FINALIZE);
    ASSERT_EQ(module_canonical_phase_to_public(MODULE_CANONICAL_PHASE_IR_ENTRY_POINTS),
              MODULE_PUBLIC_COMPILE_PHASE_FINALIZE);
}

TEST(module_ownership_state_table_covers_legal_transitions_and_fail_closed_reuse) {
    size_t count = 0;
    const VJModuleOwnershipStateInfo* table = module_get_ownership_state_table(&count);
    ASSERT_NOT_NULL(table);
    ASSERT_EQ(count, MODULE_OWNERSHIP_STATE_COUNT);

    const char* const state_keys[] = {
        "loading", "parse_bound", "semantic_bound", "finalized.semantic_ready",
        "finalized.ir_ready", "error",
    };
    const char* const next_states[] = {
        "parse_bound | error", "semantic_bound | error",
        "finalized.semantic_ready | finalized.ir_ready | error", "finalized.ir_ready | error",
        "error", "loading | parse_bound",
    };
    for (size_t index = 0; index < count; ++index) {
        ASSERT_EQ(table[index].state, static_cast<VJModuleOwnershipState>(index));
        ASSERT_STR_EQ(table[index].state_key, state_keys[index]);
        ASSERT_STR_EQ(table[index].legal_next_states, next_states[index]);
    }
}

TEST(module_accessor_policy_table_assigns_one_accessor_per_consumer_lane) {
    size_t count = 0;
    const VJModuleAccessorPolicyInfo* table = module_get_accessor_policy_table(&count);
    ASSERT_NOT_NULL(table);
    ASSERT_EQ(count, MODULE_ACCESSOR_POLICY_COUNT);

    const char* const consumer_keys[] = {
        "loader.ready_module_discovery", "loader.diagnostics_and_recovery",
        "semantic_and_ir.imported_symbol_lookup", "ir.imported_module_ast",
        "ir.imported_module_symbols", "loader.error_reporting",
    };
    const char* const accessor_names[] = {
        "module_loader_get_ready_module(...)", "module_loader_get_cached(...)",
        "module_get_semantic_symbols_for_reuse(...)", "module_get_ast_for_reuse(...)",
        "module_get_ir_symbol_table_for_reuse(...)", "module_get_loader_owned_error(...)",
    };
    const char* const required_states[] = {
        "finalized.ir_ready", "any cached owner; never semantic/IR reuse",
        "finalized.semantic_ready | finalized.ir_ready", "finalized.ir_ready",
        "finalized.ir_ready", "error",
    };
    for (size_t index = 0; index < count; ++index) {
        ASSERT_EQ(table[index].policy, static_cast<VJModuleAccessorPolicy>(index));
        ASSERT_STR_EQ(table[index].consumer_key, consumer_keys[index]);
        ASSERT_STR_EQ(table[index].accessor_name, accessor_names[index]);
        ASSERT_STR_EQ(table[index].required_state, required_states[index]);
    }
}

// ============================================================================
// Import/Export Specifier Tests
// ============================================================================

TEST(import_specifier_create) {
    Arena* arena = arena_create(4096);
    ASSERT_NOT_NULL(arena);

    VJImportSpecifier const* spec = import_specifier_create(arena, "foo", 3, nullptr, 0);
    ASSERT_NOT_NULL(spec);
    ASSERT_EQ(spec->name_length, 3);
    ASSERT_NULL(spec->alias);

    arena_destroy(arena);
}

TEST(import_specifier_with_alias) {
    Arena* arena = arena_create(4096);
    ASSERT_NOT_NULL(arena);

    VJImportSpecifier const* spec = import_specifier_create(arena, "foo", 3, "bar", 3);
    ASSERT_NOT_NULL(spec);
    ASSERT_EQ(spec->name_length, 3);
    ASSERT_NOT_NULL(spec->alias);
    ASSERT_EQ(spec->alias_length, 3);

    arena_destroy(arena);
}

TEST(export_specifier_create) {
    Arena* arena = arena_create(4096);
    ASSERT_NOT_NULL(arena);

    VJExportSpecifier const* spec = export_specifier_create(arena, "myFunc", 6, nullptr, 0);
    ASSERT_NOT_NULL(spec);
    ASSERT_EQ(spec->name_length, 6);
    ASSERT_NULL(spec->alias);

    arena_destroy(arena);
}

// ============================================================================
// Import Declaration Tests
// ============================================================================

TEST(import_decl_side_effect) {
    Arena* arena = arena_create(4096);
    ASSERT_NOT_NULL(arena);

    Location const loc = {1, 1, 0};
    VJImportDecl const* decl = import_decl_create(arena, IMPORT_SIDE_EFFECT, "./other.vj", 10, loc);
    ASSERT_NOT_NULL(decl);
    ASSERT_EQ(decl->kind, IMPORT_SIDE_EFFECT);
    ASSERT_EQ(decl->module_path_length, 10);

    arena_destroy(arena);
}

TEST(import_decl_named) {
    Arena* arena = arena_create(4096);
    ASSERT_NOT_NULL(arena);

    Location const loc = {1, 1, 0};
    VJImportDecl const* decl = import_decl_create(arena, IMPORT_NAMED, "math", 4, loc);
    ASSERT_NOT_NULL(decl);
    ASSERT_EQ(decl->kind, IMPORT_NAMED);

    arena_destroy(arena);
}

// ============================================================================
// Export Declaration Tests
// ============================================================================

TEST(export_decl_named) {
    Arena* arena = arena_create(4096);
    ASSERT_NOT_NULL(arena);

    VJExportSpecifier* specs = static_cast<VJExportSpecifier*>(arena_alloc(arena, sizeof(VJExportSpecifier)));
    specs[0].name = "foo";
    specs[0].name_length = 3;
    specs[0].alias = nullptr;
    specs[0].alias_length = 0;

    Location const loc = {1, 1, 0};
    VJExportDecl const* decl = export_decl_named_create(arena, specs, 1, loc);
    ASSERT_NOT_NULL(decl);
    ASSERT_EQ(decl->kind, EXPORT_NAMED);
    ASSERT_EQ(decl->as.named.specifier_count, 1);

    arena_destroy(arena);
}

TEST(export_decl_reexport) {
    Arena* arena = arena_create(4096);
    ASSERT_NOT_NULL(arena);

    Location const loc = {1, 1, 0};
    VJExportDecl const* decl = export_decl_reexport_create(arena, "./other", 7, nullptr, 0, loc);
    ASSERT_NOT_NULL(decl);
    ASSERT_EQ(decl->kind, EXPORT_ALL);

    arena_destroy(arena);
}

TEST(export_decl_reexport_as) {
    Arena* arena = arena_create(4096);
    ASSERT_NOT_NULL(arena);

    Location const loc = {1, 1, 0};
    VJExportDecl const* decl = export_decl_reexport_create(arena, "./other", 7, "Other", 5, loc);
    ASSERT_NOT_NULL(decl);
    ASSERT_EQ(decl->kind, EXPORT_ALL_AS);
    ASSERT_EQ(decl->as.reexport.alias_length, 5);

    arena_destroy(arena);
}

// ============================================================================
// Module Resolution Tests
// ============================================================================

TEST(module_is_stdlib_true) {
    ASSERT(module_is_stdlib("std:io"));
    ASSERT(module_is_stdlib("std/math"));
    ASSERT(module_is_stdlib("vj-express/app"));
    ASSERT(module_is_stdlib("stdlib/express/app"));
    ASSERT(module_is_stdlib("io"));
    ASSERT(module_is_stdlib("math"));
}

TEST(module_is_stdlib_false) {
    ASSERT(!module_is_stdlib("./local"));
    ASSERT(!module_is_stdlib("../parent"));
    ASSERT(!module_is_stdlib("mypackage"));
}

TEST(module_is_relative_path) {
    ASSERT(module_is_relative_path("./local"));
    ASSERT(module_is_relative_path("../parent"));
    ASSERT(module_is_relative_path("./nested/path"));

    ASSERT(!module_is_relative_path("std:io"));
    ASSERT(!module_is_relative_path("mypackage"));
    ASSERT(!module_is_relative_path("/absolute/path"));
}

// ============================================================================
// Module Cache Tests
// ============================================================================

TEST(module_cache_create) {
    Arena* arena = arena_create(4096);
    ASSERT_NOT_NULL(arena);

    VJModuleCache const* cache = module_cache_create(arena);
    ASSERT_NOT_NULL(cache);
    ASSERT_NOT_NULL(cache->modules);
    ASSERT_EQ(cache->module_count, 0);

    arena_destroy(arena);
}

TEST(module_cache_add_get) {
    Arena* arena = arena_create(8192);
    ASSERT_NOT_NULL(arena);

    VJModuleCache* cache = module_cache_create(arena);
    ASSERT_NOT_NULL(cache);

    VJModule* module = module_create(arena, "test", 4, "test.vj", 7);
    ASSERT_NOT_NULL(module);

    // Set resolved path
    module->resolved_path = "/abs/path/test.vj";
    module->resolved_path_length = 17;

    module_cache_add(cache, module);
    ASSERT_EQ(cache->module_count, 1);

    VJModule const* found = module_cache_get(cache, "/abs/path/test.vj");
    ASSERT_NOT_NULL(found);
    ASSERT_EQ(found, module);

    VJModule const* not_found = module_cache_get(cache, "/other/path.vj");
    ASSERT_NULL(not_found);

    arena_destroy(arena);
}

// ============================================================================
// Module Loader Tests
// ============================================================================

TEST(module_loader_create) {
    Arena* arena = arena_create(8192);
    ASSERT_NOT_NULL(arena);

    VJModuleResolverConfig const config = {.search_paths = nullptr,
                                           .search_path_count = 0,
                                           .std_lib_path = "/usr/lib/vj/std",
                                           .project_root = "/project",
                                           .allow_relative = true,
                                           .allow_absolute = true};

    VJModuleLoader* loader = module_loader_create(arena, &config);
    ASSERT_NOT_NULL(loader);
    ASSERT_NOT_NULL(loader->cache);
    ASSERT(loader->config.allow_relative);

    module_loader_free(loader);
    arena_destroy(arena);
}

TEST(module_loader_read_only_view_reuses_ready_cache_without_mutation) {
    Arena* arena = arena_create(8192);
    ASSERT_NOT_NULL(arena);

    VJModuleResolverConfig const config = {.search_paths = nullptr,
                                           .search_path_count = 0,
                                           .std_lib_path = nullptr,
                                           .project_root = "/project",
                                           .allow_relative = true,
                                           .allow_absolute = true};
    VJModuleLoader* loader = module_loader_create(arena, &config);
    ASSERT_NOT_NULL(loader);

    const char* source = "export func readyValue() -> int { return 1 }\n";
    VJModule const* ready =
        module_loader_load_source(loader, source, strlen(source), "/project/ready.vj");
    ASSERT_NOT_NULL(ready);
    ASSERT_NULL(module_loader_get_error(loader));

    VJModuleLoader* view = module_loader_create_read_only_view(loader);
    ASSERT_NOT_NULL(view);
    ASSERT(view->read_only_view);
    ASSERT_EQ(module_loader_load(view, "/project/ready.vj", nullptr), ready);
    ASSERT_NULL(module_loader_load(view, "/project/missing.vj", nullptr));
    ASSERT_NOT_NULL(module_loader_get_error(view));
    ASSERT_NULL(module_loader_get_error(loader));

    module_loader_destroy_read_only_view(view);
    module_loader_free(loader);
    arena_destroy(arena);
}

TEST(module_loader_parallel_source_hydration_publishes_owned_workers_safely) {
    // Distinct concurrent owners force shared path-table growth and rehash.
    constexpr size_t worker_count = 32;
    char temp_dir[1024];
    ASSERT(make_temp_dir(temp_dir, sizeof(temp_dir)));
    Arena* arena = arena_create(8192);
    ASSERT_NOT_NULL(arena);
    VJModuleLoader* loader = create_project_module_loader(arena, temp_dir);
    ASSERT_NOT_NULL(loader);

    std::array<std::string, worker_count> paths;
    std::array<bool, worker_count> succeeded{};
    for (size_t i = 0; i < worker_count; ++i) {
        paths[i] = std::string(temp_dir) + "/hydrated" + std::to_string(i) + ".vj";
        const std::string source = "export func value" + std::to_string(i) +
                                   "() -> int { return " + std::to_string(i) + " }\n";
        ASSERT(write_text_file(paths[i].c_str(), source.c_str()));
    }

    std::atomic<bool> begin{false};
    std::array<std::thread, worker_count> workers;
    for (size_t i = 0; i < worker_count; ++i) {
        workers[i] = std::thread([&, i]() {
            while (!begin.load(std::memory_order_acquire)) {
                std::this_thread::yield();
            }
            const char* module_path = paths[i].c_str();
            size_t hydrated = 0;
            succeeded[i] = module_loader_hydrate_source_implementations(
                loader, &module_path, 1, &hydrated) && hydrated == 1;
        });
    }
    begin.store(true, std::memory_order_release);
    for (std::thread& worker : workers) {
        worker.join();
    }

    for (size_t i = 0; i < worker_count; ++i) {
        ASSERT(succeeded[i]);
        ASSERT_NOT_NULL(module_loader_get_source_implementation(loader, paths[i].c_str()));
        unlink(paths[i].c_str());
    }
    module_loader_free(loader);
    arena_destroy(arena);
    rmdir(temp_dir);
}

TEST(module_loader_parallel_source_hydration_waits_for_an_in_flight_owner) {
    constexpr size_t caller_count = 8;
    char temp_dir[1024];
    ASSERT(make_temp_dir(temp_dir, sizeof(temp_dir)));
    Arena* arena = arena_create(8192);
    ASSERT_NOT_NULL(arena);
    VJModuleLoader* loader = create_project_module_loader(arena, temp_dir);
    ASSERT_NOT_NULL(loader);

    const std::string path = std::string(temp_dir) + "/shared.vj";
    std::string source = "//" + std::string(128 * 1024, 'x') +
                         "\nexport func sharedValue() -> int { return 42 }\n";
    ASSERT(write_text_file(path.c_str(), source.c_str()));

    std::atomic<bool> begin{false};
    std::array<bool, caller_count> succeeded{};
    std::array<size_t, caller_count> hydrated_counts{};
    std::array<std::thread, caller_count> callers;
    for (size_t i = 0; i < caller_count; ++i) {
        callers[i] = std::thread([&, i]() {
            while (!begin.load(std::memory_order_acquire)) {
                std::this_thread::yield();
            }
            const char* module_path = path.c_str();
            succeeded[i] = module_loader_hydrate_source_implementations(
                loader, &module_path, 1, &hydrated_counts[i]);
            succeeded[i] = succeeded[i] &&
                           module_loader_get_source_implementation(loader, path.c_str()) != nullptr;
        });
    }
    begin.store(true, std::memory_order_release);
    for (std::thread& caller : callers) {
        caller.join();
    }

    size_t total_hydrated = 0;
    for (size_t i = 0; i < caller_count; ++i) {
        ASSERT(succeeded[i]);
        total_hydrated += hydrated_counts[i];
    }
    ASSERT_EQ(total_hydrated, 1);
    unlink(path.c_str());
    module_loader_free(loader);
    arena_destroy(arena);
    rmdir(temp_dir);
}

static void assert_registered_cli_module_cache_entry(VJModuleLoader* loader,
                                                     const VJModule* module,
                                                     ASTProgram* ast,
                                                     void* semantic_symbols) {
    ASSERT_NOT_NULL(module);
    ASSERT_EQ(module->status, MODULE_STATUS_LOADED);
    ASSERT_EQ(module->compile_phase, MODULE_COMPILE_PHASE_FINALIZED);
    ASSERT_EQ(module->ast, ast);
    ASSERT_EQ(module->semantic_symbol_table, semantic_symbols);
    ASSERT_NOT_NULL(module->resolved_path);

    VJModule const* cached = module_loader_get_cached(loader, "./entry.vj");
    ASSERT_NOT_NULL(cached);
    ASSERT_EQ(cached, module);
    ASSERT_EQ(loader->cache->module_count, 1);
}

struct NormalizedCliPathFixture {
    Arena* arena;
    VJModuleLoader* loader;
    ASTProgram* ast;
    char temp_dir[1024];
    char package_dir[1024];
    char module_path[1024];
};

static bool create_normalized_cli_path_fixture(NormalizedCliPathFixture* fixture) {
    if (fixture == nullptr) {
        return false;
    }
    fixture->arena = arena_create(16384);
    if (fixture->arena == nullptr || !make_temp_dir(fixture->temp_dir, sizeof(fixture->temp_dir))) {
        return false;
    }
    snprintf(fixture->package_dir, sizeof(fixture->package_dir), "%s/pkg", fixture->temp_dir);
    if (mkdir(fixture->package_dir, 0700) != 0) {
        return false;
    }
    snprintf(fixture->module_path, sizeof(fixture->module_path), "%s/entry.vj",
             fixture->package_dir);
    char const* const source = "export func entryValue() -> int {\n    return 1\n}\n";
    if (!write_text_file(fixture->module_path, source)) {
        return false;
    }
    fixture->loader = create_project_module_loader(fixture->arena, fixture->temp_dir);
    fixture->ast = parse_program(fixture->arena, source);
    return fixture->loader != nullptr && fixture->ast != nullptr;
}

static void destroy_normalized_cli_path_fixture(NormalizedCliPathFixture const& fixture) {
    unlink(fixture.module_path);
    rmdir(fixture.package_dir);
    rmdir(fixture.temp_dir);
    arena_destroy(fixture.arena);
}

static void assert_cli_entry_path_and_aliases(VJModuleLoader* loader, VJModule const* module,
                                              ASTProgram* ast, void* semantic_symbols,
                                              const char* canonical_path, const char* import_text,
                                              const char* relative_path) {
    ASSERT_NOT_NULL(module);
    ASSERT_STR_EQ(module->resolved_path, canonical_path);
    ASSERT_STR_EQ(module_loader_get_cli_entry_path(loader, ast, semantic_symbols),
                  canonical_path);
    VJModule const* cached_by_import = module_loader_get_cached(loader, import_text);
    ASSERT_NOT_NULL(cached_by_import);
    ASSERT_EQ(cached_by_import, module);
    VJModule const* cached_by_relative = module_loader_get_cached(loader, relative_path);
    ASSERT_NOT_NULL(cached_by_relative);
    ASSERT_EQ(cached_by_relative, module);
}

struct ProjectRelativeCliPathFixture {
    Arena* arena;
    VJModuleLoader* loader;
    ASTProgram* ast;
    char original_cwd[1024];
    char temp_dir[1024];
    char package_dir[1024];
    char module_path[1024];
};

static bool create_project_relative_cli_path_fixture(ProjectRelativeCliPathFixture* fixture) {
    if (fixture == nullptr) {
        return false;
    }
    fixture->arena = arena_create(16384);
    if (fixture->arena == nullptr || !make_temp_dir(fixture->temp_dir, sizeof(fixture->temp_dir)) ||
        getcwd(fixture->original_cwd, sizeof(fixture->original_cwd)) == nullptr) {
        return false;
    }
    snprintf(fixture->package_dir, sizeof(fixture->package_dir), "%s/pkg", fixture->temp_dir);
    if (mkdir(fixture->package_dir, 0700) != 0) {
        return false;
    }
    snprintf(fixture->module_path, sizeof(fixture->module_path), "%s/pkg/entry.vj",
             fixture->temp_dir);
    char const* const source = "export func entryValue() -> int {\n    return 1\n}\n";
    if (!write_text_file(fixture->module_path, source) || chdir(fixture->temp_dir) != 0) {
        return false;
    }
    VJModuleResolverConfig const config = {.search_paths = nullptr,
                                           .search_path_count = 0,
                                           .std_lib_path = "engine/vj/cpp/std",
                                           .project_root = nullptr,
                                           .allow_relative = true,
                                           .allow_absolute = true};
    fixture->loader = module_loader_create(fixture->arena, &config);
    fixture->ast = parse_program(fixture->arena, source);
    return fixture->loader != nullptr && fixture->ast != nullptr;
}

static void destroy_project_relative_cli_path_fixture(ProjectRelativeCliPathFixture const& fixture) {
    chdir(fixture.original_cwd);
    unlink(fixture.module_path);
    rmdir(fixture.package_dir);
    rmdir(fixture.temp_dir);
    arena_destroy(fixture.arena);
}

struct LoadingCliFailureFixture {
    VJModuleLoader* loader;
    ASTProgram* ready_ast;
    void* ready_symbols;
    ASTProgram* failed_ast;
    void* failed_symbols;
};

static bool create_loading_cli_failure_fixture(Arena* arena, LoadingCliFailureFixture* fixture) {
    if (arena == nullptr || fixture == nullptr) {
        return false;
    }
    fixture->loader = create_project_module_loader(arena);
    fixture->ready_ast = parse_program(
        arena, "export func readyValue() -> int {\n    return 1\n}\n");
    fixture->failed_ast = parse_program(
        arena, "export func failedValue() -> int {\n    return 2\n}\n");
    if (fixture->loader == nullptr || fixture->ready_ast == nullptr ||
        fixture->failed_ast == nullptr) {
        return false;
    }
    fixture->ready_symbols = reinterpret_cast<void*>(0x1111);
    fixture->failed_symbols = reinterpret_cast<void*>(0x2222);
    VJModule const* ready = module_loader_register_cli_module(
        fixture->loader, "/project/ready.vj", fixture->ready_ast, fixture->ready_symbols, nullptr);
    if (ready == nullptr) {
        return false;
    }
    VJModule* loading =
        module_create(arena, "loading", 7, "/project/loading.vj", strlen("/project/loading.vj"));
    if (loading == nullptr) {
        return false;
    }
    loading->resolved_path = "/project/loading.vj";
    loading->resolved_path_length = strlen(loading->resolved_path);
    loading->status = MODULE_STATUS_LOADING;
    module_cache_add(fixture->loader->cache, loading);
    return true;
}

TEST(module_loader_register_cli_module_creates_canonical_cache_entry) {
    Arena* arena = arena_create(8192);
    ASSERT_NOT_NULL(arena);

    VJModuleLoader* loader = create_project_module_loader(arena);
    ASSERT_NOT_NULL(loader);

    ASTProgram* ast = static_cast<ASTProgram*>(arena_alloc(arena, sizeof(ASTProgram)));
    ASSERT_NOT_NULL(ast);
    memset(ast, 0, sizeof(ASTProgram));

    void* semantic_symbols = reinterpret_cast<void*>(0x1234);
    VJModule const* module =
        module_loader_register_cli_module(loader, "./src/../entry.vj", ast, semantic_symbols, nullptr);
    assert_registered_cli_module_cache_entry(loader, module, ast, semantic_symbols);

    arena_destroy(arena);
}

TEST(module_loader_register_cli_module_normalizes_import_text_against_project_root) {
    NormalizedCliPathFixture fixture{};
    ASSERT(create_normalized_cli_path_fixture(&fixture));

    void* semantic_symbols = reinterpret_cast<void*>(0x2233);
    VJModule const* module =
        module_loader_register_cli_module(fixture.loader, "pkg.entry", fixture.ast,
                                          semantic_symbols, nullptr);
    char expected_canonical_path[1024];
    ASSERT(realpath(fixture.module_path, expected_canonical_path) != nullptr);
    assert_cli_entry_path_and_aliases(fixture.loader, module, fixture.ast, semantic_symbols,
                                      expected_canonical_path, "pkg.entry", "./pkg/entry.vj");
    destroy_normalized_cli_path_fixture(fixture);
}

static void assert_std_module_aliases_share_cache(VJModuleLoader* loader) {
    char dot_path[1024];
    char slash_path[1024];
    ASSERT(module_loader_resolve_canonical_path(loader, "std.fs", nullptr,
                                                dot_path, sizeof(dot_path)));
    ASSERT(module_loader_resolve_canonical_path(loader, "std/fs", nullptr,
                                                slash_path, sizeof(slash_path)));
    ASSERT_STR_EQ(dot_path, slash_path);

    VJModule const* dot_module = module_loader_load(loader, "std.fs", nullptr);
    ASSERT_NOT_NULL(dot_module);
    VJModule const* slash_module = module_loader_load(loader, "std/fs", nullptr);
    ASSERT_NOT_NULL(slash_module);
    ASSERT_EQ(dot_module, slash_module);
    ASSERT_EQ(loader->cache->module_count, 1);
}

TEST(module_loader_std_dot_and_slash_paths_share_canonical_identity) {
    Arena* arena = arena_create(16384);
    ASSERT_NOT_NULL(arena);

    char temp_dir[1024];
    ASSERT(make_temp_dir(temp_dir, sizeof(temp_dir)));
    char fs_path[1200];
    snprintf(fs_path, sizeof(fs_path), "%s/fs.vj", temp_dir);
    ASSERT(write_text_file(fs_path, "export func exists() -> bool { return true; }\n"));

    VJModuleResolverConfig const config = {.search_paths = nullptr,
                                           .search_path_count = 0,
                                           .std_lib_path = temp_dir,
                                           .project_root = temp_dir,
                                           .allow_relative = true,
                                           .allow_absolute = true};
    VJModuleLoader* loader = module_loader_create(arena, &config);
    ASSERT_NOT_NULL(loader);

    assert_std_module_aliases_share_cache(loader);

    unlink(fs_path);
    rmdir(temp_dir);
    arena_destroy(arena);
}

TEST(module_loader_loads_intrinsic_modules_through_the_checked_source_pipeline) {
    Arena* arena = arena_create(16384);
    ASSERT_NOT_NULL(arena);

    char temp_dir[1024];
    ASSERT(make_temp_dir(temp_dir, sizeof(temp_dir)));
    char io_path[1200];
    snprintf(io_path, sizeof(io_path), "%s/io.vj", temp_dir);
    char task_path[1200];
    snprintf(task_path, sizeof(task_path), "%s/task.vj", temp_dir);
    ASSERT(write_text_file(
        io_path,
        "import { writeStdout } from \"intrinsic.io\"\n"
        "export func write(text: string) -> void { writeStdout(text); }\n"));
    ASSERT(write_text_file(
        task_path,
        "import { closeTask } from \"intrinsic.task\"\n"
        "export func close(value: any) -> bool { return closeTask(value); }\n"));

    VJModuleResolverConfig const config = {.search_paths = nullptr,
                                           .search_path_count = 0,
                                           .std_lib_path = temp_dir,
                                           .project_root = temp_dir,
                                           .allow_relative = true,
                                           .allow_absolute = true};
    VJModuleLoader* loader = module_loader_create(arena, &config);
    ASSERT_NOT_NULL(loader);

    VJModule* module = module_loader_load(loader, "std.io", nullptr);
    ASSERT_NOT_NULL(module);
    ASSERT_EQ(module->status, MODULE_STATUS_LOADED);
    ASSERT_EQ(module->symbol_count, 1u);
    ASSERT_STR_EQ(module->symbols[0].name, "write");

    char intrinsic_path[1024];
    ASSERT(module_loader_resolve_canonical_path(loader, "intrinsic.io", nullptr,
                                                intrinsic_path, sizeof(intrinsic_path)));
    ASSERT_STR_EQ(intrinsic_path, "/__vj_intrinsic__/io.vj");
    VJModule* intrinsic = module_loader_get_cached(loader, intrinsic_path);
    ASSERT_NOT_NULL(intrinsic);
    ASSERT_EQ(intrinsic->status, MODULE_STATUS_LOADED);
    ASSERT_EQ(intrinsic->symbol_count, 1u);
    ASSERT_STR_EQ(intrinsic->symbols[0].name, "writeStdout");

    VJModule* task_module = module_loader_load(loader, "std.task", nullptr);
    ASSERT_NOT_NULL(task_module);
    ASSERT_EQ(task_module->status, MODULE_STATUS_LOADED);
    ASSERT_EQ(task_module->symbol_count, 1u);
    ASSERT_STR_EQ(task_module->symbols[0].name, "close");

    char intrinsic_task_path[1024];
    ASSERT(module_loader_resolve_canonical_path(loader, "intrinsic.task", nullptr,
                                                intrinsic_task_path,
                                                sizeof(intrinsic_task_path)));
    ASSERT_STR_EQ(intrinsic_task_path, "/__vj_intrinsic__/task.vj");
    VJModule* intrinsic_task = module_loader_get_cached(loader, intrinsic_task_path);
    ASSERT_NOT_NULL(intrinsic_task);
    ASSERT_EQ(intrinsic_task->status, MODULE_STATUS_LOADED);
    ASSERT_EQ(intrinsic_task->symbol_count, 1u);
    ASSERT_STR_EQ(intrinsic_task->symbols[0].name, "closeTask");

    unlink(io_path);
    unlink(task_path);
    rmdir(temp_dir);
    arena_destroy(arena);
}

TEST(module_loader_preserves_dots_in_absolute_filesystem_directories) {
    Arena* arena = arena_create(16384);
    ASSERT_NOT_NULL(arena);
    VJModuleResolverConfig const config = {nullptr, 0, nullptr, "/project", true, true};
    VJModuleLoader* loader = module_loader_create(arena, &config);
    ASSERT_NOT_NULL(loader);

    const char* path = "/private/tmp/vj-roundtrip.A1b2/module.vj";
    char canonical[1024];
    ASSERT(module_loader_resolve_canonical_path(loader, path, nullptr,
                                                canonical, sizeof(canonical)));
    ASSERT_STR_EQ(canonical, path);

    arena_destroy(arena);
}

struct NamedReexportFixture {
    Arena* arena;
    VJModuleLoader* loader;
    VJModule* barrel;
    char temp_dir[1024];
    char source_path[1200];
    char extra_path[1200];
    char barrel_path[1200];
};

static bool create_named_reexport_fixture(NamedReexportFixture* fixture) {
    if (fixture == nullptr || !make_temp_dir(fixture->temp_dir, sizeof(fixture->temp_dir))) {
        return false;
    }
    snprintf(fixture->source_path, sizeof(fixture->source_path), "%s/source.vj",
             fixture->temp_dir);
    snprintf(fixture->extra_path, sizeof(fixture->extra_path), "%s/extra.vj",
             fixture->temp_dir);
    snprintf(fixture->barrel_path, sizeof(fixture->barrel_path), "%s/barrel.vj",
             fixture->temp_dir);
    if (!write_text_file(fixture->source_path,
                         "export func sourceValue() -> int { return 7; }\n") ||
        !write_text_file(fixture->extra_path,
                         "export func extraValue() -> int { return 9; }\n") ||
        !write_text_file(fixture->barrel_path,
                         "export { sourceValue as publicValue } from \"./source\";\n"
                         "export * from \"./extra\";\n"
                         "export * as sourceNamespace from \"./source\";\n")) {
        return false;
    }
    fixture->arena = arena_create(4 * static_cast<size_t>(1024) * 1024);
    if (fixture->arena == nullptr) {
        return false;
    }
    VJModuleResolverConfig const config = {nullptr, 0, nullptr, fixture->temp_dir, true, true};
    fixture->loader = module_loader_create(fixture->arena, &config);
    if (fixture->loader == nullptr) {
        return false;
    }
    fixture->barrel = module_loader_load(fixture->loader, "./barrel", nullptr);
    return fixture->barrel != nullptr;
}

static void destroy_named_reexport_fixture(NamedReexportFixture const& fixture) {
    unlink(fixture.source_path);
    unlink(fixture.extra_path);
    unlink(fixture.barrel_path);
    rmdir(fixture.temp_dir);
    arena_destroy(fixture.arena);
}

static void assert_named_and_all_reexport_symbols(VJModule* barrel) {
    VJModuleSymbol const* named = module_get_symbol(barrel, "publicValue", 11);
    ASSERT_NOT_NULL(named);
    ASSERT_EQ(named->link_name_length, strlen("sourceValue"));
    ASSERT(strncmp(named->link_name, "sourceValue", named->link_name_length) == 0);
    ASSERT_NOT_NULL(named->origin_module_path);
    ASSERT(strstr(named->origin_module_path, "/source.vj") != nullptr);

    VJModuleSymbol const* all = module_get_symbol(barrel, "extraValue", 10);
    ASSERT_NOT_NULL(all);
    ASSERT(strstr(all->origin_module_path, "/extra.vj") != nullptr);

}

static void assert_namespace_reexport_symbol(VJModule* barrel) {
    VJModuleSymbol const* namespace_symbol = module_get_symbol(barrel, "sourceNamespace", 15);
    ASSERT_NOT_NULL(namespace_symbol);
    ASSERT(namespace_symbol->is_module);
    ASSERT_NOT_NULL(namespace_symbol->module);
    ASSERT(module_get_symbol(namespace_symbol->module, "sourceValue", 11) != nullptr);
}

TEST(module_loader_resolves_named_all_and_namespace_reexports) {
    NamedReexportFixture fixture{};
    ASSERT(create_named_reexport_fixture(&fixture));
    VJModule* barrel = fixture.barrel;
    assert_named_and_all_reexport_symbols(barrel);
    assert_namespace_reexport_symbol(barrel);

    destroy_named_reexport_fixture(fixture);
}

TEST(module_loader_rejects_conflicting_export_all_symbols) {
    char temp_dir[1024];
    ASSERT(make_temp_dir(temp_dir, sizeof(temp_dir)));
    char left_path[1200];
    char right_path[1200];
    char barrel_path[1200];
    snprintf(left_path, sizeof(left_path), "%s/left.vj", temp_dir);
    snprintf(right_path, sizeof(right_path), "%s/right.vj", temp_dir);
    snprintf(barrel_path, sizeof(barrel_path), "%s/barrel.vj", temp_dir);
    ASSERT(write_text_file(left_path, "export func value() -> int { return 1; }\n"));
    ASSERT(write_text_file(right_path, "export func value() -> int { return 2; }\n"));
    ASSERT(write_text_file(barrel_path,
                           "export * from \"./left\";\n"
                           "export * from \"./right\";\n"));

    Arena* arena = arena_create(4 * static_cast<size_t>(1024) * 1024);
    VJModuleResolverConfig const config = {nullptr, 0, nullptr, temp_dir, true, true};
    VJModuleLoader* loader = module_loader_create(arena, &config);
    ASSERT_NOT_NULL(loader);
    ASSERT_NULL(module_loader_load(loader, "./barrel", nullptr));
    ASSERT(strstr(module_loader_get_error(loader), "Conflicting export-all symbol") != nullptr);

    unlink(left_path);
    unlink(right_path);
    unlink(barrel_path);
    rmdir(temp_dir);
    arena_destroy(arena);
}

TEST(module_loader_rejects_circular_reexports) {
    char temp_dir[1024];
    ASSERT(make_temp_dir(temp_dir, sizeof(temp_dir)));
    char a_path[1200];
    char b_path[1200];
    snprintf(a_path, sizeof(a_path), "%s/a.vj", temp_dir);
    snprintf(b_path, sizeof(b_path), "%s/b.vj", temp_dir);
    ASSERT(write_text_file(a_path, "export * from \"./b\";\n"));
    ASSERT(write_text_file(b_path, "export * from \"./a\";\n"));

    Arena* arena = arena_create(4 * static_cast<size_t>(1024) * 1024);
    VJModuleResolverConfig const config = {nullptr, 0, nullptr, temp_dir, true, true};
    VJModuleLoader* loader = module_loader_create(arena, &config);
    ASSERT_NOT_NULL(loader);
    ASSERT_NULL(module_loader_load(loader, "./a", nullptr));
    ASSERT(strstr(module_loader_get_error(loader), "Circular dependency") != nullptr);

    unlink(a_path);
    unlink(b_path);
    rmdir(temp_dir);
    arena_destroy(arena);
}

TEST(module_loader_rejects_missing_local_named_export) {
    Arena* arena = arena_create(4 * static_cast<size_t>(1024) * 1024);
    ASSERT_NOT_NULL(arena);
    VJModuleResolverConfig const config = {nullptr, 0, nullptr, "/project", true, true};
    VJModuleLoader* loader = module_loader_create(arena, &config);
    ASSERT_NOT_NULL(loader);

    const char* source = "export { missingValue };\n";
    ASSERT_NULL(module_loader_load_source(loader, source, strlen(source),
                                          "/project/missing-export.vj"));
    ASSERT_NOT_NULL(module_loader_get_error(loader));
    ASSERT(strstr(module_loader_get_error(loader),
                  "Named export references a missing local declaration") != nullptr);

    arena_destroy(arena);
}

TEST(module_loader_rejects_missing_named_reexport) {
    char temp_dir[1024];
    ASSERT(make_temp_dir(temp_dir, sizeof(temp_dir)));
    char source_path[1200];
    char barrel_path[1200];
    snprintf(source_path, sizeof(source_path), "%s/source.vj", temp_dir);
    snprintf(barrel_path, sizeof(barrel_path), "%s/barrel.vj", temp_dir);
    ASSERT(write_text_file(source_path,
                           "export func present() -> int { return 1; }\n"));
    ASSERT(write_text_file(barrel_path,
                           "export { missing as publicName } from \"./source\";\n"));

    Arena* arena = arena_create(4 * static_cast<size_t>(1024) * 1024);
    VJModuleResolverConfig const config = {nullptr, 0, nullptr, temp_dir, true, true};
    VJModuleLoader* loader = module_loader_create(arena, &config);
    ASSERT_NOT_NULL(loader);
    ASSERT_NULL(module_loader_load(loader, "./barrel", nullptr));
    ASSERT(strstr(module_loader_get_error(loader),
                  "Named re-export references a missing export") != nullptr);

    unlink(source_path);
    unlink(barrel_path);
    rmdir(temp_dir);
    arena_destroy(arena);
}

TEST(module_loader_does_not_reexport_private_dependency_declarations) {
    char temp_dir[1024];
    ASSERT(make_temp_dir(temp_dir, sizeof(temp_dir)));
    char source_path[1200];
    char barrel_path[1200];
    snprintf(source_path, sizeof(source_path), "%s/source.vj", temp_dir);
    snprintf(barrel_path, sizeof(barrel_path), "%s/barrel.vj", temp_dir);
    ASSERT(write_text_file(source_path,
                           "func privateValue() -> int { return 1; }\n"));
    ASSERT(write_text_file(barrel_path,
                           "export { privateValue } from \"./source\";\n"));

    Arena* arena = arena_create(4 * static_cast<size_t>(1024) * 1024);
    VJModuleResolverConfig const config = {nullptr, 0, nullptr, temp_dir, true, true};
    VJModuleLoader* loader = module_loader_create(arena, &config);
    ASSERT_NOT_NULL(loader);
    ASSERT_NULL(module_loader_load(loader, "./barrel", nullptr));
    ASSERT(strstr(module_loader_get_error(loader),
                  "Named re-export references a missing export") != nullptr);

    unlink(source_path);
    unlink(barrel_path);
    rmdir(temp_dir);
    arena_destroy(arena);
}

TEST(module_loader_allows_explicit_export_of_private_local_declaration) {
    Arena* arena = arena_create(4 * static_cast<size_t>(1024) * 1024);
    ASSERT_NOT_NULL(arena);
    VJModuleResolverConfig const config = {nullptr, 0, nullptr, "/project", true, true};
    VJModuleLoader* loader = module_loader_create(arena, &config);
    ASSERT_NOT_NULL(loader);

    const char* source =
        "func privateValue() -> int { return 7; }\n"
        "export { privateValue as publicValue };\n";
    VJModule* module = module_loader_load_source(loader, source, strlen(source),
                                                 "/project/local-export.vj");
    ASSERT_NOT_NULL(module);
    VJModuleSymbol const* symbol = module_get_symbol(module, "publicValue", 11);
    ASSERT_NOT_NULL(symbol);
    ASSERT_NOT_NULL(symbol->declaration);
    ASSERT_EQ(symbol->link_name_length, strlen("privateValue"));
    ASSERT(strncmp(symbol->link_name, "privateValue", symbol->link_name_length) == 0);

    arena_destroy(arena);
}

TEST(module_loader_rejects_named_reexport_alias_collisions) {
    char temp_dir[1024];
    ASSERT(make_temp_dir(temp_dir, sizeof(temp_dir)));
    char source_path[1200];
    char barrel_path[1200];
    snprintf(source_path, sizeof(source_path), "%s/source.vj", temp_dir);
    snprintf(barrel_path, sizeof(barrel_path), "%s/barrel.vj", temp_dir);
    ASSERT(write_text_file(
        source_path,
        "export func left() -> int { return 1; }\n"
        "export func right() -> int { return 2; }\n"));
    ASSERT(write_text_file(
        barrel_path,
        "export { left as value, right as value } from \"./source\";\n"));

    Arena* arena = arena_create(4 * static_cast<size_t>(1024) * 1024);
    VJModuleResolverConfig const config = {nullptr, 0, nullptr, temp_dir, true, true};
    VJModuleLoader* loader = module_loader_create(arena, &config);
    ASSERT_NOT_NULL(loader);
    ASSERT_NULL(module_loader_load(loader, "./barrel", nullptr));
    ASSERT(strstr(module_loader_get_error(loader), "Conflicting named re-export") != nullptr);

    unlink(source_path);
    unlink(barrel_path);
    rmdir(temp_dir);
    arena_destroy(arena);
}

TEST(module_loader_rejects_namespace_reexport_alias_collisions) {
    char temp_dir[1024];
    ASSERT(make_temp_dir(temp_dir, sizeof(temp_dir)));
    char source_path[1200];
    char barrel_path[1200];
    snprintf(source_path, sizeof(source_path), "%s/source.vj", temp_dir);
    snprintf(barrel_path, sizeof(barrel_path), "%s/barrel.vj", temp_dir);
    ASSERT(write_text_file(source_path,
                           "export func value() -> int { return 1; }\n"));
    ASSERT(write_text_file(
        barrel_path,
        "export func sourceNamespace() -> int { return 2; }\n"
        "export * as sourceNamespace from \"./source\";\n"));

    Arena* arena = arena_create(4 * static_cast<size_t>(1024) * 1024);
    VJModuleResolverConfig const config = {nullptr, 0, nullptr, temp_dir, true, true};
    VJModuleLoader* loader = module_loader_create(arena, &config);
    ASSERT_NOT_NULL(loader);
    ASSERT_NULL(module_loader_load(loader, "./barrel", nullptr));
    ASSERT(strstr(module_loader_get_error(loader),
                  "Conflicting namespace re-export") != nullptr);

    unlink(source_path);
    unlink(barrel_path);
    rmdir(temp_dir);
    arena_destroy(arena);
}

TEST(module_loader_register_cli_module_accepts_project_relative_cli_path_without_project_root) {
    ProjectRelativeCliPathFixture fixture{};
    ASSERT(create_project_relative_cli_path_fixture(&fixture));

    void* semantic_symbols = reinterpret_cast<void*>(0x3344);
    VJModule const* module =
        module_loader_register_cli_module(fixture.loader, "pkg/entry.vj", fixture.ast,
                                          semantic_symbols, nullptr);

    char expected_canonical_path[1024];
    ASSERT(realpath(fixture.module_path, expected_canonical_path) != nullptr);
    assert_cli_entry_path_and_aliases(fixture.loader, module, fixture.ast, semantic_symbols,
                                      expected_canonical_path, "pkg/entry.vj", "pkg/entry.vj");
    destroy_project_relative_cli_path_fixture(fixture);
}

TEST(module_loader_register_cli_module_finalizes_exports_and_symbols) {
    Arena* arena = arena_create(16384);
    ASSERT_NOT_NULL(arena);

    VJModuleResolverConfig const config = {.search_paths = nullptr,
                                           .search_path_count = 0,
                                           .std_lib_path = nullptr,
                                           .project_root = "/project",
                                           .allow_relative = true,
                                           .allow_absolute = true};

    VJModuleLoader* loader = module_loader_create(arena, &config);
    ASSERT_NOT_NULL(loader);

    ASTProgram* ast = parse_program(arena, "export func exportedValue() -> int {\n    return 1\n}\n");
    ASSERT_NOT_NULL(ast);

    void* semantic_symbols = reinterpret_cast<void*>(0x5678);
    VJModule* module = module_loader_register_cli_module(loader, "/project/entry.vj", ast,
                                                         semantic_symbols, nullptr);
    ASSERT_NOT_NULL(module);
    ASSERT_EQ(module->status, MODULE_STATUS_LOADED);
    ASSERT_EQ(module->compile_phase, MODULE_COMPILE_PHASE_FINALIZED);
    ASSERT_EQ(module->export_count, 1);
    ASSERT(module->symbol_count >= 1);

    VJModuleSymbol const* exported_symbol = module_get_symbol(module, "exportedValue", 13);
    ASSERT_NOT_NULL(exported_symbol);
    ASSERT_NOT_NULL(exported_symbol->declaration);

    arena_destroy(arena);
}

TEST(module_loader_register_cli_module_replaces_ready_cached_entry_with_current_cli_state) {
    Arena* arena = arena_create(8192);
    ASSERT_NOT_NULL(arena);
    CliEntryIdentityFixture fixture{};
    ASSERT(create_cli_entry_identity_fixture(arena, &fixture));
    ASSERT_EQ(fixture.registered, fixture.imported);
    ASSERT_EQ(fixture.registered->semantic_symbol_table, fixture.cli_symbols);
    ASSERT_EQ(fixture.registered->ast, fixture.cli_ast);
    ASSERT_STR_EQ(module_loader_get_cli_entry_path(fixture.loader, fixture.cli_ast,
                                                   fixture.cli_symbols),
                  "/project/shared.vj");
    ASSERT_NULL(module_loader_get_cli_entry_path(fixture.loader, fixture.imported_ast,
                                                 fixture.imported_symbols));
    ASSERT_EQ(fixture.loader->cache->module_count, 1);

    arena_destroy(arena);
}

TEST(module_loader_tracks_cli_entry_identity_separately_from_cached_module_state) {
    Arena* arena = arena_create(8192);
    ASSERT_NOT_NULL(arena);
    CliEntryIdentityFixture fixture{};
    ASSERT(create_cli_entry_identity_fixture(arena, &fixture));
    ASSERT_EQ(fixture.registered, fixture.imported);
    ASSERT_EQ(fixture.registered->ast, fixture.cli_ast);
    ASSERT_EQ(fixture.registered->semantic_symbol_table, fixture.cli_symbols);
    ASSERT_STR_EQ(module_loader_get_cli_entry_path(fixture.loader, fixture.cli_ast,
                                                   fixture.cli_symbols),
                  "/project/shared.vj");
    ASSERT_NULL(module_loader_get_cli_entry_path(fixture.loader, fixture.imported_ast,
                                                 fixture.imported_symbols));

    arena_destroy(arena);
}

TEST(module_loader_register_cli_module_replaces_prefinalized_cached_entry_with_current_cli_state) {
    Arena* arena = arena_create(16384);
    ASSERT_NOT_NULL(arena);
    CliReplacementFixture fixture{};
    ASSERT(create_cli_replacement_fixture(arena, &fixture, MODULE_STATUS_LOADED,
                                           MODULE_COMPILE_PHASE_SEMANTIC_BOUND, false, false,
                                           nullptr, 2));
    VJModule* registered =
        module_loader_register_cli_module(fixture.loader, "/project/entry.vj", fixture.cli_ast,
                                          fixture.cli_symbols, nullptr);
    assert_clean_cli_replacement(fixture, registered, "freshValue", 10);
    ASSERT_NULL(module_get_symbol(registered, "staleValue", 10));

    arena_destroy(arena);
}

TEST(module_loader_register_cli_module_replaces_errored_cached_entry_with_current_cli_state) {
    Arena* arena = arena_create(16384);
    ASSERT_NOT_NULL(arena);
    CliReplacementFixture fixture{};
    ASSERT(create_cli_replacement_fixture(arena, &fixture, MODULE_STATUS_ERROR,
                                           MODULE_COMPILE_PHASE_SEMANTIC_BOUND, false, false,
                                           "stale semantic error", 2));
    VJModule* registered =
        module_loader_register_cli_module(fixture.loader, "/project/entry.vj", fixture.cli_ast,
                                          fixture.cli_symbols, nullptr);
    assert_clean_cli_replacement(fixture, registered, "freshValue", 10);
    ASSERT_NULL(module_get_symbol(registered, "staleValue", 10));

    arena_destroy(arena);
}

TEST(module_loader_register_cli_module_same_owner_errored_entry_rebuilds_clean_ready_state) {
    Arena* arena = arena_create(16384);
    ASSERT_NOT_NULL(arena);
    CliReplacementFixture fixture{};
    ASSERT(create_cli_replacement_fixture(arena, &fixture, MODULE_STATUS_ERROR,
                                           MODULE_COMPILE_PHASE_SEMANTIC_BOUND, true, true,
                                           "stale semantic error", 2));
    VJModule* registered = module_loader_register_cli_module(
        fixture.loader, "/project/entry.vj", fixture.cli_ast, fixture.cli_symbols, nullptr);
    assert_clean_cli_replacement(fixture, registered, "freshValue", 10);

    arena_destroy(arena);
}

TEST(module_loader_register_cli_module_same_owner_parsed_entry_rebuilds_clean_ready_state) {
    Arena* arena = arena_create(16384);
    ASSERT_NOT_NULL(arena);
    CliReplacementFixture fixture{};
    ASSERT(create_cli_replacement_fixture(arena, &fixture, MODULE_STATUS_LOADED,
                                           MODULE_COMPILE_PHASE_PARSED, true, true,
                                           "stale parse-bound residue", 3));
    VJModule* registered = module_loader_register_cli_module(
        fixture.loader, "/project/entry.vj", fixture.cli_ast, fixture.cli_symbols, nullptr);
    assert_clean_cli_replacement(fixture, registered, "freshValue", 10);
    ASSERT_NULL(registered->error_message);

    arena_destroy(arena);
}

TEST(module_loader_register_cli_module_restores_missing_symbol_table_before_ready_transition) {
    Arena* arena = arena_create(16384);
    ASSERT_NOT_NULL(arena);
    MissingSymbolTableFixture fixture{};
    ASSERT(create_missing_symbol_table_fixture(arena, &fixture));
    VJModule* registered = module_loader_register_cli_module(
        fixture.loader, "/project/entry.vj", fixture.cli_ast, fixture.cli_symbols, nullptr);
    ASSERT_NOT_NULL(registered);
    ASSERT_EQ(registered, fixture.stale);
    ASSERT_EQ(registered->status, MODULE_STATUS_LOADED);
    ASSERT_EQ(registered->compile_phase, MODULE_COMPILE_PHASE_FINALIZED);
    ASSERT_NOT_NULL(registered->symbol_table);
    ASSERT_NOT_NULL(module_get_symbol(registered, "freshValue", 10));
    ASSERT_NULL(module_loader_get_error(fixture.loader));

    arena_destroy(arena);
}

TEST(module_loader_register_cli_module_failure_keeps_previous_cli_identity) {
    Arena* arena = arena_create(16384);
    ASSERT_NOT_NULL(arena);
    LoadingCliFailureFixture fixture{};
    ASSERT(create_loading_cli_failure_fixture(arena, &fixture));
    ASSERT_STR_EQ(module_loader_get_cli_entry_path(fixture.loader, fixture.ready_ast,
                                                   fixture.ready_symbols),
                  "/project/ready.vj");
    ASSERT_NULL(
        module_loader_register_cli_module(fixture.loader, "/project/loading.vj", fixture.failed_ast,
                                          fixture.failed_symbols, nullptr));
    ASSERT_STR_EQ(module_loader_get_error(fixture.loader),
                  "Cannot register module while it is still loading");
    ASSERT_STR_EQ(module_loader_get_cli_entry_path(fixture.loader, fixture.ready_ast,
                                                   fixture.ready_symbols),
                  "/project/ready.vj");
    ASSERT_NULL(module_loader_get_cli_entry_path(fixture.loader, fixture.failed_ast,
                                                 fixture.failed_symbols));

    arena_destroy(arena);
}

TEST(module_loader_collect_ready_modules_filters_incomplete_entries) {
    Arena* arena = arena_create(16384);
    ASSERT_NOT_NULL(arena);
    VJModuleLoader* loader = create_project_module_loader(arena);
    ASSERT_NOT_NULL(loader);
    VJModule const* ready = register_empty_module_fixture(
        loader, arena, "/project/ready.vj", reinterpret_cast<void*>(0x1234));
    ASSERT_NOT_NULL(ready);

    ASSERT(add_incomplete_module_entries(loader, arena));

    VJModule* ready_modules[8] = {nullptr};
    size_t const ready_count = module_loader_collect_ready_modules(loader, ready_modules, 8);
    ASSERT_EQ(ready_count, 1);
    ASSERT_EQ(ready_modules[0], ready);

    arena_destroy(arena);
}

TEST(module_loader_collect_ready_modules_sorts_by_canonical_path) {
    Arena* arena = arena_create(16384);
    ASSERT_NOT_NULL(arena);
    VJModuleLoader* loader = create_project_module_loader(arena);
    ASSERT_NOT_NULL(loader);
    VJModule const* zeta = register_empty_module_fixture(
        loader, arena, "/project/zeta.vj", reinterpret_cast<void*>(0x1111));
    VJModule const* alpha = register_empty_module_fixture(
        loader, arena, "/project/alpha.vj", reinterpret_cast<void*>(0x2222));
    VJModule const* middle = register_empty_module_fixture(
        loader, arena, "/project/middle.vj", reinterpret_cast<void*>(0x3333));
    ASSERT_NOT_NULL(zeta);
    ASSERT_NOT_NULL(alpha);
    ASSERT_NOT_NULL(middle);

    VJModule* ready_modules[8] = {nullptr};
    size_t const ready_count = module_loader_collect_ready_modules(loader, ready_modules, 8);
    ASSERT_EQ(ready_count, 3);
    ASSERT_EQ(ready_modules[0], alpha);
    ASSERT_EQ(ready_modules[1], middle);
    ASSERT_EQ(ready_modules[2], zeta);

    arena_destroy(arena);
}

TEST(module_loader_get_ready_module_rejects_error_and_prefinalized_entries) {
    Arena* arena = arena_create(16384);
    ASSERT_NOT_NULL(arena);
    VJModuleLoader* loader = create_project_module_loader(arena);
    ASSERT_NOT_NULL(loader);
    VJModule const* ready = register_empty_module_fixture(
        loader, arena, "/project/ready.vj", reinterpret_cast<void*>(0x1234));
    ASSERT_NOT_NULL(ready);
    ASSERT(add_incomplete_module_entries(loader, arena));

    ASSERT_EQ(module_loader_get_ready_module(loader, "/project/ready.vj"), ready);
    ASSERT_NULL(module_loader_get_ready_module(loader, "/project/errored.vj"));
    ASSERT_NULL(module_loader_get_ready_module(loader, "/project/prefinalized.vj"));
    ASSERT_NULL(module_loader_get_ready_module(loader, "/project/semantic_no_ir.vj"));

    arena_destroy(arena);
}

struct OwnershipAccessorFixture {
    VJModuleLoader* loader;
    VJModule const* ready;
    VJModule* errored;
    VJModule* prefinalized;
    VJModule* semantic_ready_no_ir;
    VJModule* loading;
    void* ready_symbols;
};

static VJModule* create_module_state_fixture(Arena* arena, const char* name, const char* path,
                                              VJModuleStatus status, VJModuleCompilePhase phase,
                                              void* semantic_symbols, bool with_ast) {
    if (arena == nullptr || name == nullptr || path == nullptr) {
        return nullptr;
    }
    VJModule* module = module_create(arena, name, strlen(name), path, strlen(path));
    if (module == nullptr) {
        return nullptr;
    }
    module->resolved_path = const_cast<char*>(path);
    module->resolved_path_length = strlen(path);
    if (with_ast) {
        module->ast = static_cast<ASTProgram*>(arena_alloc(arena, sizeof(ASTProgram)));
        if (module->ast == nullptr) {
            return nullptr;
        }
        memset(module->ast, 0, sizeof(ASTProgram));
    }
    module->semantic_symbol_table = semantic_symbols;
    module->status = status;
    module->compile_phase = phase;
    return module;
}

static bool create_ownership_accessor_fixture(Arena* arena, OwnershipAccessorFixture* fixture) {
    if (arena == nullptr || fixture == nullptr) {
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

    fixture->ready_symbols = reinterpret_cast<void*>(0x1234);
    ASTProgram* ready_ast = static_cast<ASTProgram*>(arena_alloc(arena, sizeof(ASTProgram)));
    if (ready_ast == nullptr) {
        return false;
    }
    memset(ready_ast, 0, sizeof(ASTProgram));
    fixture->ready = module_loader_register_cli_module(
        fixture->loader, "/project/ready.vj", ready_ast, fixture->ready_symbols, nullptr);
    fixture->errored = create_module_state_fixture(
        arena, "errored", "/project/errored.vj", MODULE_STATUS_ERROR,
        MODULE_COMPILE_PHASE_SEMANTIC_BOUND, reinterpret_cast<void*>(0x9999), true);
    fixture->prefinalized = create_module_state_fixture(
        arena, "prefinalized", "/project/prefinalized.vj", MODULE_STATUS_LOADED,
        MODULE_COMPILE_PHASE_SEMANTIC_BOUND, reinterpret_cast<void*>(0x5678), true);
    fixture->semantic_ready_no_ir = create_module_state_fixture(
        arena, "semantic_no_ir", "/project/semantic_no_ir.vj", MODULE_STATUS_LOADED,
        MODULE_COMPILE_PHASE_FINALIZED, reinterpret_cast<void*>(0x2468), true);
    fixture->loading = create_module_state_fixture(
        arena, "loading", "/project/loading.vj", MODULE_STATUS_LOADING,
        MODULE_COMPILE_PHASE_NONE, nullptr, false);
    if (fixture->ready == nullptr || fixture->errored == nullptr || fixture->prefinalized == nullptr ||
        fixture->semantic_ready_no_ir == nullptr || fixture->loading == nullptr) {
        return false;
    }
    fixture->errored->error_message = "stale semantic failure";
    fixture->semantic_ready_no_ir->symbol_table = nullptr;
    module_cache_add(fixture->loader->cache, fixture->errored);
    module_cache_add(fixture->loader->cache, fixture->prefinalized);
    module_cache_add(fixture->loader->cache, fixture->semantic_ready_no_ir);
    module_cache_add(fixture->loader->cache, fixture->loading);
    return true;
}

static bool ready_ownership_accessors_are_correct(const OwnershipAccessorFixture& fixture) {
    return module_is_ready_for_semantic_reuse(fixture.ready) &&
           module_get_semantic_symbols_for_reuse(fixture.ready) == fixture.ready_symbols &&
           module_is_ready_for_ir_reuse(fixture.ready) &&
           module_get_ast_for_reuse(fixture.ready) == fixture.ready->ast &&
           module_get_ir_symbol_table_for_reuse(fixture.ready) == fixture.ready->symbol_table &&
           module_get_loader_owned_error(fixture.ready) == nullptr &&
           module_get_ownership_state(fixture.ready) == MODULE_OWNERSHIP_STATE_FINALIZED_IR_READY;
}

static bool errored_ownership_accessors_are_correct(const OwnershipAccessorFixture& fixture) {
    return !module_is_ready_for_semantic_reuse(fixture.errored) &&
           module_get_semantic_symbols_for_reuse(fixture.errored) == nullptr &&
           !module_is_ready_for_ir_reuse(fixture.errored) &&
           module_get_ast_for_reuse(fixture.errored) == nullptr &&
           module_get_ir_symbol_table_for_reuse(fixture.errored) == nullptr &&
           strcmp(module_get_loader_owned_error(fixture.errored), "stale semantic failure") == 0 &&
           module_get_ownership_state(fixture.errored) == MODULE_OWNERSHIP_STATE_ERROR;
}

static bool prefinalized_ownership_accessors_are_correct(const OwnershipAccessorFixture& fixture) {
    return !module_is_ready_for_semantic_reuse(fixture.prefinalized) &&
           module_get_semantic_symbols_for_reuse(fixture.prefinalized) == nullptr &&
           !module_is_ready_for_ir_reuse(fixture.prefinalized) &&
           module_get_ast_for_reuse(fixture.prefinalized) == nullptr &&
           module_get_ir_symbol_table_for_reuse(fixture.prefinalized) == nullptr &&
           module_get_loader_owned_error(fixture.prefinalized) == nullptr &&
           module_get_ownership_state(fixture.prefinalized) == MODULE_OWNERSHIP_STATE_SEMANTIC_BOUND;
}

static bool semantic_ready_ownership_accessors_are_correct(const OwnershipAccessorFixture& fixture) {
    return module_is_ready_for_semantic_reuse(fixture.semantic_ready_no_ir) &&
           module_get_semantic_symbols_for_reuse(fixture.semantic_ready_no_ir) ==
               fixture.semantic_ready_no_ir->semantic_symbol_table &&
           !module_is_ready_for_ir_reuse(fixture.semantic_ready_no_ir) &&
           module_get_ast_for_reuse(fixture.semantic_ready_no_ir) == nullptr &&
           module_get_ir_symbol_table_for_reuse(fixture.semantic_ready_no_ir) == nullptr &&
           module_get_loader_owned_error(fixture.semantic_ready_no_ir) == nullptr &&
           module_get_ownership_state(fixture.semantic_ready_no_ir) ==
               MODULE_OWNERSHIP_STATE_FINALIZED_SEMANTIC_READY;
}

static bool loading_ownership_accessors_are_correct(const OwnershipAccessorFixture& fixture) {
    return !module_is_ready_for_semantic_reuse(fixture.loading) &&
           module_get_semantic_symbols_for_reuse(fixture.loading) == nullptr &&
           !module_is_ready_for_ir_reuse(fixture.loading) &&
           module_get_ast_for_reuse(fixture.loading) == nullptr &&
           module_get_ir_symbol_table_for_reuse(fixture.loading) == nullptr &&
           module_get_loader_owned_error(fixture.loading) == nullptr &&
           module_get_ownership_state(fixture.loading) == MODULE_OWNERSHIP_STATE_LOADING;
}

TEST(module_loader_explicit_ownership_accessors_follow_ready_and_error_state) {
    Arena* arena = arena_create(16384);
    ASSERT_NOT_NULL(arena);

    OwnershipAccessorFixture fixture{};
    ASSERT(create_ownership_accessor_fixture(arena, &fixture));
    ASSERT(ready_ownership_accessors_are_correct(fixture));
    ASSERT(errored_ownership_accessors_are_correct(fixture));
    ASSERT(prefinalized_ownership_accessors_are_correct(fixture));
    ASSERT(semantic_ready_ownership_accessors_are_correct(fixture));
    ASSERT(loading_ownership_accessors_are_correct(fixture));

    arena_destroy(arena);
}

TEST(module_loader_load_reloads_prefinalized_cached_entry_through_canonical_source_lane) {
    Arena* arena = arena_create(16384);
    ASSERT_NOT_NULL(arena);

    char temp_dir[1024];
    ASSERT(make_temp_dir(temp_dir, sizeof(temp_dir)));

    char module_path[1024];
    snprintf(module_path, sizeof(module_path), "%s/prefinalized.vj", temp_dir);
    ASSERT(write_text_file(module_path, "export func recoveredValue() -> int {\n    return 7\n}\n"));

    VJModuleResolverConfig const config = {.search_paths = nullptr,
                                           .search_path_count = 0,
                                           .std_lib_path = nullptr,
                                           .project_root = temp_dir,
                                           .allow_relative = true,
                                           .allow_absolute = true};

    VJModuleLoader* loader = module_loader_create(arena, &config);
    ASSERT_NOT_NULL(loader);

    VJModule* prefinalized =
        module_create(arena, "prefinalized", 12, module_path, strlen(module_path));
    ASSERT_NOT_NULL(prefinalized);
    prefinalized->resolved_path = module_path;
    prefinalized->resolved_path_length = strlen(prefinalized->resolved_path);
    prefinalized->ast = static_cast<ASTProgram*>(arena_alloc(arena, sizeof(ASTProgram)));
    ASSERT_NOT_NULL(prefinalized->ast);
    memset(prefinalized->ast, 0, sizeof(ASTProgram));
    prefinalized->semantic_symbol_table = reinterpret_cast<void*>(0x5678);
    prefinalized->status = MODULE_STATUS_LOADED;
    prefinalized->compile_phase = MODULE_COMPILE_PHASE_SEMANTIC_BOUND;
    module_cache_add(loader->cache, prefinalized);

    VJModule* reloaded = module_loader_load(loader, module_path, nullptr);
    ASSERT(reloaded_module_is_ready(loader, module_path, reloaded, prefinalized,
                                    "recoveredValue", false));

    arena_destroy(arena);
}

TEST(module_loader_load_reloads_errored_cached_entry_through_canonical_source_lane) {
    Arena* arena = arena_create(16384);
    ASSERT_NOT_NULL(arena);

    char temp_dir[1024];
    ASSERT(make_temp_dir(temp_dir, sizeof(temp_dir)));

    char module_path[1024];
    snprintf(module_path, sizeof(module_path), "%s/recovered_error.vj", temp_dir);
    ASSERT(write_text_file(module_path, "export func recoveredValue() -> int {\n    return 11\n}\n"));

    VJModuleResolverConfig const config = {.search_paths = nullptr,
                                           .search_path_count = 0,
                                           .std_lib_path = nullptr,
                                           .project_root = temp_dir,
                                           .allow_relative = true,
                                           .allow_absolute = true};

    VJModuleLoader* loader = module_loader_create(arena, &config);
    ASSERT_NOT_NULL(loader);

    VJModule* errored = create_errored_module_fixture(
        arena, "recovered_error", module_path, reinterpret_cast<void*>(0x5678),
        "stale semantic failure", true);
    ASSERT_NOT_NULL(errored);
    module_cache_add(loader->cache, errored);

    VJModule* reloaded = module_loader_load(loader, module_path, nullptr);
    ASSERT(reloaded_module_is_ready(loader, module_path, reloaded, errored,
                                    "recoveredValue", true));

    arena_destroy(arena);
}

[[maybe_unused]] TEST(module_loader_load_keeps_cached_import_error_for_non_top_level_importers) {
    Arena* arena = arena_create(16384);
    ASSERT_NOT_NULL(arena);

    char temp_dir[1024];
    char module_path[1024];
    char importer_path[1024];
    ASSERT(create_import_error_fixture_files(temp_dir, sizeof(temp_dir), module_path,
                                             sizeof(module_path), importer_path,
                                             sizeof(importer_path)));

    VJModuleLoader* loader = create_project_module_loader(arena, temp_dir);
    ASSERT_NOT_NULL(loader);

    VJModule* errored =
        module_create(arena, "recovered_error", 15, module_path, strlen(module_path));
    ASSERT_NOT_NULL(errored);
    errored->resolved_path = module_path;
    errored->resolved_path_length = strlen(errored->resolved_path);
    errored->ast = static_cast<ASTProgram*>(arena_alloc(arena, sizeof(ASTProgram)));
    ASSERT_NOT_NULL(errored->ast);
    memset(errored->ast, 0, sizeof(ASTProgram));
    errored->semantic_symbol_table = reinterpret_cast<void*>(0x5678);
    errored->status = MODULE_STATUS_ERROR;
    errored->compile_phase = MODULE_COMPILE_PHASE_SEMANTIC_BOUND;
    errored->error_message = "stale semantic failure";
    module_cache_add(loader->cache, errored);

    VJModule const* imported = module_loader_load(loader, module_path, importer_path);
    ASSERT_NULL(imported);
    ASSERT_EQ(module_loader_get_cached(loader, module_path), errored);
    ASSERT_STR_EQ(module_loader_get_error(loader), "stale semantic failure");

    arena_destroy(arena);
}

TEST(module_loader_load_source_finalizes_large_simple_module) {
    Arena* arena = arena_create(16384);
    ASSERT_NOT_NULL(arena);

    VJModuleResolverConfig const config = {.search_paths = nullptr,
                                           .search_path_count = 0,
                                           .std_lib_path = nullptr,
                                           .project_root = "/project",
                                           .allow_relative = true,
                                           .allow_absolute = true};

    VJModuleLoader* loader = module_loader_create(arena, &config);
    ASSERT_NOT_NULL(loader);

    std::string const source = make_padded_module_source(24000);

    VJModule* module =
        module_loader_load_source(loader, source.c_str(), source.size(), "/project/padded.vj");
    if (module == nullptr) {
        printf("FAILED\n");
        tests_failed++;
        module_loader_free(loader);
        arena_destroy(arena);
        return;
    }
    ASSERT_EQ(module->status, MODULE_STATUS_LOADED);
    ASSERT_EQ(module->compile_phase, MODULE_COMPILE_PHASE_FINALIZED);
    ASSERT_NOT_NULL(module->ast);
    ASSERT_NOT_NULL(module->semantic_symbol_table);
    ASSERT_NOT_NULL(module_get_symbol(module, "paddedValue", 11));
    ASSERT_NULL(module_loader_get_error(loader));

    arena_destroy(arena);
}

TEST(module_loader_load_source_reuses_canonical_cache_owner_for_same_path) {
    Arena* arena = arena_create(16384);
    ASSERT_NOT_NULL(arena);

    VJModuleResolverConfig const config = {.search_paths = nullptr,
                                           .search_path_count = 0,
                                           .std_lib_path = nullptr,
                                           .project_root = "/project",
                                           .allow_relative = true,
                                           .allow_absolute = true};

    VJModuleLoader* loader = module_loader_create(arena, &config);
    ASSERT_NOT_NULL(loader);

    const char* first_source = "export func firstValue() -> int {\n    return 1\n}\n";
    const char* second_source = "export func secondValue() -> int {\n    return 2\n}\n";

    VJModule const* first =
        module_loader_load_source(loader, first_source, strlen(first_source), "/project/reload.vj");
    ASSERT_NOT_NULL(first);
    ASSERT_EQ(first->status, MODULE_STATUS_LOADED);
    ASSERT_EQ(first->compile_phase, MODULE_COMPILE_PHASE_FINALIZED);

    VJModule* second = module_loader_load_source(loader, second_source, strlen(second_source),
                                                 "/project/reload.vj");
    ASSERT(source_reload_preserves_only_current_module(
        loader, "/project/reload.vj", first, second, "secondValue", "firstValue"));

    arena_destroy(arena);
}

TEST(module_loader_accepts_empty_source_file) {
    char temp_dir[PATH_MAX];
    ASSERT(make_temp_dir(temp_dir, sizeof(temp_dir)));
    char path[PATH_MAX];
    snprintf(path, sizeof(path), "%s/empty.vj", temp_dir);
    ASSERT(write_text_file(path, ""));
    Arena* arena = arena_create(16384);
    ASSERT_NOT_NULL(arena);
    VJModuleResolverConfig const config = {.search_paths = nullptr,
                                           .search_path_count = 0,
                                           .std_lib_path = nullptr,
                                           .project_root = temp_dir,
                                           .allow_relative = true,
                                           .allow_absolute = true};
    VJModuleLoader* loader = module_loader_create(arena, &config);
    ASSERT_NOT_NULL(loader);
    VJModule* module = module_loader_load(loader, path, nullptr);
    ASSERT_NOT_NULL(module);
    ASSERT_EQ(module->status, MODULE_STATUS_LOADED);
    unlink(path);
    rmdir(temp_dir);
    arena_destroy(arena);
}

TEST(module_loader_reload_replaces_only_the_changed_module) {
    char temp_dir[PATH_MAX];
    ASSERT(make_temp_dir(temp_dir, sizeof(temp_dir)));

    char module_path[PATH_MAX];
    snprintf(module_path, sizeof(module_path), "%s/reload_target.vj", temp_dir);
    ASSERT(write_text_file(module_path,
                           "export func firstValue() -> int {\n    return 1\n}\n"));

    Arena* arena = arena_create(16384);
    ASSERT_NOT_NULL(arena);
    VJModuleResolverConfig const config = {.search_paths = nullptr,
                                           .search_path_count = 0,
                                           .std_lib_path = nullptr,
                                           .project_root = temp_dir,
                                           .allow_relative = true,
                                           .allow_absolute = true};
    VJModuleLoader* loader = module_loader_create(arena, &config);
    ASSERT_NOT_NULL(loader);

    VJModule* first = module_loader_load(loader, module_path, nullptr);
    ASSERT_NOT_NULL(first);
    ASSERT_NOT_NULL(module_get_symbol(first, "firstValue", 10));

    ASSERT(write_text_file(module_path,
                           "export func secondValue() -> int {\n    return 2\n}\n"));
    VJModule* second = module_loader_reload(loader, module_path);
    ASSERT(source_reload_preserves_only_current_module(
        loader, module_path, first, second, "secondValue", "firstValue"));

    unlink(module_path);
    rmdir(temp_dir);
    arena_destroy(arena);
}

TEST(module_loader_load_source_clears_stale_loader_error_after_successful_reload) {
    Arena* arena = arena_create(16384);
    ASSERT_NOT_NULL(arena);

    VJModuleResolverConfig const config = {.search_paths = nullptr,
                                           .search_path_count = 0,
                                           .std_lib_path = nullptr,
                                           .project_root = "/project",
                                           .allow_relative = true,
                                           .allow_absolute = true};

    VJModuleLoader* loader = module_loader_create(arena, &config);
    ASSERT_NOT_NULL(loader);

    const char* broken_source =
        "export func brokenValue() -> int {\n"
        "    return 19\n";
    ASSERT_NULL(module_loader_load_source(loader, broken_source, strlen(broken_source),
                                          "/project/recover_error.vj"));
    ASSERT_NOT_NULL(module_loader_get_error(loader));

    const char* recovered_source =
        "export func recoveredValue() -> int {\n"
        "    return 19\n"
        "}\n";
    VJModule* recovered =
        module_loader_load_source(loader, recovered_source, strlen(recovered_source),
                                  "/project/recover_error.vj");
    ASSERT_NOT_NULL(recovered);
    ASSERT_EQ(recovered->status, MODULE_STATUS_LOADED);
    ASSERT_EQ(recovered->compile_phase, MODULE_COMPILE_PHASE_FINALIZED);
    ASSERT_EQ(module_loader_get_cached(loader, "/project/recover_error.vj"), recovered);
    ASSERT_NOT_NULL(module_get_symbol(recovered, "recoveredValue", 14));
    ASSERT_NULL(module_loader_get_error(loader));

    arena_destroy(arena);
}

static void assert_reloaded_cli_identity(VJModuleLoader* loader, VJModule const* cli_module,
                                         ASTProgram* cli_ast, void* cli_symbols,
                                         VJModule* reloaded) {
    ASSERT_EQ(reloaded->status, MODULE_STATUS_LOADED);
    ASSERT_EQ(reloaded->compile_phase, MODULE_COMPILE_PHASE_FINALIZED);
    ASSERT(reloaded != cli_module);
    ASSERT_EQ(module_loader_get_cached(loader, "/project/entry.vj"), reloaded);
    ASSERT_NULL(module_loader_get_cli_entry_path(loader, cli_ast, cli_symbols));
    ASSERT_NOT_NULL(module_get_symbol(reloaded, "loaderValue", 11));
    ASSERT_NULL(module_get_symbol(reloaded, "cliValue", 8));
}

TEST(module_loader_load_source_replacement_invalidates_stale_cli_identity) {
    Arena* arena = arena_create(16384);
    ASSERT_NOT_NULL(arena);

    VJModuleResolverConfig const config = {.search_paths = nullptr,
                                           .search_path_count = 0,
                                           .std_lib_path = nullptr,
                                           .project_root = "/project",
                                           .allow_relative = true,
                                           .allow_absolute = true};

    VJModuleLoader* loader = module_loader_create(arena, &config);
    ASSERT_NOT_NULL(loader);

    ASTProgram* cli_ast =
        parse_program(arena, "export func cliValue() -> int {\n    return 1\n}\n");
    ASSERT_NOT_NULL(cli_ast);
    void* cli_symbols = reinterpret_cast<void*>(0x4242);
    VJModule const* cli_module =
        module_loader_register_cli_module(loader, "/project/entry.vj", cli_ast, cli_symbols, nullptr);
    ASSERT_NOT_NULL(cli_module);
    ASSERT_STR_EQ(module_loader_get_cli_entry_path(loader, cli_ast, cli_symbols),
                  "/project/entry.vj");

    const char* reloaded_source =
        "export func loaderValue() -> int {\n"
        "    return 2\n"
        "}\n";
    VJModule* reloaded =
        module_loader_load_source(loader, reloaded_source, strlen(reloaded_source),
                                  "/project/entry.vj");
    ASSERT_NOT_NULL(reloaded);
    assert_reloaded_cli_identity(loader, cli_module, cli_ast, cli_symbols, reloaded);

    arena_destroy(arena);
}

TEST(module_loader_load_source_parse_failure_invalidates_stale_cli_identity) {
    Arena* arena = arena_create(16384);
    ASSERT_NOT_NULL(arena);

    VJModuleLoader* loader = create_project_module_loader(arena);
    ASSERT_NOT_NULL(loader);

    void* cli_symbols = reinterpret_cast<void*>(0x5353);
    const char* cli_source = "export func cliValue() -> int {\n    return 1\n}\n";
    VJModule const* cli_module = register_cli_entry_fixture(
        loader, arena, "/project/entry.vj", cli_source, cli_symbols);
    ASSERT_NOT_NULL(cli_module);
    ASTProgram* cli_ast = cli_module->ast;
    ASSERT_STR_EQ(module_loader_get_cli_entry_path(loader, cli_ast, cli_symbols),
                  "/project/entry.vj");

    const char* broken_source =
        "export func brokenValue() -> int {\n"
        "    return 2\n";
    ASSERT_NULL(module_loader_load_source(loader, broken_source, strlen(broken_source),
                                          "/project/entry.vj"));
    ASSERT_NOT_NULL(module_loader_get_error(loader));

    VJModule const* cached = module_loader_get_cached(loader, "/project/entry.vj");
    ASSERT_NOT_NULL(cached);
    ASSERT_EQ(cached->status, MODULE_STATUS_ERROR);
    ASSERT_EQ(cached->compile_phase, MODULE_COMPILE_PHASE_NONE);
    ASSERT_NULL(module_loader_get_cli_entry_path(loader, cli_ast, cli_symbols));

    arena_destroy(arena);
}

TEST(module_loader_load_source_records_parse_failure_before_parse_bound_phase) {
    Arena* arena = arena_create(16384);
    ASSERT_NOT_NULL(arena);

    VJModuleResolverConfig const config = {.search_paths = nullptr,
                                           .search_path_count = 0,
                                           .std_lib_path = nullptr,
                                           .project_root = "/project",
                                           .allow_relative = true,
                                           .allow_absolute = true};

    VJModuleLoader* loader = module_loader_create(arena, &config);
    ASSERT_NOT_NULL(loader);

    const char* broken_source =
        "export func brokenValue() -> int {\n"
        "    return 19\n";
    ASSERT_NULL(module_loader_load_source(loader, broken_source, strlen(broken_source),
                                          "/project/parse_error_state.vj"));

    VJModule const* cached = module_loader_get_cached(loader, "/project/parse_error_state.vj");
    ASSERT_NOT_NULL(cached);
    ASSERT_EQ(cached->status, MODULE_STATUS_ERROR);
    ASSERT_EQ(cached->compile_phase, MODULE_COMPILE_PHASE_NONE);
    ASSERT_NULL(cached->ast);
    ASSERT_NULL(cached->semantic_symbol_table);
    ASSERT_STR_EQ(module_loader_get_error(loader), "Parse error");

    arena_destroy(arena);
}

TEST(module_loader_load_source_records_semantic_failure_after_parse_bound_phase) {
    Arena* arena = arena_create(16384);
    ASSERT_NOT_NULL(arena);

    VJModuleResolverConfig const config = {.search_paths = nullptr,
                                           .search_path_count = 0,
                                           .std_lib_path = nullptr,
                                           .project_root = "/project",
                                           .allow_relative = true,
                                           .allow_absolute = true};

    VJModuleLoader* loader = module_loader_create(arena, &config);
    ASSERT_NOT_NULL(loader);

    const char* semantic_failure_source =
        "export func brokenValue(value: MissingType) -> int {\n"
        "    return 19\n"
        "}\n";
    ASSERT_NULL(module_loader_load_source(loader, semantic_failure_source,
                                          strlen(semantic_failure_source),
                                          "/project/semantic_error_state.vj"));

    VJModule const* cached = module_loader_get_cached(loader, "/project/semantic_error_state.vj");
    ASSERT_NOT_NULL(cached);
    ASSERT_EQ(cached->status, MODULE_STATUS_ERROR);
    ASSERT_EQ(cached->compile_phase, MODULE_COMPILE_PHASE_PARSED);
    ASSERT_NOT_NULL(cached->ast);
    ASSERT_NULL(cached->semantic_symbol_table);
    ASSERT_NOT_NULL(module_loader_get_error(loader));
    ASSERT(strstr(module_loader_get_error(loader), "Undefined parameter type") != nullptr ||
           strstr(module_loader_get_error(loader), "Semantic error") != nullptr);

    arena_destroy(arena);
}

TEST(module_loader_load_rejects_self_import_with_noncached_from_path_variant) {
    Arena* arena = arena_create(16384);
    ASSERT_NOT_NULL(arena);

    char temp_dir[1024];
    ASSERT(make_temp_dir(temp_dir, sizeof(temp_dir)));

    char nested_dir[1024];
    snprintf(nested_dir, sizeof(nested_dir), "%s/sub", temp_dir);
    ASSERT(mkdir(nested_dir, 0700) == 0);

    char entry_path[1024];
    snprintf(entry_path, sizeof(entry_path), "%s/entry.vj", temp_dir);
    ASSERT(write_text_file(entry_path, "export func noop() -> int { return 0; }\n"));

    char noncanonical_from_path[1024];
    snprintf(noncanonical_from_path, sizeof(noncanonical_from_path), "%s/sub/../entry.vj",
             temp_dir);

    VJModuleResolverConfig const config = {.search_paths = nullptr,
                                           .search_path_count = 0,
                                           .std_lib_path = nullptr,
                                           .project_root = temp_dir,
                                           .allow_relative = true,
                                           .allow_absolute = true};

    VJModuleLoader* loader = module_loader_create(arena, &config);
    ASSERT_NOT_NULL(loader);

    ASSERT_NULL(module_loader_load(loader, "./entry", noncanonical_from_path));
    ASSERT_STR_EQ(module_loader_get_error(loader), "Module cannot import itself");

    // Repeating the same identity check must preserve the self-import
    // contract while reusing the loader's canonical-path resolution state.
    ASSERT_NULL(module_loader_load(loader, "./entry", noncanonical_from_path));
    ASSERT_STR_EQ(module_loader_get_error(loader), "Module cannot import itself");

    unlink(entry_path);
    rmdir(nested_dir);
    rmdir(temp_dir);
    arena_destroy(arena);
}

// ============================================================================
// Symbol Table Tests
// ============================================================================

TEST(module_symbol_lookup) {
    Arena* arena = arena_create(8192);
    ASSERT_NOT_NULL(arena);

    VJModule* module = module_create(arena, "test", 4, "test.vj", 7);
    ASSERT_NOT_NULL(module);

    // Add an export
    VJExportSpecifier* specs = static_cast<VJExportSpecifier*>(arena_alloc(arena, sizeof(VJExportSpecifier)));
    specs[0].name = "myFunc";
    specs[0].name_length = 6;
    specs[0].alias = nullptr;
    specs[0].alias_length = 0;

    Location const loc = {1, 1, 0};
    VJExportDecl* exp = export_decl_named_create(arena, specs, 1, loc);
    module_add_export(module, exp, arena);

    // Build symbol table
    module_build_symbol_table(module, arena);

    // Look up symbol
    VJModuleSymbol const* sym = module_get_symbol(module, "myFunc", 6);
    ASSERT_NOT_NULL(sym);
    ASSERT_EQ(sym->name_length, 6);

    // Look up non-existent symbol
    VJModuleSymbol const* not_found = module_get_symbol(module, "notFound", 8);
    ASSERT_NULL(not_found);

    arena_destroy(arena);
}

// ============================================================================
// Main Test Runner
// ============================================================================

static void run_module_creation_tests() {
    RUN_TEST(module_create_basic);
    RUN_TEST(module_create_with_path);
    RUN_TEST(module_canonical_phase_table_covers_loader_and_ir_lifecycle);
    RUN_TEST(module_public_compile_phase_table_aligns_owner_phase_naming);
    RUN_TEST(module_ownership_state_table_covers_legal_transitions_and_fail_closed_reuse);
    RUN_TEST(module_accessor_policy_table_assigns_one_accessor_per_consumer_lane);
}

static void run_module_specifier_tests() {
    RUN_TEST(import_specifier_create);
    RUN_TEST(import_specifier_with_alias);
    RUN_TEST(export_specifier_create);
    RUN_TEST(import_decl_side_effect);
    RUN_TEST(import_decl_named);
    RUN_TEST(export_decl_named);
    RUN_TEST(export_decl_reexport);
    RUN_TEST(export_decl_reexport_as);
}

static void run_module_resolution_tests() {
    RUN_TEST(module_is_stdlib_true);
    RUN_TEST(module_is_stdlib_false);
    RUN_TEST(module_is_relative_path);
    RUN_TEST(module_cache_create);
    RUN_TEST(module_cache_add_get);
}

static void run_module_loader_creation_tests() {
    RUN_TEST(module_loader_create);
    RUN_TEST(module_loader_read_only_view_reuses_ready_cache_without_mutation);
    RUN_TEST(module_loader_parallel_source_hydration_publishes_owned_workers_safely);
    RUN_TEST(module_loader_parallel_source_hydration_waits_for_an_in_flight_owner);
    RUN_TEST(module_loader_register_cli_module_creates_canonical_cache_entry);
    RUN_TEST(module_loader_register_cli_module_normalizes_import_text_against_project_root);
    RUN_TEST(module_loader_std_dot_and_slash_paths_share_canonical_identity);
    RUN_TEST(module_loader_loads_intrinsic_modules_through_the_checked_source_pipeline);
    RUN_TEST(module_loader_preserves_dots_in_absolute_filesystem_directories);
    RUN_TEST(module_loader_resolves_named_all_and_namespace_reexports);
    RUN_TEST(module_loader_rejects_conflicting_export_all_symbols);
    RUN_TEST(module_loader_rejects_circular_reexports);
    RUN_TEST(module_loader_rejects_missing_named_reexport);
    RUN_TEST(module_loader_does_not_reexport_private_dependency_declarations);
}

static void run_module_loader_reexport_tests() {
    RUN_TEST(module_loader_allows_explicit_export_of_private_local_declaration);
    RUN_TEST(module_loader_rejects_named_reexport_alias_collisions);
    RUN_TEST(module_loader_rejects_namespace_reexport_alias_collisions);
    RUN_TEST(module_loader_rejects_missing_local_named_export);
}

static void run_module_loader_state_tests() {
    RUN_TEST(module_loader_register_cli_module_accepts_project_relative_cli_path_without_project_root);
    RUN_TEST(module_loader_register_cli_module_finalizes_exports_and_symbols);
    RUN_TEST(module_loader_register_cli_module_replaces_ready_cached_entry_with_current_cli_state);
    RUN_TEST(module_loader_tracks_cli_entry_identity_separately_from_cached_module_state);
    RUN_TEST(module_loader_register_cli_module_replaces_prefinalized_cached_entry_with_current_cli_state);
    RUN_TEST(module_loader_register_cli_module_replaces_errored_cached_entry_with_current_cli_state);
    RUN_TEST(module_loader_register_cli_module_same_owner_errored_entry_rebuilds_clean_ready_state);
    RUN_TEST(module_loader_register_cli_module_same_owner_parsed_entry_rebuilds_clean_ready_state);
    RUN_TEST(module_loader_register_cli_module_restores_missing_symbol_table_before_ready_transition);
    RUN_TEST(module_loader_register_cli_module_failure_keeps_previous_cli_identity);
    RUN_TEST(module_loader_collect_ready_modules_filters_incomplete_entries);
    RUN_TEST(module_loader_collect_ready_modules_sorts_by_canonical_path);
    RUN_TEST(module_loader_get_ready_module_rejects_error_and_prefinalized_entries);
    RUN_TEST(module_loader_explicit_ownership_accessors_follow_ready_and_error_state);
}

static void run_module_loader_reload_tests() {
    RUN_TEST(module_loader_load_reloads_prefinalized_cached_entry_through_canonical_source_lane);
    RUN_TEST(module_loader_load_reloads_errored_cached_entry_through_canonical_source_lane);
    RUN_TEST(module_loader_load_source_finalizes_large_simple_module);
    RUN_TEST(module_loader_load_source_reuses_canonical_cache_owner_for_same_path);
    RUN_TEST(module_loader_accepts_empty_source_file);
    RUN_TEST(module_loader_reload_replaces_only_the_changed_module);
    RUN_TEST(module_loader_load_source_clears_stale_loader_error_after_successful_reload);
    RUN_TEST(module_loader_load_source_replacement_invalidates_stale_cli_identity);
    RUN_TEST(module_loader_load_source_parse_failure_invalidates_stale_cli_identity);
    RUN_TEST(module_loader_load_source_records_parse_failure_before_parse_bound_phase);
    RUN_TEST(module_loader_load_source_records_semantic_failure_after_parse_bound_phase);
    RUN_TEST(module_loader_load_rejects_self_import_with_noncached_from_path_variant);
    RUN_TEST(module_symbol_lookup);
}

TEST(module_loader_bound_definition_owner_uses_checked_graph_identity) {
    Arena* arena = arena_create(8192);
    ASSERT_NOT_NULL(arena);
    VJModuleResolverConfig config = {};
    config.project_root = "/project";
    VJModuleLoader* loader = module_loader_create(arena, &config);
    ASSERT_NOT_NULL(loader);
    int semantic_owner = 1;
    const char* path = "/project/notOnDiskDefinitionOwner.vj";
    VJModule* interface_owner = create_module_state_fixture(
        arena, "interfaceOwner", path, MODULE_STATUS_LOADED, MODULE_COMPILE_PHASE_FINALIZED,
        &semantic_owner, true);
    ASSERT_NOT_NULL(interface_owner);
    interface_owner->semantic_interface_only = true;
    module_cache_add(loader->cache, interface_owner);
    ASSERT_EQ(module_loader_get_definition_owner(loader, path), interface_owner);
    Symbol namespace_symbol = {};
    namespace_symbol.kind = SYMBOL_MODULE;
    namespace_symbol.name = "boundNamespace";
    namespace_symbol.module = interface_owner;
    namespace_symbol.module_path = path;
    const char* namespace_error = "stale error";
    ASSERT_EQ(module_loader_resolve_symbol_owner(
        loader, &namespace_symbol, "/different/importer.vj", &namespace_error), interface_owner);
    ASSERT_NULL(namespace_error);
    Symbol imported = {};
    imported.kind = SYMBOL_FUNCTION;
    imported.name = "aliasValue";
    imported.module_path = path;
    imported.definition_owner = interface_owner;
    const char* owner_error = "stale error";
    ASSERT_EQ(module_loader_resolve_imported_symbol_owner(
        loader, &imported, "/different/importer.vj", &owner_error), interface_owner);
    ASSERT_NULL(owner_error);
    Symbol conflicting = imported;
    conflicting.module_path = "/project/differentDefinitionOwner.vj";
    ASSERT_NULL(module_loader_resolve_imported_symbol_owner(
        loader, &conflicting, nullptr, &owner_error));
    ASSERT_NOT_NULL(owner_error);
    ASSERT(strstr(owner_error, "conflicting definition identity") != nullptr);
    VJModule* missing_owner = create_module_state_fixture(
        arena, "missingOwner", "/project/missingBoundOwner.vj", MODULE_STATUS_LOADED,
        MODULE_COMPILE_PHASE_FINALIZED, &semantic_owner, true);
    ASSERT_NOT_NULL(missing_owner);
    Symbol missing_namespace = namespace_symbol;
    missing_namespace.module = missing_owner;
    missing_namespace.module_path = missing_owner->resolved_path;
    ASSERT_NULL(module_loader_resolve_symbol_owner(
        loader, &missing_namespace, nullptr, &namespace_error));
    ASSERT_NOT_NULL(namespace_error);
    Symbol missing = imported;
    missing.definition_owner = missing_owner;
    missing.module_path = missing_owner->resolved_path;
    ASSERT_NULL(module_loader_resolve_imported_symbol_owner(
        loader, &missing, nullptr, &owner_error));
    ASSERT_NOT_NULL(owner_error);
    VJModule* pending_owner = create_module_state_fixture(
        arena, "pendingOwner", "/project/pendingBoundOwner.vj", MODULE_STATUS_LOADED,
        MODULE_COMPILE_PHASE_SEMANTIC_BOUND, &semantic_owner, true);
    ASSERT_NOT_NULL(pending_owner);
    module_cache_add(loader->cache, pending_owner);
    Symbol pending = imported;
    pending.definition_owner = pending_owner;
    pending.module_path = pending_owner->resolved_path;
    ASSERT_NULL(module_loader_resolve_imported_symbol_owner(
        loader, &pending, nullptr, &owner_error));
    ASSERT_NOT_NULL(owner_error);
    ASSERT_NULL(module_loader_get_definition_owner(loader, "./notOnDiskDefinitionOwner.vj"));
    VJModule* source_owner = create_module_state_fixture(
        arena, "sourceOwner", path, MODULE_STATUS_LOADED, MODULE_COMPILE_PHASE_FINALIZED,
        &semantic_owner, true);
    ASSERT_NOT_NULL(source_owner);
    ASSERT(module_loader_register_source_implementation(loader, source_owner));
    ASSERT_EQ(module_loader_get_definition_owner(loader, path), source_owner);
    ASSERT_EQ(module_loader_resolve_symbol_owner(
        loader, &namespace_symbol, nullptr, &namespace_error), source_owner);
    ASSERT_NULL(namespace_error);
    ASSERT_EQ(module_loader_resolve_imported_symbol_owner(
        loader, &imported, nullptr, &owner_error), source_owner);
    ASSERT_NULL(owner_error);
    VJModuleLoader* view = module_loader_create_read_only_view(loader);
    ASSERT_NOT_NULL(view);
    ASSERT_EQ(module_loader_get_definition_owner(view, path), source_owner);
    ASSERT_EQ(module_loader_resolve_symbol_owner(
        view, &namespace_symbol, nullptr, &namespace_error), source_owner);
    ASSERT_NULL(namespace_error);
    ASSERT_EQ(module_loader_resolve_imported_symbol_owner(
        view, &imported, nullptr, &owner_error), source_owner);
    ASSERT_NULL(owner_error);
    ASSERT_NULL(module_loader_get_definition_owner(view, "/project/missingOwner.vj"));
    module_loader_destroy_read_only_view(view);
    module_loader_free(loader);
    arena_destroy(arena);
}

int main(int argc, char** argv) {
    if (argc == 2 && strcmp(argv[1], "--definition-owner") == 0) {
        RUN_TEST(module_loader_bound_definition_owner_uses_checked_graph_identity);
        return tests_failed > 0 ? 1 : 0;
    }
    printf("\n=== VJ Language Module System Tests ===\n\n");

    RUN_TEST(module_loader_bound_definition_owner_uses_checked_graph_identity);
    run_module_creation_tests();
    run_module_specifier_tests();
    run_module_resolution_tests();
    run_module_loader_creation_tests();
    run_module_loader_reexport_tests();
    run_module_loader_state_tests();
    run_module_loader_reload_tests();

    printf("\n=== Test Results ===\n");
    printf("Total:  %d\n", tests_run);
    printf("Passed: %d\n", tests_passed);
    printf("Failed: %d\n", tests_failed);
    printf("==================\n\n");

    return tests_failed > 0 ? 1 : 0;
}
