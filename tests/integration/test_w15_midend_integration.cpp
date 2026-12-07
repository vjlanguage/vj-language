/**
 * @file test_w15_midend_integration.cpp
 * @brief Week 15 Day 73 — Semantic + IR + Optimizer integration
 */

#include "../test.h"
#include "vj/ast.hpp"
#include "../parser/llstar_test_helpers.h"
#include "vj/ir.hpp"
#include "vj/scope.hpp"
#include "vj/symbol_table.hpp"
#include "vj/semantic_analyzer.hpp"
#include "vj/arena.hpp"
#include "vj/type.hpp"
#include "vj/module.hpp"
#include "../../src/semantic/express_function_effect_contracts.hpp"
#include "../../src/semantic/builtin_contract_types.hpp"
#include "../../src/semantic/string_builtin_contracts.hpp"
#include "../../src/semantic/path_builtin_contracts.hpp"
#include "../../src/semantic/path_function_effect_contracts.hpp"
#include "../../src/semantic/string_function_effect_contracts.hpp"
#include "../../src/semantic/math_function_effect_contracts.hpp"
#include "../../src/semantic/array_function_effect_contracts.hpp"
#include "../../src/semantic/bytes_function_effect_contracts.hpp"
#include "../../src/semantic/object_function_effect_contracts.hpp"
#include "../../src/semantic/collections_function_effect_contracts.hpp"
#include "../../src/semantic/markdown_function_effect_contracts.hpp"
#include "../../src/semantic/process_function_effect_contracts.hpp"
#include "../../src/semantic/time_builtin_contracts.hpp"
#include "../../src/semantic/time_function_effect_contracts.hpp"
#include "../../src/semantic/net_function_effect_contracts.hpp"
#include "../../src/semantic/net_http_builtin_contracts.hpp"
#include "../../src/semantic/fs_builtin_contracts.hpp"
#include "../../src/semantic/fs_function_effect_contracts.hpp"
#include "../../src/semantic/re_function_effect_contracts.hpp"
extern "C" {
#include "vj/llstar_parser.hpp"
#include "vj/ir_builder.hpp"
#include "vj/opt_pass.hpp"
}

#include <cstdio>
#include <cstdlib>
#include <cstring>
#ifndef _WIN32
#include <unistd.h>
#endif


static Arena* g_arena = nullptr;
static TypeContext* g_type_ctx = nullptr;

static void setup(void) {
    g_arena = arena_create(16 * static_cast<size_t>(1024) * 1024);
    ASSERT(g_arena != nullptr, "arena_create failed");
    g_type_ctx = (TypeContext*)arena_alloc(g_arena, sizeof(TypeContext));
    ASSERT(g_type_ctx != nullptr, "type context alloc failed");
    ASSERT(type_context_init(g_type_ctx, g_arena), "type_context_init failed");
}

static void teardown(void) {
    if (g_arena) {
        arena_destroy(g_arena);
        g_arena = nullptr;
    }
    g_type_ctx = nullptr;
}

static ASTProgram* parse_source(const char* source) {
    LLStarParser* parser = llstar_parser_create(source, g_arena);
    if (!parser) return nullptr;
    ASTProgram* program = reinterpret_cast<ASTProgram*>(llstar_parse_program(parser));
    bool const ok = (program != nullptr && !llstar_has_errors(parser));
    llstar_parser_destroy(parser);
    return ok ? program : nullptr;
}

static ASTProgram* parse_source_llstar(const char* source) {
    LLStarParser* parser = llstar_parser_create(source, g_arena);
    if (!parser) {
        return nullptr;
    }

    ASTProgram* program = (ASTProgram*)llstar_parse_program(parser);
    bool const ok = (program != nullptr && !llstar_has_errors(parser));
    llstar_parser_destroy(parser);
    return ok ? program : nullptr;
}

static char* read_file_text(const char* path) {
    if (!path) {
        return nullptr;
    }

    FILE* file = fopen(path, "rb");
    if (!file) {
        return nullptr;
    }

    fseek(file, 0, SEEK_END);
    long const size = ftell(file);
    fseek(file, 0, SEEK_SET);
    if (size < 0) {
        fclose(file);
        return nullptr;
    }

    char* buffer = static_cast<char*>(malloc((size_t)size + 1));
    if (!buffer) {
        fclose(file);
        return nullptr;
    }

    size_t const read = fread(buffer, 1, (size_t)size, file);
    buffer[read] = '\0';
    fclose(file);
    return buffer;
}

[[maybe_unused]] static ASTProgram* parse_source_file(const char* path) {
    char* source = read_file_text(path);
    if (!source) {
        return nullptr;
    }

    ASTProgram* program = parse_source(source);
    free(source);
    return program;
}

static bool semantic_has_error_code(SemanticAnalyzer* analyzer, SemanticErrorCode code) {
    const SemanticError* err = semantic_first_error(analyzer);
    while (err) {
        if (err->code == code) return true;
        err = err->next;
    }
    return false;
}

static size_t count_module_instructions(IRModule* module) {
    size_t count = 0;
    for (IRFunction const* func = module->first_function; func; func = func->next) {
        for (IRBasicBlock const* block = func->first_block; block; block = block->next) {
            for (IRInstruction const* inst = block->first_inst; inst; inst = inst->next) {
                count++;
            }
        }
    }
    return count;
}

static bool module_has_return(IRModule* module) {
    for (IRFunction const* func = module->first_function; func; func = func->next) {
        for (IRBasicBlock const* block = func->first_block; block; block = block->next) {
            for (IRInstruction const* inst = block->first_inst; inst; inst = inst->next) {
                if (inst->opcode == IR_RET) return true;
            }
        }
    }
    return false;
}

static int find_function_index_by_suffix(IRModule* module, const char* suffix) {
    if (!module || !suffix) {
        return -1;
    }

    size_t const suffix_len = strlen(suffix);
    int index = 0;
    for (IRFunction const* func = module->first_function; func; func = func->next, index++) {
        if (!func->name) {
            continue;
        }
        size_t const name_len = strlen(func->name);
        if (name_len >= suffix_len &&
            strcmp(func->name + (name_len - suffix_len), suffix) == 0) {
            return index;
        }
    }
    return -1;
}

static IRFunction* find_function_by_suffix(IRModule* module, const char* suffix) {
    if (!module || !suffix) {
        return nullptr;
    }

    size_t const suffix_len = strlen(suffix);
    for (IRFunction* func = module->first_function; func; func = func->next) {
        if (!func->name) {
            continue;
        }
        size_t const name_len = strlen(func->name);
        if (name_len >= suffix_len &&
            strcmp(func->name + (name_len - suffix_len), suffix) == 0) {
            return func;
        }
    }
    return nullptr;
}

static int count_functions_by_suffix(IRModule* module, const char* suffix) {
    if (!module || !suffix) {
        return 0;
    }

    size_t const suffix_len = strlen(suffix);
    int count = 0;
    for (IRFunction const* func = module->first_function; func; func = func->next) {
        if (!func->name) {
            continue;
        }
        size_t const name_len = strlen(func->name);
        if (name_len >= suffix_len &&
            strcmp(func->name + (name_len - suffix_len), suffix) == 0) {
            count++;
        }
    }

    return count;
}

static int find_store_index_for_global_suffix(IRFunction* func, const char* suffix) {
    if (!func || !suffix) {
        return -1;
    }

    size_t const suffix_len = strlen(suffix);
    int index = 0;
    for (IRBasicBlock const* block = func->first_block; block; block = block->next) {
        for (IRInstruction const* inst = block->first_inst; inst; inst = inst->next, index++) {
            if (inst->opcode != IR_STORE || inst->operand_count < 2 || !inst->operands[1] ||
                !inst->operands[1]->name) {
                continue;
            }
            const char* name = inst->operands[1]->name;
            size_t const name_len = strlen(name);
            if (name_len >= suffix_len && strcmp(name + (name_len - suffix_len), suffix) == 0) {
                return index;
            }
        }
    }

    return -1;
}

static int count_globals_by_suffix(IRModule* module, const char* suffix) {
    if (!module || !suffix) {
        return 0;
    }

    size_t const suffix_len = strlen(suffix);
    int count = 0;
    for (size_t i = 0; i < module->global_count; i++) {
        IRValue const* global = module->globals[i];
        if (!global || !global->name) {
            continue;
        }
        size_t const name_len = strlen(global->name);
        if (name_len >= suffix_len &&
            strcmp(global->name + (name_len - suffix_len), suffix) == 0) {
            count++;
        }
    }

    return count;
}

static int find_call_index_by_suffix(IRFunction* func, const char* suffix) {
    if (!func || !suffix) {
        return -1;
    }

    size_t const suffix_len = strlen(suffix);
    int index = 0;
    for (IRBasicBlock const* block = func->first_block; block; block = block->next) {
        for (IRInstruction const* inst = block->first_inst; inst; inst = inst->next, index++) {
            if (inst->opcode != IR_CALL || !inst->call.function || !inst->call.function->name) {
                continue;
            }
            const char* name = inst->call.function->name;
            size_t const name_len = strlen(name);
            if (name_len >= suffix_len && strcmp(name + (name_len - suffix_len), suffix) == 0) {
                return index;
            }
        }
    }

    return -1;
}

static const IRInstruction* find_call_by_suffix(const IRFunction* func, const char* suffix) {
    if (!func || !suffix) {
        return nullptr;
    }

    size_t const suffix_len = strlen(suffix);
    for (const IRBasicBlock* block = func->first_block; block; block = block->next) {
        for (const IRInstruction* inst = block->first_inst; inst; inst = inst->next) {
            if (inst->opcode != IR_CALL || !inst->call.function || !inst->call.function->name) {
                continue;
            }
            const char* name = inst->call.function->name;
            size_t const name_len = strlen(name);
            if (name_len >= suffix_len &&
                strcmp(name + (name_len - suffix_len), suffix) == 0) {
                return inst;
            }
        }
    }
    return nullptr;
}

static bool function_calls_suffix(IRFunction const* func, const char* suffix) {
    if (func == nullptr || suffix == nullptr) {
        return false;
    }
    for (IRBasicBlock const* block = func->first_block; block; block = block->next) {
        for (IRInstruction const* inst = block->first_inst; inst; inst = inst->next) {
            if (inst->opcode == IR_CALL && inst->call.function && inst->call.function->name &&
                strstr(inst->call.function->name, suffix) != nullptr) {
                return true;
            }
        }
    }
    return false;
}

static const IRInstruction* find_call_by_name(const IRFunction* func, const char* name) {
    if (func == nullptr || name == nullptr) {
        return nullptr;
    }
    for (const IRBasicBlock* block = func->first_block; block; block = block->next) {
        for (const IRInstruction* inst = block->first_inst; inst; inst = inst->next) {
            if (inst->opcode == IR_CALL && inst->call.function != nullptr &&
                inst->call.function->name != nullptr && strcmp(inst->call.function->name, name) == 0) {
                return inst;
            }
        }
    }
    return nullptr;
}

static void assert_function_order(IRModule* module, const char* before_suffix,
                                  const char* after_suffix, const char* order_message) {
    int const before_index = find_function_index_by_suffix(module, before_suffix);
    int const after_index = find_function_index_by_suffix(module, after_suffix);
    if (before_index < 0 || after_index < 0) {
        std::fprintf(stderr, "IR order missing %s or %s; functions:", before_suffix, after_suffix);
        for (IRFunction const* function = module->first_function; function; function = function->next) {
            std::fprintf(stderr, " %s", function->name ? function->name : "<unnamed>");
        }
        std::fprintf(stderr, "\n");
    }
    ASSERT(before_index >= 0, "expected first function in IR order assertion");
    ASSERT(after_index >= 0, "expected second function in IR order assertion");
    ASSERT(before_index < after_index, order_message);
}

static void assert_function_emitted_once(IRModule* module, const char* suffix,
                                         const char* message) {
    ASSERT(count_functions_by_suffix(module, suffix) == 1, message);
}

static VJModuleLoader* create_error_module_loader(void) {
    VJModuleResolverConfig const loader_config = {
        .search_paths = nullptr,
        .search_path_count = 0,
        .std_lib_path = nullptr,
        .project_root = "/project",
        .allow_relative = true,
        .allow_absolute = true,
    };
    VJModuleLoader* loader = module_loader_create(g_arena, &loader_config);
    if (loader == nullptr) {
        return nullptr;
    }
    return loader;
}

static VJModule* create_cached_error_module(VJModuleLoader* loader, const char* path,
                                            const char* symbol_name, SymbolKind symbol_kind) {
    if (loader == nullptr || path == nullptr || symbol_name == nullptr) {
        return nullptr;
    }
    VJModule* module = module_create(g_arena, "pkg", 3, path, strlen(path));
    if (module == nullptr) {
        return nullptr;
    }
    module->resolved_path = const_cast<char*>(path);
    module->resolved_path_length = strlen(path);
    module->status = MODULE_STATUS_ERROR;
    module->compile_phase = MODULE_COMPILE_PHASE_SEMANTIC_BOUND;
    module->error_message = const_cast<char*>("stale semantic failure");
    module->semantic_symbol_table = symbol_table_create();
    if (module->semantic_symbol_table == nullptr) {
        return nullptr;
    }

    SourceLocation const loc{};
    Symbol const* symbol = symbol_table_define(
        (SymbolTable*)module->semantic_symbol_table, symbol_name, symbol_kind, 0, loc);
    if (symbol == nullptr) {
        return nullptr;
    }
    module_cache_add(loader->cache, module);
    return module;
}

static SymbolTable* create_module_alias_symbols(VJModule* module, const char* module_path) {
    if (module == nullptr || module_path == nullptr) {
        return nullptr;
    }
    SymbolTable* symbols = symbol_table_create();
    if (symbols == nullptr) {
        return nullptr;
    }
    SourceLocation const loc{};
    Symbol* alias = symbol_table_define(symbols, "alias", SYMBOL_MODULE, SYMBOL_FLAG_IMPORTED, loc);
    if (alias == nullptr) {
        return nullptr;
    }
    alias->data = module;
    alias->module_path = module_path;
    return symbols;
}

static bool build_ir_and_expect_stale_error(IRBuilder* builder, ASTProgram* program,
                                            SymbolTable* symbols, VJModuleLoader* loader,
                                            const char* expected_expression,
                                            const char* alternate_expression = nullptr) {
    if (builder == nullptr || program == nullptr || symbols == nullptr || loader == nullptr) {
        return false;
    }
    if (ir_builder_build_program(builder, program, symbols, loader)) {
        return false;
    }
    const char* error = ir_builder_get_error(builder);
    bool const expression_matches =
        error != nullptr && strstr(error, expected_expression) != nullptr;
    bool const alternate_matches =
        alternate_expression != nullptr && error != nullptr &&
        strstr(error, alternate_expression) != nullptr;
    return (expression_matches || alternate_matches) &&
           strstr(error, "stale semantic failure") != nullptr;
}

struct NoncachedAliasErrorFixture {
    VJModuleLoader* loader;
    VJModule* stale_module;
    SymbolTable* symbols;
};

struct CachedAliasErrorFixture {
    VJModuleLoader* loader;
    VJModule* stale_module;
    SymbolTable* symbols;
};

static bool create_cached_alias_error_fixture(const char* symbol_name, SymbolKind symbol_kind,
                                              CachedAliasErrorFixture* fixture) {
    if (symbol_name == nullptr || fixture == nullptr) {
        return false;
    }
    fixture->loader = create_error_module_loader();
    if (fixture->loader == nullptr) {
        return false;
    }
    fixture->stale_module = create_cached_error_module(
        fixture->loader, "/project/pkg.vj", symbol_name, symbol_kind);
    if (fixture->stale_module == nullptr) {
        return false;
    }
    fixture->symbols = create_module_alias_symbols(
        fixture->stale_module, fixture->stale_module->resolved_path);
    return fixture->symbols != nullptr;
}

static bool create_noncached_alias_error_fixture(const char* symbol_name, SymbolKind symbol_kind,
                                                 const char* alias_path,
                                                 bool attach_module_to_alias,
                                                 bool define_qualified_symbol,
                                                 NoncachedAliasErrorFixture* fixture) {
    if (symbol_name == nullptr || alias_path == nullptr || fixture == nullptr) {
        return false;
    }
    VJModuleResolverConfig const loader_config = {
        .search_paths = nullptr,
        .search_path_count = 0,
        .std_lib_path = nullptr,
        .project_root = "/project",
        .allow_relative = true,
        .allow_absolute = true,
    };
    fixture->loader = module_loader_create(g_arena, &loader_config);
    if (fixture->loader == nullptr) {
        return false;
    }

    fixture->stale_module = module_create(g_arena, "pkg", 3, "/project/pkg.vj", strlen("/project/pkg.vj"));
    if (fixture->stale_module == nullptr) {
        return false;
    }
    fixture->stale_module->resolved_path = "/project/pkg.vj";
    fixture->stale_module->resolved_path_length = strlen(fixture->stale_module->resolved_path);
    fixture->stale_module->status = MODULE_STATUS_ERROR;
    fixture->stale_module->compile_phase = MODULE_COMPILE_PHASE_SEMANTIC_BOUND;
    fixture->stale_module->error_message = const_cast<char*>("stale semantic failure");
    fixture->stale_module->semantic_symbol_table = symbol_table_create();
    if (fixture->stale_module->semantic_symbol_table == nullptr) {
        return false;
    }

    SourceLocation const loc{};
    Symbol const* exported_symbol = symbol_table_define(
        (SymbolTable*)fixture->stale_module->semantic_symbol_table, symbol_name, symbol_kind, 0, loc);
    if (exported_symbol == nullptr) {
        return false;
    }
    module_cache_add(fixture->loader->cache, fixture->stale_module);

    fixture->symbols = symbol_table_create();
    if (fixture->symbols == nullptr) {
        return false;
    }
    Symbol* alias = symbol_table_define(
        fixture->symbols, "alias", SYMBOL_MODULE, SYMBOL_FLAG_IMPORTED, loc);
    if (alias == nullptr) {
        return false;
    }
    alias->module_path = alias_path;
    if (attach_module_to_alias) {
        alias->data = fixture->stale_module;
    }
    if (define_qualified_symbol) {
        char qualified_name[256];
        snprintf(qualified_name, sizeof(qualified_name), "alias::%s", symbol_name);
        Symbol* imported_symbol = symbol_table_define(
            fixture->symbols, qualified_name, symbol_kind, SYMBOL_FLAG_IMPORTED, loc);
        if (imported_symbol == nullptr) {
            return false;
        }
        if (symbol_kind == SYMBOL_FUNCTION) {
            imported_symbol->type = type_function(g_type_ctx, nullptr, 0,
                                                   type_int(g_type_ctx), false);
        }
        imported_symbol->module_path = alias->module_path;
    }
    return true;
}

static void assert_method_entry_main_order(IRModule* module, bool requires_later_global) {
    ASSERT(module != nullptr, "IR module is required");
    if (requires_later_global) {
        ASSERT(count_globals_by_suffix(module, "laterGlobal") == 1,
               "expected predeclared same-module global before impl method IR");
    }
    int const method_index = find_function_index_by_suffix(module, "Direction::code");
    int const entry_index = find_function_index_by_suffix(module, "entry");
    int const main_index = find_function_index_by_suffix(module, "main");
    ASSERT(method_index >= 0, "expected same-module impl method IR");
    ASSERT(entry_index >= 0, "expected same-module exported entry IR");
    ASSERT(main_index >= 0, "expected main IR");
    ASSERT(method_index < entry_index,
           "same-module impl method should compile before exported entry IR");
    ASSERT(entry_index < main_index,
           "same-module exported entry should compile before main IR");
}

struct ImportedEntryIRFixture {
    VJModuleLoader* loader;
    VJModule const* entry_module;
    IRBuilder* builder;
    IRModule* module;
};

static bool create_imported_entry_ir_fixture(const char* relative_path, const char* builder_name,
                                             ImportedEntryIRFixture* fixture) {
    if (relative_path == nullptr || builder_name == nullptr || fixture == nullptr) {
        return false;
    }
    char cwd[1024];
    if (getcwd(cwd, sizeof(cwd)) == nullptr) {
        return false;
    }
    char entry_path[1400];
    snprintf(entry_path, sizeof(entry_path), "%s/%s", cwd, relative_path);
    const char* search_paths[] = {cwd};
    VJModuleResolverConfig const loader_config = {
        .search_paths = search_paths,
        .search_path_count = 1,
        .std_lib_path = "engine/vj/cpp/std",
        .project_root = cwd,
        .allow_relative = true,
        .allow_absolute = true,
    };
    fixture->loader = module_loader_create(g_arena, &loader_config);
    if (fixture->loader == nullptr) {
        return false;
    }
    fixture->entry_module = module_loader_load(fixture->loader, entry_path, nullptr);
    if (fixture->entry_module == nullptr || fixture->entry_module->ast == nullptr ||
        fixture->entry_module->semantic_symbol_table == nullptr) {
        return false;
    }
    fixture->builder = ir_builder_create(builder_name);
    if (fixture->builder == nullptr ||
        !ir_builder_build_program(fixture->builder, fixture->entry_module->ast,
                                  (SymbolTable*)fixture->entry_module->semantic_symbol_table,
                                  fixture->loader)) {
        return false;
    }
    fixture->module = ir_builder_get_module(fixture->builder);
    return fixture->module != nullptr;
}

static bool callback_is_bound_to_suffix(IRModule* module, const char* suffix) {
    if (module == nullptr || suffix == nullptr) return false;
    IRFunction const* main_func = find_function_by_suffix(module, "main");
    if (main_func == nullptr) return false;
    for (IRBasicBlock const* block = main_func->first_block; block; block = block->next) {
        for (IRInstruction const* inst = block->first_inst; inst; inst = inst->next) {
            if (inst->opcode != IR_STORE || inst->operand_count < 2 ||
                inst->operands[0] == nullptr || inst->operands[0]->name == nullptr ||
                inst->operands[1] == nullptr || inst->operands[1]->name == nullptr ||
                strcmp(inst->operands[1]->name, "callback") != 0) continue;
            if (strstr(inst->operands[0]->name, suffix) != nullptr) return true;
        }
    }
    return false;
}

static void assert_callback_bound_to_suffix(IRModule* module, const char* suffix,
                                            const char* message) {
    ASSERT(callback_is_bound_to_suffix(module, suffix), message);
}

static bool build_imported_ready_type_fixture(const char* relative_path,
                                              const char* builder_name,
                                              ImportedEntryIRFixture* fixture) {
    if (relative_path == nullptr || builder_name == nullptr || fixture == nullptr) return false;
    char cwd[1024];
    if (getcwd(cwd, sizeof(cwd)) == nullptr) return false;
    char entry_path[1400];
    snprintf(entry_path, sizeof(entry_path), "%s/%s", cwd, relative_path);
    const char* search_paths[] = {cwd};
    VJModuleResolverConfig const loader_config = {
        .search_paths = search_paths,
        .search_path_count = 1,
        .std_lib_path = "engine/vj/cpp/std",
        .project_root = cwd,
        .allow_relative = true,
        .allow_absolute = true,
    };
    fixture->loader = module_loader_create(g_arena, &loader_config);
    if (fixture->loader == nullptr) return false;
    fixture->entry_module = module_loader_load(fixture->loader, entry_path, nullptr);
    if (fixture->entry_module == nullptr || fixture->entry_module->ast == nullptr ||
        fixture->entry_module->semantic_symbol_table == nullptr) return false;
    SymbolTable* symbols = (SymbolTable*)fixture->entry_module->semantic_symbol_table;
    Symbol* stale_func = symbol_table_lookup(symbols, "aliasSupport::aliasSupportValue");
    if (stale_func == nullptr) return false;
    stale_func->type = type_function(g_type_ctx, nullptr, 0, type_string(g_type_ctx), false);
    fixture->builder = ir_builder_create(builder_name);
    if (fixture->builder == nullptr ||
        !ir_builder_build_program(fixture->builder, fixture->entry_module->ast, symbols,
                                  fixture->loader)) return false;
    fixture->module = ir_builder_get_module(fixture->builder);
    return fixture->module != nullptr;
}

static bool callback_uses_ready_int_signature(IRModule* module) {
    IRFunction const* main_func = find_function_by_suffix(module, "main");
    if (main_func == nullptr) return false;
    for (IRBasicBlock const* block = main_func->first_block; block; block = block->next) {
        for (IRInstruction const* inst = block->first_inst; inst; inst = inst->next) {
            if (inst->opcode != IR_STORE || inst->operand_count < 2 ||
                inst->operands[1] == nullptr || inst->operands[1]->name == nullptr ||
                strcmp(inst->operands[1]->name, "callback") != 0) continue;
            IRType const* type = inst->operands[1]->type;
            if (type != nullptr && type->kind == IR_TYPE_PTR &&
                type->pointer.pointee_type != nullptr &&
                type->pointer.pointee_type->kind == IR_TYPE_FUNCTION &&
                type->pointer.pointee_type->function.return_type != nullptr &&
                type->pointer.pointee_type->function.return_type->kind == IR_TYPE_I64) return true;
        }
    }
    return false;
}

struct RawPathAliasFixture {
    VJModuleLoader* loader;
    ASTProgram* entry_program;
    SymbolTable* entry_symbols;
};

#define FIXTURE_ASSERT(condition, message) \
    do { \
        if (!(condition)) { \
            fprintf(stderr, "fixture assertion failed: %s\n", message); \
            std::abort(); \
        } \
    } while (0)

static bool register_ready_raw_path_module(VJModuleLoader* loader,
                                           const char* canonical_path) {
    ASTProgram* program =
        parse_source("export func readyExport() -> int { return 1; }");
    if (program == nullptr) return false;
    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, g_type_ctx, g_arena, loader);
    if (analyzer == nullptr) return false;
    analyzer->source_path = canonical_path;
    if (!semantic_analyze(analyzer, program)) return false;
    return module_loader_register_cli_module(loader, canonical_path, program,
                                             analyzer->symbol_table, analyzer) != nullptr;
}

static VJModule* create_stale_raw_path_module(VJModuleLoader* loader,
                                              const char* stale_path) {
    ASTProgram* program =
        parse_source("export func staleExport() -> int { return 2; }");
    if (program == nullptr) return nullptr;
    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, g_type_ctx, g_arena, loader);
    if (analyzer == nullptr) return nullptr;
    analyzer->source_path = stale_path;
    if (!semantic_analyze(analyzer, program)) return nullptr;
    VJModule* module = module_create(g_arena, "stale", 5, stale_path, strlen(stale_path));
    if (module == nullptr) return nullptr;
    module->resolved_path = const_cast<char*>(stale_path);
    module->resolved_path_length = strlen(stale_path);
    module->ast = program;
    module->semantic_symbol_table = analyzer->symbol_table;
    module->status = MODULE_STATUS_LOADED;
    module->compile_phase = MODULE_COMPILE_PHASE_FINALIZED;
    return module;
}

static RawPathAliasFixture create_raw_path_alias_fixture(bool canonical_ready) {
    RawPathAliasFixture fixture{};
    VJModuleResolverConfig const loader_config = {
        .search_paths = nullptr,
        .search_path_count = 0,
        .std_lib_path = nullptr,
        .project_root = "/project",
        .allow_relative = true,
        .allow_absolute = true,
    };
    fixture.loader = module_loader_create(g_arena, &loader_config);
    FIXTURE_ASSERT(fixture.loader != nullptr, "module loader create failed");
    const char* canonical_path = "/project/pkg.vj";
    const char* stale_path = "/project/stale.vj";
    if (canonical_ready) {
        FIXTURE_ASSERT(register_ready_raw_path_module(fixture.loader, canonical_path),
                       "ready module registration failed");
    }
    VJModule* stale_module = create_stale_raw_path_module(fixture.loader, stale_path);
    FIXTURE_ASSERT(stale_module != nullptr, "stale module create failed");
    fixture.entry_program = canonical_ready
        ? parse_source("func main() -> int { let callback = alias::readyExport; return callback(); }")
        : parse_source("func main() -> int { let callback = alias::staleExport; return callback(); }");
    FIXTURE_ASSERT(fixture.entry_program != nullptr, "entry program should parse");
    fixture.entry_symbols = symbol_table_create();
    FIXTURE_ASSERT(fixture.entry_symbols != nullptr, "entry symbol table create failed");
    SourceLocation const loc{};
    Symbol* alias = symbol_table_define(
        fixture.entry_symbols, "alias", SYMBOL_MODULE, SYMBOL_FLAG_IMPORTED, loc);
    FIXTURE_ASSERT(alias != nullptr, "alias symbol missing");
    alias->data = stale_module;
    alias->module_path = canonical_path;
    return fixture;
}

#undef FIXTURE_ASSERT

static bool create_missing_member_fixture(const char* support_source,
                                           const char* entry_source,
                                           VJModuleLoader** loader_out,
                                           ASTProgram** program_out,
                                           SymbolTable** symbols_out) {
    if (support_source == nullptr || entry_source == nullptr || loader_out == nullptr ||
        program_out == nullptr || symbols_out == nullptr) return false;
    VJModuleLoader* loader = create_error_module_loader();
    if (loader == nullptr) return false;
    VJModule* stale = module_create(g_arena, "stale", 5, "/project/stale.vj", 17);
    if (stale == nullptr) return false;
    stale->resolved_path = "/project/stale.vj";
    stale->resolved_path_length = strlen(stale->resolved_path);
    stale->status = MODULE_STATUS_ERROR;
    stale->compile_phase = MODULE_COMPILE_PHASE_SEMANTIC_BOUND;
    stale->error_message = const_cast<char*>("stale semantic failure");
    module_cache_add(loader->cache, stale);
    if (module_loader_load(loader, "/project/stale.vj", nullptr) != nullptr ||
        module_loader_get_error(loader) == nullptr ||
        strstr(module_loader_get_error(loader), "stale semantic failure") == nullptr) return false;

    const char* support_path = "/project/moduleAliasMissingMemberSupport.vj";
    ASTProgram* support_program = parse_source(support_source);
    if (support_program == nullptr) return false;
    SemanticAnalyzer* support_analyzer = semantic_analyzer_create(nullptr, g_type_ctx, g_arena, loader);
    if (support_analyzer == nullptr) return false;
    support_analyzer->source_path = support_path;
    if (!semantic_analyze(support_analyzer, support_program)) return false;
    VJModule* ready = module_loader_register_cli_module(
        loader, support_path, support_program, support_analyzer->symbol_table, support_analyzer);
    if (ready == nullptr) return false;
    ASTProgram* program = parse_source(entry_source);
    SymbolTable* symbols = create_module_alias_symbols(ready, support_path);
    if (program == nullptr || symbols == nullptr) return false;
    *loader_out = loader;
    *program_out = program;
    *symbols_out = symbols;
    return true;
}

struct ValueAliasFixture {
    VJModuleLoader* loader;
    IRBuilder* builder;
    IRModule* module;
};

static bool create_value_alias_fixture(bool scope_access, ValueAliasFixture* fixture) {
    if (fixture == nullptr) return false;
    VJModuleResolverConfig const loader_config = {
        .search_paths = nullptr,
        .search_path_count = 0,
        .std_lib_path = nullptr,
        .project_root = "/project",
        .allow_relative = true,
        .allow_absolute = true,
    };
    fixture->loader = module_loader_create(g_arena, &loader_config);
    if (fixture->loader == nullptr) return false;
    const char* support_path = "/project/moduleAliasValueSupport.vj";
    ASTProgram* support_program =
        parse_source("let aliasSupportBase = 41;\nexport let aliasSupportValue = aliasSupportBase + 1;");
    if (support_program == nullptr) return false;
    SemanticAnalyzer* support_analyzer = semantic_analyzer_create(nullptr, g_type_ctx, g_arena, fixture->loader);
    if (support_analyzer == nullptr) return false;
    support_analyzer->source_path = support_path;
    if (!semantic_analyze(support_analyzer, support_program)) return false;
    VJModule* support_module = module_loader_register_cli_module(
        fixture->loader, support_path, support_program, support_analyzer->symbol_table, support_analyzer);
    if (support_module == nullptr) return false;
    const char* source = scope_access
        ? "func main() -> int { let aliasSupportValue = -1; let value = alias::aliasSupportValue; return value; }"
        : "func main() -> int { let aliasSupportValue = -1; let value = alias.aliasSupportValue; return value; }";
    ASTProgram* entry_program = parse_source(source);
    if (entry_program == nullptr) return false;
    SymbolTable* entry_symbols = symbol_table_create();
    if (entry_symbols == nullptr) return false;
    SourceLocation const loc{};
    Symbol* alias = symbol_table_define(
        entry_symbols, "alias", SYMBOL_MODULE, SYMBOL_FLAG_IMPORTED, loc);
    if (alias == nullptr) return false;
    alias->data = support_module;
    alias->module_path = support_path;
    const char* entry_path = scope_access
        ? "/project/test_moduleAliasScopeValueShadow.vj"
        : "/project/test_moduleAliasValueShadow.vj";
    if (module_loader_register_cli_module(fixture->loader, entry_path, entry_program,
                                          entry_symbols, nullptr) == nullptr) return false;
    fixture->builder = ir_builder_create(scope_access
        ? "w15_module_alias_scope_value_success_path"
        : "w15_module_alias_value_member_success_path");
    if (fixture->builder == nullptr ||
        !ir_builder_build_program(fixture->builder, entry_program, entry_symbols,
                                  fixture->loader)) return false;
    fixture->module = ir_builder_get_module(fixture->builder);
    return fixture->module != nullptr;
}

static bool value_alias_binds_canonical_global(IRModule* module) {
    if (module == nullptr || count_globals_by_suffix(module, "::aliasSupportValue") != 1) {
        return false;
    }
    IRFunction const* main_func = find_function_by_suffix(module, "main");
    if (main_func == nullptr) return false;
    const char* suffix = "/project/moduleAliasValueSupport.vj::aliasSupportValue";
    for (IRBasicBlock const* block = main_func->first_block; block; block = block->next) {
        for (IRInstruction const* inst = block->first_inst; inst; inst = inst->next) {
            if (inst->opcode != IR_STORE || inst->operand_count < 2 ||
                inst->operands[0] == nullptr || inst->operands[0]->name == nullptr ||
                inst->operands[1] == nullptr || inst->operands[1]->name == nullptr ||
                strcmp(inst->operands[1]->name, "value") != 0) continue;
            if (strstr(inst->operands[0]->name, suffix) != nullptr) return true;
        }
    }
    return false;
}

struct EnumChainFixture {
    VJModuleLoader* loader;
    IRBuilder* builder;
    IRModule* module;
    bool build_succeeded;
};

static bool create_enum_chain_fixture(bool errored, bool missing,
                                      EnumChainFixture* fixture) {
    if (fixture == nullptr) return false;
    fixture->loader = create_error_module_loader();
    if (fixture->loader == nullptr) return false;
    const char* module_path = "/project/moduleAliasEnumSupport.vj";
    VJModule* imported_module = nullptr;
    if (errored) {
        imported_module = module_create(g_arena, "pkg", 3, "/project/pkg.vj", 15);
        if (imported_module == nullptr) return false;
        imported_module->resolved_path = "/project/pkg.vj";
        imported_module->resolved_path_length = strlen(imported_module->resolved_path);
        imported_module->status = MODULE_STATUS_ERROR;
        imported_module->compile_phase = MODULE_COMPILE_PHASE_SEMANTIC_BOUND;
        imported_module->error_message = const_cast<char*>("stale semantic failure");
        imported_module->semantic_symbol_table = symbol_table_create();
        if (imported_module->semantic_symbol_table == nullptr) return false;
        SourceLocation const loc{};
        if (symbol_table_define((SymbolTable*)imported_module->semantic_symbol_table, "Status",
                                SYMBOL_ENUM, 0, loc) == nullptr) return false;
        Symbol* member = symbol_table_define(
            (SymbolTable*)imported_module->semantic_symbol_table, "Status::Active",
            SYMBOL_ENUM_MEMBER, 0, loc);
        if (member == nullptr) return false;
        member->enum_discriminant = 0;
        module_cache_add(fixture->loader->cache, imported_module);
        module_path = imported_module->resolved_path;
    } else {
        ASTProgram* support_program = parse_source("export enum Status { Active, Inactive }");
        if (support_program == nullptr) return false;
        SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, g_type_ctx, g_arena, fixture->loader);
        if (analyzer == nullptr) return false;
        analyzer->source_path = module_path;
        if (!semantic_analyze(analyzer, support_program)) return false;
        imported_module = module_loader_register_cli_module(
            fixture->loader, module_path, support_program, analyzer->symbol_table, analyzer);
        if (imported_module == nullptr) return false;
    }
    char const* source = missing
        ? "func main() -> int { return alias::Status::Missing; }"
        : "func main() -> int { return alias::Status::Active; }";
    ASTProgram* entry_program = parse_source(source);
    if (entry_program == nullptr) return false;
    SymbolTable* entry_symbols = symbol_table_create();
    if (entry_symbols == nullptr) return false;
    SourceLocation const loc{};
    Symbol* alias = symbol_table_define(
        entry_symbols, "alias", SYMBOL_MODULE, SYMBOL_FLAG_IMPORTED, loc);
    if (alias == nullptr) return false;
    alias->data = imported_module;
    alias->module_path = module_path;
    const char* builder_name = "w15_module_alias_scope_chain_enum_variant";
    if (errored) {
        builder_name = "w15_module_alias_scope_chain_error_propagation";
    } else if (missing) {
        builder_name = "w15_module_alias_scope_chain_missing_member";
    }
    fixture->builder = ir_builder_create(builder_name);
    if (fixture->builder == nullptr) return false;
    fixture->build_succeeded = ir_builder_build_program(
        fixture->builder, entry_program, entry_symbols, fixture->loader);
    fixture->module = ir_builder_get_module(fixture->builder);
    return true;
}

struct ImportedMethodFixture {
    VJModuleLoader* loader;
    ASTProgram* entry_program;
    SymbolTable* entry_symbols;
    IRBuilder* builder;
    IRModule* module;
};

static bool create_ready_imported_method_fixture(const char* entry_source,
                                                 const char* builder_name,
                                                 ImportedMethodFixture* fixture) {
    if (entry_source == nullptr || builder_name == nullptr || fixture == nullptr) return false;
    fixture->loader = create_error_module_loader();
    if (fixture->loader == nullptr) return false;
    const char* support_path = "/project/moduleAliasImplSupport.vj";
    ASTProgram* support_program = parse_source(
        "export enum Direction { North, South }\n"
        "impl Direction {\n"
        "    func code(self: Direction) -> int { return 7; }\n"
        "}\n");
    if (support_program == nullptr) return false;
    SemanticAnalyzer* support_analyzer = semantic_analyzer_create(nullptr, g_type_ctx, g_arena, fixture->loader);
    if (support_analyzer == nullptr) return false;
    support_analyzer->source_path = support_path;
    if (!semantic_analyze(support_analyzer, support_program)) return false;
    VJModule* support_module = module_loader_register_cli_module(
        fixture->loader, support_path, support_program, support_analyzer->symbol_table, support_analyzer);
    if (support_module == nullptr) return false;
    fixture->entry_program = parse_source(entry_source);
    fixture->entry_symbols = create_module_alias_symbols(support_module, support_path);
    if (fixture->entry_program == nullptr || fixture->entry_symbols == nullptr) return false;
    fixture->builder = ir_builder_create(builder_name);
    if (fixture->builder == nullptr ||
        !ir_builder_build_program(fixture->builder, fixture->entry_program,
                                   fixture->entry_symbols, fixture->loader)) return false;
    fixture->module = ir_builder_get_module(fixture->builder);
    return fixture->module != nullptr;
}

static bool imported_method_call_uses_canonical_owner(IRModule* module) {
    if (module == nullptr) return false;
    IRFunction const* main_func = find_function_by_suffix(module, "main");
    if (main_func == nullptr) return false;
    for (IRBasicBlock const* block = main_func->first_block; block; block = block->next) {
        for (IRInstruction const* inst = block->first_inst; inst; inst = inst->next) {
            if (inst->opcode == IR_CALL && inst->call.function && inst->call.function->name &&
                strstr(inst->call.function->name,
                       "/project/moduleAliasImplSupport.vj::Direction::code") != nullptr) {
                return true;
            }
        }
    }
    return false;
}

static bool imported_method_ref_uses_canonical_owner(IRModule* module) {
    return callback_is_bound_to_suffix(
               module, "/project/moduleAliasImplSupport.vj::Direction::code") &&
           callback_uses_ready_int_signature(module);
}

struct ErroredImportedMethodFixture {
    VJModuleLoader* loader;
    ASTProgram* entry_program;
    SymbolTable* entry_symbols;
    IRBuilder* builder;
};

static bool create_errored_imported_method_fixture(const char* entry_source,
                                                   const char* alias_path,
                                                   bool attach_module,
                                                   const char* builder_name,
                                                   ErroredImportedMethodFixture* fixture) {
    if (entry_source == nullptr || alias_path == nullptr || builder_name == nullptr ||
        fixture == nullptr) return false;
    fixture->loader = create_error_module_loader();
    if (fixture->loader == nullptr) return false;
    VJModule* stale = module_create(g_arena, "pkg", 3, "/project/pkg.vj",
                                    strlen("/project/pkg.vj"));
    if (stale == nullptr) return false;
    stale->resolved_path = "/project/pkg.vj";
    stale->resolved_path_length = strlen(stale->resolved_path);
    stale->status = MODULE_STATUS_ERROR;
    stale->compile_phase = MODULE_COMPILE_PHASE_SEMANTIC_BOUND;
    stale->error_message = const_cast<char*>("stale semantic failure");
    stale->semantic_symbol_table = symbol_table_create();
    if (stale->semantic_symbol_table == nullptr) return false;
    SourceLocation const loc{};
    if (symbol_table_define((SymbolTable*)stale->semantic_symbol_table, "Direction",
                            SYMBOL_ENUM, 0, loc) == nullptr) return false;
    Symbol* member = symbol_table_define((SymbolTable*)stale->semantic_symbol_table,
                                         "Direction::South", SYMBOL_ENUM_MEMBER, 0, loc);
    if (member == nullptr) return false;
    member->enum_discriminant = 1;
    if (symbol_table_define((SymbolTable*)stale->semantic_symbol_table, "Direction::code",
                            SYMBOL_FUNCTION, 0, loc) == nullptr) return false;
    module_cache_add(fixture->loader->cache, stale);
    fixture->entry_program = parse_source(entry_source);
    fixture->entry_symbols = symbol_table_create();
    if (fixture->entry_program == nullptr || fixture->entry_symbols == nullptr) return false;
    Symbol* alias = symbol_table_define(fixture->entry_symbols, "alias", SYMBOL_MODULE,
                                        SYMBOL_FLAG_IMPORTED, loc);
    if (alias == nullptr) return false;
    if (attach_module) alias->data = stale;
    alias->module_path = alias_path;
    fixture->builder = ir_builder_create(builder_name);
    return fixture->builder != nullptr;
}

struct ImportedCallbackLoaderFixture {
    VJModuleLoader* loader;
    VJModule const* entry_module;
    SymbolTable* entry_symbols;
    char noncanonical_owner_path[1600];
};

static bool create_imported_callback_loader_fixture(ImportedCallbackLoaderFixture* fixture) {
    if (fixture == nullptr) {
        return false;
    }
    char cwd[1024];
    if (getcwd(cwd, sizeof(cwd)) == nullptr) {
        return false;
    }
    char entry_path[1400];
    snprintf(entry_path, sizeof(entry_path),
             "%s/tests/module/workstream2/testModuleCallbackRefImport.vj", cwd);
    const char* search_paths[] = {cwd};
    VJModuleResolverConfig const loader_config = {
        .search_paths = search_paths,
        .search_path_count = 1,
        .std_lib_path = "engine/vj/cpp/std",
        .project_root = cwd,
        .allow_relative = true,
        .allow_absolute = true,
    };
    fixture->loader = module_loader_create(g_arena, &loader_config);
    if (fixture->loader == nullptr) {
        return false;
    }
    fixture->entry_module = module_loader_load(fixture->loader, entry_path, nullptr);
    if (fixture->entry_module == nullptr || fixture->entry_module->ast == nullptr ||
        fixture->entry_module->semantic_symbol_table == nullptr) {
        return false;
    }
    fixture->entry_symbols =
        static_cast<SymbolTable*>(fixture->entry_module->semantic_symbol_table);
    Symbol* imported_factory = symbol_table_lookup(fixture->entry_symbols, "exposeCallback");
    if (imported_factory == nullptr || imported_factory->kind != SYMBOL_FUNCTION) {
        return false;
    }
    snprintf(fixture->noncanonical_owner_path, sizeof(fixture->noncanonical_owner_path),
             "%s/tests/module/workstream2/../workstream2/callbackRefSupport.vj", cwd);
    imported_factory->module_path = fixture->noncanonical_owner_path;
    return true;
}

static IRModule* build_imported_callback_variant(const ImportedCallbackLoaderFixture* fixture,
                                                 IRBuilder** builder_out) {
    if (fixture == nullptr || builder_out == nullptr) {
        return nullptr;
    }
    *builder_out = ir_builder_create("w15_imported_callback_ref_noncached_owner_variant");
    if (*builder_out == nullptr ||
        !ir_builder_build_program(*builder_out, fixture->entry_module->ast,
                                  fixture->entry_symbols, fixture->loader)) {
        return nullptr;
    }
    IRModule* module = ir_builder_get_module(*builder_out);
    if (module == nullptr) {
        return nullptr;
    }
    return module;
}

struct SemanticIRFixture {
    SemanticAnalyzer* analyzer;
    IRBuilder* builder;
    IRModule* module;
};

static bool create_semantic_ir_fixture(const char* source, const char* builder_name,
                                       SemanticIRFixture* fixture) {
    if (source == nullptr || builder_name == nullptr || fixture == nullptr) {
        return false;
    }
    ASTProgram* program = parse_source(source);
    if (program == nullptr) {
        return false;
    }
    fixture->analyzer = semantic_analyzer_create(nullptr, g_type_ctx, g_arena);
    if (fixture->analyzer == nullptr || !semantic_analyze(fixture->analyzer, program)) {
        return false;
    }
    fixture->builder = ir_builder_create(builder_name);
    if (fixture->builder == nullptr ||
        !ir_builder_build_program(fixture->builder, program, fixture->analyzer->symbol_table,
                                  nullptr)) {
        return false;
    }
    fixture->module = ir_builder_get_module(fixture->builder);
    return fixture->module != nullptr;
}

TEST(test_w15_semantic_error_undefined_type) {
    setup();
    const char* source = "func test() -> NonExistentType { return 42 }";
    ASTProgram* program = parse_source(source);
    ASSERT(program != nullptr, "program should parse");

    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, g_type_ctx, g_arena);
    semantic_analyze(analyzer, program);

    ASSERT(semantic_has_errors(analyzer), "should have semantic errors");
    ASSERT(semantic_has_error_code(analyzer, SEMANTIC_ERR_UNDEFINED_TYPE),
           "expected undefined type error");

    teardown();
    TEST_PASS();
}

TEST(test_w15_semantic_error_undefined_symbol) {
    setup();
    const char* source = "func test() { x = 5 }";
    ASTProgram* program = parse_source(source);
    ASSERT(program != nullptr, "program should parse");

    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, g_type_ctx, g_arena);
    semantic_analyze(analyzer, program);

    ASSERT(semantic_has_errors(analyzer), "should have semantic errors");
    ASSERT(semantic_has_error_code(analyzer, SEMANTIC_ERR_UNDEFINED_SYMBOL),
           "expected undefined symbol error");

    teardown();
    TEST_PASS();
}

TEST(test_w15_semantic_valid_program) {
    setup();
    const char* source =
        "func add(a: int, b: int) -> int {\n"
        "    return a + b\n"
        "}\n"
        "func main() -> int {\n"
        "    return add(5, 10)\n"
        "}\n";

    ASTProgram* program = parse_source(source);
    ASSERT(program != nullptr, "program should parse");

    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, g_type_ctx, g_arena);
    bool const ok = semantic_analyze(analyzer, program);

    ASSERT(ok, "semantic analysis should succeed");
    ASSERT(semantic_analyzer_error_count(analyzer) == 0, "should have no errors");
    ASSERT(symbol_table_lookup(analyzer->symbol_table, "main") != nullptr,
           "main should be in symbol table");

    teardown();
    TEST_PASS();
}

TEST(test_w15_ir_build_from_semantic) {
    setup();
    const char* source = "func main() -> int { return 1 + 2 }";
    ASTProgram* program = parse_source(source);
    ASSERT(program != nullptr, "program should parse");

    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, g_type_ctx, g_arena);
    ASSERT(semantic_analyze(analyzer, program), "semantic analysis failed");

    IRBuilder* builder = ir_builder_create("w15_midend");
    ASSERT(builder != nullptr, "ir_builder_create failed");

    bool const built = ir_builder_build_program(builder, program, analyzer->symbol_table, nullptr);
    ASSERT(built, "ir_builder_build_program failed");
    ASSERT(!ir_builder_has_error(builder), "ir builder error");

    IRModule* module = ir_builder_get_module(builder);
    ASSERT(module != nullptr, "IR module missing");
    ASSERT(module->function_count > 0, "expected functions in IR module");
    ASSERT(count_module_instructions(module) > 0, "expected IR instructions");

    teardown();
    TEST_PASS();
}

TEST(test_w15_ir_marks_http_handler_builtin_effects) {
    setup();
    const char* source =
        "func probe(frame: *any, sink: *any) {\n"
        "    let path = _net_http_frame_path(frame)\n"
        "    _net_http_response_text(sink, 200, \"\", path)\n"
        "}\n";
    ASTProgram* program = parse_source(source);
    ASSERT(program != nullptr, "HTTP effect source should parse");

    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, g_type_ctx, g_arena);
    ASSERT(analyzer != nullptr, "semantic analyzer should be created");
    ASSERT(semantic_register_builtins(analyzer), "builtin contracts should register");
    // Raw _net calls are intentionally private to std/net; the test models
    // that owning module rather than opening a source-level back door.
    analyzer->source_path = "engine/vj/cpp/std/net.vj";
    ASSERT(semantic_analyze(analyzer, program), "HTTP effect semantic analysis failed");

    IRBuilder* builder = ir_builder_create("w15_http_handler_effects");
    ASSERT(builder != nullptr, "IR builder should be created");
    ASSERT(ir_builder_build_program(builder, program, analyzer->symbol_table, nullptr),
           "HTTP effect IR build failed");

    IRModule* module = ir_builder_get_module(builder);
    IRFunction* probe = find_function_by_suffix(module, "probe");
    ASSERT(probe != nullptr, "probe function should be present in IR");
    const IRInstruction* path = find_call_by_name(probe, "_net_http_frame_path");
    const IRInstruction* response = find_call_by_name(probe, "_net_http_response_text");
    ASSERT(path != nullptr, "request-frame builtin call should be present");
    ASSERT(response != nullptr, "terminal response builtin call should be present");
    ASSERT_EQ(path->call.effect, IR_CALL_EFFECT_HTTP_REQUEST_FRAME_READ,
              "request-frame call should retain its semantic effect in IR");
    ASSERT_EQ(response->call.effect, IR_CALL_EFFECT_HTTP_RESPONSE_TERMINAL,
              "terminal response call should retain its semantic effect in IR");

    teardown();
    TEST_PASS();
}

TEST(test_w15_function_effect_metadata_reaches_ir_function_refs) {
    setup();
    const char* source =
        "func probe(value: any) {\n"
        "    let ignored = _string_callable_name(value)\n"
        "}\n";
    ASTProgram* program = parse_source(source);
    ASSERT(program != nullptr, "function-effect source should parse");

    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, g_type_ctx, g_arena);
    ASSERT(analyzer != nullptr, "semantic analyzer should be created");
    ASSERT(semantic_register_builtins(analyzer), "builtin contracts should register");
    analyzer->source_path = "engine/vj/cpp/std/string.vj";
    ASSERT(semantic_analyze(analyzer, program), "function-effect semantic analysis failed");

    Symbol* callable_name = symbol_table_lookup(analyzer->symbol_table, "_string_callable_name");
    ASSERT(callable_name != nullptr, "callable-name builtin should be registered");
    const VJBuiltinContractSpec* callable_name_spec = nullptr;
    for (size_t i = 0; i < vj_string_builtin_contract_count; ++i) {
        if (strcmp(vj_string_builtin_contracts[i].name, "_string_callable_name") == 0) {
            callable_name_spec = &vj_string_builtin_contracts[i];
            break;
        }
    }
    ASSERT(callable_name_spec != nullptr, "callable-name contract row should be present");
    ASSERT(vj_function_effect_is_known(callable_name_spec->function_effects),
           "string contract should expose its explicit pure effect");
    ASSERT(vj_function_effect_has(callable_name_spec->function_effects, VJ_FUNCTION_EFFECT_PURE),
           "string contract should classify the operation as pure");
    ASSERT(!vj_function_effect_has(callable_name_spec->function_effects, VJ_FUNCTION_EFFECT_MUTATING),
           "pure string contract must not acquire a mutating effect");

    ASSERT(vj_function_effect_is_known(callable_name->function_effects),
           "contract-owned builtin binding should expose its effect");
    ASSERT(vj_function_effect_has(callable_name->function_effects, VJ_FUNCTION_EFFECT_PURE),
           "contract-owned builtin symbol should expose pure metadata");

    constexpr VJFunctionEffectMask effects =
        VJ_FUNCTION_EFFECT_PURE | VJ_FUNCTION_EFFECT_MUTATING |
        VJ_FUNCTION_EFFECT_BLOCKING | VJ_FUNCTION_EFFECT_ASYNC |
        VJ_FUNCTION_EFFECT_UNSAFE_NATIVE | VJ_FUNCTION_EFFECT_RESOURCE_CONSUMING;
    ASSERT(vj_function_effect_has(effects, VJ_FUNCTION_EFFECT_PURE), "pure bit should be exposed");
    ASSERT(vj_function_effect_has(effects, VJ_FUNCTION_EFFECT_MUTATING),
           "mutating bit should be exposed");
    ASSERT(vj_function_effect_has(effects, VJ_FUNCTION_EFFECT_BLOCKING),
           "blocking bit should be exposed");
    ASSERT(vj_function_effect_has(effects, VJ_FUNCTION_EFFECT_ASYNC),
           "async bit should be exposed");
    ASSERT(vj_function_effect_has(effects, VJ_FUNCTION_EFFECT_UNSAFE_NATIVE),
           "unsafe/native bit should be exposed");
    ASSERT(vj_function_effect_has(effects, VJ_FUNCTION_EFFECT_RESOURCE_CONSUMING),
           "resource-consuming bit should be exposed");

    callable_name->function_effects = effects;
    IRBuilder* builder = ir_builder_create("w15_function_effect_metadata");
    ASSERT(builder != nullptr, "IR builder should be created");
    ASSERT(ir_builder_build_program(builder, program, analyzer->symbol_table, nullptr),
           "function-effect IR build failed");

    IRModule* module = ir_builder_get_module(builder);
    IRFunction* probe = find_function_by_suffix(module, "probe");
    ASSERT(probe != nullptr, "probe function should be present in IR");
    const IRInstruction* callable = find_call_by_name(probe, "_string_callable_name");
    ASSERT(callable != nullptr && callable->call.function != nullptr,
           "callable-name call should carry a function reference");
    ASSERT_EQ(callable->call.function->function_effects, effects,
              "function-effect metadata should reach the IR function reference");

    ir_builder_destroy(builder);
    teardown();
    TEST_PASS();
}

TEST(test_w15_path_function_effect_metadata_reaches_ir_function_refs) {
    setup();
    const char* source =
        "func probe() {\n"
        "    let normalized = _path_normalize(\"a/./b\")\n"
        "    let resolved = _path_resolve_symlinks(\"a/./b\")\n"
        "}\n";
    ASTProgram* program = parse_source(source);
    ASSERT(program != nullptr, "path effect source should parse");

    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, g_type_ctx, g_arena);
    ASSERT(analyzer != nullptr, "semantic analyzer should be created");
    ASSERT(semantic_register_builtins(analyzer), "builtin contracts should register");
    analyzer->source_path = "engine/vj/cpp/std/path.vj";
    ASSERT(semantic_analyze(analyzer, program), "path effect semantic analysis failed");

    const VJBuiltinContractSpec* path_normalize_spec = nullptr;
    const VJBuiltinContractSpec* path_resolve_symlinks_spec = nullptr;
    for (size_t i = 0; i < vj_path_builtin_contract_count; ++i) {
        if (strcmp(vj_path_builtin_contracts[i].name, "_path_normalize") == 0) {
            path_normalize_spec = &vj_path_builtin_contracts[i];
        } else if (strcmp(vj_path_builtin_contracts[i].name, "_path_resolve_symlinks") == 0) {
            path_resolve_symlinks_spec = &vj_path_builtin_contracts[i];
        }
    }
    ASSERT(path_normalize_spec != nullptr, "path normalize contract row should be present");
    ASSERT(path_resolve_symlinks_spec != nullptr,
           "path resolve-symlinks contract row should be present");
    ASSERT_EQ(path_normalize_spec->function_effects, VJ_FUNCTION_EFFECT_PURE,
              "lexical path contract should classify normalize as pure");
    ASSERT_EQ(path_resolve_symlinks_spec->function_effects, VJ_FUNCTION_EFFECT_UNKNOWN,
              "filesystem-aware path contract should remain conservative unknown");

    Symbol* path_normalize = symbol_table_lookup(analyzer->symbol_table, "_path_normalize");
    Symbol* path_resolve_symlinks =
        symbol_table_lookup(analyzer->symbol_table, "_path_resolve_symlinks");
    ASSERT(path_normalize != nullptr, "path normalize builtin should be registered");
    ASSERT(path_resolve_symlinks != nullptr,
           "path resolve-symlinks builtin should be registered");
    ASSERT_EQ(path_normalize->function_effects, VJ_FUNCTION_EFFECT_PURE,
              "path normalize symbol should carry pure metadata");
    ASSERT_EQ(path_resolve_symlinks->function_effects, VJ_FUNCTION_EFFECT_UNKNOWN,
              "path resolve-symlinks symbol should preserve unknown metadata");

    IRBuilder* builder = ir_builder_create("w15_path_function_effect_metadata");
    ASSERT(builder != nullptr, "IR builder should be created");
    ASSERT(ir_builder_build_program(builder, program, analyzer->symbol_table, nullptr),
           "path effect IR build failed");

    IRModule* module = ir_builder_get_module(builder);
    IRFunction* probe = find_function_by_suffix(module, "probe");
    ASSERT(probe != nullptr, "probe function should be present in IR");
    const IRInstruction* normalized = find_call_by_name(probe, "_path_normalize");
    const IRInstruction* resolved = find_call_by_name(probe, "_path_resolve_symlinks");
    ASSERT(normalized != nullptr && normalized->call.function != nullptr,
           "path normalize call should carry a function reference");
    ASSERT(resolved != nullptr && resolved->call.function != nullptr,
           "path resolve-symlinks call should carry a function reference");
    ASSERT_EQ(normalized->call.function->function_effects, VJ_FUNCTION_EFFECT_PURE,
              "path normalize effect should reach the IR function reference");
    ASSERT_EQ(resolved->call.function->function_effects, VJ_FUNCTION_EFFECT_UNKNOWN,
              "path resolve-symlinks effect should remain unknown in the IR reference");

    ir_builder_destroy(builder);
    teardown();
    TEST_PASS();
}

TEST(test_w15_trusted_express_export_effect_uses_export_name_not_link_name) {
    ASSERT_EQ(vj_express_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "stdlib/express/response.vj", "sendText"),
              VJBuiltinContractEffect::HttpResponseTerminal,
              "trusted Express export should receive terminal-response effect");
    ASSERT_EQ(vj_express_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "stdlib/express/response.vj",
                  "sendJsonWithApiTransportHeaders"),
              VJBuiltinContractEffect::HttpResponseTerminal,
              "API-header JSON export should receive terminal-response effect");
    ASSERT_EQ(vj_express_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "stdlib/express/response.vj",
                  "_sendJsonWithApiTransportHeaders"),
              VJBuiltinContractEffect::HttpResponseTerminal,
              "trusted API-header alias should receive terminal-response effect");
    ASSERT_EQ(vj_express_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "stdlib/express/response.vj",
                  "vj_express_response_sendText"),
              VJBuiltinContractEffect::Unknown,
              "compiler link name must not be mistaken for a public export name");
    ASSERT_EQ(vj_express_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "project/express/response.vj", "sendText"),
              VJBuiltinContractEffect::Unknown,
              "project-local lookalike module must not receive Express effect");

    TEST_PASS();
}

TEST(test_w15_public_path_wrapper_effect_metadata_is_trusted_and_propagated) {
    setup();
    ImportedEntryIRFixture fixture{};
    ASSERT(create_imported_entry_ir_fixture("tests/misc/testStdPathEffectPropagation.vj",
                                             "w15_public_path_effects", &fixture),
           "public path effect fixture should load and build");

    SymbolTable* symbols = (SymbolTable*)fixture.entry_module->semantic_symbol_table;
    Symbol* namespace_normalize = symbol_table_lookup(symbols, "path::normalize");
    Symbol* named_normalize = symbol_table_lookup(symbols, "normalizePath");
    Symbol* namespace_resolve = symbol_table_lookup(symbols, "path::resolveSymlinks");
    ASSERT(namespace_normalize != nullptr, "namespace path wrapper should be imported");
    ASSERT(named_normalize != nullptr, "named path wrapper should be imported");
    ASSERT(namespace_resolve != nullptr, "filesystem-aware path wrapper should be imported");
    ASSERT_EQ(namespace_normalize->function_effects, VJ_FUNCTION_EFFECT_PURE,
              "trusted lexical path wrapper should carry pure metadata");
    ASSERT_EQ(named_normalize->function_effects, VJ_FUNCTION_EFFECT_PURE,
              "named lexical path wrapper should carry pure metadata");
    ASSERT_EQ(namespace_resolve->function_effects, VJ_FUNCTION_EFFECT_UNKNOWN,
              "filesystem-aware path wrapper must remain conservatively unknown");

    IRFunction* main_func = find_function_by_suffix(fixture.module, "main");
    ASSERT(main_func != nullptr, "public path effect fixture should emit main");
    const IRInstruction* normalize_call = find_call_by_suffix(main_func, "::normalize");
    ASSERT(normalize_call != nullptr && normalize_call->call.function != nullptr,
           "namespace path wrapper call should carry a function reference");
    ASSERT_EQ(normalize_call->call.function->function_effects, VJ_FUNCTION_EFFECT_PURE,
              "public wrapper effect should reach its IR function reference");

    ASSERT_EQ(vj_std_path_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "engine/vj/cpp/std/path.vj", "normalize"),
              VJ_FUNCTION_EFFECT_PURE,
              "canonical std.path export should receive pure metadata");
    ASSERT_EQ(vj_std_path_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "project/std/path.vj", "normalize"),
              VJ_FUNCTION_EFFECT_UNKNOWN,
              "project-local lookalike path module must not receive pure metadata");
    ASSERT_EQ(vj_std_path_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "engine/vj/cpp/std/path.vj", "resolveSymlinks"),
              VJ_FUNCTION_EFFECT_UNKNOWN,
              "filesystem-aware path export must remain unknown");

    ir_builder_destroy(fixture.builder);
    teardown();
    TEST_PASS();
}

TEST(test_w15_public_string_wrapper_effect_metadata_is_trusted_and_propagated) {
    setup();
    ImportedEntryIRFixture fixture{};
    ASSERT(create_imported_entry_ir_fixture("tests/misc/testStdStringEffectPropagation.vj",
                                             "w15_public_string_effects", &fixture),
           "public string effect fixture should load and build");

    SymbolTable* symbols = (SymbolTable*)fixture.entry_module->semantic_symbol_table;
    Symbol* namespace_concat = symbol_table_lookup(symbols, "string::concat");
    Symbol* named_concat = symbol_table_lookup(symbols, "concatStrings");
    Symbol* namespace_missing = symbol_table_lookup(symbols, "string::normalizeNfc");
    Symbol* safe_identifier = symbol_table_lookup(symbols, "safeIdentifier");
    ASSERT(namespace_concat != nullptr, "namespace string wrapper should be imported");
    ASSERT(named_concat != nullptr, "named string wrapper should be imported");
    ASSERT(namespace_missing != nullptr, "normalization string wrapper should be imported");
    ASSERT(safe_identifier != nullptr, "string predicate fixture should be declared");
    ASSERT_EQ(namespace_concat->function_effects, VJ_FUNCTION_EFFECT_PURE,
              "trusted string wrapper should carry pure metadata");
    ASSERT_EQ(named_concat->function_effects, VJ_FUNCTION_EFFECT_PURE,
              "named string wrapper should carry pure metadata");
    ASSERT_EQ(namespace_missing->function_effects, VJ_FUNCTION_EFFECT_PURE,
              "normalization string wrapper should carry pure metadata");
    ASSERT_EQ(safe_identifier->function_effects, VJ_FUNCTION_EFFECT_PURE,
              "byte length and ASCII membership should preserve pure effect inference");

    IRFunction* main_func = find_function_by_suffix(fixture.module, "main");
    ASSERT(main_func != nullptr, "public string effect fixture should emit main");
    const IRInstruction* concat_call = find_call_by_suffix(main_func, "::concat");
    ASSERT(concat_call != nullptr && concat_call->call.function != nullptr,
           "namespace string wrapper call should carry a function reference");
    ASSERT_EQ(concat_call->call.function->function_effects, VJ_FUNCTION_EFFECT_PURE,
              "public string wrapper effect should reach its IR function reference");

    ASSERT_EQ(vj_std_string_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "engine/vj/cpp/std/string.vj", "concat"),
              VJ_FUNCTION_EFFECT_PURE,
              "canonical std.string export should receive pure metadata");
    ASSERT_EQ(vj_std_string_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "engine/vj/cpp/std/string.vj", "byteLen"),
              VJ_FUNCTION_EFFECT_PURE,
              "canonical byte length helper should receive pure metadata");
    ASSERT_EQ(vj_std_string_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "engine/vj/cpp/std/string.vj", "allAsciiIn"),
              VJ_FUNCTION_EFFECT_PURE,
              "canonical ASCII membership helper should receive pure metadata");
    ASSERT_EQ(vj_std_string_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "project/std/string.vj", "concat"),
              VJ_FUNCTION_EFFECT_UNKNOWN,
              "project-local lookalike string module must not receive pure metadata");
    ASSERT_EQ(vj_std_string_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "project/std/string.vj", "allAsciiIn"),
              VJ_FUNCTION_EFFECT_UNKNOWN,
              "project-local lookalike helper must not receive pure metadata");
    ASSERT_EQ(vj_std_string_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "engine/vj/cpp/std/string.vj", "unknownFunction"),
              VJ_FUNCTION_EFFECT_UNKNOWN,
              "unclassified string export must remain unknown");

    ir_builder_destroy(fixture.builder);
    teardown();
    TEST_PASS();
}

TEST(test_w15_public_math_wrapper_effect_metadata_is_trusted_and_conservative) {
    setup();
    ImportedEntryIRFixture fixture{};
    ASSERT(create_imported_entry_ir_fixture("tests/misc/testStdMathEffectPropagation.vj",
                                             "w15_public_math_effects", &fixture),
           "public math effect fixture should load and build");

    SymbolTable* symbols = (SymbolTable*)fixture.entry_module->semantic_symbol_table;
    Symbol* namespace_sqrt = symbol_table_lookup(symbols, "math::sqrt");
    Symbol* named_sqrt = symbol_table_lookup(symbols, "squareRoot");
    Symbol* random = symbol_table_lookup(symbols, "randomValue");
    ASSERT(namespace_sqrt != nullptr, "namespace math wrapper should be imported");
    ASSERT(named_sqrt != nullptr, "named math wrapper should be imported");
    ASSERT(random != nullptr, "random math wrapper should be imported");
    ASSERT_EQ(namespace_sqrt->function_effects, VJ_FUNCTION_EFFECT_PURE,
              "trusted deterministic math wrapper should carry pure metadata");
    ASSERT_EQ(named_sqrt->function_effects, VJ_FUNCTION_EFFECT_PURE,
              "named deterministic math wrapper should carry pure metadata");
    ASSERT_EQ(random->function_effects, VJ_FUNCTION_EFFECT_UNKNOWN,
              "random-state math wrapper must remain conservatively unknown");

    IRFunction* main_func = find_function_by_suffix(fixture.module, "main");
    ASSERT(main_func != nullptr, "public math effect fixture should emit main");
    const IRInstruction* sqrt_call = find_call_by_suffix(main_func, "::sqrt");
    ASSERT(sqrt_call != nullptr && sqrt_call->call.function != nullptr,
           "namespace math wrapper call should carry a function reference");
    ASSERT_EQ(sqrt_call->call.function->function_effects, VJ_FUNCTION_EFFECT_PURE,
              "public math wrapper effect should reach its IR function reference");

    ASSERT_EQ(vj_std_math_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "engine/vj/cpp/std/math.vj", "sqrt"),
              VJ_FUNCTION_EFFECT_PURE,
              "canonical std.math export should receive pure metadata");
    ASSERT_EQ(vj_std_math_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "project/std/math.vj", "sqrt"),
              VJ_FUNCTION_EFFECT_UNKNOWN,
              "project-local lookalike math module must not receive pure metadata");
    ASSERT_EQ(vj_std_math_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "engine/vj/cpp/std/math.vj", "random"),
              VJ_FUNCTION_EFFECT_UNKNOWN,
              "random-state math export must remain unknown");

    ir_builder_destroy(fixture.builder);
    teardown();
    TEST_PASS();
}

TEST(test_w15_public_array_wrapper_effect_metadata_is_trusted_and_conservative) {
    setup();
    ImportedEntryIRFixture fixture{};
    ASSERT(create_imported_entry_ir_fixture("tests/misc/testStdArrayEffectPropagation.vj",
                                             "w15_public_array_effects", &fixture),
           "public array effect fixture should load and build");

    SymbolTable* symbols = (SymbolTable*)fixture.entry_module->semantic_symbol_table;
    Symbol* namespace_len = symbol_table_lookup(symbols, "array::len");
    Symbol* named_get_at = symbol_table_lookup(symbols, "arrayGetAt");
    Symbol* named_push = symbol_table_lookup(symbols, "arrayPush");
    ASSERT(namespace_len != nullptr, "namespace array wrapper should be imported");
    ASSERT(named_get_at != nullptr, "named array wrapper should be imported");
    ASSERT(named_push != nullptr, "array update wrapper should be imported");
    ASSERT_EQ(namespace_len->function_effects, VJ_FUNCTION_EFFECT_PURE,
              "trusted array observation should carry pure metadata");
    ASSERT_EQ(named_get_at->function_effects, VJ_FUNCTION_EFFECT_PURE,
              "named array observation should carry pure metadata");
    ASSERT_EQ(named_push->function_effects, VJ_FUNCTION_EFFECT_UNKNOWN,
              "array update wrapper must remain conservatively unknown");

    IRFunction* main_func = find_function_by_suffix(fixture.module, "main");
    ASSERT(main_func != nullptr, "public array effect fixture should emit main");
    const IRInstruction* len_call = find_call_by_suffix(main_func, "::len");
    ASSERT(len_call != nullptr && len_call->call.function != nullptr,
           "namespace array wrapper call should carry a function reference");
    ASSERT_EQ(len_call->call.function->function_effects, VJ_FUNCTION_EFFECT_PURE,
              "public array wrapper effect should reach its IR function reference");

    ASSERT_EQ(vj_std_array_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "engine/vj/cpp/std/array.vj", "len"),
              VJ_FUNCTION_EFFECT_PURE,
              "canonical std.array observation should receive pure metadata");
    ASSERT_EQ(vj_std_array_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "project/std/array.vj", "len"),
              VJ_FUNCTION_EFFECT_UNKNOWN,
              "project-local lookalike array module must not receive pure metadata");
    ASSERT_EQ(vj_std_array_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "engine/vj/cpp/std/array.vj", "push"),
              VJ_FUNCTION_EFFECT_UNKNOWN,
              "array update export must remain unknown");

    ir_builder_destroy(fixture.builder);
    teardown();
    TEST_PASS();
}

TEST(test_w15_public_bytes_wrapper_effect_metadata_is_trusted_and_conservative) {
    setup();
    ImportedEntryIRFixture fixture{};
    ASSERT(create_imported_entry_ir_fixture("tests/misc/testStdBytesEffectPropagation.vj",
                                             "w15_public_bytes_effects", &fixture),
           "public bytes effect fixture should load and build");

    SymbolTable* symbols = (SymbolTable*)fixture.entry_module->semantic_symbol_table;
    Symbol* namespace_len = symbol_table_lookup(symbols, "bytes::len");
    Symbol* named_get = symbol_table_lookup(symbols, "bytesGet");
    Symbol* named_set = symbol_table_lookup(symbols, "bytesSet");
    ASSERT(namespace_len != nullptr, "namespace bytes wrapper should be imported");
    ASSERT(named_get != nullptr, "named bytes wrapper should be imported");
    ASSERT(named_set != nullptr, "bytes update wrapper should be imported");
    ASSERT_EQ(namespace_len->function_effects, VJ_FUNCTION_EFFECT_PURE,
              "trusted bytes observation should carry pure metadata");
    ASSERT_EQ(named_get->function_effects, VJ_FUNCTION_EFFECT_PURE,
              "named bytes observation should carry pure metadata");
    ASSERT_EQ(named_set->function_effects, VJ_FUNCTION_EFFECT_UNKNOWN,
              "bytes update wrapper must remain conservatively unknown");

    IRFunction* main_func = find_function_by_suffix(fixture.module, "main");
    ASSERT(main_func != nullptr, "public bytes effect fixture should emit main");
    const IRInstruction* len_call = find_call_by_suffix(main_func, "::len");
    ASSERT(len_call != nullptr && len_call->call.function != nullptr,
           "namespace bytes wrapper call should carry a function reference");
    ASSERT_EQ(len_call->call.function->function_effects, VJ_FUNCTION_EFFECT_PURE,
              "public bytes wrapper effect should reach its IR function reference");

    ASSERT_EQ(vj_std_bytes_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "engine/vj/cpp/std/bytes.vj", "len"),
              VJ_FUNCTION_EFFECT_PURE,
              "canonical std.bytes observation should receive pure metadata");
    ASSERT_EQ(vj_std_bytes_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "project/std/bytes.vj", "len"),
              VJ_FUNCTION_EFFECT_UNKNOWN,
              "project-local lookalike bytes module must not receive pure metadata");
    ASSERT_EQ(vj_std_bytes_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "engine/vj/cpp/std/bytes.vj", "set"),
              VJ_FUNCTION_EFFECT_UNKNOWN,
              "bytes update export must remain unknown");

    ir_builder_destroy(fixture.builder);
    teardown();
    TEST_PASS();
}

TEST(test_w15_public_object_wrapper_effect_metadata_is_trusted_and_conservative) {
    setup();
    ImportedEntryIRFixture fixture{};
    ASSERT(create_imported_entry_ir_fixture("tests/misc/testStdObjectEffectPropagation.vj",
                                             "w15_public_object_effects", &fixture),
           "public object effect fixture should load and build");

    SymbolTable* symbols = (SymbolTable*)fixture.entry_module->semantic_symbol_table;
    Symbol* namespace_has = symbol_table_lookup(symbols, "objectUtil::has");
    Symbol* named_get = symbol_table_lookup(symbols, "objectGet");
    Symbol* named_set = symbol_table_lookup(symbols, "objectSet");
    ASSERT(namespace_has != nullptr, "namespace object wrapper should be imported");
    ASSERT(named_get != nullptr, "named object wrapper should be imported");
    ASSERT(named_set != nullptr, "object update wrapper should be imported");
    ASSERT_EQ(namespace_has->function_effects, VJ_FUNCTION_EFFECT_PURE,
              "trusted object observation should carry pure metadata");
    ASSERT_EQ(named_get->function_effects, VJ_FUNCTION_EFFECT_PURE,
              "named object observation should carry pure metadata");
    ASSERT_EQ(named_set->function_effects, VJ_FUNCTION_EFFECT_UNKNOWN,
              "object update wrapper must remain conservatively unknown");

    IRFunction* main_func = find_function_by_suffix(fixture.module, "main");
    ASSERT(main_func != nullptr, "public object effect fixture should emit main");
    const IRInstruction* has_call = find_call_by_suffix(main_func, "::has");
    ASSERT(has_call != nullptr && has_call->call.function != nullptr,
           "namespace object wrapper call should carry a function reference");
    ASSERT_EQ(has_call->call.function->function_effects, VJ_FUNCTION_EFFECT_PURE,
              "public object wrapper effect should reach its IR function reference");

    ASSERT_EQ(vj_std_object_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "engine/vj/cpp/std/object.vj", "has"),
              VJ_FUNCTION_EFFECT_PURE,
              "canonical std.object observation should receive pure metadata");
    ASSERT_EQ(vj_std_object_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "project/std/object.vj", "has"),
              VJ_FUNCTION_EFFECT_UNKNOWN,
              "project-local lookalike object module must not receive pure metadata");
    ASSERT_EQ(vj_std_object_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "engine/vj/cpp/std/object.vj", "set"),
              VJ_FUNCTION_EFFECT_UNKNOWN,
              "object update export must remain unknown");

    ir_builder_destroy(fixture.builder);
    teardown();
    TEST_PASS();
}

TEST(test_w15_public_collections_wrapper_effect_metadata_is_trusted_and_conservative) {
    setup();
    ImportedEntryIRFixture fixture{};
    ASSERT(create_imported_entry_ir_fixture("tests/misc/testStdCollectionsEffectPropagation.vj",
                                             "w15_public_collections_effects", &fixture),
           "public collections effect fixture should load and build");

    SymbolTable* symbols = (SymbolTable*)fixture.entry_module->semantic_symbol_table;
    Symbol* namespace_has = symbol_table_lookup(symbols, "collections::typedMapHas");
    Symbol* named_get = symbol_table_lookup(symbols, "collectionsGet");
    Symbol* named_set = symbol_table_lookup(symbols, "collectionsSet");
    ASSERT(namespace_has != nullptr, "namespace collections wrapper should be imported");
    ASSERT(named_get != nullptr, "named collections wrapper should be imported");
    ASSERT(named_set != nullptr, "collections update wrapper should be imported");
    ASSERT_EQ(namespace_has->function_effects, VJ_FUNCTION_EFFECT_PURE,
              "trusted collections observation should carry pure metadata");
    ASSERT_EQ(named_get->function_effects, VJ_FUNCTION_EFFECT_PURE,
              "named collections observation should carry pure metadata");
    ASSERT_EQ(named_set->function_effects, VJ_FUNCTION_EFFECT_UNKNOWN,
              "collections update wrapper must remain conservatively unknown");

    IRFunction* main_func = find_function_by_suffix(fixture.module, "main");
    ASSERT(main_func != nullptr, "public collections effect fixture should emit main");
    const IRInstruction* has_call = find_call_by_suffix(main_func, "::typedMapHas");
    ASSERT(has_call != nullptr && has_call->call.function != nullptr,
           "namespace collections wrapper call should carry a function reference");
    ASSERT_EQ(has_call->call.function->function_effects, VJ_FUNCTION_EFFECT_PURE,
              "public collections wrapper effect should reach its IR function reference");

    ASSERT_EQ(vj_std_collections_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "engine/vj/cpp/std/collections.vj", "typedMapHas"),
              VJ_FUNCTION_EFFECT_PURE,
              "canonical std.collections observation should receive pure metadata");
    ASSERT_EQ(vj_std_collections_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "project/std/collections.vj", "typedMapHas"),
              VJ_FUNCTION_EFFECT_UNKNOWN,
              "project-local lookalike collections module must not receive pure metadata");
    ASSERT_EQ(vj_std_collections_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "engine/vj/cpp/std/collections.vj", "typedMapSet"),
              VJ_FUNCTION_EFFECT_UNKNOWN,
              "collections update export must remain unknown");

    ir_builder_destroy(fixture.builder);
    teardown();
    TEST_PASS();
}

TEST(test_w15_public_markdown_wrapper_effect_metadata_is_trusted_and_conservative) {
    setup();
    ImportedEntryIRFixture fixture{};
    ASSERT(create_imported_entry_ir_fixture("tests/misc/testStdMarkdownEffectPropagation.vj",
                                             "w15_public_markdown_effects", &fixture),
           "public markdown effect fixture should load and build");

    SymbolTable* symbols = (SymbolTable*)fixture.entry_module->semantic_symbol_table;
    Symbol* namespace_render = symbol_table_lookup(symbols, "markdown::renderHtml");
    Symbol* named_render = symbol_table_lookup(symbols, "renderMarkdown");
    ASSERT(namespace_render != nullptr, "namespace markdown wrapper should be imported");
    ASSERT(named_render != nullptr, "named markdown wrapper should be imported");
    ASSERT_EQ(namespace_render->function_effects, VJ_FUNCTION_EFFECT_PURE,
              "trusted markdown transformation should carry pure metadata");
    ASSERT_EQ(named_render->function_effects, VJ_FUNCTION_EFFECT_PURE,
              "named markdown transformation should carry pure metadata");

    IRFunction* main_func = find_function_by_suffix(fixture.module, "main");
    ASSERT(main_func != nullptr, "public markdown effect fixture should emit main");
    const IRInstruction* render_call = find_call_by_suffix(main_func, "::renderHtml");
    ASSERT(render_call != nullptr && render_call->call.function != nullptr,
           "namespace markdown wrapper call should carry a function reference");
    ASSERT_EQ(render_call->call.function->function_effects, VJ_FUNCTION_EFFECT_PURE,
              "public markdown wrapper effect should reach its IR function reference");

    ASSERT_EQ(vj_std_markdown_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "engine/vj/cpp/std/markdown.vj", "renderHtml"),
              VJ_FUNCTION_EFFECT_PURE,
              "canonical std.markdown export should receive pure metadata");
    ASSERT_EQ(vj_std_markdown_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "project/std/markdown.vj", "renderHtml"),
              VJ_FUNCTION_EFFECT_UNKNOWN,
              "project-local lookalike markdown module must not receive pure metadata");
    ASSERT_EQ(vj_std_markdown_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "engine/vj/cpp/std/markdown.vj", "unknown"),
              VJ_FUNCTION_EFFECT_UNKNOWN,
              "unclassified markdown export must remain unknown");

    ir_builder_destroy(fixture.builder);
    teardown();
    TEST_PASS();
}

TEST(test_w15_public_re_wrapper_effect_metadata_is_trusted_and_conservative) {
    setup();
    ImportedEntryIRFixture fixture{};
    ASSERT(create_imported_entry_ir_fixture("tests/misc/testStdReEffectPropagation.vj",
                                             "w15_public_re_effects", &fixture),
           "public re effect fixture should load and build");

    SymbolTable* symbols = (SymbolTable*)fixture.entry_module->semantic_symbol_table;
    Symbol* namespace_test = symbol_table_lookup(symbols, "re::test");
    Symbol* named_match = symbol_table_lookup(symbols, "regexMatch");
    Symbol* named_create = symbol_table_lookup(symbols, "regexCreate");
    ASSERT(namespace_test != nullptr, "namespace re wrapper should be imported");
    ASSERT(named_match != nullptr, "named re wrapper should be imported");
    ASSERT(named_create != nullptr, "re handle creation wrapper should be imported");
    ASSERT_EQ(namespace_test->function_effects, VJ_FUNCTION_EFFECT_PURE,
              "trusted regex observation should carry pure metadata");
    ASSERT_EQ(named_match->function_effects, VJ_FUNCTION_EFFECT_PURE,
              "named regex observation should carry pure metadata");
    ASSERT_EQ(named_create->function_effects, VJ_FUNCTION_EFFECT_UNKNOWN,
              "regex handle creation must remain conservatively unknown");

    IRFunction* main_func = find_function_by_suffix(fixture.module, "main");
    ASSERT(main_func != nullptr, "public re effect fixture should emit main");
    const IRInstruction* test_call = find_call_by_suffix(main_func, "::test");
    ASSERT(test_call != nullptr && test_call->call.function != nullptr,
           "namespace re wrapper call should carry a function reference");
    ASSERT_EQ(test_call->call.function->function_effects, VJ_FUNCTION_EFFECT_PURE,
              "public re wrapper effect should reach its IR function reference");

    ASSERT_EQ(vj_std_re_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "engine/vj/cpp/std/re.vj", "test"),
              VJ_FUNCTION_EFFECT_PURE,
              "canonical std.re observation should receive pure metadata");
    ASSERT_EQ(vj_std_re_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "project/std/re.vj", "test"),
              VJ_FUNCTION_EFFECT_UNKNOWN,
              "project-local lookalike re module must not receive pure metadata");
    ASSERT_EQ(vj_std_re_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "engine/vj/cpp/std/re.vj", "create"),
              VJ_FUNCTION_EFFECT_UNKNOWN,
              "regex handle creation export must remain unknown");

    ir_builder_destroy(fixture.builder);
    teardown();
    TEST_PASS();
}

TEST(test_w15_public_process_blocking_effect_metadata_is_trusted_and_conservative) {
    setup();
    ImportedEntryIRFixture fixture{};
    ASSERT(create_imported_entry_ir_fixture("tests/misc/testStdProcessEffectPropagation.vj",
                                             "w15_public_process_effects", &fixture),
           "public process effect fixture should load and build");

    SymbolTable* symbols = (SymbolTable*)fixture.entry_module->semantic_symbol_table;
    Symbol* namespace_wait = symbol_table_lookup(symbols, "process::waitFor");
    Symbol* namespace_is_process = symbol_table_lookup(symbols, "process::isProcess");
    ASSERT(namespace_wait != nullptr, "namespace process waitFor wrapper should be imported");
    ASSERT(namespace_is_process != nullptr,
           "namespace process isProcess wrapper should be imported");
    ASSERT_EQ(namespace_wait->function_effects,
              VJ_FUNCTION_EFFECT_BLOCKING | VJ_FUNCTION_EFFECT_UNSAFE_NATIVE,
              "trusted process waitFor wrapper should carry blocking native metadata");
    ASSERT_EQ(namespace_is_process->function_effects, VJ_FUNCTION_EFFECT_UNKNOWN,
              "unclassified process observation must remain conservatively unknown");

    IRFunction* probe_func = find_function_by_suffix(fixture.module, "safeProbe$asyncBody");
    ASSERT(probe_func != nullptr, "public process effect fixture should emit safeProbe");
    const IRInstruction* is_process_call = find_call_by_suffix(probe_func, "::isProcess");
    ASSERT(is_process_call != nullptr && is_process_call->call.function != nullptr,
           "namespace process observation call should carry a function reference");
    ASSERT_EQ(is_process_call->call.function->function_effects, VJ_FUNCTION_EFFECT_UNKNOWN,
              "unclassified process observation must remain unknown in IR");

    ASSERT_EQ(vj_std_process_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "engine/vj/cpp/std/process.vj", "waitFor"),
              VJ_FUNCTION_EFFECT_BLOCKING | VJ_FUNCTION_EFFECT_UNSAFE_NATIVE,
              "canonical std.process waitFor export should receive blocking metadata");
    ASSERT_EQ(vj_std_process_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "project/std/process.vj", "waitFor"),
              VJ_FUNCTION_EFFECT_UNKNOWN,
              "project-local lookalike process module must remain unknown");
    ASSERT_EQ(vj_std_process_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "engine/vj/cpp/std/process.vj", "isProcess"),
              VJ_FUNCTION_EFFECT_UNKNOWN,
              "unclassified process export must remain unknown");

    ir_builder_destroy(fixture.builder);
    teardown();
    TEST_PASS();
}

TEST(test_w15_public_time_sleep_blocking_effect_metadata_is_trusted_and_conservative) {
    setup();
    ImportedEntryIRFixture fixture{};
    ASSERT(create_imported_entry_ir_fixture("tests/misc/testStdTimeEffectPropagation.vj",
                                             "w15_public_time_effects", &fixture),
           "public time effect fixture should load and build");

    SymbolTable* symbols = (SymbolTable*)fixture.entry_module->semantic_symbol_table;
    Symbol* namespace_sleep = symbol_table_lookup(symbols, "time::sleep");
    ASSERT(namespace_sleep != nullptr, "namespace time sleep wrapper should be imported");
    ASSERT_EQ(namespace_sleep->function_effects, VJ_FUNCTION_EFFECT_BLOCKING,
              "trusted time sleep wrapper should carry blocking metadata");

    IRFunction* sleep_func = find_function_by_suffix(fixture.module, "syncSleep");
    ASSERT(sleep_func != nullptr, "public time effect fixture should emit syncSleep");
    const IRInstruction* sleep_call = find_call_by_suffix(sleep_func, "::sleep");
    ASSERT(sleep_call != nullptr && sleep_call->call.function != nullptr,
           "time sleep call should carry a function reference");
    ASSERT_EQ(sleep_call->call.function->function_effects, VJ_FUNCTION_EFFECT_BLOCKING,
              "time sleep effect should reach the IR function reference");

    const VJBuiltinContractSpec* sleep_spec = nullptr;
    for (size_t i = 0; i < vj_time_builtin_contract_count; ++i) {
        if (strcmp(vj_time_builtin_contracts[i].name, "_time_sleep") == 0) {
            sleep_spec = &vj_time_builtin_contracts[i];
            break;
        }
    }
    ASSERT(sleep_spec != nullptr, "time sleep contract row should be present");
    ASSERT_EQ(sleep_spec->function_effects, VJ_FUNCTION_EFFECT_BLOCKING,
              "time sleep builtin contract should be blocking");
    ASSERT_EQ(vj_std_time_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "engine/vj/cpp/std/time.vj", "sleep"),
              VJ_FUNCTION_EFFECT_BLOCKING,
              "canonical std.time sleep export should receive blocking metadata");
    ASSERT_EQ(vj_std_time_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "project/std/time.vj", "sleep"),
              VJ_FUNCTION_EFFECT_UNKNOWN,
              "project-local lookalike time module must remain unknown");
    ASSERT_EQ(vj_std_time_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "engine/vj/cpp/std/time.vj", "now"),
              VJ_FUNCTION_EFFECT_UNKNOWN,
              "unclassified time export must remain unknown");

    ir_builder_destroy(fixture.builder);
    teardown();
    TEST_PASS();
}

TEST(test_w15_public_net_http_get_blocking_effect_metadata_is_trusted_and_conservative) {
    setup();
    ImportedEntryIRFixture fixture{};
    ASSERT(create_imported_entry_ir_fixture("tests/misc/testStdNetHttpGetEffectPropagation.vj",
                                             "w15_public_net_http_get_effects", &fixture),
           "public net HTTP GET effect fixture should load and build");

    SymbolTable* symbols = (SymbolTable*)fixture.entry_module->semantic_symbol_table;
    Symbol* namespace_get = symbol_table_lookup(symbols, "net::httpGet");
    ASSERT(namespace_get != nullptr, "namespace net httpGet wrapper should be imported");
    ASSERT_EQ(namespace_get->function_effects,
              VJ_FUNCTION_EFFECT_BLOCKING | VJ_FUNCTION_EFFECT_UNSAFE_NATIVE,
              "trusted net httpGet wrapper should carry blocking native metadata");

    IRFunction* main_func = find_function_by_suffix(fixture.module, "main");
    ASSERT(main_func != nullptr, "public net HTTP GET effect fixture should emit main");
    const IRInstruction* get_call = find_call_by_suffix(main_func, "::httpGet");
    ASSERT(get_call != nullptr && get_call->call.function != nullptr,
           "net httpGet call should carry a function reference");
    ASSERT_EQ(get_call->call.function->function_effects,
              VJ_FUNCTION_EFFECT_BLOCKING | VJ_FUNCTION_EFFECT_UNSAFE_NATIVE,
              "net httpGet effect should reach the IR function reference");

    const VJBuiltinContractSpec* get_spec = nullptr;
    for (size_t i = 0; i < vj_net_http_builtin_contract_count; ++i) {
        if (strcmp(vj_net_http_builtin_contracts[i].name, "_net_http_get") == 0) {
            get_spec = &vj_net_http_builtin_contracts[i];
            break;
        }
    }
    ASSERT(get_spec != nullptr, "net httpGet builtin contract row should be present");
    ASSERT_EQ(get_spec->function_effects,
              VJ_FUNCTION_EFFECT_BLOCKING | VJ_FUNCTION_EFFECT_UNSAFE_NATIVE,
              "net httpGet builtin contract should be blocking and native");
    ASSERT_EQ(vj_std_net_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "engine/vj/cpp/std/net.vj", "httpGet"),
              VJ_FUNCTION_EFFECT_BLOCKING | VJ_FUNCTION_EFFECT_UNSAFE_NATIVE,
              "canonical std.net httpGet export should receive blocking native metadata");
    ASSERT_EQ(vj_std_net_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "project/std/net.vj", "httpGet"),
              VJ_FUNCTION_EFFECT_UNKNOWN,
              "project-local lookalike net module must remain unknown");
    ASSERT_EQ(vj_std_net_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "engine/vj/cpp/std/net.vj", "httpGetResult"),
              VJ_FUNCTION_EFFECT_UNKNOWN,
              "unclassified net export must remain unknown");

    ir_builder_destroy(fixture.builder);
    teardown();
    TEST_PASS();
}

TEST(test_w15_public_fs_exists_blocking_effect_metadata_is_trusted_and_conservative) {
    setup();
    ImportedEntryIRFixture fixture{};
    ASSERT(create_imported_entry_ir_fixture("tests/misc/testStdFsExistsEffectPropagation.vj",
                                             "w15_public_fs_exists_effects", &fixture),
           "public fs exists effect fixture should load and build");

    SymbolTable* symbols = (SymbolTable*)fixture.entry_module->semantic_symbol_table;
    Symbol* namespace_exists = symbol_table_lookup(symbols, "fs::exists");
    ASSERT(namespace_exists != nullptr, "namespace fs exists wrapper should be imported");
    ASSERT_EQ(namespace_exists->function_effects,
              VJ_FUNCTION_EFFECT_BLOCKING | VJ_FUNCTION_EFFECT_UNSAFE_NATIVE,
              "trusted fs exists wrapper should carry blocking native metadata");

    IRFunction* main_func = find_function_by_suffix(fixture.module, "main");
    ASSERT(main_func != nullptr, "public fs exists effect fixture should emit main");
    const IRInstruction* exists_call = find_call_by_suffix(main_func, "::exists");
    ASSERT(exists_call != nullptr && exists_call->call.function != nullptr,
           "fs exists call should carry a function reference");
    ASSERT_EQ(exists_call->call.function->function_effects,
              VJ_FUNCTION_EFFECT_BLOCKING | VJ_FUNCTION_EFFECT_UNSAFE_NATIVE,
              "fs exists effect should reach the IR function reference");

    const VJBuiltinContractSpec* exists_spec = nullptr;
    for (size_t i = 0; i < vj_fs_builtin_contract_count; ++i) {
        if (strcmp(vj_fs_builtin_contracts[i].name, "_fs_exists") == 0) {
            exists_spec = &vj_fs_builtin_contracts[i];
            break;
        }
    }
    ASSERT(exists_spec != nullptr, "fs exists builtin contract row should be present");
    ASSERT_EQ(exists_spec->function_effects,
              VJ_FUNCTION_EFFECT_BLOCKING | VJ_FUNCTION_EFFECT_UNSAFE_NATIVE,
              "fs exists builtin contract should be blocking and native");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "engine/vj/cpp/std/fs.vj", "exists"),
              VJ_FUNCTION_EFFECT_BLOCKING | VJ_FUNCTION_EFFECT_UNSAFE_NATIVE,
              "canonical std.fs exists export should receive blocking native metadata");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "project/std/fs.vj", "exists"),
              VJ_FUNCTION_EFFECT_UNKNOWN,
              "project-local lookalike fs module must remain unknown");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "engine/vj/cpp/std/fs.vj", "scriptFile"),
              VJ_FUNCTION_EFFECT_UNKNOWN,
              "unclassified fs scriptFile export must remain unknown");

    ir_builder_destroy(fixture.builder);
    teardown();
    TEST_PASS();
}

TEST(test_w15_public_fs_exists_result_blocking_effect_metadata_is_trusted_and_conservative) {
    setup();
    ImportedEntryIRFixture fixture{};
    ASSERT(create_imported_entry_ir_fixture("tests/misc/testStdFsExistsResultEffectPropagation.vj",
                                             "w15_public_fs_exists_result_effects", &fixture),
           "public fs existsResult effect fixture should load and build");

    SymbolTable* symbols = (SymbolTable*)fixture.entry_module->semantic_symbol_table;
    Symbol* namespace_exists_result = symbol_table_lookup(symbols, "fs::existsResult");
    ASSERT(namespace_exists_result != nullptr,
           "namespace fs existsResult wrapper should be imported");
    ASSERT_EQ(namespace_exists_result->function_effects,
              VJ_FUNCTION_EFFECT_BLOCKING | VJ_FUNCTION_EFFECT_UNSAFE_NATIVE,
              "trusted fs existsResult wrapper should carry blocking native metadata");

    IRFunction* main_func = find_function_by_suffix(fixture.module, "main");
    ASSERT(main_func != nullptr, "public fs existsResult effect fixture should emit main");
    const IRInstruction* exists_result_call = find_call_by_suffix(main_func, "::existsResult");
    ASSERT(exists_result_call != nullptr && exists_result_call->call.function != nullptr,
           "fs existsResult call should carry a function reference");
    ASSERT_EQ(exists_result_call->call.function->function_effects,
              VJ_FUNCTION_EFFECT_BLOCKING | VJ_FUNCTION_EFFECT_UNSAFE_NATIVE,
              "fs existsResult effect should reach the IR function reference");

    const VJBuiltinContractSpec* exists_result_spec = nullptr;
    for (size_t i = 0; i < vj_fs_builtin_contract_count; ++i) {
        if (strcmp(vj_fs_builtin_contracts[i].name, "_fs_exists_checked") == 0) {
            exists_result_spec = &vj_fs_builtin_contracts[i];
            break;
        }
    }
    ASSERT(exists_result_spec != nullptr,
           "fs exists checked builtin contract row should be present");
    ASSERT_EQ(exists_result_spec->function_effects,
              VJ_FUNCTION_EFFECT_BLOCKING | VJ_FUNCTION_EFFECT_UNSAFE_NATIVE,
              "fs exists checked builtin contract should be blocking and native");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "engine/vj/cpp/std/fs.vj", "existsResult"),
              VJ_FUNCTION_EFFECT_BLOCKING | VJ_FUNCTION_EFFECT_UNSAFE_NATIVE,
              "canonical std.fs existsResult export should receive blocking native metadata");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "project/std/fs.vj", "existsResult"),
              VJ_FUNCTION_EFFECT_UNKNOWN,
              "project-local lookalike fs existsResult must remain unknown");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "engine/vj/cpp/std/fs.vj", "scriptFile"),
              VJ_FUNCTION_EFFECT_UNKNOWN,
              "unclassified fs scriptFile export must remain unknown");

    ir_builder_destroy(fixture.builder);
    teardown();
    TEST_PASS();
}

TEST(test_w15_public_fs_read_blocking_effect_metadata_is_trusted_and_conservative) {
    setup();
    ImportedEntryIRFixture fixture{};
    ASSERT(create_imported_entry_ir_fixture("tests/misc/testStdFsReadEffectPropagation.vj",
                                             "w15_public_fs_read_effects", &fixture),
           "public fs read effect fixture should load and build");

    SymbolTable* symbols = (SymbolTable*)fixture.entry_module->semantic_symbol_table;
    Symbol* namespace_read = symbol_table_lookup(symbols, "fs::read");
    ASSERT(namespace_read != nullptr, "namespace fs read wrapper should be imported");
    ASSERT_EQ(namespace_read->function_effects,
              VJ_FUNCTION_EFFECT_BLOCKING | VJ_FUNCTION_EFFECT_UNSAFE_NATIVE,
              "trusted fs read wrapper should carry blocking native metadata");

    IRFunction* main_func = find_function_by_suffix(fixture.module, "main");
    ASSERT(main_func != nullptr, "public fs read effect fixture should emit main");
    const IRInstruction* read_call = find_call_by_suffix(main_func, "::read");
    ASSERT(read_call != nullptr && read_call->call.function != nullptr,
           "fs read call should carry a function reference");
    ASSERT_EQ(read_call->call.function->function_effects,
              VJ_FUNCTION_EFFECT_BLOCKING | VJ_FUNCTION_EFFECT_UNSAFE_NATIVE,
              "fs read effect should reach the IR function reference");

    const VJBuiltinContractSpec* read_spec = nullptr;
    for (size_t i = 0; i < vj_fs_builtin_contract_count; ++i) {
        if (strcmp(vj_fs_builtin_contracts[i].name, "_fs_read_file") == 0) {
            read_spec = &vj_fs_builtin_contracts[i];
            break;
        }
    }
    ASSERT(read_spec != nullptr, "fs read builtin contract row should be present");
    ASSERT_EQ(read_spec->function_effects,
              VJ_FUNCTION_EFFECT_BLOCKING | VJ_FUNCTION_EFFECT_UNSAFE_NATIVE,
              "fs read builtin contract should be blocking and native");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "engine/vj/cpp/std/fs.vj", "read"),
              VJ_FUNCTION_EFFECT_BLOCKING | VJ_FUNCTION_EFFECT_UNSAFE_NATIVE,
              "canonical std.fs read export should receive blocking native metadata");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "project/std/fs.vj", "read"),
              VJ_FUNCTION_EFFECT_UNKNOWN,
              "project-local lookalike fs read must remain unknown");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "engine/vj/cpp/std/fs.vj", "scriptFile"),
              VJ_FUNCTION_EFFECT_UNKNOWN,
              "unclassified fs scriptFile export must remain unknown");

    ir_builder_destroy(fixture.builder);
    teardown();
    TEST_PASS();
}

TEST(test_w15_public_fs_write_effect_metadata_is_trusted_and_conservative) {
    setup();
    ImportedEntryIRFixture fixture{};
    ASSERT(create_imported_entry_ir_fixture("tests/misc/testStdFsWriteEffectPropagation.vj",
                                             "w15_public_fs_write_effects", &fixture),
           "public fs write effect fixture should load and build");

    VJFunctionEffectMask const expected_effects =
        VJ_FUNCTION_EFFECT_MUTATING | VJ_FUNCTION_EFFECT_BLOCKING |
        VJ_FUNCTION_EFFECT_UNSAFE_NATIVE;
    SymbolTable* symbols = (SymbolTable*)fixture.entry_module->semantic_symbol_table;
    Symbol* namespace_write = symbol_table_lookup(symbols, "fs::write");
    ASSERT(namespace_write != nullptr, "namespace fs write wrapper should be imported");
    ASSERT_EQ(namespace_write->function_effects, expected_effects,
              "trusted fs write wrapper should carry mutation blocking native metadata");

    IRFunction* main_func = find_function_by_suffix(fixture.module, "main");
    ASSERT(main_func != nullptr, "public fs write effect fixture should emit main");
    const IRInstruction* write_call = find_call_by_suffix(main_func, "::write");
    ASSERT(write_call != nullptr && write_call->call.function != nullptr,
           "fs write call should carry a function reference");
    ASSERT_EQ(write_call->call.function->function_effects, expected_effects,
              "fs write effect should reach the IR function reference");

    const VJBuiltinContractSpec* write_spec = nullptr;
    for (size_t i = 0; i < vj_fs_builtin_contract_count; ++i) {
        if (strcmp(vj_fs_builtin_contracts[i].name, "_fs_write_file") == 0) {
            write_spec = &vj_fs_builtin_contracts[i];
            break;
        }
    }
    ASSERT(write_spec != nullptr, "fs write builtin contract row should be present");
    ASSERT_EQ(write_spec->function_effects, expected_effects,
              "fs write builtin contract should expose mutation blocking native effects");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "engine/vj/cpp/std/fs.vj", "write"),
              expected_effects,
              "canonical std.fs write export should receive mutation blocking native metadata");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "project/std/fs.vj", "write"),
              VJ_FUNCTION_EFFECT_UNKNOWN,
              "project-local lookalike fs write must remain unknown");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "engine/vj/cpp/std/fs.vj", "scriptFile"),
              VJ_FUNCTION_EFFECT_UNKNOWN,
              "unclassified fs scriptFile export must remain unknown");

    ir_builder_destroy(fixture.builder);
    teardown();
    TEST_PASS();
}

TEST(test_w15_public_fs_write_checked_effect_metadata_is_trusted_and_conservative) {
    setup();
    ImportedEntryIRFixture fixture{};
    ASSERT(create_imported_entry_ir_fixture(
               "tests/misc/testStdFsWriteCheckedEffectPropagation.vj",
               "w15_public_fs_write_checked_effects", &fixture),
           "public fs writeChecked effect fixture should load and build");

    VJFunctionEffectMask const expected_effects =
        VJ_FUNCTION_EFFECT_MUTATING | VJ_FUNCTION_EFFECT_BLOCKING |
        VJ_FUNCTION_EFFECT_UNSAFE_NATIVE;
    SymbolTable* symbols = (SymbolTable*)fixture.entry_module->semantic_symbol_table;
    Symbol* namespace_write_checked = symbol_table_lookup(symbols, "fs::writeChecked");
    ASSERT(namespace_write_checked != nullptr,
           "namespace fs writeChecked wrapper should be imported");
    ASSERT_EQ(namespace_write_checked->function_effects, expected_effects,
              "trusted fs writeChecked wrapper should carry mutation blocking native metadata");

    IRFunction* main_func = find_function_by_suffix(fixture.module, "main");
    ASSERT(main_func != nullptr, "public fs writeChecked effect fixture should emit main");
    const IRInstruction* write_checked_call = find_call_by_suffix(main_func, "::writeChecked");
    ASSERT(write_checked_call != nullptr && write_checked_call->call.function != nullptr,
           "fs writeChecked call should carry a function reference");
    ASSERT_EQ(write_checked_call->call.function->function_effects, expected_effects,
              "fs writeChecked effect should reach the IR function reference");

    const VJBuiltinContractSpec* write_checked_spec = nullptr;
    for (size_t i = 0; i < vj_fs_builtin_contract_count; ++i) {
        if (strcmp(vj_fs_builtin_contracts[i].name, "_fs_write_checked") == 0) {
            write_checked_spec = &vj_fs_builtin_contracts[i];
            break;
        }
    }
    ASSERT(write_checked_spec != nullptr,
           "fs write checked builtin contract row should be present");
    ASSERT_EQ(write_checked_spec->function_effects, expected_effects,
              "fs write checked builtin contract should expose mutation blocking native effects");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "engine/vj/cpp/std/fs.vj", "writeChecked"),
              expected_effects,
              "canonical std.fs writeChecked export should receive mutation blocking native metadata");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "project/std/fs.vj", "writeChecked"),
              VJ_FUNCTION_EFFECT_UNKNOWN,
              "project-local lookalike fs writeChecked must remain unknown");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "engine/vj/cpp/std/fs.vj", "scriptFile"),
              VJ_FUNCTION_EFFECT_UNKNOWN,
              "unclassified fs scriptFile export must remain unknown");

    ir_builder_destroy(fixture.builder);
    teardown();
    TEST_PASS();
}

TEST(test_w15_public_fs_write_result_effect_metadata_is_trusted_and_conservative) {
    setup();
    ImportedEntryIRFixture fixture{};
    ASSERT(create_imported_entry_ir_fixture(
               "tests/misc/testStdFsWriteResultEffectPropagation.vj",
               "w15_public_fs_write_result_effects", &fixture),
           "public fs writeResult effect fixture should load and build");

    VJFunctionEffectMask const expected_effects =
        VJ_FUNCTION_EFFECT_MUTATING | VJ_FUNCTION_EFFECT_BLOCKING |
        VJ_FUNCTION_EFFECT_UNSAFE_NATIVE;
    SymbolTable* symbols = (SymbolTable*)fixture.entry_module->semantic_symbol_table;
    Symbol* namespace_write_result = symbol_table_lookup(symbols, "fs::writeResult");
    ASSERT(namespace_write_result != nullptr,
           "namespace fs writeResult wrapper should be imported");
    ASSERT_EQ(namespace_write_result->function_effects, expected_effects,
              "trusted fs writeResult wrapper should carry mutation blocking native metadata");

    IRFunction* main_func = find_function_by_suffix(fixture.module, "main");
    ASSERT(main_func != nullptr, "public fs writeResult effect fixture should emit main");
    const IRInstruction* write_result_call = find_call_by_suffix(main_func, "::writeResult");
    ASSERT(write_result_call != nullptr && write_result_call->call.function != nullptr,
           "fs writeResult call should carry a function reference");
    ASSERT_EQ(write_result_call->call.function->function_effects, expected_effects,
              "fs writeResult effect should reach the IR function reference");

    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "engine/vj/cpp/std/fs.vj", "writeResult"),
              expected_effects,
              "canonical std.fs writeResult export should receive mutation blocking native metadata");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "project/std/fs.vj", "writeResult"),
              VJ_FUNCTION_EFFECT_UNKNOWN,
              "project-local lookalike fs writeResult must remain unknown");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "engine/vj/cpp/std/fs.vj", "scriptFile"),
              VJ_FUNCTION_EFFECT_UNKNOWN,
              "unclassified fs scriptFile export must remain unknown");

    ir_builder_destroy(fixture.builder);
    teardown();
    TEST_PASS();
}

TEST(test_w15_public_fs_append_effect_metadata_is_trusted_and_conservative) {
    setup();
    ImportedEntryIRFixture fixture{};
    ASSERT(create_imported_entry_ir_fixture("tests/misc/testStdFsAppendEffectPropagation.vj",
                                             "w15_public_fs_append_effects", &fixture),
           "public fs append effect fixture should load and build");

    VJFunctionEffectMask const expected_effects =
        VJ_FUNCTION_EFFECT_MUTATING | VJ_FUNCTION_EFFECT_BLOCKING |
        VJ_FUNCTION_EFFECT_UNSAFE_NATIVE;
    SymbolTable* symbols = (SymbolTable*)fixture.entry_module->semantic_symbol_table;
    Symbol* namespace_append = symbol_table_lookup(symbols, "fs::append");
    ASSERT(namespace_append != nullptr, "namespace fs append wrapper should be imported");
    ASSERT_EQ(namespace_append->function_effects, expected_effects,
              "trusted fs append wrapper should carry mutation blocking native metadata");

    IRFunction* main_func = find_function_by_suffix(fixture.module, "main");
    ASSERT(main_func != nullptr, "public fs append effect fixture should emit main");
    const IRInstruction* append_call = find_call_by_suffix(main_func, "::append");
    ASSERT(append_call != nullptr && append_call->call.function != nullptr,
           "fs append call should carry a function reference");
    ASSERT_EQ(append_call->call.function->function_effects, expected_effects,
              "fs append effect should reach the IR function reference");

    const VJBuiltinContractSpec* append_spec = nullptr;
    for (size_t i = 0; i < vj_fs_builtin_contract_count; ++i) {
        if (strcmp(vj_fs_builtin_contracts[i].name, "_fs_append_file") == 0) {
            append_spec = &vj_fs_builtin_contracts[i];
            break;
        }
    }
    ASSERT(append_spec != nullptr, "fs append builtin contract row should be present");
    ASSERT_EQ(append_spec->function_effects, expected_effects,
              "fs append builtin contract should expose mutation blocking native effects");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "engine/vj/cpp/std/fs.vj", "append"),
              expected_effects,
              "canonical std.fs append export should receive mutation blocking native metadata");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "project/std/fs.vj", "append"),
              VJ_FUNCTION_EFFECT_UNKNOWN,
              "project-local lookalike fs append must remain unknown");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "engine/vj/cpp/std/fs.vj", "scriptFile"),
              VJ_FUNCTION_EFFECT_UNKNOWN,
              "unclassified fs scriptFile export must remain unknown");

    ir_builder_destroy(fixture.builder);
    teardown();
    TEST_PASS();
}

TEST(test_w15_public_fs_append_result_effect_metadata_is_trusted_and_conservative) {
    setup();
    ImportedEntryIRFixture fixture{};
    ASSERT(create_imported_entry_ir_fixture("tests/misc/testStdFsAppendResultEffectPropagation.vj",
                                             "w15_public_fs_append_result_effects", &fixture),
           "public fs appendResult effect fixture should load and build");

    VJFunctionEffectMask const expected_effects =
        VJ_FUNCTION_EFFECT_MUTATING | VJ_FUNCTION_EFFECT_BLOCKING |
        VJ_FUNCTION_EFFECT_UNSAFE_NATIVE;
    SymbolTable* symbols = (SymbolTable*)fixture.entry_module->semantic_symbol_table;
    Symbol* namespace_append_result = symbol_table_lookup(symbols, "fs::appendResult");
    ASSERT(namespace_append_result != nullptr,
           "namespace fs appendResult wrapper should be imported");
    ASSERT_EQ(namespace_append_result->function_effects, expected_effects,
              "trusted fs appendResult wrapper should carry mutation blocking native metadata");

    IRFunction* main_func = find_function_by_suffix(fixture.module, "main");
    ASSERT(main_func != nullptr, "public fs appendResult effect fixture should emit main");
    const IRInstruction* append_result_call = find_call_by_suffix(main_func, "::appendResult");
    ASSERT(append_result_call != nullptr && append_result_call->call.function != nullptr,
           "fs appendResult call should carry a function reference");
    ASSERT_EQ(append_result_call->call.function->function_effects, expected_effects,
              "fs appendResult effect should reach the IR function reference");

    const VJBuiltinContractSpec* append_result_spec = nullptr;
    for (size_t i = 0; i < vj_fs_builtin_contract_count; ++i) {
        if (strcmp(vj_fs_builtin_contracts[i].name, "_fs_append_file_checked") == 0) {
            append_result_spec = &vj_fs_builtin_contracts[i];
            break;
        }
    }
    ASSERT(append_result_spec != nullptr,
           "fs append checked builtin contract row should be present");
    ASSERT_EQ(append_result_spec->function_effects, expected_effects,
              "fs append checked builtin contract should expose mutation blocking native effects");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "engine/vj/cpp/std/fs.vj", "appendResult"),
              expected_effects,
              "canonical std.fs appendResult export should receive mutation blocking native metadata");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "project/std/fs.vj", "appendResult"),
              VJ_FUNCTION_EFFECT_UNKNOWN,
              "project-local lookalike fs appendResult must remain unknown");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "engine/vj/cpp/std/fs.vj", "scriptFile"),
              VJ_FUNCTION_EFFECT_UNKNOWN,
              "unclassified fs scriptFile export must remain unknown");

    ir_builder_destroy(fixture.builder);
    teardown();
    TEST_PASS();
}

TEST(test_w15_public_fs_open_effect_metadata_is_trusted_and_conservative) {
    setup();
    ImportedEntryIRFixture fixture{};
    ASSERT(create_imported_entry_ir_fixture("tests/misc/testStdFsOpenEffectPropagation.vj",
                                             "w15_public_fs_open_effects", &fixture),
           "public fs open effect fixture should load and build");

    VJFunctionEffectMask const expected_effects =
        VJ_FUNCTION_EFFECT_MUTATING | VJ_FUNCTION_EFFECT_BLOCKING |
        VJ_FUNCTION_EFFECT_UNSAFE_NATIVE | VJ_FUNCTION_EFFECT_RESOURCE_CONSUMING;
    SymbolTable* symbols = (SymbolTable*)fixture.entry_module->semantic_symbol_table;
    Symbol* namespace_open = symbol_table_lookup(symbols, "fs::open");
    ASSERT(namespace_open != nullptr, "namespace fs open wrapper should be imported");
    ASSERT_EQ(namespace_open->function_effects, expected_effects,
              "trusted fs open wrapper should carry resource mutation blocking native metadata");

    IRFunction* main_func = find_function_by_suffix(fixture.module, "main");
    ASSERT(main_func != nullptr, "public fs open effect fixture should emit main");
    const IRInstruction* open_call = find_call_by_suffix(main_func, "::open");
    ASSERT(open_call != nullptr && open_call->call.function != nullptr,
           "fs open call should carry a function reference");
    ASSERT_EQ(open_call->call.function->function_effects, expected_effects,
              "fs open effect should reach the IR function reference");

    const VJBuiltinContractSpec* open_spec = nullptr;
    for (size_t i = 0; i < vj_fs_builtin_contract_count; ++i) {
        if (strcmp(vj_fs_builtin_contracts[i].name, "_fs_open") == 0) {
            open_spec = &vj_fs_builtin_contracts[i];
            break;
        }
    }
    ASSERT(open_spec != nullptr, "fs open builtin contract row should be present");
    ASSERT_EQ(open_spec->function_effects, expected_effects,
              "fs open builtin contract should expose resource mutation blocking native effects");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "engine/vj/cpp/std/fs.vj", "open"),
              expected_effects,
              "canonical std.fs open export should receive resource mutation blocking native metadata");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "project/std/fs.vj", "open"),
              VJ_FUNCTION_EFFECT_UNKNOWN,
              "project-local lookalike fs open must remain unknown");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "engine/vj/cpp/std/fs.vj", "scriptFile"),
              VJ_FUNCTION_EFFECT_UNKNOWN,
              "unclassified fs scriptFile export must remain unknown");

    ir_builder_destroy(fixture.builder);
    teardown();
    TEST_PASS();
}

TEST(test_w15_public_fs_open_result_effect_metadata_is_trusted_and_conservative) {
    setup();
    ImportedEntryIRFixture fixture{};
    ASSERT(create_imported_entry_ir_fixture("tests/misc/testStdFsOpenResultEffectPropagation.vj",
                                             "w15_public_fs_open_result_effects", &fixture),
           "public fs openResult effect fixture should load and build");

    VJFunctionEffectMask const expected_effects =
        VJ_FUNCTION_EFFECT_MUTATING | VJ_FUNCTION_EFFECT_BLOCKING |
        VJ_FUNCTION_EFFECT_UNSAFE_NATIVE | VJ_FUNCTION_EFFECT_RESOURCE_CONSUMING;
    SymbolTable* symbols = (SymbolTable*)fixture.entry_module->semantic_symbol_table;
    Symbol* namespace_open_result = symbol_table_lookup(symbols, "fs::openResult");
    ASSERT(namespace_open_result != nullptr,
           "namespace fs openResult wrapper should be imported");
    ASSERT_EQ(namespace_open_result->function_effects, expected_effects,
              "trusted fs openResult wrapper should carry resource mutation blocking native metadata");

    IRFunction* main_func = find_function_by_suffix(fixture.module, "main");
    ASSERT(main_func != nullptr, "public fs openResult effect fixture should emit main");
    const IRInstruction* open_result_call = find_call_by_suffix(main_func, "::openResult");
    ASSERT(open_result_call != nullptr && open_result_call->call.function != nullptr,
           "fs openResult call should carry a function reference");
    ASSERT_EQ(open_result_call->call.function->function_effects, expected_effects,
              "fs openResult effect should reach the IR function reference");

    const VJBuiltinContractSpec* open_result_spec = nullptr;
    for (size_t i = 0; i < vj_fs_builtin_contract_count; ++i) {
        if (strcmp(vj_fs_builtin_contracts[i].name, "_fs_open_checked") == 0) {
            open_result_spec = &vj_fs_builtin_contracts[i];
            break;
        }
    }
    ASSERT(open_result_spec != nullptr,
           "fs open checked builtin contract row should be present");
    ASSERT_EQ(open_result_spec->function_effects, expected_effects,
              "fs open checked builtin contract should expose resource mutation blocking native effects");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "engine/vj/cpp/std/fs.vj", "openResult"),
              expected_effects,
              "canonical std.fs openResult export should receive resource mutation blocking native metadata");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "project/std/fs.vj", "openResult"),
              VJ_FUNCTION_EFFECT_UNKNOWN,
              "project-local lookalike fs openResult must remain unknown");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "engine/vj/cpp/std/fs.vj", "scriptFile"),
              VJ_FUNCTION_EFFECT_UNKNOWN,
              "unclassified fs scriptFile export must remain unknown");

    ir_builder_destroy(fixture.builder);
    teardown();
    TEST_PASS();
}

TEST(test_w15_public_fs_open_dir_effect_metadata_is_trusted_and_conservative) {
    setup();
    ImportedEntryIRFixture fixture{};
    ASSERT(create_imported_entry_ir_fixture("tests/misc/testStdFsOpenDirEffectPropagation.vj",
                                             "w15_public_fs_open_dir_effects", &fixture),
           "public fs openDir effect fixture should load and build");

    VJFunctionEffectMask const expected_effects =
        VJ_FUNCTION_EFFECT_BLOCKING | VJ_FUNCTION_EFFECT_UNSAFE_NATIVE |
        VJ_FUNCTION_EFFECT_RESOURCE_CONSUMING;
    SymbolTable* symbols = (SymbolTable*)fixture.entry_module->semantic_symbol_table;
    Symbol* namespace_open_dir = symbol_table_lookup(symbols, "fs::openDir");
    ASSERT(namespace_open_dir != nullptr,
           "namespace fs openDir wrapper should be imported");
    ASSERT_EQ(namespace_open_dir->function_effects, expected_effects,
              "trusted fs openDir wrapper should carry resource blocking native metadata");

    IRFunction* main_func = find_function_by_suffix(fixture.module, "main");
    ASSERT(main_func != nullptr, "public fs openDir effect fixture should emit main");
    const IRInstruction* open_dir_call = find_call_by_suffix(main_func, "::openDir");
    ASSERT(open_dir_call != nullptr && open_dir_call->call.function != nullptr,
           "fs openDir call should carry a function reference");
    ASSERT_EQ(open_dir_call->call.function->function_effects, expected_effects,
              "fs openDir effect should reach the IR function reference");

    const VJBuiltinContractSpec* open_dir_spec = nullptr;
    for (size_t i = 0; i < vj_fs_builtin_contract_count; ++i) {
        if (strcmp(vj_fs_builtin_contracts[i].name, "_fs_open_dir") == 0) {
            open_dir_spec = &vj_fs_builtin_contracts[i];
            break;
        }
    }
    ASSERT(open_dir_spec != nullptr,
           "fs openDir builtin contract row should be present");
    ASSERT_EQ(open_dir_spec->function_effects, expected_effects,
              "fs openDir builtin contract should expose resource blocking native effects");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "engine/vj/cpp/std/fs.vj", "openDir"),
              expected_effects,
              "canonical std.fs openDir export should receive resource blocking native metadata");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "project/std/fs.vj", "openDir"),
              VJ_FUNCTION_EFFECT_UNKNOWN,
              "project-local lookalike fs openDir must remain unknown");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "engine/vj/cpp/std/fs.vj", "scriptFile"),
              VJ_FUNCTION_EFFECT_UNKNOWN,
              "unclassified fs scriptFile export must remain unknown");

    ir_builder_destroy(fixture.builder);
    teardown();
    TEST_PASS();
}

TEST(test_w15_public_fs_open_dir_result_effect_metadata_is_trusted_and_conservative) {
    setup();
    ImportedEntryIRFixture fixture{};
    ASSERT(create_imported_entry_ir_fixture(
               "tests/misc/testStdFsOpenDirResultEffectPropagation.vj",
               "w15_public_fs_open_dir_result_effects", &fixture),
           "public fs openDirResult effect fixture should load and build");

    VJFunctionEffectMask const expected_effects =
        VJ_FUNCTION_EFFECT_BLOCKING | VJ_FUNCTION_EFFECT_UNSAFE_NATIVE |
        VJ_FUNCTION_EFFECT_RESOURCE_CONSUMING;
    SymbolTable* symbols = (SymbolTable*)fixture.entry_module->semantic_symbol_table;
    Symbol* namespace_open_dir_result = symbol_table_lookup(symbols, "fs::openDirResult");
    ASSERT(namespace_open_dir_result != nullptr,
           "namespace fs openDirResult wrapper should be imported");
    ASSERT_EQ(namespace_open_dir_result->function_effects, expected_effects,
              "trusted fs openDirResult wrapper should carry resource blocking native metadata");

    IRFunction* main_func = find_function_by_suffix(fixture.module, "main");
    ASSERT(main_func != nullptr, "public fs openDirResult effect fixture should emit main");
    const IRInstruction* open_dir_result_call =
        find_call_by_suffix(main_func, "::openDirResult");
    ASSERT(open_dir_result_call != nullptr && open_dir_result_call->call.function != nullptr,
           "fs openDirResult call should carry a function reference");
    ASSERT_EQ(open_dir_result_call->call.function->function_effects, expected_effects,
              "fs openDirResult effect should reach the IR function reference");

    const VJBuiltinContractSpec* open_dir_result_spec = nullptr;
    for (size_t i = 0; i < vj_fs_builtin_contract_count; ++i) {
        if (strcmp(vj_fs_builtin_contracts[i].name, "_fs_open_dir_checked") == 0) {
            open_dir_result_spec = &vj_fs_builtin_contracts[i];
            break;
        }
    }
    ASSERT(open_dir_result_spec != nullptr,
           "fs openDir checked builtin contract row should be present");
    ASSERT_EQ(open_dir_result_spec->function_effects, expected_effects,
              "fs openDir checked builtin contract should expose resource blocking native effects");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "engine/vj/cpp/std/fs.vj", "openDirResult"),
              expected_effects,
              "canonical std.fs openDirResult export should receive resource blocking native metadata");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "project/std/fs.vj", "openDirResult"),
              VJ_FUNCTION_EFFECT_UNKNOWN,
              "project-local lookalike fs openDirResult must remain unknown");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "engine/vj/cpp/std/fs.vj", "scriptFile"),
              VJ_FUNCTION_EFFECT_UNKNOWN,
              "unclassified fs scriptFile export must remain unknown");

    ir_builder_destroy(fixture.builder);
    teardown();
    TEST_PASS();
}

TEST(test_w15_public_fs_close_effect_metadata_is_trusted_and_conservative) {
    setup();
    ImportedEntryIRFixture fixture{};
    ASSERT(create_imported_entry_ir_fixture("tests/misc/testStdFsCloseEffectPropagation.vj",
                                             "w15_public_fs_close_effects", &fixture),
           "public fs close effect fixture should load and build");

    VJFunctionEffectMask const expected_effects =
        VJ_FUNCTION_EFFECT_MUTATING | VJ_FUNCTION_EFFECT_BLOCKING |
        VJ_FUNCTION_EFFECT_UNSAFE_NATIVE | VJ_FUNCTION_EFFECT_RESOURCE_CONSUMING;
    SymbolTable* symbols = (SymbolTable*)fixture.entry_module->semantic_symbol_table;
    Symbol* namespace_close = symbol_table_lookup(symbols, "fs::close");
    ASSERT(namespace_close != nullptr, "namespace fs close wrapper should be imported");
    ASSERT_EQ(namespace_close->function_effects, expected_effects,
              "trusted fs close wrapper should carry resource mutation blocking native metadata");

    IRFunction* main_func = find_function_by_suffix(fixture.module, "main");
    ASSERT(main_func != nullptr, "public fs close effect fixture should emit main");
    const IRInstruction* close_call = find_call_by_suffix(main_func, "::close");
    ASSERT(close_call != nullptr && close_call->call.function != nullptr,
           "fs close call should carry a function reference");
    ASSERT_EQ(close_call->call.function->function_effects, expected_effects,
              "fs close effect should reach the IR function reference");

    const VJBuiltinContractSpec* close_spec = nullptr;
    for (size_t i = 0; i < vj_fs_builtin_contract_count; ++i) {
        if (strcmp(vj_fs_builtin_contracts[i].name, "_fs_close_handle") == 0) {
            close_spec = &vj_fs_builtin_contracts[i];
            break;
        }
    }
    ASSERT(close_spec != nullptr, "fs close builtin contract row should be present");
    ASSERT_EQ(close_spec->function_effects, expected_effects,
              "fs close builtin contract should expose resource mutation blocking native effects");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "engine/vj/cpp/std/fs.vj", "close"),
              expected_effects,
              "canonical std.fs close export should receive resource mutation blocking native metadata");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "project/std/fs.vj", "close"),
              VJ_FUNCTION_EFFECT_UNKNOWN,
              "project-local lookalike fs close must remain unknown");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "engine/vj/cpp/std/fs.vj", "scriptFile"),
              VJ_FUNCTION_EFFECT_UNKNOWN,
              "unclassified fs scriptFile export must remain unknown");

    ir_builder_destroy(fixture.builder);
    teardown();
    TEST_PASS();
}

TEST(test_w15_public_fs_close_result_effect_metadata_is_trusted_and_conservative) {
    setup();
    ImportedEntryIRFixture fixture{};
    ASSERT(create_imported_entry_ir_fixture(
               "tests/misc/testStdFsCloseResultEffectPropagation.vj",
               "w15_public_fs_close_result_effects", &fixture),
           "public fs closeResult effect fixture should load and build");

    VJFunctionEffectMask const expected_effects =
        VJ_FUNCTION_EFFECT_MUTATING | VJ_FUNCTION_EFFECT_BLOCKING |
        VJ_FUNCTION_EFFECT_UNSAFE_NATIVE | VJ_FUNCTION_EFFECT_RESOURCE_CONSUMING;
    SymbolTable* symbols = (SymbolTable*)fixture.entry_module->semantic_symbol_table;
    Symbol* namespace_close_result = symbol_table_lookup(symbols, "fs::closeResult");
    ASSERT(namespace_close_result != nullptr,
           "namespace fs closeResult wrapper should be imported");
    ASSERT_EQ(namespace_close_result->function_effects, expected_effects,
              "trusted fs closeResult wrapper should carry resource mutation blocking native metadata");

    IRFunction* main_func = find_function_by_suffix(fixture.module, "main");
    ASSERT(main_func != nullptr, "public fs closeResult effect fixture should emit main");
    const IRInstruction* close_result_call =
        find_call_by_suffix(main_func, "::closeResult");
    ASSERT(close_result_call != nullptr && close_result_call->call.function != nullptr,
           "fs closeResult call should carry a function reference");
    ASSERT_EQ(close_result_call->call.function->function_effects, expected_effects,
              "fs closeResult effect should reach the IR function reference");

    const VJBuiltinContractSpec* close_result_spec = nullptr;
    for (size_t i = 0; i < vj_fs_builtin_contract_count; ++i) {
        if (strcmp(vj_fs_builtin_contracts[i].name, "_fs_close_handle_checked") == 0) {
            close_result_spec = &vj_fs_builtin_contracts[i];
            break;
        }
    }
    ASSERT(close_result_spec != nullptr,
           "fs close checked builtin contract row should be present");
    ASSERT_EQ(close_result_spec->function_effects, expected_effects,
              "fs close checked builtin contract should expose resource mutation blocking native effects");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "engine/vj/cpp/std/fs.vj", "closeResult"),
              expected_effects,
              "canonical std.fs closeResult export should receive resource mutation blocking native metadata");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "project/std/fs.vj", "closeResult"),
              VJ_FUNCTION_EFFECT_UNKNOWN,
              "project-local lookalike fs closeResult must remain unknown");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "engine/vj/cpp/std/fs.vj", "scriptFile"),
              VJ_FUNCTION_EFFECT_UNKNOWN,
              "unclassified fs scriptFile export must remain unknown");

    ir_builder_destroy(fixture.builder);
    teardown();
    TEST_PASS();
}

TEST(test_w15_public_fs_read_chunk_effect_metadata_is_trusted_and_conservative) {
    setup();
    ImportedEntryIRFixture fixture{};
    ASSERT(create_imported_entry_ir_fixture("tests/misc/testStdFsReadChunkEffectPropagation.vj",
                                             "w15_public_fs_read_chunk_effects", &fixture),
           "public fs readChunk effect fixture should load and build");

    VJFunctionEffectMask const expected_effects =
        VJ_FUNCTION_EFFECT_BLOCKING | VJ_FUNCTION_EFFECT_UNSAFE_NATIVE;
    SymbolTable* symbols = (SymbolTable*)fixture.entry_module->semantic_symbol_table;
    Symbol* namespace_read_chunk = symbol_table_lookup(symbols, "fs::readChunk");
    ASSERT(namespace_read_chunk != nullptr,
           "namespace fs readChunk wrapper should be imported");
    ASSERT_EQ(namespace_read_chunk->function_effects, expected_effects,
              "trusted fs readChunk wrapper should carry blocking native metadata");

    IRFunction* main_func = find_function_by_suffix(fixture.module, "main");
    ASSERT(main_func != nullptr, "public fs readChunk effect fixture should emit main");
    const IRInstruction* read_chunk_call = find_call_by_suffix(main_func, "::readChunk");
    ASSERT(read_chunk_call != nullptr && read_chunk_call->call.function != nullptr,
           "fs readChunk call should carry a function reference");
    ASSERT_EQ(read_chunk_call->call.function->function_effects, expected_effects,
              "fs readChunk effect should reach the IR function reference");

    const VJBuiltinContractSpec* read_chunk_spec = nullptr;
    for (size_t i = 0; i < vj_fs_builtin_contract_count; ++i) {
        if (strcmp(vj_fs_builtin_contracts[i].name, "_fs_read_chunk") == 0) {
            read_chunk_spec = &vj_fs_builtin_contracts[i];
            break;
        }
    }
    ASSERT(read_chunk_spec != nullptr,
           "fs readChunk builtin contract row should be present");
    ASSERT_EQ(read_chunk_spec->function_effects, expected_effects,
              "fs readChunk builtin contract should expose blocking native effects");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "engine/vj/cpp/std/fs.vj", "readChunk"),
              expected_effects,
              "canonical std.fs readChunk export should receive blocking native metadata");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "project/std/fs.vj", "readChunk"),
              VJ_FUNCTION_EFFECT_UNKNOWN,
              "project-local lookalike fs readChunk must remain unknown");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "engine/vj/cpp/std/fs.vj", "scriptFile"),
              VJ_FUNCTION_EFFECT_UNKNOWN,
              "unclassified fs scriptFile export must remain unknown");

    ir_builder_destroy(fixture.builder);
    teardown();
    TEST_PASS();
}

TEST(test_w15_public_fs_read_chunk_result_effect_metadata_is_trusted_and_conservative) {
    setup();
    ImportedEntryIRFixture fixture{};
    ASSERT(create_imported_entry_ir_fixture(
               "tests/misc/testStdFsReadChunkResultEffectPropagation.vj",
               "w15_public_fs_read_chunk_result_effects", &fixture),
           "public fs readChunkResult effect fixture should load and build");

    VJFunctionEffectMask const expected_effects =
        VJ_FUNCTION_EFFECT_BLOCKING | VJ_FUNCTION_EFFECT_UNSAFE_NATIVE;
    SymbolTable* symbols = (SymbolTable*)fixture.entry_module->semantic_symbol_table;
    Symbol* namespace_read_chunk_result = symbol_table_lookup(symbols, "fs::readChunkResult");
    ASSERT(namespace_read_chunk_result != nullptr,
           "namespace fs readChunkResult wrapper should be imported");
    ASSERT_EQ(namespace_read_chunk_result->function_effects, expected_effects,
              "trusted fs readChunkResult wrapper should carry blocking native metadata");

    IRFunction* main_func = find_function_by_suffix(fixture.module, "main");
    ASSERT(main_func != nullptr, "public fs readChunkResult effect fixture should emit main");
    const IRInstruction* read_chunk_result_call =
        find_call_by_suffix(main_func, "::readChunkResult");
    ASSERT(read_chunk_result_call != nullptr && read_chunk_result_call->call.function != nullptr,
           "fs readChunkResult call should carry a function reference");
    ASSERT_EQ(read_chunk_result_call->call.function->function_effects, expected_effects,
              "fs readChunkResult effect should reach the IR function reference");

    const VJBuiltinContractSpec* read_chunk_result_spec = nullptr;
    for (size_t i = 0; i < vj_fs_builtin_contract_count; ++i) {
        if (strcmp(vj_fs_builtin_contracts[i].name, "_fs_read_chunk_checked") == 0) {
            read_chunk_result_spec = &vj_fs_builtin_contracts[i];
            break;
        }
    }
    ASSERT(read_chunk_result_spec != nullptr,
           "fs readChunk checked builtin contract row should be present");
    ASSERT_EQ(read_chunk_result_spec->function_effects, expected_effects,
              "fs readChunk checked builtin contract should expose blocking native effects");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "engine/vj/cpp/std/fs.vj", "readChunkResult"),
              expected_effects,
              "canonical std.fs readChunkResult export should receive blocking native metadata");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "project/std/fs.vj", "readChunkResult"),
              VJ_FUNCTION_EFFECT_UNKNOWN,
              "project-local lookalike fs readChunkResult must remain unknown");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "engine/vj/cpp/std/fs.vj", "scriptFile"),
              VJ_FUNCTION_EFFECT_UNKNOWN,
              "unclassified fs scriptFile export must remain unknown");

    ir_builder_destroy(fixture.builder);
    teardown();
    TEST_PASS();
}

TEST(test_w15_public_fs_write_chunk_effect_metadata_is_trusted_and_conservative) {
    setup();
    ImportedEntryIRFixture fixture{};
    ASSERT(create_imported_entry_ir_fixture(
               "tests/misc/testStdFsWriteChunkEffectPropagation.vj",
               "w15_public_fs_write_chunk_effects", &fixture),
           "public fs writeChunk effect fixture should load and build");

    VJFunctionEffectMask const expected_effects =
        VJ_FUNCTION_EFFECT_MUTATING | VJ_FUNCTION_EFFECT_BLOCKING |
        VJ_FUNCTION_EFFECT_UNSAFE_NATIVE;
    SymbolTable* symbols = (SymbolTable*)fixture.entry_module->semantic_symbol_table;
    Symbol* namespace_write_chunk = symbol_table_lookup(symbols, "fs::writeChunk");
    ASSERT(namespace_write_chunk != nullptr,
           "namespace fs writeChunk wrapper should be imported");
    ASSERT_EQ(namespace_write_chunk->function_effects, expected_effects,
              "trusted fs writeChunk wrapper should carry mutation blocking native metadata");

    IRFunction* main_func = find_function_by_suffix(fixture.module, "main");
    ASSERT(main_func != nullptr, "public fs writeChunk effect fixture should emit main");
    const IRInstruction* write_chunk_call = find_call_by_suffix(main_func, "::writeChunk");
    ASSERT(write_chunk_call != nullptr && write_chunk_call->call.function != nullptr,
           "fs writeChunk call should carry a function reference");
    ASSERT_EQ(write_chunk_call->call.function->function_effects, expected_effects,
              "fs writeChunk effect should reach the IR function reference");

    const VJBuiltinContractSpec* write_chunk_spec = nullptr;
    for (size_t i = 0; i < vj_fs_builtin_contract_count; ++i) {
        if (strcmp(vj_fs_builtin_contracts[i].name, "_fs_write_chunk") == 0) {
            write_chunk_spec = &vj_fs_builtin_contracts[i];
            break;
        }
    }
    ASSERT(write_chunk_spec != nullptr,
           "fs writeChunk builtin contract row should be present");
    ASSERT_EQ(write_chunk_spec->function_effects, expected_effects,
              "fs writeChunk builtin contract should expose mutation blocking native effects");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "engine/vj/cpp/std/fs.vj", "writeChunk"),
              expected_effects,
              "canonical std.fs writeChunk export should receive mutation blocking native metadata");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "project/std/fs.vj", "writeChunk"),
              VJ_FUNCTION_EFFECT_UNKNOWN,
              "project-local lookalike fs writeChunk must remain unknown");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "engine/vj/cpp/std/fs.vj", "scriptFile"),
              VJ_FUNCTION_EFFECT_UNKNOWN,
              "unclassified fs scriptFile export must remain unknown");

    ir_builder_destroy(fixture.builder);
    teardown();
    TEST_PASS();
}

TEST(test_w15_public_fs_write_chunk_result_effect_metadata_is_trusted_and_conservative) {
    setup();
    ImportedEntryIRFixture fixture{};
    ASSERT(create_imported_entry_ir_fixture(
               "tests/misc/testStdFsWriteChunkResultEffectPropagation.vj",
               "w15_public_fs_write_chunk_result_effects", &fixture),
           "public fs writeChunkResult effect fixture should load and build");

    VJFunctionEffectMask const expected_effects =
        VJ_FUNCTION_EFFECT_MUTATING | VJ_FUNCTION_EFFECT_BLOCKING |
        VJ_FUNCTION_EFFECT_UNSAFE_NATIVE;
    SymbolTable* symbols = (SymbolTable*)fixture.entry_module->semantic_symbol_table;
    Symbol* namespace_write_chunk_result = symbol_table_lookup(symbols, "fs::writeChunkResult");
    ASSERT(namespace_write_chunk_result != nullptr,
           "namespace fs writeChunkResult wrapper should be imported");
    ASSERT_EQ(namespace_write_chunk_result->function_effects, expected_effects,
              "trusted fs writeChunkResult wrapper should carry mutation blocking native metadata");

    IRFunction* main_func = find_function_by_suffix(fixture.module, "main");
    ASSERT(main_func != nullptr, "public fs writeChunkResult effect fixture should emit main");
    const IRInstruction* write_chunk_result_call =
        find_call_by_suffix(main_func, "::writeChunkResult");
    ASSERT(write_chunk_result_call != nullptr && write_chunk_result_call->call.function != nullptr,
           "fs writeChunkResult call should carry a function reference");
    ASSERT_EQ(write_chunk_result_call->call.function->function_effects, expected_effects,
              "fs writeChunkResult effect should reach the IR function reference");

    const VJBuiltinContractSpec* write_chunk_result_spec = nullptr;
    for (size_t i = 0; i < vj_fs_builtin_contract_count; ++i) {
        if (strcmp(vj_fs_builtin_contracts[i].name, "_fs_write_chunk_checked") == 0) {
            write_chunk_result_spec = &vj_fs_builtin_contracts[i];
            break;
        }
    }
    ASSERT(write_chunk_result_spec != nullptr,
           "fs writeChunk checked builtin contract row should be present");
    ASSERT_EQ(write_chunk_result_spec->function_effects, expected_effects,
              "fs writeChunk checked builtin contract should expose mutation blocking native effects");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "engine/vj/cpp/std/fs.vj", "writeChunkResult"),
              expected_effects,
              "canonical std.fs writeChunkResult export should receive mutation blocking native metadata");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "project/std/fs.vj", "writeChunkResult"),
              VJ_FUNCTION_EFFECT_UNKNOWN,
              "project-local lookalike fs writeChunkResult must remain unknown");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "engine/vj/cpp/std/fs.vj", "scriptFile"),
              VJ_FUNCTION_EFFECT_UNKNOWN,
              "unclassified fs scriptFile export must remain unknown");

    ir_builder_destroy(fixture.builder);
    teardown();
    TEST_PASS();
}

TEST(test_w15_public_fs_flush_effect_metadata_is_trusted_and_conservative) {
    setup();
    ImportedEntryIRFixture fixture{};
    ASSERT(create_imported_entry_ir_fixture(
               "tests/misc/testStdFsFlushEffectPropagation.vj",
               "w15_public_fs_flush_effects", &fixture),
           "public fs flush effect fixture should load and build");

    VJFunctionEffectMask const expected_effects =
        VJ_FUNCTION_EFFECT_MUTATING | VJ_FUNCTION_EFFECT_BLOCKING |
        VJ_FUNCTION_EFFECT_UNSAFE_NATIVE;
    SymbolTable* symbols = (SymbolTable*)fixture.entry_module->semantic_symbol_table;
    Symbol* namespace_flush = symbol_table_lookup(symbols, "fs::flush");
    ASSERT(namespace_flush != nullptr, "namespace fs flush wrapper should be imported");
    ASSERT_EQ(namespace_flush->function_effects, expected_effects,
              "trusted fs flush wrapper should carry mutation blocking native metadata");

    IRFunction* main_func = find_function_by_suffix(fixture.module, "main");
    ASSERT(main_func != nullptr, "public fs flush effect fixture should emit main");
    const IRInstruction* flush_call = find_call_by_suffix(main_func, "::flush");
    ASSERT(flush_call != nullptr && flush_call->call.function != nullptr,
           "fs flush call should carry a function reference");
    ASSERT_EQ(flush_call->call.function->function_effects, expected_effects,
              "fs flush effect should reach the IR function reference");

    const VJBuiltinContractSpec* flush_spec = nullptr;
    for (size_t i = 0; i < vj_fs_builtin_contract_count; ++i) {
        if (strcmp(vj_fs_builtin_contracts[i].name, "_fs_flush_handle") == 0) {
            flush_spec = &vj_fs_builtin_contracts[i];
            break;
        }
    }
    ASSERT(flush_spec != nullptr, "fs flush builtin contract row should be present");
    ASSERT_EQ(flush_spec->function_effects, expected_effects,
              "fs flush builtin contract should expose mutation blocking native effects");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "engine/vj/cpp/std/fs.vj", "flush"),
              expected_effects,
              "canonical std.fs flush export should receive mutation blocking native metadata");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "project/std/fs.vj", "flush"),
              VJ_FUNCTION_EFFECT_UNKNOWN,
              "project-local lookalike fs flush must remain unknown");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "engine/vj/cpp/std/fs.vj", "scriptFile"),
              VJ_FUNCTION_EFFECT_UNKNOWN,
              "unclassified fs scriptFile export must remain unknown");

    ir_builder_destroy(fixture.builder);
    teardown();
    TEST_PASS();
}

TEST(test_w15_public_fs_flush_result_effect_metadata_is_trusted_and_conservative) {
    setup();
    ImportedEntryIRFixture fixture{};
    ASSERT(create_imported_entry_ir_fixture(
               "tests/misc/testStdFsFlushResultEffectPropagation.vj",
               "w15_public_fs_flush_result_effects", &fixture),
           "public fs flushResult effect fixture should load and build");

    VJFunctionEffectMask const expected_effects =
        VJ_FUNCTION_EFFECT_MUTATING | VJ_FUNCTION_EFFECT_BLOCKING |
        VJ_FUNCTION_EFFECT_UNSAFE_NATIVE;
    SymbolTable* symbols = (SymbolTable*)fixture.entry_module->semantic_symbol_table;
    Symbol* namespace_flush_result = symbol_table_lookup(symbols, "fs::flushResult");
    ASSERT(namespace_flush_result != nullptr,
           "namespace fs flushResult wrapper should be imported");
    ASSERT_EQ(namespace_flush_result->function_effects, expected_effects,
              "trusted fs flushResult wrapper should carry mutation blocking native metadata");

    IRFunction* main_func = find_function_by_suffix(fixture.module, "main");
    ASSERT(main_func != nullptr, "public fs flushResult effect fixture should emit main");
    const IRInstruction* flush_result_call =
        find_call_by_suffix(main_func, "::flushResult");
    ASSERT(flush_result_call != nullptr && flush_result_call->call.function != nullptr,
           "fs flushResult call should carry a function reference");
    ASSERT_EQ(flush_result_call->call.function->function_effects, expected_effects,
              "fs flushResult effect should reach the IR function reference");

    const VJBuiltinContractSpec* flush_result_spec = nullptr;
    for (size_t i = 0; i < vj_fs_builtin_contract_count; ++i) {
        if (strcmp(vj_fs_builtin_contracts[i].name, "_fs_flush_handle_checked") == 0) {
            flush_result_spec = &vj_fs_builtin_contracts[i];
            break;
        }
    }
    ASSERT(flush_result_spec != nullptr,
           "fs flush checked builtin contract row should be present");
    ASSERT_EQ(flush_result_spec->function_effects, expected_effects,
              "fs flush checked builtin contract should expose mutation blocking native effects");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "engine/vj/cpp/std/fs.vj", "flushResult"),
              expected_effects,
              "canonical std.fs flushResult export should receive mutation blocking native metadata");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "project/std/fs.vj", "flushResult"),
              VJ_FUNCTION_EFFECT_UNKNOWN,
              "project-local lookalike fs flushResult must remain unknown");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "engine/vj/cpp/std/fs.vj", "scriptFile"),
              VJ_FUNCTION_EFFECT_UNKNOWN,
              "unclassified fs scriptFile export must remain unknown");

    ir_builder_destroy(fixture.builder);
    teardown();
    TEST_PASS();
}

TEST(test_w15_public_fs_seek_effect_metadata_is_trusted_and_conservative) {
    setup();
    ImportedEntryIRFixture fixture{};
    ASSERT(create_imported_entry_ir_fixture(
               "tests/misc/testStdFsSeekEffectPropagation.vj",
               "w15_public_fs_seek_effects", &fixture),
           "public fs seek effect fixture should load and build");

    VJFunctionEffectMask const expected_effects =
        VJ_FUNCTION_EFFECT_MUTATING | VJ_FUNCTION_EFFECT_BLOCKING |
        VJ_FUNCTION_EFFECT_UNSAFE_NATIVE;
    SymbolTable* symbols = (SymbolTable*)fixture.entry_module->semantic_symbol_table;
    Symbol* namespace_seek = symbol_table_lookup(symbols, "fs::seek");
    ASSERT(namespace_seek != nullptr, "namespace fs seek wrapper should be imported");
    ASSERT_EQ(namespace_seek->function_effects, expected_effects,
              "trusted fs seek wrapper should carry mutation blocking native metadata");

    IRFunction* main_func = find_function_by_suffix(fixture.module, "main");
    ASSERT(main_func != nullptr, "public fs seek effect fixture should emit main");
    const IRInstruction* seek_call = find_call_by_suffix(main_func, "::seek");
    ASSERT(seek_call != nullptr && seek_call->call.function != nullptr,
           "fs seek call should carry a function reference");
    ASSERT_EQ(seek_call->call.function->function_effects, expected_effects,
              "fs seek effect should reach the IR function reference");

    const VJBuiltinContractSpec* seek_spec = nullptr;
    for (size_t i = 0; i < vj_fs_builtin_contract_count; ++i) {
        if (strcmp(vj_fs_builtin_contracts[i].name, "_fs_seek") == 0) {
            seek_spec = &vj_fs_builtin_contracts[i];
            break;
        }
    }
    ASSERT(seek_spec != nullptr, "fs seek builtin contract row should be present");
    ASSERT_EQ(seek_spec->function_effects, expected_effects,
              "fs seek builtin contract should expose mutation blocking native effects");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "engine/vj/cpp/std/fs.vj", "seek"),
              expected_effects,
              "canonical std.fs seek export should receive mutation blocking native metadata");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "project/std/fs.vj", "seek"),
              VJ_FUNCTION_EFFECT_UNKNOWN,
              "project-local lookalike fs seek must remain unknown");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "engine/vj/cpp/std/fs.vj", "scriptFile"),
              VJ_FUNCTION_EFFECT_UNKNOWN,
              "unclassified fs scriptFile export must remain unknown");

    ir_builder_destroy(fixture.builder);
    teardown();
    TEST_PASS();
}

TEST(test_w15_public_fs_seek_result_effect_metadata_is_trusted_and_conservative) {
    setup();
    ImportedEntryIRFixture fixture{};
    ASSERT(create_imported_entry_ir_fixture(
               "tests/misc/testStdFsSeekResultEffectPropagation.vj",
               "w15_public_fs_seek_result_effects", &fixture),
           "public fs seekResult effect fixture should load and build");

    VJFunctionEffectMask const expected_effects =
        VJ_FUNCTION_EFFECT_MUTATING | VJ_FUNCTION_EFFECT_BLOCKING |
        VJ_FUNCTION_EFFECT_UNSAFE_NATIVE;
    SymbolTable* symbols = (SymbolTable*)fixture.entry_module->semantic_symbol_table;
    Symbol* namespace_seek_result = symbol_table_lookup(symbols, "fs::seekResult");
    ASSERT(namespace_seek_result != nullptr,
           "namespace fs seekResult wrapper should be imported");
    ASSERT_EQ(namespace_seek_result->function_effects, expected_effects,
              "trusted fs seekResult wrapper should carry mutation blocking native metadata");

    IRFunction* main_func = find_function_by_suffix(fixture.module, "main");
    ASSERT(main_func != nullptr, "public fs seekResult effect fixture should emit main");
    const IRInstruction* seek_result_call = find_call_by_suffix(main_func, "::seekResult");
    ASSERT(seek_result_call != nullptr && seek_result_call->call.function != nullptr,
           "fs seekResult call should carry a function reference");
    ASSERT_EQ(seek_result_call->call.function->function_effects, expected_effects,
              "fs seekResult effect should reach the IR function reference");

    const VJBuiltinContractSpec* seek_result_spec = nullptr;
    for (size_t i = 0; i < vj_fs_builtin_contract_count; ++i) {
        if (strcmp(vj_fs_builtin_contracts[i].name, "_fs_seek_checked") == 0) {
            seek_result_spec = &vj_fs_builtin_contracts[i];
            break;
        }
    }
    ASSERT(seek_result_spec != nullptr,
           "fs seek checked builtin contract row should be present");
    ASSERT_EQ(seek_result_spec->function_effects, expected_effects,
              "fs seek checked builtin contract should expose mutation blocking native effects");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "engine/vj/cpp/std/fs.vj", "seekResult"),
              expected_effects,
              "canonical std.fs seekResult export should receive mutation blocking native metadata");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "project/std/fs.vj", "seekResult"),
              VJ_FUNCTION_EFFECT_UNKNOWN,
              "project-local lookalike fs seekResult must remain unknown");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "engine/vj/cpp/std/fs.vj", "scriptFile"),
              VJ_FUNCTION_EFFECT_UNKNOWN,
              "unclassified fs scriptFile export must remain unknown");

    ir_builder_destroy(fixture.builder);
    teardown();
    TEST_PASS();
}

TEST(test_w15_public_fs_tell_effect_metadata_is_trusted_and_conservative) {
    setup();
    ImportedEntryIRFixture fixture{};
    ASSERT(create_imported_entry_ir_fixture(
               "tests/misc/testStdFsTellEffectPropagation.vj",
               "w15_public_fs_tell_effects", &fixture),
           "public fs tell effect fixture should load and build");

    VJFunctionEffectMask const expected_effects =
        VJ_FUNCTION_EFFECT_BLOCKING | VJ_FUNCTION_EFFECT_UNSAFE_NATIVE;
    SymbolTable* symbols = (SymbolTable*)fixture.entry_module->semantic_symbol_table;
    Symbol* namespace_tell = symbol_table_lookup(symbols, "fs::tell");
    ASSERT(namespace_tell != nullptr, "namespace fs tell wrapper should be imported");
    ASSERT_EQ(namespace_tell->function_effects, expected_effects,
              "trusted fs tell wrapper should carry blocking native metadata");

    IRFunction* main_func = find_function_by_suffix(fixture.module, "main");
    ASSERT(main_func != nullptr, "public fs tell effect fixture should emit main");
    const IRInstruction* tell_call = find_call_by_suffix(main_func, "::tell");
    ASSERT(tell_call != nullptr && tell_call->call.function != nullptr,
           "fs tell call should carry a function reference");
    ASSERT_EQ(tell_call->call.function->function_effects, expected_effects,
              "fs tell effect should reach the IR function reference");

    const VJBuiltinContractSpec* tell_spec = nullptr;
    for (size_t i = 0; i < vj_fs_builtin_contract_count; ++i) {
        if (strcmp(vj_fs_builtin_contracts[i].name, "_fs_tell") == 0) {
            tell_spec = &vj_fs_builtin_contracts[i];
            break;
        }
    }
    ASSERT(tell_spec != nullptr, "fs tell builtin contract row should be present");
    ASSERT_EQ(tell_spec->function_effects, expected_effects,
              "fs tell builtin contract should expose blocking native effects");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "engine/vj/cpp/std/fs.vj", "tell"),
              expected_effects,
              "canonical std.fs tell export should receive blocking native metadata");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "project/std/fs.vj", "tell"),
              VJ_FUNCTION_EFFECT_UNKNOWN,
              "project-local lookalike fs tell must remain unknown");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "engine/vj/cpp/std/fs.vj", "scriptFile"),
              VJ_FUNCTION_EFFECT_UNKNOWN,
              "unclassified fs scriptFile export must remain unknown");

    ir_builder_destroy(fixture.builder);
    teardown();
    TEST_PASS();
}

TEST(test_w15_public_fs_tell_result_effect_metadata_is_trusted_and_conservative) {
    setup();
    ImportedEntryIRFixture fixture{};
    ASSERT(create_imported_entry_ir_fixture(
               "tests/misc/testStdFsTellResultEffectPropagation.vj",
               "w15_public_fs_tell_result_effects", &fixture),
           "public fs tellResult effect fixture should load and build");

    VJFunctionEffectMask const expected_effects =
        VJ_FUNCTION_EFFECT_BLOCKING | VJ_FUNCTION_EFFECT_UNSAFE_NATIVE;
    SymbolTable* symbols = (SymbolTable*)fixture.entry_module->semantic_symbol_table;
    Symbol* namespace_tell_result = symbol_table_lookup(symbols, "fs::tellResult");
    ASSERT(namespace_tell_result != nullptr,
           "namespace fs tellResult wrapper should be imported");
    ASSERT_EQ(namespace_tell_result->function_effects, expected_effects,
              "trusted fs tellResult wrapper should carry blocking native metadata");

    IRFunction* main_func = find_function_by_suffix(fixture.module, "main");
    ASSERT(main_func != nullptr, "public fs tellResult effect fixture should emit main");
    const IRInstruction* tell_result_call = find_call_by_suffix(main_func, "::tellResult");
    ASSERT(tell_result_call != nullptr && tell_result_call->call.function != nullptr,
           "fs tellResult call should carry a function reference");
    ASSERT_EQ(tell_result_call->call.function->function_effects, expected_effects,
              "fs tellResult effect should reach the IR function reference");

    const VJBuiltinContractSpec* tell_result_spec = nullptr;
    for (size_t i = 0; i < vj_fs_builtin_contract_count; ++i) {
        if (strcmp(vj_fs_builtin_contracts[i].name, "_fs_tell_checked") == 0) {
            tell_result_spec = &vj_fs_builtin_contracts[i];
            break;
        }
    }
    ASSERT(tell_result_spec != nullptr,
           "fs tell checked builtin contract row should be present");
    ASSERT_EQ(tell_result_spec->function_effects, expected_effects,
              "fs tell checked builtin contract should expose blocking native effects");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "engine/vj/cpp/std/fs.vj", "tellResult"),
              expected_effects,
              "canonical std.fs tellResult export should receive blocking native metadata");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "project/std/fs.vj", "tellResult"),
              VJ_FUNCTION_EFFECT_UNKNOWN,
              "project-local lookalike fs tellResult must remain unknown");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "engine/vj/cpp/std/fs.vj", "scriptFile"),
              VJ_FUNCTION_EFFECT_UNKNOWN,
              "unclassified fs scriptFile export must remain unknown");

    ir_builder_destroy(fixture.builder);
    teardown();
    TEST_PASS();
}

TEST(test_w15_public_fs_eof_effect_metadata_is_trusted_and_conservative) {
    setup();
    ImportedEntryIRFixture fixture{};
    ASSERT(create_imported_entry_ir_fixture(
               "tests/misc/testStdFsEofEffectPropagation.vj",
               "w15_public_fs_eof_effects", &fixture),
           "public fs eof effect fixture should load and build");

    VJFunctionEffectMask const expected_effects =
        VJ_FUNCTION_EFFECT_BLOCKING | VJ_FUNCTION_EFFECT_UNSAFE_NATIVE;
    SymbolTable* symbols = (SymbolTable*)fixture.entry_module->semantic_symbol_table;
    Symbol* namespace_eof = symbol_table_lookup(symbols, "fs::eof");
    ASSERT(namespace_eof != nullptr, "namespace fs eof wrapper should be imported");
    ASSERT_EQ(namespace_eof->function_effects, expected_effects,
              "trusted fs eof wrapper should carry blocking native metadata");

    IRFunction* main_func = find_function_by_suffix(fixture.module, "main");
    ASSERT(main_func != nullptr, "public fs eof effect fixture should emit main");
    const IRInstruction* eof_call = find_call_by_suffix(main_func, "::eof");
    ASSERT(eof_call != nullptr && eof_call->call.function != nullptr,
           "fs eof call should carry a function reference");
    ASSERT_EQ(eof_call->call.function->function_effects, expected_effects,
              "fs eof effect should reach the IR function reference");

    const VJBuiltinContractSpec* eof_spec = nullptr;
    for (size_t i = 0; i < vj_fs_builtin_contract_count; ++i) {
        if (strcmp(vj_fs_builtin_contracts[i].name, "_fs_eof") == 0) {
            eof_spec = &vj_fs_builtin_contracts[i];
            break;
        }
    }
    ASSERT(eof_spec != nullptr, "fs eof builtin contract row should be present");
    ASSERT_EQ(eof_spec->function_effects, expected_effects,
              "fs eof builtin contract should expose blocking native effects");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "engine/vj/cpp/std/fs.vj", "eof"),
              expected_effects,
              "canonical std.fs eof export should receive blocking native metadata");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "project/std/fs.vj", "eof"),
              VJ_FUNCTION_EFFECT_UNKNOWN,
              "project-local lookalike fs eof must remain unknown");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "engine/vj/cpp/std/fs.vj", "scriptFile"),
              VJ_FUNCTION_EFFECT_UNKNOWN,
              "unclassified fs scriptFile export must remain unknown");

    ir_builder_destroy(fixture.builder);
    teardown();
    TEST_PASS();
}

TEST(test_w15_public_fs_eof_result_effect_metadata_is_trusted_and_conservative) {
    setup();
    ImportedEntryIRFixture fixture{};
    ASSERT(create_imported_entry_ir_fixture(
               "tests/misc/testStdFsEofResultEffectPropagation.vj",
               "w15_public_fs_eof_result_effects", &fixture),
           "public fs eofResult effect fixture should load and build");

    VJFunctionEffectMask const expected_effects =
        VJ_FUNCTION_EFFECT_BLOCKING | VJ_FUNCTION_EFFECT_UNSAFE_NATIVE;
    SymbolTable* symbols = (SymbolTable*)fixture.entry_module->semantic_symbol_table;
    Symbol* namespace_eof_result = symbol_table_lookup(symbols, "fs::eofResult");
    ASSERT(namespace_eof_result != nullptr,
           "namespace fs eofResult wrapper should be imported");
    ASSERT_EQ(namespace_eof_result->function_effects, expected_effects,
              "trusted fs eofResult wrapper should carry blocking native metadata");

    IRFunction* main_func = find_function_by_suffix(fixture.module, "main");
    ASSERT(main_func != nullptr, "public fs eofResult effect fixture should emit main");
    const IRInstruction* eof_result_call = find_call_by_suffix(main_func, "::eofResult");
    ASSERT(eof_result_call != nullptr && eof_result_call->call.function != nullptr,
           "fs eofResult call should carry a function reference");
    ASSERT_EQ(eof_result_call->call.function->function_effects, expected_effects,
              "fs eofResult effect should reach the IR function reference");

    const VJBuiltinContractSpec* eof_result_spec = nullptr;
    for (size_t i = 0; i < vj_fs_builtin_contract_count; ++i) {
        if (strcmp(vj_fs_builtin_contracts[i].name, "_fs_eof_checked") == 0) {
            eof_result_spec = &vj_fs_builtin_contracts[i];
            break;
        }
    }
    ASSERT(eof_result_spec != nullptr,
           "fs eof checked builtin contract row should be present");
    ASSERT_EQ(eof_result_spec->function_effects, expected_effects,
              "fs eof checked builtin contract should expose blocking native effects");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "engine/vj/cpp/std/fs.vj", "eofResult"),
              expected_effects,
              "canonical std.fs eofResult export should receive blocking native metadata");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "project/std/fs.vj", "eofResult"),
              VJ_FUNCTION_EFFECT_UNKNOWN,
              "project-local lookalike fs eofResult must remain unknown");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "engine/vj/cpp/std/fs.vj", "scriptFile"),
              VJ_FUNCTION_EFFECT_UNKNOWN,
              "unclassified fs scriptFile export must remain unknown");

    ir_builder_destroy(fixture.builder);
    teardown();
    TEST_PASS();
}

TEST(test_w15_public_fs_is_open_result_effect_metadata_is_trusted_and_conservative) {
    setup();
    ImportedEntryIRFixture fixture{};
    ASSERT(create_imported_entry_ir_fixture(
               "tests/misc/testStdFsIsOpenResultEffectPropagation.vj",
               "w15_public_fs_is_open_result_effects", &fixture),
           "public fs isOpenResult effect fixture should load and build");

    VJFunctionEffectMask const expected_effects =
        VJ_FUNCTION_EFFECT_BLOCKING | VJ_FUNCTION_EFFECT_UNSAFE_NATIVE;
    SymbolTable* symbols = (SymbolTable*)fixture.entry_module->semantic_symbol_table;
    Symbol* namespace_is_open = symbol_table_lookup(symbols, "fs::isOpenResult");
    ASSERT(namespace_is_open != nullptr,
           "namespace fs isOpenResult wrapper should be imported");
    ASSERT_EQ(namespace_is_open->function_effects, expected_effects,
              "trusted fs isOpenResult wrapper should carry blocking native metadata");

    IRFunction* main_func = find_function_by_suffix(fixture.module, "main");
    ASSERT(main_func != nullptr, "public fs isOpenResult fixture should emit main");
    const IRInstruction* is_open_call = find_call_by_suffix(main_func, "::isOpenResult");
    ASSERT(is_open_call != nullptr && is_open_call->call.function != nullptr,
           "fs isOpenResult call should carry a function reference");
    ASSERT_EQ(is_open_call->call.function->function_effects, expected_effects,
              "fs isOpenResult effect should reach the IR function reference");

    const VJBuiltinContractSpec* is_open_spec = nullptr;
    for (size_t i = 0; i < vj_fs_builtin_contract_count; ++i) {
        if (strcmp(vj_fs_builtin_contracts[i].name, "_fs_is_open_checked") == 0) {
            is_open_spec = &vj_fs_builtin_contracts[i];
            break;
        }
    }
    ASSERT(is_open_spec != nullptr,
           "fs isOpen checked builtin contract row should be present");
    ASSERT_EQ(is_open_spec->function_effects, expected_effects,
              "fs isOpen checked builtin contract should expose blocking native effects");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "engine/vj/cpp/std/fs.vj", "isOpenResult"),
              expected_effects,
              "canonical std.fs isOpenResult export should receive blocking native metadata");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "project/std/fs.vj", "isOpenResult"),
              VJ_FUNCTION_EFFECT_UNKNOWN,
              "project-local lookalike fs isOpenResult must remain unknown");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "engine/vj/cpp/std/fs.vj", "scriptFile"),
              VJ_FUNCTION_EFFECT_UNKNOWN,
              "unclassified fs scriptFile export must remain unknown");

    ir_builder_destroy(fixture.builder);
    teardown();
    TEST_PASS();
}

TEST(test_w15_public_fs_is_file_handle_result_effect_metadata_is_trusted_and_conservative) {
    setup();
    ImportedEntryIRFixture fixture{};
    ASSERT(create_imported_entry_ir_fixture(
               "tests/misc/testStdFsIsFileHandleResultEffectPropagation.vj",
               "w15_public_fs_is_file_handle_result_effects", &fixture),
           "public fs isFileHandleResult effect fixture should load and build");

    VJFunctionEffectMask const expected_effects =
        VJ_FUNCTION_EFFECT_BLOCKING | VJ_FUNCTION_EFFECT_UNSAFE_NATIVE;
    SymbolTable* symbols = (SymbolTable*)fixture.entry_module->semantic_symbol_table;
    Symbol* namespace_is_file = symbol_table_lookup(symbols, "fs::isFileHandleResult");
    ASSERT(namespace_is_file != nullptr,
           "namespace fs isFileHandleResult wrapper should be imported");
    ASSERT_EQ(namespace_is_file->function_effects, expected_effects,
              "trusted fs isFileHandleResult wrapper should carry blocking native metadata");

    IRFunction* main_func = find_function_by_suffix(fixture.module, "main");
    ASSERT(main_func != nullptr, "public fs isFileHandleResult fixture should emit main");
    const IRInstruction* is_file_call = find_call_by_suffix(main_func, "::isFileHandleResult");
    ASSERT(is_file_call != nullptr && is_file_call->call.function != nullptr,
           "fs isFileHandleResult call should carry a function reference");
    ASSERT_EQ(is_file_call->call.function->function_effects, expected_effects,
              "fs isFileHandleResult effect should reach the IR function reference");

    const VJBuiltinContractSpec* is_file_spec = nullptr;
    for (size_t i = 0; i < vj_fs_builtin_contract_count; ++i) {
        if (strcmp(vj_fs_builtin_contracts[i].name, "_fs_is_file_handle_checked") == 0) {
            is_file_spec = &vj_fs_builtin_contracts[i];
            break;
        }
    }
    ASSERT(is_file_spec != nullptr,
           "fs isFileHandle checked builtin contract row should be present");
    ASSERT_EQ(is_file_spec->function_effects, expected_effects,
              "fs isFileHandle checked builtin contract should expose blocking native effects");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "engine/vj/cpp/std/fs.vj", "isFileHandleResult"),
              expected_effects,
              "canonical std.fs isFileHandleResult export should receive blocking native metadata");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "project/std/fs.vj", "isFileHandleResult"),
              VJ_FUNCTION_EFFECT_UNKNOWN,
              "project-local lookalike fs isFileHandleResult must remain unknown");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "engine/vj/cpp/std/fs.vj", "scriptFile"),
              VJ_FUNCTION_EFFECT_UNKNOWN,
              "unclassified fs scriptFile export must remain unknown");

    ir_builder_destroy(fixture.builder);
    teardown();
    TEST_PASS();
}

TEST(test_w15_public_fs_is_dir_handle_result_effect_metadata_is_trusted_and_conservative) {
    setup();
    ImportedEntryIRFixture fixture{};
    ASSERT(create_imported_entry_ir_fixture(
               "tests/misc/testStdFsIsDirHandleResultEffectPropagation.vj",
               "w15_public_fs_is_dir_handle_result_effects", &fixture),
           "public fs isDirHandleResult effect fixture should load and build");

    VJFunctionEffectMask const expected_effects =
        VJ_FUNCTION_EFFECT_BLOCKING | VJ_FUNCTION_EFFECT_UNSAFE_NATIVE;
    SymbolTable* symbols = (SymbolTable*)fixture.entry_module->semantic_symbol_table;
    Symbol* namespace_is_dir = symbol_table_lookup(symbols, "fs::isDirHandleResult");
    ASSERT(namespace_is_dir != nullptr,
           "namespace fs isDirHandleResult wrapper should be imported");
    ASSERT_EQ(namespace_is_dir->function_effects, expected_effects,
              "trusted fs isDirHandleResult wrapper should carry blocking native metadata");

    IRFunction* main_func = find_function_by_suffix(fixture.module, "main");
    ASSERT(main_func != nullptr, "public fs isDirHandleResult fixture should emit main");
    const IRInstruction* is_dir_call = find_call_by_suffix(main_func, "::isDirHandleResult");
    ASSERT(is_dir_call != nullptr && is_dir_call->call.function != nullptr,
           "fs isDirHandleResult call should carry a function reference");
    ASSERT_EQ(is_dir_call->call.function->function_effects, expected_effects,
              "fs isDirHandleResult effect should reach the IR function reference");

    const VJBuiltinContractSpec* is_dir_spec = nullptr;
    for (size_t i = 0; i < vj_fs_builtin_contract_count; ++i) {
        if (strcmp(vj_fs_builtin_contracts[i].name, "_fs_is_dir_handle_checked") == 0) {
            is_dir_spec = &vj_fs_builtin_contracts[i];
            break;
        }
    }
    ASSERT(is_dir_spec != nullptr,
           "fs isDirHandle checked builtin contract row should be present");
    ASSERT_EQ(is_dir_spec->function_effects, expected_effects,
              "fs isDirHandle checked builtin contract should expose blocking native effects");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "engine/vj/cpp/std/fs.vj", "isDirHandleResult"),
              expected_effects,
              "canonical std.fs isDirHandleResult export should receive blocking native metadata");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "project/std/fs.vj", "isDirHandleResult"),
              VJ_FUNCTION_EFFECT_UNKNOWN,
              "project-local lookalike fs isDirHandleResult must remain unknown");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "engine/vj/cpp/std/fs.vj", "scriptFile"),
              VJ_FUNCTION_EFFECT_UNKNOWN,
              "unclassified fs scriptFile export must remain unknown");

    ir_builder_destroy(fixture.builder);
    teardown();
    TEST_PASS();
}

TEST(test_w15_public_fs_is_open_effect_metadata_is_trusted_and_conservative) {
    setup();
    ImportedEntryIRFixture fixture{};
    ASSERT(create_imported_entry_ir_fixture(
               "tests/misc/testStdFsIsOpenEffectPropagation.vj",
               "w15_public_fs_is_open_effects", &fixture),
           "public fs isOpen effect fixture should load and build");

    VJFunctionEffectMask const expected_effects =
        VJ_FUNCTION_EFFECT_BLOCKING | VJ_FUNCTION_EFFECT_UNSAFE_NATIVE;
    SymbolTable* symbols = (SymbolTable*)fixture.entry_module->semantic_symbol_table;
    Symbol* namespace_is_open = symbol_table_lookup(symbols, "fs::isOpen");
    ASSERT(namespace_is_open != nullptr, "namespace fs isOpen wrapper should be imported");
    ASSERT_EQ(namespace_is_open->function_effects, expected_effects,
              "trusted fs isOpen wrapper should carry blocking native metadata");

    IRFunction* main_func = find_function_by_suffix(fixture.module, "main");
    ASSERT(main_func != nullptr, "public fs isOpen effect fixture should emit main");
    const IRInstruction* is_open_call = find_call_by_suffix(main_func, "::isOpen");
    ASSERT(is_open_call != nullptr && is_open_call->call.function != nullptr,
           "fs isOpen call should carry a function reference");
    ASSERT_EQ(is_open_call->call.function->function_effects, expected_effects,
              "fs isOpen effect should reach the IR function reference");

    const VJBuiltinContractSpec* is_open_spec = nullptr;
    for (size_t i = 0; i < vj_fs_builtin_contract_count; ++i) {
        if (strcmp(vj_fs_builtin_contracts[i].name, "_fs_is_open") == 0) {
            is_open_spec = &vj_fs_builtin_contracts[i];
            break;
        }
    }
    ASSERT(is_open_spec != nullptr,
           "fs isOpen builtin contract row should be present");
    ASSERT_EQ(is_open_spec->function_effects, expected_effects,
              "fs isOpen builtin contract should expose blocking native effects");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "engine/vj/cpp/std/fs.vj", "isOpen"),
              expected_effects,
              "canonical std.fs isOpen export should receive blocking native metadata");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "project/std/fs.vj", "isOpen"),
              VJ_FUNCTION_EFFECT_UNKNOWN,
              "project-local lookalike fs isOpen must remain unknown");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "engine/vj/cpp/std/fs.vj", "scriptFile"),
              VJ_FUNCTION_EFFECT_UNKNOWN,
              "unclassified fs scriptFile export must remain unknown");

    ir_builder_destroy(fixture.builder);
    teardown();
    TEST_PASS();
}

TEST(test_w15_public_fs_is_file_handle_effect_metadata_is_trusted_and_conservative) {
    setup();
    ImportedEntryIRFixture fixture{};
    ASSERT(create_imported_entry_ir_fixture(
               "tests/misc/testStdFsIsFileHandleEffectPropagation.vj",
               "w15_public_fs_is_file_handle_effects", &fixture),
           "public fs isFileHandle effect fixture should load and build");

    VJFunctionEffectMask const expected_effects =
        VJ_FUNCTION_EFFECT_BLOCKING | VJ_FUNCTION_EFFECT_UNSAFE_NATIVE;
    SymbolTable* symbols = (SymbolTable*)fixture.entry_module->semantic_symbol_table;
    Symbol* namespace_is_file = symbol_table_lookup(symbols, "fs::isFileHandle");
    ASSERT(namespace_is_file != nullptr,
           "namespace fs isFileHandle wrapper should be imported");
    ASSERT_EQ(namespace_is_file->function_effects, expected_effects,
              "trusted fs isFileHandle wrapper should carry blocking native metadata");

    IRFunction* main_func = find_function_by_suffix(fixture.module, "main");
    ASSERT(main_func != nullptr, "public fs isFileHandle effect fixture should emit main");
    const IRInstruction* is_file_call = find_call_by_suffix(main_func, "::isFileHandle");
    ASSERT(is_file_call != nullptr && is_file_call->call.function != nullptr,
           "fs isFileHandle call should carry a function reference");
    ASSERT_EQ(is_file_call->call.function->function_effects, expected_effects,
              "fs isFileHandle effect should reach the IR function reference");

    const VJBuiltinContractSpec* is_file_spec = nullptr;
    for (size_t i = 0; i < vj_fs_builtin_contract_count; ++i) {
        if (strcmp(vj_fs_builtin_contracts[i].name, "_fs_is_file_handle") == 0) {
            is_file_spec = &vj_fs_builtin_contracts[i];
            break;
        }
    }
    ASSERT(is_file_spec != nullptr,
           "fs isFileHandle builtin contract row should be present");
    ASSERT_EQ(is_file_spec->function_effects, expected_effects,
              "fs isFileHandle builtin contract should expose blocking native effects");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "engine/vj/cpp/std/fs.vj", "isFileHandle"),
              expected_effects,
              "canonical std.fs isFileHandle export should receive blocking native metadata");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "project/std/fs.vj", "isFileHandle"),
              VJ_FUNCTION_EFFECT_UNKNOWN,
              "project-local lookalike fs isFileHandle must remain unknown");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "engine/vj/cpp/std/fs.vj", "scriptFile"),
              VJ_FUNCTION_EFFECT_UNKNOWN,
              "unclassified fs scriptFile export must remain unknown");

    ir_builder_destroy(fixture.builder);
    teardown();
    TEST_PASS();
}

TEST(test_w15_public_fs_is_dir_handle_effect_metadata_is_trusted_and_conservative) {
    setup();
    ImportedEntryIRFixture fixture{};
    ASSERT(create_imported_entry_ir_fixture(
               "tests/misc/testStdFsIsDirHandleEffectPropagation.vj",
               "w15_public_fs_is_dir_handle_effects", &fixture),
           "public fs isDirHandle effect fixture should load and build");

    VJFunctionEffectMask const expected_effects =
        VJ_FUNCTION_EFFECT_BLOCKING | VJ_FUNCTION_EFFECT_UNSAFE_NATIVE;
    SymbolTable* symbols = (SymbolTable*)fixture.entry_module->semantic_symbol_table;
    Symbol* namespace_is_dir = symbol_table_lookup(symbols, "fs::isDirHandle");
    ASSERT(namespace_is_dir != nullptr,
           "namespace fs isDirHandle wrapper should be imported");
    ASSERT_EQ(namespace_is_dir->function_effects, expected_effects,
              "trusted fs isDirHandle wrapper should carry blocking native metadata");

    IRFunction* main_func = find_function_by_suffix(fixture.module, "main");
    ASSERT(main_func != nullptr, "public fs isDirHandle effect fixture should emit main");
    const IRInstruction* is_dir_call = find_call_by_suffix(main_func, "::isDirHandle");
    ASSERT(is_dir_call != nullptr && is_dir_call->call.function != nullptr,
           "fs isDirHandle call should carry a function reference");
    ASSERT_EQ(is_dir_call->call.function->function_effects, expected_effects,
              "fs isDirHandle effect should reach the IR function reference");

    const VJBuiltinContractSpec* is_dir_spec = nullptr;
    for (size_t i = 0; i < vj_fs_builtin_contract_count; ++i) {
        if (strcmp(vj_fs_builtin_contracts[i].name, "_fs_is_dir_handle") == 0) {
            is_dir_spec = &vj_fs_builtin_contracts[i];
            break;
        }
    }
    ASSERT(is_dir_spec != nullptr,
           "fs isDirHandle builtin contract row should be present");
    ASSERT_EQ(is_dir_spec->function_effects, expected_effects,
              "fs isDirHandle builtin contract should expose blocking native effects");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "engine/vj/cpp/std/fs.vj", "isDirHandle"),
              expected_effects,
              "canonical std.fs isDirHandle export should receive blocking native metadata");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "project/std/fs.vj", "isDirHandle"),
              VJ_FUNCTION_EFFECT_UNKNOWN,
              "project-local lookalike fs isDirHandle must remain unknown");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "engine/vj/cpp/std/fs.vj", "scriptFile"),
              VJ_FUNCTION_EFFECT_UNKNOWN,
              "unclassified fs scriptFile export must remain unknown");

    ir_builder_destroy(fixture.builder);
    teardown();
    TEST_PASS();
}

TEST(test_w15_public_fs_read_dir_next_effect_metadata_is_trusted_and_conservative) {
    setup();
    ImportedEntryIRFixture fixture{};
    ASSERT(create_imported_entry_ir_fixture(
               "tests/misc/testStdFsReadDirNextEffectPropagation.vj",
               "w15_public_fs_read_dir_next_effects", &fixture),
           "public fs readDirNext effect fixture should load and build");

    VJFunctionEffectMask const expected_effects =
        VJ_FUNCTION_EFFECT_BLOCKING | VJ_FUNCTION_EFFECT_UNSAFE_NATIVE;
    SymbolTable* symbols = (SymbolTable*)fixture.entry_module->semantic_symbol_table;
    Symbol* namespace_read_dir_next = symbol_table_lookup(symbols, "fs::readDirNext");
    ASSERT(namespace_read_dir_next != nullptr,
           "namespace fs readDirNext wrapper should be imported");
    ASSERT_EQ(namespace_read_dir_next->function_effects, expected_effects,
              "trusted fs readDirNext wrapper should carry blocking native metadata");

    IRFunction* main_func = find_function_by_suffix(fixture.module, "main");
    ASSERT(main_func != nullptr, "public fs readDirNext effect fixture should emit main");
    const IRInstruction* read_dir_next_call = find_call_by_suffix(main_func, "::readDirNext");
    ASSERT(read_dir_next_call != nullptr && read_dir_next_call->call.function != nullptr,
           "fs readDirNext call should carry a function reference");
    ASSERT_EQ(read_dir_next_call->call.function->function_effects, expected_effects,
              "fs readDirNext effect should reach the IR function reference");

    const VJBuiltinContractSpec* read_dir_next_spec = nullptr;
    for (size_t i = 0; i < vj_fs_builtin_contract_count; ++i) {
        if (strcmp(vj_fs_builtin_contracts[i].name, "_fs_read_dir_next") == 0) {
            read_dir_next_spec = &vj_fs_builtin_contracts[i];
            break;
        }
    }
    ASSERT(read_dir_next_spec != nullptr,
           "fs readDirNext builtin contract row should be present");
    ASSERT_EQ(read_dir_next_spec->function_effects, expected_effects,
              "fs readDirNext builtin contract should expose blocking native effects");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "engine/vj/cpp/std/fs.vj", "readDirNext"),
              expected_effects,
              "canonical std.fs readDirNext export should receive blocking native metadata");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "project/std/fs.vj", "readDirNext"),
              VJ_FUNCTION_EFFECT_UNKNOWN,
              "project-local lookalike fs readDirNext must remain unknown");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "engine/vj/cpp/std/fs.vj", "scriptFile"),
              VJ_FUNCTION_EFFECT_UNKNOWN,
              "unclassified fs scriptFile export must remain unknown");

    ir_builder_destroy(fixture.builder);
    teardown();
    TEST_PASS();
}

TEST(test_w15_public_fs_delete_effect_metadata_is_trusted_and_conservative) {
    setup();
    ImportedEntryIRFixture fixture{};
    ASSERT(create_imported_entry_ir_fixture(
               "tests/misc/testStdFsDeleteEffectPropagation.vj",
               "w15_public_fs_delete_effects", &fixture),
           "public fs delete effect fixture should load and build");

    VJFunctionEffectMask const expected_effects =
        VJ_FUNCTION_EFFECT_MUTATING | VJ_FUNCTION_EFFECT_BLOCKING |
        VJ_FUNCTION_EFFECT_UNSAFE_NATIVE;
    SymbolTable* symbols = (SymbolTable*)fixture.entry_module->semantic_symbol_table;
    Symbol* namespace_delete = symbol_table_lookup(symbols, "fs::delete");
    ASSERT(namespace_delete != nullptr, "namespace fs delete wrapper should be imported");
    ASSERT_EQ(namespace_delete->function_effects, expected_effects,
              "trusted fs delete wrapper should carry mutating blocking native metadata");

    IRFunction* main_func = find_function_by_suffix(fixture.module, "main");
    ASSERT(main_func != nullptr, "public fs delete effect fixture should emit main");
    const IRInstruction* delete_call = find_call_by_suffix(main_func, "::delete");
    ASSERT(delete_call != nullptr && delete_call->call.function != nullptr,
           "fs delete call should carry a function reference");
    ASSERT_EQ(delete_call->call.function->function_effects, expected_effects,
              "fs delete effect should reach the IR function reference");

    const VJBuiltinContractSpec* delete_spec = nullptr;
    for (size_t i = 0; i < vj_fs_builtin_contract_count; ++i) {
        if (strcmp(vj_fs_builtin_contracts[i].name, "_fs_remove") == 0) {
            delete_spec = &vj_fs_builtin_contracts[i];
            break;
        }
    }
    ASSERT(delete_spec != nullptr, "fs delete builtin contract row should be present");
    ASSERT_EQ(delete_spec->function_effects, expected_effects,
              "fs delete builtin contract should expose mutating blocking native effects");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "engine/vj/cpp/std/fs.vj", "delete"),
              expected_effects,
              "canonical std.fs delete export should receive mutating blocking native metadata");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "project/std/fs.vj", "delete"),
              VJ_FUNCTION_EFFECT_UNKNOWN,
              "project-local lookalike fs delete must remain unknown");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "engine/vj/cpp/std/fs.vj", "scriptFile"),
              VJ_FUNCTION_EFFECT_UNKNOWN,
              "unclassified fs scriptFile export must remain unknown");

    ir_builder_destroy(fixture.builder);
    teardown();
    TEST_PASS();
}

TEST(test_w15_public_fs_delete_checked_effect_metadata_is_trusted_and_conservative) {
    setup();
    ImportedEntryIRFixture fixture{};
    ASSERT(create_imported_entry_ir_fixture(
               "tests/misc/testStdFsDeleteCheckedEffectPropagation.vj",
               "w15_public_fs_delete_checked_effects", &fixture),
           "public fs deleteChecked effect fixture should load and build");

    VJFunctionEffectMask const expected_effects =
        VJ_FUNCTION_EFFECT_MUTATING | VJ_FUNCTION_EFFECT_BLOCKING |
        VJ_FUNCTION_EFFECT_UNSAFE_NATIVE;
    SymbolTable* symbols = (SymbolTable*)fixture.entry_module->semantic_symbol_table;
    Symbol* namespace_delete_checked = symbol_table_lookup(symbols, "fs::deleteChecked");
    ASSERT(namespace_delete_checked != nullptr,
           "namespace fs deleteChecked wrapper should be imported");
    ASSERT_EQ(namespace_delete_checked->function_effects, expected_effects,
              "trusted fs deleteChecked wrapper should carry mutation blocking native metadata");

    IRFunction* main_func = find_function_by_suffix(fixture.module, "main");
    ASSERT(main_func != nullptr, "public fs deleteChecked effect fixture should emit main");
    const IRInstruction* delete_checked_call =
        find_call_by_suffix(main_func, "::deleteChecked");
    ASSERT(delete_checked_call != nullptr && delete_checked_call->call.function != nullptr,
           "fs deleteChecked call should carry a function reference");
    ASSERT_EQ(delete_checked_call->call.function->function_effects, expected_effects,
              "fs deleteChecked effect should reach the IR function reference");

    const VJBuiltinContractSpec* delete_checked_spec = nullptr;
    for (size_t i = 0; i < vj_fs_builtin_contract_count; ++i) {
        if (strcmp(vj_fs_builtin_contracts[i].name, "_fs_delete_checked") == 0) {
            delete_checked_spec = &vj_fs_builtin_contracts[i];
            break;
        }
    }
    ASSERT(delete_checked_spec != nullptr,
           "fs delete checked builtin contract row should be present");
    ASSERT_EQ(delete_checked_spec->function_effects, expected_effects,
              "fs delete checked builtin contract should expose mutation blocking native effects");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "engine/vj/cpp/std/fs.vj", "deleteChecked"),
              expected_effects,
              "canonical std.fs deleteChecked export should receive mutation blocking native metadata");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "project/std/fs.vj", "deleteChecked"),
              VJ_FUNCTION_EFFECT_UNKNOWN,
              "project-local lookalike fs deleteChecked must remain unknown");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "engine/vj/cpp/std/fs.vj", "scriptFile"),
              VJ_FUNCTION_EFFECT_UNKNOWN,
              "unclassified fs scriptFile export must remain unknown");

    ir_builder_destroy(fixture.builder);
    teardown();
    TEST_PASS();
}

TEST(test_w15_public_fs_delete_result_effect_metadata_is_trusted_and_conservative) {
    setup();
    ImportedEntryIRFixture fixture{};
    ASSERT(create_imported_entry_ir_fixture(
               "tests/misc/testStdFsDeleteResultEffectPropagation.vj",
               "w15_public_fs_delete_result_effects", &fixture),
           "public fs deleteResult effect fixture should load and build");

    VJFunctionEffectMask const expected_effects =
        VJ_FUNCTION_EFFECT_MUTATING | VJ_FUNCTION_EFFECT_BLOCKING |
        VJ_FUNCTION_EFFECT_UNSAFE_NATIVE;
    SymbolTable* symbols = (SymbolTable*)fixture.entry_module->semantic_symbol_table;
    Symbol* namespace_delete_result = symbol_table_lookup(symbols, "fs::deleteResult");
    ASSERT(namespace_delete_result != nullptr,
           "namespace fs deleteResult wrapper should be imported");
    ASSERT_EQ(namespace_delete_result->function_effects, expected_effects,
              "trusted fs deleteResult wrapper should carry mutation blocking native metadata");

    IRFunction* main_func = find_function_by_suffix(fixture.module, "main");
    ASSERT(main_func != nullptr, "public fs deleteResult effect fixture should emit main");
    const IRInstruction* delete_result_call =
        find_call_by_suffix(main_func, "::deleteResult");
    ASSERT(delete_result_call != nullptr && delete_result_call->call.function != nullptr,
           "fs deleteResult call should carry a function reference");
    ASSERT_EQ(delete_result_call->call.function->function_effects, expected_effects,
              "fs deleteResult effect should reach the IR function reference");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "engine/vj/cpp/std/fs.vj", "deleteResult"),
              expected_effects,
              "canonical std.fs deleteResult export should receive mutation blocking native metadata");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "project/std/fs.vj", "deleteResult"),
              VJ_FUNCTION_EFFECT_UNKNOWN,
              "project-local lookalike fs deleteResult must remain unknown");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "engine/vj/cpp/std/fs.vj", "scriptFile"),
              VJ_FUNCTION_EFFECT_UNKNOWN,
              "unclassified fs scriptFile export must remain unknown");

    ir_builder_destroy(fixture.builder);
    teardown();
    TEST_PASS();
}

TEST(test_w15_public_fs_list_dir_effect_metadata_is_trusted_and_conservative) {
    setup();
    ImportedEntryIRFixture fixture{};
    ASSERT(create_imported_entry_ir_fixture(
               "tests/misc/testStdFsListDirEffectPropagation.vj",
               "w15_public_fs_list_dir_effects", &fixture),
           "public fs listDir effect fixture should load and build");

    VJFunctionEffectMask const expected_effects =
        VJ_FUNCTION_EFFECT_BLOCKING | VJ_FUNCTION_EFFECT_UNSAFE_NATIVE;
    SymbolTable* symbols = (SymbolTable*)fixture.entry_module->semantic_symbol_table;
    Symbol* namespace_list_dir = symbol_table_lookup(symbols, "fs::listDir");
    ASSERT(namespace_list_dir != nullptr, "namespace fs listDir wrapper should be imported");
    ASSERT_EQ(namespace_list_dir->function_effects, expected_effects,
              "trusted fs listDir wrapper should carry blocking native metadata");

    IRFunction* main_func = find_function_by_suffix(fixture.module, "main");
    ASSERT(main_func != nullptr, "public fs listDir effect fixture should emit main");
    const IRInstruction* list_dir_call = find_call_by_suffix(main_func, "::listDir");
    ASSERT(list_dir_call != nullptr && list_dir_call->call.function != nullptr,
           "fs listDir call should carry a function reference");
    ASSERT_EQ(list_dir_call->call.function->function_effects, expected_effects,
              "fs listDir effect should reach the IR function reference");

    const VJBuiltinContractSpec* list_dir_spec = nullptr;
    for (size_t i = 0; i < vj_fs_builtin_contract_count; ++i) {
        if (strcmp(vj_fs_builtin_contracts[i].name, "_fs_read_dir") == 0) {
            list_dir_spec = &vj_fs_builtin_contracts[i];
            break;
        }
    }
    ASSERT(list_dir_spec != nullptr, "fs listDir builtin contract row should be present");
    ASSERT_EQ(list_dir_spec->function_effects, expected_effects,
              "fs listDir builtin contract should expose blocking native effects");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "engine/vj/cpp/std/fs.vj", "listDir"),
              expected_effects,
              "canonical std.fs listDir export should receive blocking native metadata");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "project/std/fs.vj", "listDir"),
              VJ_FUNCTION_EFFECT_UNKNOWN,
              "project-local lookalike fs listDir must remain unknown");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "engine/vj/cpp/std/fs.vj", "scriptFile"),
              VJ_FUNCTION_EFFECT_UNKNOWN,
              "unclassified fs scriptFile export must remain unknown");

    ir_builder_destroy(fixture.builder);
    teardown();
    TEST_PASS();
}

TEST(test_w15_public_fs_list_dir_checked_effect_metadata_is_trusted_and_conservative) {
    setup();
    ImportedEntryIRFixture fixture{};
    ASSERT(create_imported_entry_ir_fixture(
               "tests/misc/testStdFsListDirCheckedEffectPropagation.vj",
               "w15_public_fs_list_dir_checked_effects", &fixture),
           "public fs listDirChecked effect fixture should load and build");

    VJFunctionEffectMask const expected_effects =
        VJ_FUNCTION_EFFECT_BLOCKING | VJ_FUNCTION_EFFECT_UNSAFE_NATIVE;
    SymbolTable* symbols = (SymbolTable*)fixture.entry_module->semantic_symbol_table;
    Symbol* namespace_list_dir_checked = symbol_table_lookup(symbols, "fs::listDirChecked");
    ASSERT(namespace_list_dir_checked != nullptr,
           "namespace fs listDirChecked wrapper should be imported");
    ASSERT_EQ(namespace_list_dir_checked->function_effects, expected_effects,
              "trusted fs listDirChecked wrapper should carry blocking native metadata");

    IRFunction* main_func = find_function_by_suffix(fixture.module, "main");
    ASSERT(main_func != nullptr, "public fs listDirChecked effect fixture should emit main");
    const IRInstruction* list_dir_checked_call =
        find_call_by_suffix(main_func, "::listDirChecked");
    ASSERT(list_dir_checked_call != nullptr && list_dir_checked_call->call.function != nullptr,
           "fs listDirChecked call should carry a function reference");
    ASSERT_EQ(list_dir_checked_call->call.function->function_effects, expected_effects,
              "fs listDirChecked effect should reach the IR function reference");

    const VJBuiltinContractSpec* list_dir_checked_spec = nullptr;
    for (size_t i = 0; i < vj_fs_builtin_contract_count; ++i) {
        if (strcmp(vj_fs_builtin_contracts[i].name, "_fs_list_dir_checked") == 0) {
            list_dir_checked_spec = &vj_fs_builtin_contracts[i];
            break;
        }
    }
    ASSERT(list_dir_checked_spec != nullptr,
           "fs list dir checked builtin contract row should be present");
    ASSERT_EQ(list_dir_checked_spec->function_effects, expected_effects,
              "fs list dir checked builtin contract should expose blocking native effects");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "engine/vj/cpp/std/fs.vj", "listDirChecked"),
              expected_effects,
              "canonical std.fs listDirChecked export should receive blocking native metadata");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "project/std/fs.vj", "listDirChecked"),
              VJ_FUNCTION_EFFECT_UNKNOWN,
              "project-local lookalike fs listDirChecked must remain unknown");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "engine/vj/cpp/std/fs.vj", "scriptFile"),
              VJ_FUNCTION_EFFECT_UNKNOWN,
              "unclassified fs scriptFile export must remain unknown");

    ir_builder_destroy(fixture.builder);
    teardown();
    TEST_PASS();
}

TEST(test_w15_public_fs_list_dir_result_effect_metadata_is_trusted_and_conservative) {
    setup();
    ImportedEntryIRFixture fixture{};
    ASSERT(create_imported_entry_ir_fixture(
               "tests/misc/testStdFsListDirResultEffectPropagation.vj",
               "w15_public_fs_list_dir_result_effects", &fixture),
           "public fs listDirResult effect fixture should load and build");

    VJFunctionEffectMask const expected_effects =
        VJ_FUNCTION_EFFECT_BLOCKING | VJ_FUNCTION_EFFECT_UNSAFE_NATIVE;
    SymbolTable* symbols = (SymbolTable*)fixture.entry_module->semantic_symbol_table;
    Symbol* namespace_list_dir_result = symbol_table_lookup(symbols, "fs::listDirResult");
    ASSERT(namespace_list_dir_result != nullptr,
           "namespace fs listDirResult wrapper should be imported");
    ASSERT_EQ(namespace_list_dir_result->function_effects, expected_effects,
              "trusted fs listDirResult wrapper should carry blocking native metadata");

    IRFunction* main_func = find_function_by_suffix(fixture.module, "main");
    ASSERT(main_func != nullptr, "public fs listDirResult effect fixture should emit main");
    const IRInstruction* list_dir_result_call =
        find_call_by_suffix(main_func, "::listDirResult");
    ASSERT(list_dir_result_call != nullptr && list_dir_result_call->call.function != nullptr,
           "fs listDirResult call should carry a function reference");
    ASSERT_EQ(list_dir_result_call->call.function->function_effects, expected_effects,
              "fs listDirResult effect should reach the IR function reference");

    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "engine/vj/cpp/std/fs.vj", "listDirResult"),
              expected_effects,
              "canonical std.fs listDirResult export should receive blocking native metadata");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "project/std/fs.vj", "listDirResult"),
              VJ_FUNCTION_EFFECT_UNKNOWN,
              "project-local lookalike fs listDirResult must remain unknown");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "engine/vj/cpp/std/fs.vj", "scriptFile"),
              VJ_FUNCTION_EFFECT_UNKNOWN,
              "unclassified fs scriptFile export must remain unknown");

    ir_builder_destroy(fixture.builder);
    teardown();
    TEST_PASS();
}

TEST(test_w15_public_fs_mkdir_effect_metadata_is_trusted_and_conservative) {
    setup();
    ImportedEntryIRFixture fixture{};
    ASSERT(create_imported_entry_ir_fixture(
               "tests/misc/testStdFsMkdirEffectPropagation.vj",
               "w15_public_fs_mkdir_effects", &fixture),
           "public fs mkdir effect fixture should load and build");

    VJFunctionEffectMask const expected_effects =
        VJ_FUNCTION_EFFECT_MUTATING | VJ_FUNCTION_EFFECT_BLOCKING |
        VJ_FUNCTION_EFFECT_UNSAFE_NATIVE;
    SymbolTable* symbols = (SymbolTable*)fixture.entry_module->semantic_symbol_table;
    Symbol* namespace_mkdir = symbol_table_lookup(symbols, "fs::mkdir");
    ASSERT(namespace_mkdir != nullptr, "namespace fs mkdir wrapper should be imported");
    ASSERT_EQ(namespace_mkdir->function_effects, expected_effects,
              "trusted fs mkdir wrapper should carry mutating blocking native metadata");

    IRFunction* main_func = find_function_by_suffix(fixture.module, "main");
    ASSERT(main_func != nullptr, "public fs mkdir effect fixture should emit main");
    const IRInstruction* mkdir_call = find_call_by_suffix(main_func, "::mkdir");
    ASSERT(mkdir_call != nullptr && mkdir_call->call.function != nullptr,
           "fs mkdir call should carry a function reference");
    ASSERT_EQ(mkdir_call->call.function->function_effects, expected_effects,
              "fs mkdir effect should reach the IR function reference");

    const VJBuiltinContractSpec* mkdir_spec = nullptr;
    for (size_t i = 0; i < vj_fs_builtin_contract_count; ++i) {
        if (strcmp(vj_fs_builtin_contracts[i].name, "_fs_mkdir") == 0) {
            mkdir_spec = &vj_fs_builtin_contracts[i];
            break;
        }
    }
    ASSERT(mkdir_spec != nullptr, "fs mkdir builtin contract row should be present");
    ASSERT_EQ(mkdir_spec->function_effects, expected_effects,
              "fs mkdir builtin contract should expose mutating blocking native effects");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "engine/vj/cpp/std/fs.vj", "mkdir"),
              expected_effects,
              "canonical std.fs mkdir export should receive mutating blocking native metadata");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "project/std/fs.vj", "mkdir"),
              VJ_FUNCTION_EFFECT_UNKNOWN,
              "project-local lookalike fs mkdir must remain unknown");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "engine/vj/cpp/std/fs.vj", "scriptFile"),
              VJ_FUNCTION_EFFECT_UNKNOWN,
              "unclassified fs scriptFile export must remain unknown");

    ir_builder_destroy(fixture.builder);
    teardown();
    TEST_PASS();
}

TEST(test_w15_public_fs_mkdir_all_effect_metadata_is_trusted_and_conservative) {
    setup();
    ImportedEntryIRFixture fixture{};
    ASSERT(create_imported_entry_ir_fixture(
               "tests/misc/testStdFsMkdirAllEffectPropagation.vj",
               "w15_public_fs_mkdir_all_effects", &fixture),
           "public fs mkdirAll effect fixture should load and build");

    VJFunctionEffectMask const expected_effects =
        VJ_FUNCTION_EFFECT_MUTATING | VJ_FUNCTION_EFFECT_BLOCKING |
        VJ_FUNCTION_EFFECT_UNSAFE_NATIVE;
    SymbolTable* symbols = (SymbolTable*)fixture.entry_module->semantic_symbol_table;
    Symbol* namespace_mkdir_all = symbol_table_lookup(symbols, "fs::mkdirAll");
    ASSERT(namespace_mkdir_all != nullptr,
           "namespace fs mkdirAll wrapper should be imported");
    ASSERT_EQ(namespace_mkdir_all->function_effects, expected_effects,
              "trusted fs mkdirAll wrapper should carry mutating blocking native metadata");

    IRFunction* main_func = find_function_by_suffix(fixture.module, "main");
    ASSERT(main_func != nullptr, "public fs mkdirAll effect fixture should emit main");
    const IRInstruction* mkdir_all_call = find_call_by_suffix(main_func, "::mkdirAll");
    ASSERT(mkdir_all_call != nullptr && mkdir_all_call->call.function != nullptr,
           "fs mkdirAll call should carry a function reference");
    ASSERT_EQ(mkdir_all_call->call.function->function_effects, expected_effects,
              "fs mkdirAll effect should reach the IR function reference");

    const VJBuiltinContractSpec* mkdir_all_spec = nullptr;
    for (size_t i = 0; i < vj_fs_builtin_contract_count; ++i) {
        if (strcmp(vj_fs_builtin_contracts[i].name, "_fs_mkdir_all") == 0) {
            mkdir_all_spec = &vj_fs_builtin_contracts[i];
            break;
        }
    }
    ASSERT(mkdir_all_spec != nullptr,
           "fs mkdirAll builtin contract row should be present");
    ASSERT_EQ(mkdir_all_spec->function_effects, expected_effects,
              "fs mkdirAll builtin contract should expose mutating blocking native effects");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "engine/vj/cpp/std/fs.vj", "mkdirAll"),
              expected_effects,
              "canonical std.fs mkdirAll export should receive mutating blocking native metadata");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "project/std/fs.vj", "mkdirAll"),
              VJ_FUNCTION_EFFECT_UNKNOWN,
              "project-local lookalike fs mkdirAll must remain unknown");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "engine/vj/cpp/std/fs.vj", "scriptFile"),
              VJ_FUNCTION_EFFECT_UNKNOWN,
              "unclassified fs scriptFile export must remain unknown");

    ir_builder_destroy(fixture.builder);
    teardown();
    TEST_PASS();
}

TEST(test_w15_public_fs_mkdir_all_checked_effect_metadata_is_trusted_and_conservative) {
    setup();
    ImportedEntryIRFixture fixture{};
    ASSERT(create_imported_entry_ir_fixture(
               "tests/misc/testStdFsMkdirAllCheckedEffectPropagation.vj",
               "w15_public_fs_mkdir_all_checked_effects", &fixture),
           "public fs mkdirAllChecked effect fixture should load and build");

    VJFunctionEffectMask const expected_effects =
        VJ_FUNCTION_EFFECT_MUTATING | VJ_FUNCTION_EFFECT_BLOCKING |
        VJ_FUNCTION_EFFECT_UNSAFE_NATIVE;
    SymbolTable* symbols = (SymbolTable*)fixture.entry_module->semantic_symbol_table;
    Symbol* namespace_mkdir_all_checked = symbol_table_lookup(symbols, "fs::mkdirAllChecked");
    ASSERT(namespace_mkdir_all_checked != nullptr,
           "namespace fs mkdirAllChecked wrapper should be imported");
    ASSERT_EQ(namespace_mkdir_all_checked->function_effects, expected_effects,
              "trusted fs mkdirAllChecked wrapper should carry mutation blocking native metadata");

    IRFunction* main_func = find_function_by_suffix(fixture.module, "main");
    ASSERT(main_func != nullptr, "public fs mkdirAllChecked effect fixture should emit main");
    const IRInstruction* mkdir_all_checked_call =
        find_call_by_suffix(main_func, "::mkdirAllChecked");
    ASSERT(mkdir_all_checked_call != nullptr && mkdir_all_checked_call->call.function != nullptr,
           "fs mkdirAllChecked call should carry a function reference");
    ASSERT_EQ(mkdir_all_checked_call->call.function->function_effects, expected_effects,
              "fs mkdirAllChecked effect should reach the IR function reference");

    const VJBuiltinContractSpec* mkdir_all_checked_spec = nullptr;
    for (size_t i = 0; i < vj_fs_builtin_contract_count; ++i) {
        if (strcmp(vj_fs_builtin_contracts[i].name, "_fs_mkdir_all_checked") == 0) {
            mkdir_all_checked_spec = &vj_fs_builtin_contracts[i];
            break;
        }
    }
    ASSERT(mkdir_all_checked_spec != nullptr,
           "fs mkdir all checked builtin contract row should be present");
    ASSERT_EQ(mkdir_all_checked_spec->function_effects, expected_effects,
              "fs mkdir all checked builtin contract should expose mutation blocking native effects");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "engine/vj/cpp/std/fs.vj", "mkdirAllChecked"),
              expected_effects,
              "canonical std.fs mkdirAllChecked export should receive mutation blocking native metadata");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "project/std/fs.vj", "mkdirAllChecked"),
              VJ_FUNCTION_EFFECT_UNKNOWN,
              "project-local lookalike fs mkdirAllChecked must remain unknown");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "engine/vj/cpp/std/fs.vj", "scriptFile"),
              VJ_FUNCTION_EFFECT_UNKNOWN,
              "unclassified fs scriptFile export must remain unknown");

    ir_builder_destroy(fixture.builder);
    teardown();
    TEST_PASS();
}

TEST(test_w15_public_fs_mkdir_all_result_effect_metadata_is_trusted_and_conservative) {
    setup();
    ImportedEntryIRFixture fixture{};
    ASSERT(create_imported_entry_ir_fixture(
               "tests/misc/testStdFsMkdirAllResultEffectPropagation.vj",
               "w15_public_fs_mkdir_all_result_effects", &fixture),
           "public fs mkdirAllResult effect fixture should load and build");

    VJFunctionEffectMask const expected_effects =
        VJ_FUNCTION_EFFECT_MUTATING | VJ_FUNCTION_EFFECT_BLOCKING |
        VJ_FUNCTION_EFFECT_UNSAFE_NATIVE;
    SymbolTable* symbols = (SymbolTable*)fixture.entry_module->semantic_symbol_table;
    Symbol* namespace_mkdir_all_result = symbol_table_lookup(symbols, "fs::mkdirAllResult");
    ASSERT(namespace_mkdir_all_result != nullptr,
           "namespace fs mkdirAllResult wrapper should be imported");
    ASSERT_EQ(namespace_mkdir_all_result->function_effects, expected_effects,
              "trusted fs mkdirAllResult wrapper should carry mutation blocking native metadata");

    IRFunction* main_func = find_function_by_suffix(fixture.module, "main");
    ASSERT(main_func != nullptr, "public fs mkdirAllResult effect fixture should emit main");
    const IRInstruction* mkdir_all_result_call =
        find_call_by_suffix(main_func, "::mkdirAllResult");
    ASSERT(mkdir_all_result_call != nullptr && mkdir_all_result_call->call.function != nullptr,
           "fs mkdirAllResult call should carry a function reference");
    ASSERT_EQ(mkdir_all_result_call->call.function->function_effects, expected_effects,
              "fs mkdirAllResult effect should reach the IR function reference");

    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "engine/vj/cpp/std/fs.vj", "mkdirAllResult"),
              expected_effects,
              "canonical std.fs mkdirAllResult export should receive mutation blocking native metadata");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "project/std/fs.vj", "mkdirAllResult"),
              VJ_FUNCTION_EFFECT_UNKNOWN,
              "project-local lookalike fs mkdirAllResult must remain unknown");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "engine/vj/cpp/std/fs.vj", "scriptFile"),
              VJ_FUNCTION_EFFECT_UNKNOWN,
              "unclassified fs scriptFile export must remain unknown");

    ir_builder_destroy(fixture.builder);
    teardown();
    TEST_PASS();
}

TEST(test_w15_public_fs_permissions_effect_metadata_is_trusted_and_conservative) {
    setup();
    ImportedEntryIRFixture fixture{};
    ASSERT(create_imported_entry_ir_fixture(
               "tests/misc/testStdFsPermissionsEffectPropagation.vj",
               "w15_public_fs_permissions_effects", &fixture),
           "public fs permissions effect fixture should load and build");

    VJFunctionEffectMask const expected_effects =
        VJ_FUNCTION_EFFECT_BLOCKING | VJ_FUNCTION_EFFECT_UNSAFE_NATIVE;
    SymbolTable* symbols = (SymbolTable*)fixture.entry_module->semantic_symbol_table;
    Symbol* namespace_permissions = symbol_table_lookup(symbols, "fs::permissions");
    ASSERT(namespace_permissions != nullptr,
           "namespace fs permissions wrapper should be imported");
    ASSERT_EQ(namespace_permissions->function_effects, expected_effects,
              "trusted fs permissions wrapper should carry blocking native metadata");

    IRFunction* main_func = find_function_by_suffix(fixture.module, "main");
    ASSERT(main_func != nullptr, "public fs permissions effect fixture should emit main");
    const IRInstruction* permissions_call = find_call_by_suffix(main_func, "::permissions");
    ASSERT(permissions_call != nullptr && permissions_call->call.function != nullptr,
           "fs permissions call should carry a function reference");
    ASSERT_EQ(permissions_call->call.function->function_effects, expected_effects,
              "fs permissions effect should reach the IR function reference");

    const VJBuiltinContractSpec* permissions_spec = nullptr;
    for (size_t i = 0; i < vj_fs_builtin_contract_count; ++i) {
        if (strcmp(vj_fs_builtin_contracts[i].name, "_fs_permissions") == 0) {
            permissions_spec = &vj_fs_builtin_contracts[i];
            break;
        }
    }
    ASSERT(permissions_spec != nullptr,
           "fs permissions builtin contract row should be present");
    ASSERT_EQ(permissions_spec->function_effects, expected_effects,
              "fs permissions builtin contract should expose blocking native effects");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "engine/vj/cpp/std/fs.vj", "permissions"),
              expected_effects,
              "canonical std.fs permissions export should receive blocking native metadata");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "project/std/fs.vj", "permissions"),
              VJ_FUNCTION_EFFECT_UNKNOWN,
              "project-local lookalike fs permissions must remain unknown");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "engine/vj/cpp/std/fs.vj", "scriptFile"),
              VJ_FUNCTION_EFFECT_UNKNOWN,
              "unclassified fs scriptFile export must remain unknown");

    ir_builder_destroy(fixture.builder);
    teardown();
    TEST_PASS();
}

TEST(test_w15_public_fs_permissions_checked_effect_metadata_is_trusted_and_conservative) {
    setup();
    ImportedEntryIRFixture fixture{};
    ASSERT(create_imported_entry_ir_fixture(
               "tests/misc/testStdFsPermissionsCheckedEffectPropagation.vj",
               "w15_public_fs_permissions_checked_effects", &fixture),
           "public fs permissionsChecked effect fixture should load and build");

    VJFunctionEffectMask const expected_effects =
        VJ_FUNCTION_EFFECT_BLOCKING | VJ_FUNCTION_EFFECT_UNSAFE_NATIVE;
    SymbolTable* symbols = (SymbolTable*)fixture.entry_module->semantic_symbol_table;
    Symbol* namespace_permissions_checked =
        symbol_table_lookup(symbols, "fs::permissionsChecked");
    ASSERT(namespace_permissions_checked != nullptr,
           "namespace fs permissionsChecked wrapper should be imported");
    ASSERT_EQ(namespace_permissions_checked->function_effects, expected_effects,
              "trusted fs permissionsChecked wrapper should carry blocking native metadata");

    IRFunction* main_func = find_function_by_suffix(fixture.module, "main");
    ASSERT(main_func != nullptr,
           "public fs permissionsChecked effect fixture should emit main");
    const IRInstruction* permissions_checked_call =
        find_call_by_suffix(main_func, "::permissionsChecked");
    ASSERT(permissions_checked_call != nullptr && permissions_checked_call->call.function != nullptr,
           "fs permissionsChecked call should carry a function reference");
    ASSERT_EQ(permissions_checked_call->call.function->function_effects, expected_effects,
              "fs permissionsChecked effect should reach the IR function reference");

    const VJBuiltinContractSpec* permissions_checked_spec = nullptr;
    for (size_t i = 0; i < vj_fs_builtin_contract_count; ++i) {
        if (strcmp(vj_fs_builtin_contracts[i].name, "_fs_permissions_checked") == 0) {
            permissions_checked_spec = &vj_fs_builtin_contracts[i];
            break;
        }
    }
    ASSERT(permissions_checked_spec != nullptr,
           "fs permissions checked builtin contract row should be present");
    ASSERT_EQ(permissions_checked_spec->function_effects, expected_effects,
              "fs permissions checked builtin contract should expose blocking native effects");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "engine/vj/cpp/std/fs.vj", "permissionsChecked"),
              expected_effects,
              "canonical std.fs permissionsChecked export should receive blocking native metadata");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "project/std/fs.vj", "permissionsChecked"),
              VJ_FUNCTION_EFFECT_UNKNOWN,
              "project-local lookalike fs permissionsChecked must remain unknown");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "engine/vj/cpp/std/fs.vj", "scriptFile"),
              VJ_FUNCTION_EFFECT_UNKNOWN,
              "unclassified fs scriptFile export must remain unknown");

    ir_builder_destroy(fixture.builder);
    teardown();
    TEST_PASS();
}

TEST(test_w15_public_fs_permissions_result_effect_metadata_is_trusted_and_conservative) {
    setup();
    ImportedEntryIRFixture fixture{};
    ASSERT(create_imported_entry_ir_fixture(
               "tests/misc/testStdFsPermissionsResultEffectPropagation.vj",
               "w15_public_fs_permissions_result_effects", &fixture),
           "public fs permissionsResult effect fixture should load and build");

    VJFunctionEffectMask const expected_effects =
        VJ_FUNCTION_EFFECT_BLOCKING | VJ_FUNCTION_EFFECT_UNSAFE_NATIVE;
    SymbolTable* symbols = (SymbolTable*)fixture.entry_module->semantic_symbol_table;
    Symbol* namespace_permissions_result =
        symbol_table_lookup(symbols, "fs::permissionsResult");
    ASSERT(namespace_permissions_result != nullptr,
           "namespace fs permissionsResult wrapper should be imported");
    ASSERT_EQ(namespace_permissions_result->function_effects, expected_effects,
              "trusted fs permissionsResult wrapper should carry blocking native metadata");

    IRFunction* main_func = find_function_by_suffix(fixture.module, "main");
    ASSERT(main_func != nullptr,
           "public fs permissionsResult effect fixture should emit main");
    const IRInstruction* permissions_result_call =
        find_call_by_suffix(main_func, "::permissionsResult");
    ASSERT(permissions_result_call != nullptr && permissions_result_call->call.function != nullptr,
           "fs permissionsResult call should carry a function reference");
    ASSERT_EQ(permissions_result_call->call.function->function_effects, expected_effects,
              "fs permissionsResult effect should reach the IR function reference");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "engine/vj/cpp/std/fs.vj", "permissionsResult"),
              expected_effects,
              "canonical std.fs permissionsResult export should receive blocking native metadata");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "project/std/fs.vj", "permissionsResult"),
              VJ_FUNCTION_EFFECT_UNKNOWN,
              "project-local lookalike fs permissionsResult must remain unknown");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "engine/vj/cpp/std/fs.vj", "scriptFile"),
              VJ_FUNCTION_EFFECT_UNKNOWN,
              "unclassified fs scriptFile export must remain unknown");

    ir_builder_destroy(fixture.builder);
    teardown();
    TEST_PASS();
}

TEST(test_w15_public_fs_set_permissions_effect_metadata_is_trusted_and_conservative) {
    setup();
    ImportedEntryIRFixture fixture{};
    ASSERT(create_imported_entry_ir_fixture(
               "tests/misc/testStdFsSetPermissionsEffectPropagation.vj",
               "w15_public_fs_set_permissions_effects", &fixture),
           "public fs setPermissions effect fixture should load and build");

    VJFunctionEffectMask const expected_effects =
        VJ_FUNCTION_EFFECT_MUTATING | VJ_FUNCTION_EFFECT_BLOCKING |
        VJ_FUNCTION_EFFECT_UNSAFE_NATIVE;
    SymbolTable* symbols = (SymbolTable*)fixture.entry_module->semantic_symbol_table;
    Symbol* namespace_set_permissions = symbol_table_lookup(symbols, "fs::setPermissions");
    ASSERT(namespace_set_permissions != nullptr,
           "namespace fs setPermissions wrapper should be imported");
    ASSERT_EQ(namespace_set_permissions->function_effects, expected_effects,
              "trusted fs setPermissions wrapper should carry mutating blocking native metadata");

    IRFunction* main_func = find_function_by_suffix(fixture.module, "main");
    ASSERT(main_func != nullptr, "public fs setPermissions effect fixture should emit main");
    const IRInstruction* set_permissions_call =
        find_call_by_suffix(main_func, "::setPermissions");
    ASSERT(set_permissions_call != nullptr && set_permissions_call->call.function != nullptr,
           "fs setPermissions call should carry a function reference");
    ASSERT_EQ(set_permissions_call->call.function->function_effects, expected_effects,
              "fs setPermissions effect should reach the IR function reference");

    const VJBuiltinContractSpec* set_permissions_spec = nullptr;
    for (size_t i = 0; i < vj_fs_builtin_contract_count; ++i) {
        if (strcmp(vj_fs_builtin_contracts[i].name, "_fs_set_permissions") == 0) {
            set_permissions_spec = &vj_fs_builtin_contracts[i];
            break;
        }
    }
    ASSERT(set_permissions_spec != nullptr,
           "fs setPermissions builtin contract row should be present");
    ASSERT_EQ(set_permissions_spec->function_effects, expected_effects,
              "fs setPermissions builtin contract should expose mutating blocking native effects");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "engine/vj/cpp/std/fs.vj", "setPermissions"),
              expected_effects,
              "canonical std.fs setPermissions export should receive mutating blocking native metadata");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "project/std/fs.vj", "setPermissions"),
              VJ_FUNCTION_EFFECT_UNKNOWN,
              "project-local lookalike fs setPermissions must remain unknown");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "engine/vj/cpp/std/fs.vj", "scriptFile"),
              VJ_FUNCTION_EFFECT_UNKNOWN,
              "unclassified fs scriptFile export must remain unknown");

    ir_builder_destroy(fixture.builder);
    teardown();
    TEST_PASS();
}

TEST(test_w15_public_fs_set_permissions_checked_effect_metadata_is_trusted_and_conservative) {
    setup();
    ImportedEntryIRFixture fixture{};
    ASSERT(create_imported_entry_ir_fixture(
               "tests/misc/testStdFsSetPermissionsCheckedEffectPropagation.vj",
               "w15_public_fs_set_permissions_checked_effects", &fixture),
           "public fs setPermissionsChecked effect fixture should load and build");

    VJFunctionEffectMask const expected_effects =
        VJ_FUNCTION_EFFECT_MUTATING | VJ_FUNCTION_EFFECT_BLOCKING |
        VJ_FUNCTION_EFFECT_UNSAFE_NATIVE;
    SymbolTable* symbols = (SymbolTable*)fixture.entry_module->semantic_symbol_table;
    Symbol* namespace_set_permissions_checked =
        symbol_table_lookup(symbols, "fs::setPermissionsChecked");
    ASSERT(namespace_set_permissions_checked != nullptr,
           "namespace fs setPermissionsChecked wrapper should be imported");
    ASSERT_EQ(namespace_set_permissions_checked->function_effects, expected_effects,
              "trusted fs setPermissionsChecked wrapper should carry mutating blocking native metadata");

    IRFunction* main_func = find_function_by_suffix(fixture.module, "main");
    ASSERT(main_func != nullptr,
           "public fs setPermissionsChecked effect fixture should emit main");
    const IRInstruction* set_permissions_checked_call =
        find_call_by_suffix(main_func, "::setPermissionsChecked");
    ASSERT(set_permissions_checked_call != nullptr && set_permissions_checked_call->call.function != nullptr,
           "fs setPermissionsChecked call should carry a function reference");
    ASSERT_EQ(set_permissions_checked_call->call.function->function_effects, expected_effects,
              "fs setPermissionsChecked effect should reach the IR function reference");

    const VJBuiltinContractSpec* set_permissions_checked_spec = nullptr;
    for (size_t i = 0; i < vj_fs_builtin_contract_count; ++i) {
        if (strcmp(vj_fs_builtin_contracts[i].name, "_fs_set_permissions_checked") == 0) {
            set_permissions_checked_spec = &vj_fs_builtin_contracts[i];
            break;
        }
    }
    ASSERT(set_permissions_checked_spec != nullptr,
           "fs set permissions checked builtin contract row should be present");
    ASSERT_EQ(set_permissions_checked_spec->function_effects, expected_effects,
              "fs set permissions checked builtin contract should expose mutating blocking native effects");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "engine/vj/cpp/std/fs.vj", "setPermissionsChecked"),
              expected_effects,
              "canonical std.fs setPermissionsChecked export should receive mutating blocking native metadata");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "project/std/fs.vj", "setPermissionsChecked"),
              VJ_FUNCTION_EFFECT_UNKNOWN,
              "project-local lookalike fs setPermissionsChecked must remain unknown");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "engine/vj/cpp/std/fs.vj", "scriptFile"),
              VJ_FUNCTION_EFFECT_UNKNOWN,
              "unclassified fs scriptFile export must remain unknown");

    ir_builder_destroy(fixture.builder);
    teardown();
    TEST_PASS();
}

TEST(test_w15_public_fs_set_permissions_result_effect_metadata_is_trusted_and_conservative) {
    setup();
    ImportedEntryIRFixture fixture{};
    ASSERT(create_imported_entry_ir_fixture(
               "tests/misc/testStdFsSetPermissionsResultEffectPropagation.vj",
               "w15_public_fs_set_permissions_result_effects", &fixture),
           "public fs setPermissionsResult effect fixture should load and build");

    VJFunctionEffectMask const expected_effects =
        VJ_FUNCTION_EFFECT_MUTATING | VJ_FUNCTION_EFFECT_BLOCKING |
        VJ_FUNCTION_EFFECT_UNSAFE_NATIVE;
    SymbolTable* symbols = (SymbolTable*)fixture.entry_module->semantic_symbol_table;
    Symbol* namespace_set_permissions_result =
        symbol_table_lookup(symbols, "fs::setPermissionsResult");
    ASSERT(namespace_set_permissions_result != nullptr,
           "namespace fs setPermissionsResult wrapper should be imported");
    ASSERT_EQ(namespace_set_permissions_result->function_effects, expected_effects,
              "trusted fs setPermissionsResult wrapper should carry mutating blocking native metadata");

    IRFunction* main_func = find_function_by_suffix(fixture.module, "main");
    ASSERT(main_func != nullptr,
           "public fs setPermissionsResult effect fixture should emit main");
    const IRInstruction* set_permissions_result_call =
        find_call_by_suffix(main_func, "::setPermissionsResult");
    ASSERT(set_permissions_result_call != nullptr && set_permissions_result_call->call.function != nullptr,
           "fs setPermissionsResult call should carry a function reference");
    ASSERT_EQ(set_permissions_result_call->call.function->function_effects, expected_effects,
              "fs setPermissionsResult effect should reach the IR function reference");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "engine/vj/cpp/std/fs.vj", "setPermissionsResult"),
              expected_effects,
              "canonical std.fs setPermissionsResult export should receive mutating blocking native metadata");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "project/std/fs.vj", "setPermissionsResult"),
              VJ_FUNCTION_EFFECT_UNKNOWN,
              "project-local lookalike fs setPermissionsResult must remain unknown");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "engine/vj/cpp/std/fs.vj", "scriptFile"),
              VJ_FUNCTION_EFFECT_UNKNOWN,
              "unclassified fs scriptFile export must remain unknown");

    ir_builder_destroy(fixture.builder);
    teardown();
    TEST_PASS();
}

TEST(test_w15_public_fs_temp_file_effect_metadata_is_trusted_and_conservative) {
    setup();
    ImportedEntryIRFixture fixture{};
    ASSERT(create_imported_entry_ir_fixture(
               "tests/misc/testStdFsTempFileEffectPropagation.vj",
               "w15_public_fs_temp_file_effects", &fixture),
           "public fs tempFile effect fixture should load and build");

    VJFunctionEffectMask const expected_effects =
        VJ_FUNCTION_EFFECT_MUTATING | VJ_FUNCTION_EFFECT_BLOCKING |
        VJ_FUNCTION_EFFECT_UNSAFE_NATIVE | VJ_FUNCTION_EFFECT_RESOURCE_CONSUMING;
    SymbolTable* symbols = (SymbolTable*)fixture.entry_module->semantic_symbol_table;
    Symbol* namespace_temp_file = symbol_table_lookup(symbols, "fs::tempFile");
    ASSERT(namespace_temp_file != nullptr, "namespace fs tempFile wrapper should be imported");
    ASSERT_EQ(namespace_temp_file->function_effects, expected_effects,
              "trusted fs tempFile wrapper should carry resource-consuming mutating blocking native metadata");

    IRFunction* main_func = find_function_by_suffix(fixture.module, "main");
    ASSERT(main_func != nullptr, "public fs tempFile effect fixture should emit main");
    const IRInstruction* temp_file_call = find_call_by_suffix(main_func, "::tempFile");
    ASSERT(temp_file_call != nullptr && temp_file_call->call.function != nullptr,
           "fs tempFile call should carry a function reference");
    ASSERT_EQ(temp_file_call->call.function->function_effects, expected_effects,
              "fs tempFile effect should reach the IR function reference");

    const VJBuiltinContractSpec* temp_file_spec = nullptr;
    for (size_t i = 0; i < vj_fs_builtin_contract_count; ++i) {
        if (strcmp(vj_fs_builtin_contracts[i].name, "_fs_temp_file") == 0) {
            temp_file_spec = &vj_fs_builtin_contracts[i];
            break;
        }
    }
    ASSERT(temp_file_spec != nullptr, "fs tempFile builtin contract row should be present");
    ASSERT_EQ(temp_file_spec->function_effects, expected_effects,
              "fs tempFile builtin contract should expose resource-consuming mutating blocking native effects");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "engine/vj/cpp/std/fs.vj", "tempFile"),
              expected_effects,
              "canonical std.fs tempFile export should receive resource-consuming mutating blocking native metadata");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "project/std/fs.vj", "tempFile"),
              VJ_FUNCTION_EFFECT_UNKNOWN,
              "project-local lookalike fs tempFile must remain unknown");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "engine/vj/cpp/std/fs.vj", "scriptFile"),
              VJ_FUNCTION_EFFECT_UNKNOWN,
              "unclassified fs scriptFile export must remain unknown");

    ir_builder_destroy(fixture.builder);
    teardown();
    TEST_PASS();
}

TEST(test_w15_public_fs_temp_file_checked_effect_metadata_is_trusted_and_conservative) {
    setup();
    ImportedEntryIRFixture fixture{};
    ASSERT(create_imported_entry_ir_fixture(
               "tests/misc/testStdFsTempFileCheckedEffectPropagation.vj",
               "w15_public_fs_temp_file_checked_effects", &fixture),
           "public fs tempFileChecked effect fixture should load and build");

    VJFunctionEffectMask const expected_effects =
        VJ_FUNCTION_EFFECT_MUTATING | VJ_FUNCTION_EFFECT_BLOCKING |
        VJ_FUNCTION_EFFECT_UNSAFE_NATIVE | VJ_FUNCTION_EFFECT_RESOURCE_CONSUMING;
    SymbolTable* symbols = (SymbolTable*)fixture.entry_module->semantic_symbol_table;
    Symbol* namespace_temp_file_checked =
        symbol_table_lookup(symbols, "fs::tempFileChecked");
    ASSERT(namespace_temp_file_checked != nullptr,
           "namespace fs tempFileChecked wrapper should be imported");
    ASSERT_EQ(namespace_temp_file_checked->function_effects, expected_effects,
              "trusted fs tempFileChecked wrapper should carry resource-consuming mutating blocking native metadata");

    IRFunction* main_func = find_function_by_suffix(fixture.module, "main");
    ASSERT(main_func != nullptr,
           "public fs tempFileChecked effect fixture should emit main");
    const IRInstruction* temp_file_checked_call =
        find_call_by_suffix(main_func, "::tempFileChecked");
    ASSERT(temp_file_checked_call != nullptr && temp_file_checked_call->call.function != nullptr,
           "fs tempFileChecked call should carry a function reference");
    ASSERT_EQ(temp_file_checked_call->call.function->function_effects, expected_effects,
              "fs tempFileChecked effect should reach the IR function reference");

    const VJBuiltinContractSpec* temp_file_checked_spec = nullptr;
    for (size_t i = 0; i < vj_fs_builtin_contract_count; ++i) {
        if (strcmp(vj_fs_builtin_contracts[i].name, "_fs_temp_file_checked") == 0) {
            temp_file_checked_spec = &vj_fs_builtin_contracts[i];
            break;
        }
    }
    ASSERT(temp_file_checked_spec != nullptr,
           "fs temp file checked builtin contract row should be present");
    ASSERT_EQ(temp_file_checked_spec->function_effects, expected_effects,
              "fs temp file checked builtin contract should expose resource-consuming mutating blocking native effects");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "engine/vj/cpp/std/fs.vj", "tempFileChecked"),
              expected_effects,
              "canonical std.fs tempFileChecked export should receive resource-consuming mutating blocking native metadata");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "project/std/fs.vj", "tempFileChecked"),
              VJ_FUNCTION_EFFECT_UNKNOWN,
              "project-local lookalike fs tempFileChecked must remain unknown");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "engine/vj/cpp/std/fs.vj", "scriptFile"),
              VJ_FUNCTION_EFFECT_UNKNOWN,
              "unclassified fs scriptFile export must remain unknown");

    ir_builder_destroy(fixture.builder);
    teardown();
    TEST_PASS();
}

TEST(test_w15_public_fs_temp_file_result_effect_metadata_is_trusted_and_conservative) {
    setup();
    ImportedEntryIRFixture fixture{};
    ASSERT(create_imported_entry_ir_fixture(
               "tests/misc/testStdFsTempFileResultEffectPropagation.vj",
               "w15_public_fs_temp_file_result_effects", &fixture),
           "public fs tempFileResult effect fixture should load and build");

    VJFunctionEffectMask const expected_effects =
        VJ_FUNCTION_EFFECT_MUTATING | VJ_FUNCTION_EFFECT_BLOCKING |
        VJ_FUNCTION_EFFECT_UNSAFE_NATIVE | VJ_FUNCTION_EFFECT_RESOURCE_CONSUMING;
    SymbolTable* symbols = (SymbolTable*)fixture.entry_module->semantic_symbol_table;
    Symbol* namespace_temp_file_result =
        symbol_table_lookup(symbols, "fs::tempFileResult");
    ASSERT(namespace_temp_file_result != nullptr,
           "namespace fs tempFileResult wrapper should be imported");
    ASSERT_EQ(namespace_temp_file_result->function_effects, expected_effects,
              "trusted fs tempFileResult wrapper should carry resource-consuming mutating blocking native metadata");

    IRFunction* main_func = find_function_by_suffix(fixture.module, "main");
    ASSERT(main_func != nullptr,
           "public fs tempFileResult effect fixture should emit main");
    const IRInstruction* temp_file_result_call =
        find_call_by_suffix(main_func, "::tempFileResult");
    ASSERT(temp_file_result_call != nullptr && temp_file_result_call->call.function != nullptr,
           "fs tempFileResult call should carry a function reference");
    ASSERT_EQ(temp_file_result_call->call.function->function_effects, expected_effects,
              "fs tempFileResult effect should reach the IR function reference");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "engine/vj/cpp/std/fs.vj", "tempFileResult"),
              expected_effects,
              "canonical std.fs tempFileResult export should receive resource-consuming mutating blocking native metadata");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "project/std/fs.vj", "tempFileResult"),
              VJ_FUNCTION_EFFECT_UNKNOWN,
              "project-local lookalike fs tempFileResult must remain unknown");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "engine/vj/cpp/std/fs.vj", "scriptFile"),
              VJ_FUNCTION_EFFECT_UNKNOWN,
              "unclassified fs scriptFile export must remain unknown");

    ir_builder_destroy(fixture.builder);
    teardown();
    TEST_PASS();
}

TEST(test_w15_public_fs_temp_dir_effect_metadata_is_trusted_and_conservative) {
    setup();
    ImportedEntryIRFixture fixture{};
    ASSERT(create_imported_entry_ir_fixture(
               "tests/misc/testStdFsTempDirEffectPropagation.vj",
               "w15_public_fs_temp_dir_effects", &fixture),
           "public fs tempDir effect fixture should load and build");

    VJFunctionEffectMask const expected_effects =
        VJ_FUNCTION_EFFECT_MUTATING | VJ_FUNCTION_EFFECT_BLOCKING |
        VJ_FUNCTION_EFFECT_UNSAFE_NATIVE | VJ_FUNCTION_EFFECT_RESOURCE_CONSUMING;
    SymbolTable* symbols = (SymbolTable*)fixture.entry_module->semantic_symbol_table;
    Symbol* namespace_temp_dir = symbol_table_lookup(symbols, "fs::tempDir");
    ASSERT(namespace_temp_dir != nullptr, "namespace fs tempDir wrapper should be imported");
    ASSERT_EQ(namespace_temp_dir->function_effects, expected_effects,
              "trusted fs tempDir wrapper should carry resource-consuming mutating blocking native metadata");

    IRFunction* main_func = find_function_by_suffix(fixture.module, "main");
    ASSERT(main_func != nullptr, "public fs tempDir effect fixture should emit main");
    const IRInstruction* temp_dir_call = find_call_by_suffix(main_func, "::tempDir");
    ASSERT(temp_dir_call != nullptr && temp_dir_call->call.function != nullptr,
           "fs tempDir call should carry a function reference");
    ASSERT_EQ(temp_dir_call->call.function->function_effects, expected_effects,
              "fs tempDir effect should reach the IR function reference");

    const VJBuiltinContractSpec* temp_dir_spec = nullptr;
    for (size_t i = 0; i < vj_fs_builtin_contract_count; ++i) {
        if (strcmp(vj_fs_builtin_contracts[i].name, "_fs_temp_dir") == 0) {
            temp_dir_spec = &vj_fs_builtin_contracts[i];
            break;
        }
    }
    ASSERT(temp_dir_spec != nullptr, "fs tempDir builtin contract row should be present");
    ASSERT_EQ(temp_dir_spec->function_effects, expected_effects,
              "fs tempDir builtin contract should expose resource-consuming mutating blocking native effects");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "engine/vj/cpp/std/fs.vj", "tempDir"),
              expected_effects,
              "canonical std.fs tempDir export should receive resource-consuming mutating blocking native metadata");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "project/std/fs.vj", "tempDir"),
              VJ_FUNCTION_EFFECT_UNKNOWN,
              "project-local lookalike fs tempDir must remain unknown");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "engine/vj/cpp/std/fs.vj", "scriptFile"),
              VJ_FUNCTION_EFFECT_UNKNOWN,
              "unclassified fs scriptFile export must remain unknown");

    ir_builder_destroy(fixture.builder);
    teardown();
    TEST_PASS();
}

TEST(test_w15_public_fs_temp_dir_checked_effect_metadata_is_trusted_and_conservative) {
    setup();
    ImportedEntryIRFixture fixture{};
    ASSERT(create_imported_entry_ir_fixture(
               "tests/misc/testStdFsTempDirCheckedEffectPropagation.vj",
               "w15_public_fs_temp_dir_checked_effects", &fixture),
           "public fs tempDirChecked effect fixture should load and build");

    VJFunctionEffectMask const expected_effects =
        VJ_FUNCTION_EFFECT_MUTATING | VJ_FUNCTION_EFFECT_BLOCKING |
        VJ_FUNCTION_EFFECT_UNSAFE_NATIVE | VJ_FUNCTION_EFFECT_RESOURCE_CONSUMING;
    SymbolTable* symbols = (SymbolTable*)fixture.entry_module->semantic_symbol_table;
    Symbol* namespace_temp_dir_checked =
        symbol_table_lookup(symbols, "fs::tempDirChecked");
    ASSERT(namespace_temp_dir_checked != nullptr,
           "namespace fs tempDirChecked wrapper should be imported");
    ASSERT_EQ(namespace_temp_dir_checked->function_effects, expected_effects,
              "trusted fs tempDirChecked wrapper should carry resource-consuming mutating blocking native metadata");

    IRFunction* main_func = find_function_by_suffix(fixture.module, "main");
    ASSERT(main_func != nullptr,
           "public fs tempDirChecked effect fixture should emit main");
    const IRInstruction* temp_dir_checked_call =
        find_call_by_suffix(main_func, "::tempDirChecked");
    ASSERT(temp_dir_checked_call != nullptr && temp_dir_checked_call->call.function != nullptr,
           "fs tempDirChecked call should carry a function reference");
    ASSERT_EQ(temp_dir_checked_call->call.function->function_effects, expected_effects,
              "fs tempDirChecked effect should reach the IR function reference");

    const VJBuiltinContractSpec* temp_dir_checked_spec = nullptr;
    for (size_t i = 0; i < vj_fs_builtin_contract_count; ++i) {
        if (strcmp(vj_fs_builtin_contracts[i].name, "_fs_temp_dir_checked") == 0) {
            temp_dir_checked_spec = &vj_fs_builtin_contracts[i];
            break;
        }
    }
    ASSERT(temp_dir_checked_spec != nullptr,
           "fs tempDirChecked builtin contract row should be present");
    ASSERT_EQ(temp_dir_checked_spec->function_effects, expected_effects,
              "fs tempDirChecked builtin contract should expose resource-consuming mutating blocking native effects");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "engine/vj/cpp/std/fs.vj", "tempDirChecked"),
              expected_effects,
              "canonical std.fs tempDirChecked export should receive resource-consuming mutating blocking native metadata");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "project/std/fs.vj", "tempDirChecked"),
              VJ_FUNCTION_EFFECT_UNKNOWN,
              "project-local lookalike fs tempDirChecked must remain unknown");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "engine/vj/cpp/std/fs.vj", "scriptFile"),
              VJ_FUNCTION_EFFECT_UNKNOWN,
              "unclassified fs scriptFile export must remain unknown");

    ir_builder_destroy(fixture.builder);
    teardown();
    TEST_PASS();
}

TEST(test_w15_public_fs_temp_dir_result_effect_metadata_is_trusted_and_conservative) {
    setup();
    ImportedEntryIRFixture fixture{};
    ASSERT(create_imported_entry_ir_fixture(
               "tests/misc/testStdFsTempDirResultEffectPropagation.vj",
               "w15_public_fs_temp_dir_result_effects", &fixture),
           "public fs tempDirResult effect fixture should load and build");

    VJFunctionEffectMask const expected_effects =
        VJ_FUNCTION_EFFECT_MUTATING | VJ_FUNCTION_EFFECT_BLOCKING |
        VJ_FUNCTION_EFFECT_UNSAFE_NATIVE | VJ_FUNCTION_EFFECT_RESOURCE_CONSUMING;
    SymbolTable* symbols = (SymbolTable*)fixture.entry_module->semantic_symbol_table;
    Symbol* namespace_temp_dir_result =
        symbol_table_lookup(symbols, "fs::tempDirResult");
    ASSERT(namespace_temp_dir_result != nullptr,
           "namespace fs tempDirResult wrapper should be imported");
    ASSERT_EQ(namespace_temp_dir_result->function_effects, expected_effects,
              "trusted fs tempDirResult wrapper should carry resource-consuming mutating blocking native metadata");

    IRFunction* main_func = find_function_by_suffix(fixture.module, "main");
    ASSERT(main_func != nullptr,
           "public fs tempDirResult effect fixture should emit main");
    const IRInstruction* temp_dir_result_call =
        find_call_by_suffix(main_func, "::tempDirResult");
    ASSERT(temp_dir_result_call != nullptr && temp_dir_result_call->call.function != nullptr,
           "fs tempDirResult call should carry a function reference");
    ASSERT_EQ(temp_dir_result_call->call.function->function_effects, expected_effects,
              "fs tempDirResult effect should reach the IR function reference");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "engine/vj/cpp/std/fs.vj", "tempDirResult"),
              expected_effects,
              "canonical std.fs tempDirResult export should receive resource-consuming mutating blocking native metadata");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "project/std/fs.vj", "tempDirResult"),
              VJ_FUNCTION_EFFECT_UNKNOWN,
              "project-local lookalike fs tempDirResult must remain unknown");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "engine/vj/cpp/std/fs.vj", "scriptFile"),
              VJ_FUNCTION_EFFECT_UNKNOWN,
              "unclassified fs scriptFile export must remain unknown");

    ir_builder_destroy(fixture.builder);
    teardown();
    TEST_PASS();
}

TEST(test_w15_public_task_state_enum_contract) {
    setup();
    ImportedEntryIRFixture fixture{};
    ASSERT(create_imported_entry_ir_fixture("tests/misc/testTaskTypedState.vj",
                                             "w15_task_typed_state", &fixture),
           "public task state fixture should load and build");

    SymbolTable* symbols = (SymbolTable*)fixture.entry_module->semantic_symbol_table;
    Symbol* task_state = symbol_table_lookup(symbols, "TaskState");
    ASSERT(task_state != nullptr && task_state->kind == SYMBOL_ENUM,
           "TaskState must remain an imported enum symbol");
    ASSERT(task_state->enum_decl != nullptr, "TaskState must retain its enum declaration");
    ASSERT_EQ(task_state->enum_decl->variant_count, static_cast<size_t>(6),
              "TaskState must expose six closed lifecycle variants");

    const char* expected_names[] = {"Pending", "Running", "Ready", "Failed", "Cancelled",
                                    "Invalid"};
    for (size_t i = 0; i < sizeof(expected_names) / sizeof(expected_names[0]); ++i) {
        char qualified_name[64];
        int const written = snprintf(qualified_name, sizeof(qualified_name), "TaskState::%s",
                                     expected_names[i]);
        ASSERT(written > 0 && (size_t)written < sizeof(qualified_name),
               "TaskState variant name must fit the contract buffer");
        Symbol* variant = symbol_table_lookup(symbols, qualified_name);
        ASSERT(variant != nullptr && variant->kind == SYMBOL_ENUM_MEMBER,
               "TaskState variant must be imported as an enum member");
        ASSERT_EQ(variant->enum_discriminant, i,
                  "TaskState variant discriminants must follow declaration order");
    }

    Symbol* state_function = symbol_table_lookup(symbols, "task::state");
    ASSERT(state_function != nullptr && state_function->type != nullptr,
           "task::state must remain available as a typed function");
    ASSERT_EQ(state_function->type->kind, TypeKind::TYPE_FUNCTION,
              "task::state must have a function type");
    Type* state_return = type_resolve(state_function->type->as.function.return_type);
    ASSERT(state_return != nullptr && state_return->kind == TypeKind::TYPE_STRUCT,
           "task::state must return the enum's tagged struct representation");
    ASSERT(state_return->as.structure.name != nullptr &&
               strcmp(state_return->as.structure.name, "TaskState") == 0,
           "task::state return type must be TaskState");

    ir_builder_destroy(fixture.builder);
    teardown();
    TEST_PASS();
}

TEST(test_w15_public_net_http_response_state_enum_contract) {
    setup();
    ImportedEntryIRFixture fixture{};
    ASSERT(create_imported_entry_ir_fixture("tests/misc/testNetHttpResponseState.vj",
                                             "w15_net_http_response_state", &fixture),
           "public HTTP response state fixture should load and build");

    SymbolTable* symbols = (SymbolTable*)fixture.entry_module->semantic_symbol_table;
    Symbol* response_state = symbol_table_lookup(symbols, "HttpResponseState");
    ASSERT(response_state != nullptr && response_state->kind == SYMBOL_ENUM,
           "HttpResponseState must remain an imported enum symbol");
    ASSERT(response_state->enum_decl != nullptr,
           "HttpResponseState must retain its enum declaration");
    ASSERT_EQ(response_state->enum_decl->variant_count, static_cast<size_t>(6),
              "HttpResponseState must expose six closed lifecycle variants");

    const char* expected_names[] = {"Ready", "Committing", "Committed", "Cancelled",
                                    "Failed", "Invalid"};
    for (size_t i = 0; i < sizeof(expected_names) / sizeof(expected_names[0]); ++i) {
        char qualified_name[80];
        int const written = snprintf(qualified_name, sizeof(qualified_name),
                                     "HttpResponseState::%s", expected_names[i]);
        ASSERT(written > 0 && (size_t)written < sizeof(qualified_name),
               "HTTP response state variant name must fit the contract buffer");
        Symbol* variant = symbol_table_lookup(symbols, qualified_name);
        ASSERT(variant != nullptr && variant->kind == SYMBOL_ENUM_MEMBER,
               "HTTP response state variant must be imported as an enum member");
        ASSERT_EQ(variant->enum_discriminant, i,
                  "HTTP response state discriminants must follow declaration order");
    }

    Symbol* state_function = symbol_table_lookup(symbols, "net::responseState");
    ASSERT(state_function != nullptr && state_function->type != nullptr,
           "net::responseState must remain available as a typed function");
    ASSERT_EQ(state_function->type->kind, TypeKind::TYPE_FUNCTION,
              "net::responseState must have a function type");
    Type* state_return = type_resolve(state_function->type->as.function.return_type);
    ASSERT(state_return != nullptr && state_return->kind == TypeKind::TYPE_STRUCT,
           "net::responseState must return the enum's tagged struct representation");
    ASSERT(state_return->as.structure.name != nullptr &&
               strcmp(state_return->as.structure.name, "HttpResponseState") == 0,
           "net::responseState return type must be HttpResponseState");

    ir_builder_destroy(fixture.builder);
    teardown();
    TEST_PASS();
}

TEST(test_w15_public_fs_temp_path_effect_metadata_is_trusted_and_conservative) {
    setup();
    ImportedEntryIRFixture fixture{};
    ASSERT(create_imported_entry_ir_fixture(
               "tests/misc/testStdFsTempPathEffectPropagation.vj",
               "w15_public_fs_temp_path_effects", &fixture),
           "public fs tempPath effect fixture should load and build");

    VJFunctionEffectMask const expected_effects =
        VJ_FUNCTION_EFFECT_BLOCKING | VJ_FUNCTION_EFFECT_UNSAFE_NATIVE;
    SymbolTable* symbols = (SymbolTable*)fixture.entry_module->semantic_symbol_table;
    Symbol* namespace_temp_path = symbol_table_lookup(symbols, "fs::tempPath");
    ASSERT(namespace_temp_path != nullptr, "namespace fs tempPath wrapper should be imported");
    ASSERT_EQ(namespace_temp_path->function_effects, expected_effects,
              "trusted fs tempPath wrapper should carry blocking native metadata");

    IRFunction* main_func = find_function_by_suffix(fixture.module, "main");
    ASSERT(main_func != nullptr, "public fs tempPath effect fixture should emit main");
    const IRInstruction* temp_path_call = find_call_by_suffix(main_func, "::tempPath");
    ASSERT(temp_path_call != nullptr && temp_path_call->call.function != nullptr,
           "fs tempPath call should carry a function reference");
    ASSERT_EQ(temp_path_call->call.function->function_effects, expected_effects,
              "fs tempPath effect should reach the IR function reference");

    const VJBuiltinContractSpec* temp_path_spec = nullptr;
    for (size_t i = 0; i < vj_fs_builtin_contract_count; ++i) {
        if (strcmp(vj_fs_builtin_contracts[i].name, "_fs_temp_path") == 0) {
            temp_path_spec = &vj_fs_builtin_contracts[i];
            break;
        }
    }
    ASSERT(temp_path_spec != nullptr, "fs tempPath builtin contract row should be present");
    ASSERT_EQ(temp_path_spec->function_effects, expected_effects,
              "fs tempPath builtin contract should expose blocking native effects");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "engine/vj/cpp/std/fs.vj", "tempPath"),
              expected_effects,
              "canonical std.fs tempPath export should receive blocking native metadata");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "project/std/fs.vj", "tempPath"),
              VJ_FUNCTION_EFFECT_UNKNOWN,
              "project-local lookalike fs tempPath must remain unknown");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "engine/vj/cpp/std/fs.vj", "scriptFile"),
              VJ_FUNCTION_EFFECT_UNKNOWN,
              "unclassified fs scriptFile export must remain unknown");

    ir_builder_destroy(fixture.builder);
    teardown();
    TEST_PASS();
}

TEST(test_w15_public_fs_read_checked_effect_metadata_is_trusted_and_conservative) {
    setup();
    ImportedEntryIRFixture fixture{};
    ASSERT(create_imported_entry_ir_fixture(
               "tests/misc/testStdFsReadCheckedEffectPropagation.vj",
               "w15_public_fs_read_checked_effects", &fixture),
           "public fs readChecked effect fixture should load and build");

    VJFunctionEffectMask const expected_effects =
        VJ_FUNCTION_EFFECT_BLOCKING | VJ_FUNCTION_EFFECT_UNSAFE_NATIVE;
    SymbolTable* symbols = (SymbolTable*)fixture.entry_module->semantic_symbol_table;
    Symbol* namespace_read_checked = symbol_table_lookup(symbols, "fs::readChecked");
    ASSERT(namespace_read_checked != nullptr,
           "namespace fs readChecked wrapper should be imported");
    ASSERT_EQ(namespace_read_checked->function_effects, expected_effects,
              "trusted fs readChecked wrapper should carry blocking native metadata");

    IRFunction* main_func = find_function_by_suffix(fixture.module, "main");
    ASSERT(main_func != nullptr, "public fs readChecked effect fixture should emit main");
    const IRInstruction* read_checked_call = find_call_by_suffix(main_func, "::readChecked");
    ASSERT(read_checked_call != nullptr && read_checked_call->call.function != nullptr,
           "fs readChecked call should carry a function reference");
    ASSERT_EQ(read_checked_call->call.function->function_effects, expected_effects,
              "fs readChecked effect should reach the IR function reference");

    const VJBuiltinContractSpec* read_checked_spec = nullptr;
    for (size_t i = 0; i < vj_fs_builtin_contract_count; ++i) {
        if (strcmp(vj_fs_builtin_contracts[i].name, "_fs_read_checked") == 0) {
            read_checked_spec = &vj_fs_builtin_contracts[i];
            break;
        }
    }
    ASSERT(read_checked_spec != nullptr,
           "fs readChecked builtin contract row should be present");
    ASSERT_EQ(read_checked_spec->function_effects, expected_effects,
              "fs readChecked builtin contract should expose blocking native effects");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "engine/vj/cpp/std/fs.vj", "readChecked"),
              expected_effects,
              "canonical std.fs readChecked export should receive blocking native metadata");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "project/std/fs.vj", "readChecked"),
              VJ_FUNCTION_EFFECT_UNKNOWN,
              "project-local lookalike fs readChecked must remain unknown");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "engine/vj/cpp/std/fs.vj", "scriptFile"),
              VJ_FUNCTION_EFFECT_UNKNOWN,
              "unclassified fs scriptFile export must remain unknown");

    ir_builder_destroy(fixture.builder);
    teardown();
    TEST_PASS();
}

TEST(test_w15_public_fs_read_result_effect_metadata_is_trusted_and_conservative) {
    setup();
    ImportedEntryIRFixture fixture{};
    ASSERT(create_imported_entry_ir_fixture(
               "tests/misc/testStdFsReadResultEffectPropagation.vj",
               "w15_public_fs_read_result_effects", &fixture),
           "public fs readResult effect fixture should load and build");

    VJFunctionEffectMask const expected_effects =
        VJ_FUNCTION_EFFECT_BLOCKING | VJ_FUNCTION_EFFECT_UNSAFE_NATIVE;
    SymbolTable* symbols = (SymbolTable*)fixture.entry_module->semantic_symbol_table;
    Symbol* namespace_read_result = symbol_table_lookup(symbols, "fs::readResult");
    ASSERT(namespace_read_result != nullptr,
           "namespace fs readResult wrapper should be imported");
    ASSERT_EQ(namespace_read_result->function_effects, expected_effects,
              "trusted fs readResult wrapper should carry blocking native metadata");

    IRFunction* main_func = find_function_by_suffix(fixture.module, "main");
    ASSERT(main_func != nullptr, "public fs readResult effect fixture should emit main");
    const IRInstruction* read_result_call = find_call_by_suffix(main_func, "::readResult");
    ASSERT(read_result_call != nullptr && read_result_call->call.function != nullptr,
           "fs readResult call should carry a function reference");
    ASSERT_EQ(read_result_call->call.function->function_effects, expected_effects,
              "fs readResult effect should reach the IR function reference");

    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "engine/vj/cpp/std/fs.vj", "readResult"),
              expected_effects,
              "canonical std.fs readResult export should receive blocking native metadata");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "project/std/fs.vj", "readResult"),
              VJ_FUNCTION_EFFECT_UNKNOWN,
              "project-local lookalike fs readResult must remain unknown");
    ASSERT_EQ(vj_std_fs_function_effect_for_trusted_export(
                  "engine/vj/cpp/std", "engine/vj/cpp/std/fs.vj", "scriptFile"),
              VJ_FUNCTION_EFFECT_UNKNOWN,
              "unclassified fs scriptFile export must remain unknown");

    ir_builder_destroy(fixture.builder);
    teardown();
    TEST_PASS();
}

TEST(test_w15_imported_explicit_local_helper_precompiles_before_entrypoint) {
    setup();

    ImportedEntryIRFixture fixture{};
    ASSERT(create_imported_entry_ir_fixture(
               "tests/module/workstream2/testModuleHelperOnlyImport.vj", "w15_imported_helper_order",
               &fixture),
           "expected imported explicit-helper fixture");
    IRModule* module = fixture.module;

    int const helper_index = find_function_index_by_suffix(module, "::buildValue");
    int const entry_index = find_function_index_by_suffix(module, "::helperOnlyResult");
    ASSERT(helper_index >= 0, "expected imported local helper IR");
    ASSERT(entry_index >= 0, "expected imported exported entry IR");
    ASSERT(helper_index < entry_index,
           "explicit-signature imported local helper should compile before entrypoint IR");

    ir_builder_destroy(fixture.builder);
    teardown();
    TEST_PASS();
}

TEST(test_w15_same_module_explicit_local_helper_precompiles_before_main) {
    setup();

    const char* source =
        "func main() -> int {\n"
        "    return laterHelper()\n"
        "}\n"
        "func laterHelper() -> int {\n"
        "    return 42\n"
        "}\n";

    ASTProgram* program = parse_source(source);
    ASSERT(program != nullptr, "program should parse");

    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, g_type_ctx, g_arena);
    ASSERT(semantic_analyze(analyzer, program), "semantic analysis failed");

    IRBuilder* builder = ir_builder_create("w15_same_module_helper_order");
    ASSERT(builder != nullptr, "ir_builder_create failed");
    ASSERT(ir_builder_build_program(builder, program, analyzer->symbol_table, nullptr),
           "IR build failed");

    IRModule* module = ir_builder_get_module(builder);
    ASSERT(module != nullptr, "IR module missing");

    int const helper_index = find_function_index_by_suffix(module, "laterHelper");
    int const entry_index = find_function_index_by_suffix(module, "main");
    ASSERT(helper_index >= 0, "expected same-module local helper IR");
    ASSERT(entry_index >= 0, "expected main IR");
    ASSERT(helper_index < entry_index,
           "same-module explicit local helper should compile before main IR");

    ir_builder_destroy(builder);
    teardown();
    TEST_PASS();
}

TEST(test_w15_same_module_global_predeclares_before_local_helper_ir) {
    setup();

    const char* source =
        "func main() -> int {\n"
        "    return laterHelper()\n"
        "}\n"
        "func laterHelper() -> int {\n"
        "    return laterGlobal\n"
        "}\n"
        "let laterGlobal = 42\n";

    ASTProgram* program = parse_source(source);
    ASSERT(program != nullptr, "program should parse");

    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, g_type_ctx, g_arena);
    ASSERT(semantic_analyze(analyzer, program), "semantic analysis failed");

    IRBuilder* builder = ir_builder_create("w15_same_module_global_phase_order");
    ASSERT(builder != nullptr, "ir_builder_create failed");
    ASSERT(ir_builder_build_program(builder, program, analyzer->symbol_table, nullptr),
           "IR build failed");

    IRModule* module = ir_builder_get_module(builder);
    ASSERT(module != nullptr, "IR module missing");

    ASSERT(count_globals_by_suffix(module, "laterGlobal") == 1,
           "expected predeclared same-module global before local helper IR");

    int const helper_index = find_function_index_by_suffix(module, "laterHelper");
    int const main_index = find_function_index_by_suffix(module, "main");
    ASSERT(helper_index >= 0, "expected same-module local helper IR");
    ASSERT(main_index >= 0, "expected main IR");
    ASSERT(helper_index < main_index,
           "same-module local helper that reads a later global should compile before main IR");

    ir_builder_destroy(builder);
    teardown();
    TEST_PASS();
}

TEST(test_w15_same_module_exported_function_precompiles_before_main) {
    setup();

    const char* source =
        "func main() -> int {\n"
        "    return laterExported()\n"
        "}\n"
        "export func laterExported() -> int {\n"
        "    return 7\n"
        "}\n";

    ASTProgram* program = parse_source(source);
    ASSERT(program != nullptr, "program should parse");

    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, g_type_ctx, g_arena);
    ASSERT(semantic_analyze(analyzer, program), "semantic analysis failed");

    IRBuilder* builder = ir_builder_create("w15_same_module_exported_order");
    ASSERT(builder != nullptr, "ir_builder_create failed");
    ASSERT(ir_builder_build_program(builder, program, analyzer->symbol_table, nullptr),
           "IR build failed");

    IRModule* module = ir_builder_get_module(builder);
    ASSERT(module != nullptr, "IR module missing");

    int const exported_index = find_function_index_by_suffix(module, "laterExported");
    int const main_index = find_function_index_by_suffix(module, "main");
    ASSERT(exported_index >= 0, "expected same-module exported function IR");
    ASSERT(main_index >= 0, "expected main IR");
    ASSERT(exported_index < main_index,
           "same-module exported function should compile before main IR");

    ir_builder_destroy(builder);
    teardown();
    TEST_PASS();
}

TEST(test_w15_llstar_exported_function_keeps_same_module_helper_visible) {
    setup();

    const char* source =
        "func helper() -> int {\n"
        "    return 1\n"
        "}\n"
        "export func wrapper() -> int {\n"
        "    return helper()\n"
        "}\n";

    ASTProgram* program = parse_source_llstar(source);
    ASSERT(program != nullptr, "LL(*) program should parse");

    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, g_type_ctx, g_arena);
    ASSERT(semantic_analyze(analyzer, program), "semantic analysis failed");

    Symbol const* helper_sym = symbol_table_lookup(analyzer->symbol_table, "helper");
    Symbol const* wrapper_sym = symbol_table_lookup(analyzer->symbol_table, "wrapper");
    ASSERT(helper_sym != nullptr, "expected helper symbol in semantic table");
    ASSERT(wrapper_sym != nullptr, "expected wrapper symbol in semantic table");

    IRBuilder* builder = ir_builder_create("w15_llstar_export_helper_visibility");
    ASSERT(builder != nullptr, "ir_builder_create failed");
    ASSERT(ir_builder_build_program(builder, program, analyzer->symbol_table, nullptr),
           "LL(*) exported function should keep same-module helper visible in IR");

    IRModule* module = ir_builder_get_module(builder);
    ASSERT(module != nullptr, "IR module missing");
    ASSERT(find_function_index_by_suffix(module, "helper") >= 0, "expected helper IR");
    ASSERT(find_function_index_by_suffix(module, "wrapper") >= 0, "expected wrapper IR");

    ir_builder_destroy(builder);
    teardown();
    TEST_PASS();
}

TEST(test_w15_same_module_impl_method_precompiles_before_exported_entry) {
    setup();

    const char* source =
        "func main() -> int {\n"
        "    return entry()\n"
        "}\n"
        "export func entry() -> int {\n"
        "    return Direction::code(Direction::South)\n"
        "}\n"
        "export enum Direction { North, South }\n"
        "impl Direction {\n"
        "    func code(self: Direction) -> int { return 7; }\n"
        "}\n";

    ASTProgram* program = parse_source(source);
    ASSERT(program != nullptr, "program should parse");

    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, g_type_ctx, g_arena);
    ASSERT(semantic_analyze(analyzer, program), "semantic analysis failed");

    IRBuilder* builder = ir_builder_create("w15_same_module_impl_method_order");
    ASSERT(builder != nullptr, "ir_builder_create failed");
    ASSERT(ir_builder_build_program(builder, program, analyzer->symbol_table, nullptr),
           "IR build failed");

    IRModule* module = ir_builder_get_module(builder);
    assert_method_entry_main_order(module, false);

    ir_builder_destroy(builder);
    teardown();
    TEST_PASS();
}

TEST(test_w15_same_module_impl_method_reads_later_global_after_globals_phase) {
    setup();

    const char* source =
        "func main() -> int {\n"
        "    return entry()\n"
        "}\n"
        "export func entry() -> int {\n"
        "    return Direction::code(Direction::South)\n"
        "}\n"
        "export enum Direction { North, South }\n"
        "impl Direction {\n"
        "    func code(self: Direction) -> int { return laterGlobal; }\n"
        "}\n"
        "let laterGlobal = 42\n";

    ASTProgram* program = parse_source(source);
    ASSERT(program != nullptr, "program should parse");

    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, g_type_ctx, g_arena);
    ASSERT(semantic_analyze(analyzer, program), "semantic analysis failed");

    IRBuilder* builder = ir_builder_create("w15_same_module_impl_method_global_phase_order");
    ASSERT(builder != nullptr, "ir_builder_create failed");
    ASSERT(ir_builder_build_program(builder, program, analyzer->symbol_table, nullptr),
           "IR build failed");

    IRModule* module = ir_builder_get_module(builder);
    assert_method_entry_main_order(module, true);

    ir_builder_destroy(builder);
    teardown();
    TEST_PASS();
}

TEST(test_w15_root_program_mixed_helper_method_and_export_order_stays_deterministic) {
    setup();

    const char* source =
        "func main() -> int {\n"
        "    return entry()\n"
        "}\n"
        "export func entry() -> int {\n"
        "    return Direction::code(Direction::South)\n"
        "}\n"
        "func laterHelper() -> int {\n"
        "    return laterGlobal\n"
        "}\n"
        "export enum Direction { North, South }\n"
        "impl Direction {\n"
        "    func code(self: Direction) -> int { return laterHelper(); }\n"
        "}\n"
        "let laterGlobal = 42\n";

    SemanticIRFixture fixture{};
    ASSERT(create_semantic_ir_fixture(source, "w15_root_program_mixed_order", &fixture),
           "expected mixed-order semantic IR fixture");
    IRModule* module = fixture.module;

    ASSERT(count_globals_by_suffix(module, "laterGlobal") == 1,
           "expected mixed-order proof global to be predeclared before helper and impl IR");

    assert_function_order(module, "laterHelper", "Direction::code",
                          "same-module helper should compile before impl method IR in mixed declaration order");
    assert_function_order(module, "Direction::code", "entry",
                          "same-module impl method should compile before exported entry IR in mixed declaration order");
    assert_function_order(module, "entry", "main",
                          "same-module exported entry should compile before root main IR in mixed declaration order");

    ir_builder_destroy(fixture.builder);
    teardown();
    TEST_PASS();
}

TEST(test_w15_root_program_top_level_runtime_init_emits_after_entry_phase_functions) {
    setup();

    const char* source =
        "entry()\n"
        "export func entry() -> int {\n"
        "    return laterHelper()\n"
        "}\n"
        "func laterHelper() -> int {\n"
        "    return 42\n"
        "}\n";

    SemanticIRFixture fixture{};
    ASSERT(create_semantic_ir_fixture(source, "w15_root_program_entry_phase_runtime_init_order",
                                      &fixture),
           "expected runtime-init semantic IR fixture");
    IRModule* module = fixture.module;

    assert_function_order(module, "laterHelper", "entry",
                          "same-module local helper should compile before exported entry IR");
    assert_function_order(module, "entry", "__vj_init",
                          "same-module exported entry should compile before root runtime-init entry-point IR");

    IRFunction* init_func = find_function_by_suffix(module, "__vj_init");
    ASSERT(init_func != nullptr, "expected runtime init function");
    ASSERT(find_call_index_by_suffix(init_func, "entry") >= 0,
           "expected runtime init to call exported entrypoint");

    ir_builder_destroy(fixture.builder);
    teardown();
    TEST_PASS();
}

TEST(test_w15_imported_inferred_local_helper_precompiles_before_entrypoint) {
    setup();

    ImportedEntryIRFixture fixture{};
    ASSERT(create_imported_entry_ir_fixture(
               "tests/module/workstream2/testModuleHelperOnlyImplicitImport.vj",
               "w15_imported_implicit_helper_order", &fixture),
           "expected imported inferred-helper fixture");
    IRModule* module = fixture.module;

    int const helper_index = find_function_index_by_suffix(module, "::buildValue");
    int const entry_index = find_function_index_by_suffix(module, "::helperOnlyImplicitResult");
    ASSERT(helper_index >= 0, "expected imported inferred local helper IR");
    ASSERT(entry_index >= 0, "expected imported inferred exported entry IR");
    ASSERT(helper_index < entry_index,
           "inferred-signature imported local helper should compile before entrypoint IR");

    IRFunction const* helper = find_function_by_suffix(module, "::buildValue");
    ASSERT(helper != nullptr, "expected imported inferred local helper function");
    ASSERT(helper->type != nullptr, "expected helper function type");
    ASSERT(helper->type->kind == IR_TYPE_FUNCTION, "expected helper function IR type");
    ASSERT(helper->type->function.return_type != nullptr, "expected helper return type");
    ASSERT(helper->type->function.return_type->kind == IR_TYPE_I64,
           "expected inferred helper return type to stay concrete");

    ir_builder_destroy(fixture.builder);
    teardown();
    TEST_PASS();
}

TEST(test_w15_imported_entrypoint_callback_ref_precompiles_same_module_helper) {
    setup();

    ImportedEntryIRFixture fixture{};
    ASSERT(create_imported_entry_ir_fixture(
               "tests/module/workstream2/testModuleCallbackRefImport.vj", "w15_imported_callback_ref_order",
               &fixture),
           "expected imported callback-ref fixture");
    IRModule* module = fixture.module;

    assert_function_order(module, "::buildValue", "::exposeCallback",
                          "same-module helper callback target should compile before imported exported callback factory");
    assert_function_order(module, "::exposeCallback", "main",
                          "imported exported callback factory should compile before root main IR");

    ir_builder_destroy(fixture.builder);
    teardown();
    TEST_PASS();
}

TEST(test_w15_imported_callback_ref_rejects_conflicting_bound_identity) {
    setup();

    ImportedCallbackLoaderFixture fixture{};
    ASSERT(create_imported_callback_loader_fixture(&fixture),
           "expected imported callback loader fixture");

    IRBuilder* builder = nullptr;
    IRModule* module = build_imported_callback_variant(&fixture, &builder);
    ASSERT(builder != nullptr, "ir_builder_create failed");
    ASSERT(module == nullptr, "conflicting checked identity must reject IR generation");
    const char* error = ir_builder_get_error(builder);
    ASSERT(error != nullptr && strstr(error, "conflicting definition identity") != nullptr,
           "checked identity failure must propagate from import collection");

    ir_builder_destroy(builder);
    teardown();
    TEST_PASS();
}

TEST(test_w15_imported_entry_phase_dependencies_precompile_before_entrypoint) {
    setup();
    ImportedEntryIRFixture fixture{};
    ASSERT(create_imported_entry_ir_fixture(
               "tests/module/workstream2/testModuleEntryPhaseImport.vj",
               "w15_imported_entry_phase_order", &fixture),
           "expected imported entry-phase fixture");
    IRModule* module = fixture.module;

    int const leaf_index = find_function_index_by_suffix(module, "::leafPhaseValue");
    int const helper_index = find_function_index_by_suffix(module, "::phaseLocalHelper");
    int const entry_index = find_function_index_by_suffix(module, "::phaseEntryValue");
    int const main_index = find_function_index_by_suffix(module, "main");
    ASSERT(leaf_index >= 0, "expected transitive imported leaf IR");
    ASSERT(helper_index >= 0, "expected imported local helper IR");
    ASSERT(entry_index >= 0, "expected imported exported entry IR");
    ASSERT(main_index >= 0, "expected root main IR");
    ASSERT(leaf_index < helper_index,
           "transitive imported leaf support should compile before imported local helper IR");
    ASSERT(helper_index < entry_index,
           "imported local helper should compile before imported exported entry IR");
    ASSERT(entry_index < main_index,
           "imported exported entry should compile before root main IR");

    ir_builder_destroy(fixture.builder);
    teardown();
    TEST_PASS();
}

TEST(test_w15_imported_global_initializers_queue_after_dependency_globals) {
    setup();
    ImportedEntryIRFixture fixture{};
    ASSERT(create_imported_entry_ir_fixture(
               "tests/module/workstream2/testModuleGlobalInitOrderImport.vj",
               "w15_imported_global_init_order", &fixture),
           "expected imported global-init fixture");
    IRModule* module = fixture.module;

    IRFunction* prepare_func = find_function_by_suffix(module, "__vj_prepare");
    ASSERT(prepare_func != nullptr, "expected generated preparation function");

    int const leaf_init_index = find_store_index_for_global_suffix(prepare_func, "leafOrderBase");
    int const support_init_index =
        find_store_index_for_global_suffix(prepare_func, "supportOrderBase");
    int const support_call_index = find_call_index_by_suffix(prepare_func, "::leafOrderValue");
    ASSERT(leaf_init_index >= 0, "expected dependency-module global initializer store");
    ASSERT(support_init_index >= 0, "expected imported-module global initializer store");
    ASSERT(support_call_index >= 0, "expected dependent imported global initializer call");
    ASSERT(leaf_init_index < support_init_index,
           "dependency module global initializer should queue before dependent imported global");
    ASSERT(leaf_init_index < support_call_index,
           "dependency module global initializer should run before dependent imported global call");

    IRFunction* init_func = find_function_by_suffix(module, "__vj_init");
    ASSERT(init_func != nullptr, "expected runtime init function");
    ASSERT(find_call_index_by_suffix(init_func, "__vj_prepare") >= 0,
           "expected runtime init to call the generated preparation function");

    ir_builder_destroy(fixture.builder);
    teardown();
    TEST_PASS();
}

TEST(test_w15_named_import_owner_modules_precompile_transitive_entrypoints) {
    setup();
    ImportedEntryIRFixture fixture{};
    ASSERT(create_imported_entry_ir_fixture(
               "tests/module/workstream2/testModuleThreeHopImport.vj",
               "w15_named_import_owner_modules", &fixture),
           "expected named-import owner fixture");
    IRModule* module = fixture.module;

    int const support_index = find_function_index_by_suffix(module, "::supportValue");
    int const middle_index = find_function_index_by_suffix(module, "::middleValue");
    int const leaf_index = find_function_index_by_suffix(module, "::leafValue");
    int const main_index = find_function_index_by_suffix(module, "main");
    ASSERT(support_index >= 0, "expected named-import owner module entry IR");
    ASSERT(middle_index >= 0, "expected transitive middle import IR");
    ASSERT(leaf_index >= 0, "expected transitive leaf import IR");
    ASSERT(main_index >= 0, "expected root main IR");
    ASSERT(support_index < main_index,
           "named-import owner module entry should compile before root main IR");
    ASSERT(middle_index < main_index,
           "transitive imported entry should compile before root main IR");
    ASSERT(leaf_index < main_index,
           "transitive imported leaf entry should compile before root main IR");

    ir_builder_destroy(fixture.builder);
    teardown();
    TEST_PASS();
}

TEST(test_w15_two_hop_import_precompiles_transitive_entrypoints_before_main) {
    setup();
    ImportedEntryIRFixture fixture{};
    ASSERT(create_imported_entry_ir_fixture(
               "tests/module/workstream2/testModuleTwoHopImport.vj", "w15_two_hop_import_order",
               &fixture),
           "expected two-hop import fixture");
    IRModule* module = fixture.module;

    int const middle_index = find_function_index_by_suffix(module, "::middleValue");
    int const leaf_index = find_function_index_by_suffix(module, "::leafValue");
    int const main_index = find_function_index_by_suffix(module, "main");
    ASSERT(middle_index >= 0, "expected transitive middle import IR");
    ASSERT(leaf_index >= 0, "expected transitive leaf import IR");
    ASSERT(main_index >= 0, "expected root main IR");
    ASSERT(leaf_index < middle_index,
           "two-hop dependency leaf should compile before middle imported entry IR");
    ASSERT(middle_index < main_index,
           "two-hop imported entry should compile before root main IR");
    ASSERT(leaf_index < main_index,
           "two-hop transitive leaf entry should compile before root main IR");

    ir_builder_destroy(fixture.builder);
    teardown();
    TEST_PASS();
}

TEST(test_w15_diamond_import_precompiles_shared_leaf_once_before_main) {
    setup();
    ImportedEntryIRFixture fixture{};
    ASSERT(create_imported_entry_ir_fixture(
               "tests/module/workstream2/testModuleDiamondImport.vj", "w15_diamond_import_order",
               &fixture),
           "expected diamond import fixture");
    IRModule* module = fixture.module;

    assert_function_order(module, "::sharedValue", "::leftValue",
                          "shared diamond leaf should compile before left branch entry IR");
    assert_function_order(module, "::sharedValue", "::rightValue",
                          "shared diamond leaf should compile before right branch entry IR");
    assert_function_order(module, "::leftValue", "::diamondValue",
                          "left branch entry should compile before diamond aggregator entry IR");
    assert_function_order(module, "::rightValue", "::diamondValue",
                          "right branch entry should compile before diamond aggregator entry IR");
    assert_function_order(module, "::diamondValue", "main",
                          "diamond aggregator entry should compile before root main IR");
    assert_function_emitted_once(module, "::sharedValue",
                                 "shared diamond leaf should compile exactly once");

    ir_builder_destroy(fixture.builder);
    teardown();
    TEST_PASS();
}

TEST(test_w15_module_alias_entrypoints_precompile_before_main) {
    setup();
    ImportedEntryIRFixture fixture{};
    ASSERT(create_imported_entry_ir_fixture(
               "tests/module/workstream2/testModuleAliasImport.vj", "w15_module_alias_entrypoints",
               &fixture),
           "expected module-alias entrypoint fixture");
    IRModule* module = fixture.module;

    int const support_index = find_function_index_by_suffix(module, "::aliasSupportValue");
    int const leaf_index = find_function_index_by_suffix(module, "::aliasLeafValue");
    int const main_index = find_function_index_by_suffix(module, "main");
    ASSERT(support_index >= 0, "expected module-alias exported entry IR");
    ASSERT(leaf_index >= 0, "expected module-alias transitive leaf IR");
    ASSERT(main_index >= 0, "expected root main IR");
    ASSERT(support_index < main_index,
           "module-alias exported entry should compile before root main IR");
    ASSERT(leaf_index < main_index,
           "module-alias transitive leaf should compile before root main IR");

    ir_builder_destroy(fixture.builder);
    teardown();
    TEST_PASS();
}

TEST(test_w15_module_alias_member_call_ignores_same_name_local_shadow) {
    setup();
    ImportedEntryIRFixture fixture{};
    ASSERT(create_imported_entry_ir_fixture(
               "tests/module/workstream2/testModuleAliasImportShadow.vj",
               "w15_module_alias_shadow", &fixture),
           "expected module-alias shadow fixture");
    IRModule* module = fixture.module;

    IRFunction const* main_func = find_function_by_suffix(module, "main");
    ASSERT(main_func != nullptr, "expected root main IR");

    ASSERT(function_calls_suffix(
               main_func, "/tests/module/workstream2/moduleAliasSupport.vj::aliasSupportValue"),
           "module namespace call should use the loader-owned canonical imported module path");

    ir_builder_destroy(fixture.builder);
    teardown();
    TEST_PASS();
}

TEST(test_w15_module_alias_scope_call_ignores_same_name_local_shadow) {
    setup();
    ImportedEntryIRFixture fixture{};
    ASSERT(create_imported_entry_ir_fixture(
               "tests/module/workstream2/testModuleAliasScopeCallShadow.vj",
               "w15_module_alias_scope_call_shadow", &fixture),
           "expected module-alias scope shadow fixture");
    IRModule* module = fixture.module;

    IRFunction const* main_func = find_function_by_suffix(module, "main");
    ASSERT(main_func != nullptr, "expected root main IR");

    ASSERT(function_calls_suffix(
               main_func, "/tests/module/workstream2/moduleAliasSupport.vj::aliasSupportValue"),
           "module namespace scope-access calls should use the loader-owned canonical imported module path");

    ir_builder_destroy(fixture.builder);
    teardown();
    TEST_PASS();
}

TEST(test_w15_module_alias_call_rejects_errored_cached_module_symbol_data) {
    setup();

    VJModuleLoader* loader = create_error_module_loader();
    ASSERT(loader != nullptr, "module loader create failed");
    VJModule* stale_module = create_cached_error_module(loader, "/project/pkg.vj", "foo",
                                                         SYMBOL_FUNCTION);
    ASSERT(stale_module != nullptr, "stale module fixture create failed");

    ASTProgram* program = parse_source("func main() { alias.foo() }");
    ASSERT(program != nullptr, "program should parse");

    SymbolTable* symbols = create_module_alias_symbols(stale_module, stale_module->resolved_path);
    ASSERT(symbols != nullptr, "module alias symbol table create failed");

    IRBuilder* builder = ir_builder_create("w15_module_alias_error_propagation");
    ASSERT(builder != nullptr, "ir_builder_create failed");
    ASSERT(build_ir_and_expect_stale_error(builder, program, symbols, loader, "alias.foo"),
           "expected stale alias error propagation");

    ir_builder_destroy(builder);
    teardown();
    TEST_PASS();
}

TEST(test_w15_module_alias_scope_call_rejects_errored_cached_module_symbol_data) {
    setup();

    VJModuleLoader* loader = create_error_module_loader();
    ASSERT(loader != nullptr, "module loader create failed");
    VJModule* stale_module = create_cached_error_module(loader, "/project/pkg.vj", "foo",
                                                         SYMBOL_FUNCTION);
    ASSERT(stale_module != nullptr, "stale module fixture create failed");

    ASTProgram* program = parse_source("func main() { alias::foo() }");
    ASSERT(program != nullptr, "program should parse");

    SymbolTable* symbols = create_module_alias_symbols(stale_module, stale_module->resolved_path);
    ASSERT(symbols != nullptr, "module alias symbol table create failed");

    IRBuilder* builder = ir_builder_create("w15_module_alias_scope_call_error_propagation");
    ASSERT(builder != nullptr, "ir_builder_create failed");
    ASSERT(build_ir_and_expect_stale_error(builder, program, symbols, loader, "alias::foo",
                                           "alias.foo"),
           "expected stale alias scope error propagation");

    ir_builder_destroy(builder);
    teardown();
    TEST_PASS();
}

TEST(test_w15_module_alias_scope_call_prefers_loader_owned_error_with_noncached_module_path_variant) {
    setup();

    NoncachedAliasErrorFixture fixture{};
    ASSERT(create_noncached_alias_error_fixture("foo", SYMBOL_FUNCTION, "/project/sub/../pkg.vj",
                                                false, true, &fixture),
           "noncached alias error fixture create failed");

    ASTProgram* program = parse_source("func main() { alias::foo() }");
    ASSERT(program != nullptr, "program should parse");

    IRBuilder* builder = ir_builder_create("w15_module_alias_scope_call_error_path_noncached_variant");
    ASSERT(builder != nullptr, "ir_builder_create failed");
    ASSERT(build_ir_and_expect_stale_error(builder, program, fixture.symbols, fixture.loader,
                                           "alias::foo", "alias.foo"),
           "expected canonical loader-owned stale-module error propagation");

    ir_builder_destroy(builder);
    teardown();
    TEST_PASS();
}

TEST(test_w15_module_alias_value_member_rejects_errored_cached_module_symbol_data) {
    setup();

    CachedAliasErrorFixture fixture{};
    ASSERT(create_cached_alias_error_fixture("value", SYMBOL_VARIABLE, &fixture),
           "cached alias value fixture create failed");

    ASTProgram* program = parse_source("func main() { let value = alias.value; }");
    ASSERT(program != nullptr, "program should parse");

    IRBuilder* builder = ir_builder_create("w15_module_alias_value_member_error_propagation");
    ASSERT(builder != nullptr, "ir_builder_create failed");
    ASSERT(build_ir_and_expect_stale_error(builder, program, fixture.symbols, fixture.loader,
                                           "alias.value"),
           "expected loader-owned stale-module error propagation");

    ir_builder_destroy(builder);
    teardown();
    TEST_PASS();
}

TEST(test_w15_module_alias_value_member_prefers_loader_owned_error_with_noncached_module_path_variant) {
    setup();

    NoncachedAliasErrorFixture fixture{};
    ASSERT(create_noncached_alias_error_fixture("value", SYMBOL_VARIABLE, "/project/sub/../pkg.vj",
                                                false, false, &fixture),
           "noncached alias value fixture create failed");

    ASTProgram* program = parse_source("func main() { let value = alias.value; }");
    ASSERT(program != nullptr, "program should parse");

    IRBuilder* builder = ir_builder_create("w15_module_alias_value_member_error_path_noncached_variant");
    ASSERT(builder != nullptr, "ir_builder_create failed");
    ASSERT(build_ir_and_expect_stale_error(builder, program, fixture.symbols, fixture.loader,
                                           "alias.value", "alias::value"),
           "expected canonical loader-owned stale-module error propagation");

    ir_builder_destroy(builder);
    teardown();
    TEST_PASS();
}

TEST(test_w15_module_alias_scope_value_rejects_errored_cached_module_symbol_data) {
    setup();

    CachedAliasErrorFixture fixture{};
    ASSERT(create_cached_alias_error_fixture("value", SYMBOL_VARIABLE, &fixture),
           "cached alias scope value fixture create failed");

    ASTProgram* program = parse_source("func main() { let value = alias::value; }");
    ASSERT(program != nullptr, "program should parse");

    IRBuilder* builder = ir_builder_create("w15_module_alias_scope_value_error_propagation");
    ASSERT(builder != nullptr, "ir_builder_create failed");
    ASSERT(build_ir_and_expect_stale_error(builder, program, fixture.symbols, fixture.loader,
                                           "alias::value", "alias.value"),
           "expected loader-owned stale-module error propagation");

    ir_builder_destroy(builder);
    teardown();
    TEST_PASS();
}

TEST(test_w15_module_alias_scope_value_prefers_loader_owned_error_with_noncached_module_path_variant) {
    setup();

    NoncachedAliasErrorFixture fixture{};
    ASSERT(create_noncached_alias_error_fixture("value", SYMBOL_VARIABLE, "/project/sub/../pkg.vj",
                                                false, false, &fixture),
           "noncached alias scope value fixture create failed");

    ASTProgram* program = parse_source("func main() { let value = alias::value; }");
    ASSERT(program != nullptr, "program should parse");

    IRBuilder* builder = ir_builder_create("w15_module_alias_scope_value_error_path_noncached_variant");
    ASSERT(builder != nullptr, "ir_builder_create failed");
    ASSERT(build_ir_and_expect_stale_error(builder, program, fixture.symbols, fixture.loader,
                                           "alias::value", "alias.value"),
           "expected canonical loader-owned stale-module error propagation");

    ir_builder_destroy(builder);
    teardown();
    TEST_PASS();
}

TEST(test_w15_module_alias_function_ref_rejects_errored_cached_module_symbol_data) {
    setup();

    CachedAliasErrorFixture fixture{};
    ASSERT(create_cached_alias_error_fixture("foo", SYMBOL_FUNCTION, &fixture),
           "cached alias function fixture create failed");

    ASTProgram* program =
        parse_source("func main() { let callback = alias::foo; callback(); }");
    ASSERT(program != nullptr, "program should parse");

    IRBuilder* builder = ir_builder_create("w15_module_alias_function_ref_error_propagation");
    ASSERT(builder != nullptr, "ir_builder_create failed");
    ASSERT(build_ir_and_expect_stale_error(builder, program, fixture.symbols, fixture.loader,
                                           "alias::foo", "alias.foo"),
           "expected loader-owned stale-module error propagation");

    ir_builder_destroy(builder);
    teardown();
    TEST_PASS();
}

TEST(test_w15_module_alias_missing_member_does_not_reuse_stale_loader_error) {
    setup();
    VJModuleLoader* loader = nullptr;
    ASTProgram* program = nullptr;
    SymbolTable* symbols = nullptr;
    ASSERT(create_missing_member_fixture("export func foo() -> int { return 1 }",
                                        "func main() { alias.missing() }",
                                        &loader, &program, &symbols),
           "missing-member fixture creation failed");

    IRBuilder* builder = ir_builder_create("w15_module_alias_missing_member_error_ownership");
    ASSERT(builder != nullptr, "ir_builder_create failed");
    ASSERT(!ir_builder_build_program(builder, program, symbols, loader),
           "IR build should fail for undefined module member call");
    ASSERT(ir_builder_has_error(builder), "expected ir builder error");

    const char* error = ir_builder_get_error(builder);
    ASSERT(error != nullptr, "expected ir error text");
    ASSERT(strstr(error, "Undefined module member function: alias.missing") != nullptr,
           "expected undefined member error");
    ASSERT(strstr(error, "stale semantic failure") == nullptr,
           "ready-module lookup must not reuse stale loader error");

    ir_builder_destroy(builder);
    teardown();
    TEST_PASS();
}

TEST(test_w15_module_alias_function_ref_uses_loader_owned_canonical_module_path) {
    setup();
    ImportedEntryIRFixture fixture{};
    ASSERT(create_imported_entry_ir_fixture(
               "tests/module/workstream2/testModuleAliasFunctionRefShadow.vj",
               "w15_module_alias_function_ref_success_path", &fixture),
           "loader-owned function-ref fixture creation failed");
    IRBuilder* builder = fixture.builder;
    ASSERT(builder != nullptr, "ir_builder_create failed");
    assert_callback_bound_to_suffix(
        fixture.module, "/tests/module/workstream2/moduleAliasSupport.vj::aliasSupportValue",
        "module namespace function refs should bind the callback slot to the loader-owned canonical imported module path");

    ir_builder_destroy(builder);
    teardown();
    TEST_PASS();
}

TEST(test_w15_module_alias_member_function_ref_uses_loader_owned_canonical_module_path) {
    setup();
    ImportedEntryIRFixture fixture{};
    ASSERT(create_imported_entry_ir_fixture(
               "tests/module/workstream2/testModuleAliasMemberFunctionRefShadow.vj",
               "w15_module_alias_member_function_ref_success_path", &fixture),
           "loader-owned member function-ref fixture creation failed");
    IRBuilder* builder = fixture.builder;
    ASSERT(builder != nullptr, "ir_builder_create failed");
    assert_callback_bound_to_suffix(
        fixture.module, "/tests/module/workstream2/moduleAliasSupport.vj::aliasSupportValue",
        "module member function refs should bind the callback slot to the loader-owned canonical imported module path");

    ir_builder_destroy(builder);
    teardown();
    TEST_PASS();
}

TEST(test_w15_module_alias_member_function_ref_prefers_loader_owned_error_over_stale_qualified_symbol) {
    setup();

    CachedAliasErrorFixture fixture{};
    ASSERT(create_cached_alias_error_fixture("foo", SYMBOL_FUNCTION, &fixture),
           "cached alias member function fixture create failed");

    ASTProgram* entry_program = parse_source("func main() { let callback = alias.foo; callback(); }");
    ASSERT(entry_program != nullptr, "entry program should parse");

    IRBuilder* builder = ir_builder_create("w15_module_alias_member_function_ref_error_path");
    ASSERT(builder != nullptr, "ir builder create failed");

    ASSERT(build_ir_and_expect_stale_error(builder, entry_program, fixture.symbols, fixture.loader,
                                           "alias.foo", "alias::foo"),
           "expected loader-owned stale-module error propagation");

    ir_builder_destroy(builder);
    teardown();
    TEST_PASS();
}

TEST(test_w15_module_alias_member_function_ref_prefers_loader_owned_error_over_stale_qualified_symbol_with_noncached_module_path_variant) {
    setup();

    NoncachedAliasErrorFixture fixture{};
    ASSERT(create_noncached_alias_error_fixture("foo", SYMBOL_FUNCTION, "/project/sub/../pkg.vj",
                                                false, true, &fixture),
           "noncached alias function-ref fixture create failed");

    ASTProgram* entry_program = parse_source("func main() { let callback = alias.foo; callback(); }");
    ASSERT(entry_program != nullptr, "entry program should parse");

    IRBuilder* builder = ir_builder_create("w15_module_alias_member_function_ref_error_path_noncached_variant");
    ASSERT(builder != nullptr, "ir builder create failed");
    ASSERT(build_ir_and_expect_stale_error(builder, entry_program, fixture.symbols, fixture.loader,
                                           "alias.foo", "alias::foo"),
           "expected canonical loader-owned stale-module error propagation");

    ir_builder_destroy(builder);
    teardown();
    TEST_PASS();
}

TEST(test_w15_module_alias_member_function_ref_prefers_loader_owned_ready_type_over_stale_qualified_symbol) {
    setup();
    ImportedEntryIRFixture fixture{};
    ASSERT(build_imported_ready_type_fixture(
               "tests/module/workstream2/testModuleAliasMemberFunctionRefShadow.vj",
               "w15_module_alias_member_function_ref_ready_type_precedence", &fixture),
           "ready member function-ref fixture creation failed");
    IRBuilder* builder = fixture.builder;
    ASSERT(builder != nullptr, "ir_builder_create failed");
    assert_callback_bound_to_suffix(
        fixture.module, "/tests/module/workstream2/moduleAliasSupport.vj::aliasSupportValue",
           "module member function refs should still bind callback values to the loader-owned canonical import when a stale local qualified symbol exists");
    ASSERT(callback_uses_ready_int_signature(fixture.module),
           "callback slot should use the loader-owned ready imported function signature instead of a stale local qualified symbol type");

    ir_builder_destroy(builder);
    teardown();
    TEST_PASS();
}

TEST(test_w15_module_alias_function_ref_prefers_module_symbol_canonical_path_over_stale_raw_module_path) {
    setup();
    RawPathAliasFixture const fixture = create_raw_path_alias_fixture(true);

    IRBuilder* builder = ir_builder_create("w15_module_alias_function_ref_canonical_path_priority");
    ASSERT(builder != nullptr, "ir_builder_create failed");
    if (!ir_builder_build_program(builder, fixture.entry_program, fixture.entry_symbols,
                                  fixture.loader)) {
        fprintf(stderr, "    ir error: %s\n",
                ir_builder_get_error(builder) ? ir_builder_get_error(builder) : "<none>");
        ASSERT(false, "IR build failed");
    }

    IRModule* module = ir_builder_get_module(builder);
    ASSERT(module != nullptr, "IR module missing");

    assert_callback_bound_to_suffix(module, "/project/pkg.vj::readyExport",
           "module namespace function refs should prefer the module symbol canonical path over stale raw module paths");

    ir_builder_destroy(builder);
    teardown();
    TEST_PASS();
}

TEST(test_w15_module_alias_function_ref_rejects_conflicting_stale_raw_module_path_without_canonical_ready_module) {
    setup();
    RawPathAliasFixture const fixture = create_raw_path_alias_fixture(false);

    IRBuilder* builder =
        ir_builder_create("w15_module_alias_function_ref_conflicting_stale_raw_path_without_canonical_ready_module");
    ASSERT(builder != nullptr, "ir_builder_create failed");
    ASSERT(!ir_builder_build_program(builder, fixture.entry_program, fixture.entry_symbols,
                                     fixture.loader),
           "IR build should fail when only conflicting stale raw module data is present");
    ASSERT(ir_builder_has_error(builder), "expected ir builder error");

    const char* error = ir_builder_get_error(builder);
    ASSERT(error != nullptr, "expected ir error text");
    ASSERT(strstr(error, "alias::staleExport") != nullptr || strstr(error, "alias.staleExport") != nullptr,
           "expected failure to stay on the requested alias member");
    ASSERT(strstr(error, "stale.vj") == nullptr,
           "conflicting stale raw-module path must not be reused as fallback");

    ir_builder_destroy(builder);
    teardown();
    TEST_PASS();
}

TEST(test_w15_module_alias_function_ref_prefers_loader_owned_error_over_stale_qualified_symbol) {
    setup();

    CachedAliasErrorFixture fixture{};
    ASSERT(create_cached_alias_error_fixture("foo", SYMBOL_FUNCTION, &fixture),
           "cached alias function-ref fixture create failed");

    ASTProgram* entry_program = parse_source("func main() { let callback = alias::foo; callback(); }");
    ASSERT(entry_program != nullptr, "entry program should parse");

    IRBuilder* builder = ir_builder_create("w15_module_alias_function_ref_stale_qualified_symbol");
    ASSERT(builder != nullptr, "ir_builder_create failed");
    ASSERT(build_ir_and_expect_stale_error(builder, entry_program, fixture.symbols, fixture.loader,
                                           "alias::foo", "alias.foo"),
           "expected loader-owned stale-module error propagation");

    ir_builder_destroy(builder);
    teardown();
    TEST_PASS();
}

TEST(test_w15_module_alias_function_ref_prefers_loader_owned_error_over_stale_qualified_symbol_with_noncached_module_path_variant) {
    setup();

    NoncachedAliasErrorFixture fixture{};
    ASSERT(create_noncached_alias_error_fixture("foo", SYMBOL_FUNCTION, "/project/sub/../pkg.vj",
                                                false, true, &fixture),
           "noncached alias function-ref fixture create failed");

    ASTProgram* entry_program = parse_source("func main() { let callback = alias::foo; callback(); }");
    ASSERT(entry_program != nullptr, "entry program should parse");

    IRBuilder* builder = ir_builder_create(
        "w15_module_alias_function_ref_stale_qualified_symbol_noncached_variant");
    ASSERT(builder != nullptr, "ir_builder_create failed");
    ASSERT(build_ir_and_expect_stale_error(builder, entry_program, fixture.symbols, fixture.loader,
                                           "alias::foo", "alias.foo"),
           "expected canonical loader-owned stale-module error propagation");

    ir_builder_destroy(builder);
    teardown();
    TEST_PASS();
}

TEST(test_w15_module_alias_function_ref_prefers_loader_owned_ready_type_over_stale_qualified_symbol) {
    setup();
    ImportedEntryIRFixture fixture{};
    ASSERT(build_imported_ready_type_fixture(
               "tests/module/workstream2/testModuleAliasFunctionRefShadow.vj",
               "w15_module_alias_function_ref_ready_type_precedence", &fixture),
           "ready function-ref fixture creation failed");
    IRBuilder* builder = fixture.builder;
    ASSERT(builder != nullptr, "ir_builder_create failed");
    assert_callback_bound_to_suffix(
        fixture.module, "/tests/module/workstream2/moduleAliasSupport.vj::aliasSupportValue",
           "module namespace function refs should still bind callback values to the loader-owned canonical import when a stale local qualified symbol exists");
    ASSERT(callback_uses_ready_int_signature(fixture.module),
           "callback slot should use the loader-owned ready imported function signature instead of a stale local qualified symbol type");

    ir_builder_destroy(builder);
    teardown();
    TEST_PASS();
}

struct PrefinalizedRawOwnerFixture {
    VJModuleLoader* loader;
    IRModule* module;
};

static bool create_prefinalized_raw_owner_fixture(PrefinalizedRawOwnerFixture* fixture) {
    if (fixture == nullptr) return false;
    char cwd[1024];
    if (getcwd(cwd, sizeof(cwd)) == nullptr) return false;

    char support_path[1400];
    snprintf(support_path, sizeof(support_path), "%s/tests/module/workstream2/moduleAliasSupport.vj",
             cwd);

    const char* search_paths[] = {cwd}; // NOLINT(misc-const-correctness): C ABI config expects mutable char pointer slots.
    VJModuleResolverConfig const loader_config = {
        .search_paths = search_paths,
        .search_path_count = 1,
        .std_lib_path = "engine/vj/cpp/std",
        .project_root = cwd,
        .allow_relative = true,
        .allow_absolute = true,
    };
    fixture->loader = module_loader_create(g_arena, &loader_config);
    if (fixture->loader == nullptr) return false;

    VJModule* ready_module = module_loader_load(fixture->loader, support_path, nullptr); // NOLINT(misc-const-correctness): test fixture mutates registered module metadata.
    if (ready_module == nullptr || ready_module->ast == nullptr ||
        ready_module->semantic_symbol_table == nullptr) return false;

    VJModule* stale_module =
        module_create(g_arena, "aliasSupport", strlen("aliasSupport"), support_path,
                      strlen(support_path));
    if (stale_module == nullptr) return false;
    stale_module->resolved_path = support_path;
    stale_module->resolved_path_length = strlen(stale_module->resolved_path);
    stale_module->status = MODULE_STATUS_LOADED;
    stale_module->compile_phase = MODULE_COMPILE_PHASE_SEMANTIC_BOUND;
    stale_module->semantic_symbol_table = symbol_table_create();
    if (stale_module->semantic_symbol_table == nullptr) return false;
    Symbol* stale_func =
        symbol_table_define((SymbolTable*)stale_module->semantic_symbol_table, "aliasSupportValue",
                            SYMBOL_FUNCTION, SYMBOL_FLAG_EXPORTED, SourceLocation {});
    if (stale_func == nullptr) return false;
    stale_func->type = type_function(g_type_ctx, nullptr, 0, type_string(g_type_ctx), false);

    ASTProgram* entry_program =
        parse_source("func main() -> int { return aliasSupport::aliasSupportValue(); }");
    if (entry_program == nullptr) return false;

    SymbolTable* entry_symbols = symbol_table_create();
    if (entry_symbols == nullptr) return false;

    SourceLocation const loc{};
    Symbol* alias =
        symbol_table_define(entry_symbols, "aliasSupport", SYMBOL_MODULE, SYMBOL_FLAG_IMPORTED, loc);
    if (alias == nullptr) return false;
    alias->data = stale_module;
    alias->module_path = support_path;

    IRBuilder* builder = ir_builder_create("w15_module_alias_scope_call_prefinalized_raw_owner");
    if (builder == nullptr ||
        !ir_builder_build_program(builder, entry_program, entry_symbols, fixture->loader)) {
        return false;
    }

    fixture->module = ir_builder_get_module(builder);
    return fixture->module != nullptr &&
           find_function_index_by_suffix(fixture->module,
                                         "/tests/module/workstream2/moduleAliasSupport.vj::aliasSupportValue") >= 0 &&
           find_function_by_suffix(fixture->module, "main") != nullptr;
}

TEST(test_w15_module_alias_scope_call_ignores_prefinalized_raw_module_owner) {
    setup();
    PrefinalizedRawOwnerFixture fixture{};
    ASSERT(create_prefinalized_raw_owner_fixture(&fixture),
           "prefinalized raw owner fixture creation failed");
    teardown();
    TEST_PASS();
}

TEST(test_w15_module_alias_function_ref_prefers_loader_owned_error_when_alias_has_only_module_path) {
    setup();

    NoncachedAliasErrorFixture fixture{};
    ASSERT(create_noncached_alias_error_fixture("foo", SYMBOL_FUNCTION, "/project/pkg.vj",
                                                false, true, &fixture),
           "module-path-only alias function fixture create failed");

    ASTProgram* entry_program = parse_source("func main() { let callback = alias::foo; callback(); }");
    ASSERT(entry_program != nullptr, "entry program should parse");

    IRBuilder* builder = ir_builder_create(
        "w15_module_alias_function_ref_stale_qualified_symbol_module_path_only");
    ASSERT(builder != nullptr, "ir_builder_create failed");
    ASSERT(build_ir_and_expect_stale_error(builder, entry_program, fixture.symbols, fixture.loader,
                                           "alias::foo", "alias.foo"),
           "expected loader-owned stale-module error propagation");

    ir_builder_destroy(builder);
    teardown();
    TEST_PASS();
}

TEST(test_w15_module_alias_member_call_prefers_loader_owned_error_over_stale_qualified_symbol) {
    setup();

    CachedAliasErrorFixture fixture{};
    ASSERT(create_cached_alias_error_fixture("foo", SYMBOL_FUNCTION, &fixture),
           "cached alias member-call fixture create failed");

    ASTProgram* entry_program = parse_source("func main() { alias.foo() }");
    ASSERT(entry_program != nullptr, "entry program should parse");

    IRBuilder* builder = ir_builder_create("w15_module_alias_member_call_stale_qualified_symbol");
    ASSERT(builder != nullptr, "ir_builder_create failed");
    ASSERT(build_ir_and_expect_stale_error(builder, entry_program, fixture.symbols, fixture.loader,
                                           "alias.foo", "alias::foo"),
           "expected loader-owned stale-module error propagation");

    ir_builder_destroy(builder);
    teardown();
    TEST_PASS();
}

TEST(test_w15_module_alias_member_call_prefers_loader_owned_error_over_stale_qualified_symbol_with_noncached_module_path_variant) {
    setup();

    NoncachedAliasErrorFixture fixture{};
    ASSERT(create_noncached_alias_error_fixture("foo", SYMBOL_FUNCTION, "/project/sub/../pkg.vj",
                                                false, true, &fixture),
           "noncached alias member-call fixture create failed");

    ASTProgram* entry_program = parse_source("func main() { alias.foo() }");
    ASSERT(entry_program != nullptr, "entry program should parse");

    IRBuilder* builder = ir_builder_create("w15_module_alias_member_call_stale_qualified_symbol_noncached_variant");
    ASSERT(builder != nullptr, "ir_builder_create failed");
    ASSERT(build_ir_and_expect_stale_error(builder, entry_program, fixture.symbols, fixture.loader,
                                           "alias.foo", "alias::foo"),
           "expected canonical loader-owned stale-module error propagation");

    ir_builder_destroy(builder);
    teardown();
    TEST_PASS();
}

TEST(test_w15_module_alias_value_member_uses_loader_owned_canonical_module_path) {
    setup();
    ValueAliasFixture fixture{};
    ASSERT(create_value_alias_fixture(false, &fixture),
           "value-member alias fixture creation failed");
    IRBuilder* builder = fixture.builder;
    ASSERT(builder != nullptr, "ir_builder_create failed");
    ASSERT(value_alias_binds_canonical_global(fixture.module),
           "module namespace value members should bind local values to the loader-owned canonical imported global path");

    ir_builder_destroy(builder);
    teardown();
    TEST_PASS();
}

TEST(test_w15_module_alias_scope_value_uses_loader_owned_canonical_module_path) {
    setup();
    ValueAliasFixture fixture{};
    ASSERT(create_value_alias_fixture(true, &fixture),
           "scope-value alias fixture creation failed");
    IRBuilder* builder = fixture.builder;
    ASSERT(builder != nullptr, "ir_builder_create failed");
    ASSERT(value_alias_binds_canonical_global(fixture.module),
           "module namespace scope values should bind local values to the loader-owned canonical imported global path");

    ir_builder_destroy(builder);
    teardown();
    TEST_PASS();
}

TEST(test_w15_module_alias_scope_chain_enum_variant_builds_through_loader_owned_module) {
    setup();
    EnumChainFixture fixture{};
    ASSERT(create_enum_chain_fixture(false, false, &fixture),
           "enum scope-chain fixture creation failed");
    IRBuilder* builder = fixture.builder;
    ASSERT(builder != nullptr, "ir_builder_create failed");
    ASSERT(fixture.build_succeeded, "IR build failed");
    IRModule* module = fixture.module;
    ASSERT(module != nullptr, "IR module missing");

    IRFunction const* main_func = find_function_by_suffix(module, "main");
    ASSERT(main_func != nullptr, "expected root main IR");

    bool returned_enum_discriminant = false;
    for (IRBasicBlock const* block = main_func->first_block; block; block = block->next) {
        for (IRInstruction const* inst = block->first_inst; inst; inst = inst->next) {
            if (inst->opcode != IR_RET || inst->operand_count < 1 || !inst->operands[0]) {
                continue;
            }
            if (inst->operands[0]->kind == IR_VALUE_CONSTANT &&
                inst->operands[0]->constant.i == 0) {
                returned_enum_discriminant = true;
                break;
            }
        }
        if (returned_enum_discriminant) {
            break;
        }
    }

    ASSERT(returned_enum_discriminant,
           "module scope-access enum variants should lower through the loader-owned imported module");

    ir_builder_destroy(builder);
    teardown();
    TEST_PASS();
}

TEST(test_w15_module_alias_scope_chain_rejects_errored_cached_module_symbol_data) {
    setup();
    EnumChainFixture fixture{};
    ASSERT(create_enum_chain_fixture(true, false, &fixture),
           "errored enum scope-chain fixture creation failed");
    IRBuilder* builder = fixture.builder;
    ASSERT(builder != nullptr, "ir_builder_create failed");
    ASSERT(!fixture.build_succeeded,
           "IR build should fail when chained scope access points at errored cached module");
    ASSERT(ir_builder_has_error(builder), "expected ir builder error");

    const char* error = ir_builder_get_error(builder);
    ASSERT(error != nullptr, "expected ir error text");
    ASSERT(strstr(error, "alias::Status::Active") != nullptr,
           "expected chained alias scope member in error");
    ASSERT(strstr(error, "stale semantic failure") != nullptr,
           "expected loader-owned stale-module error propagation");

    ir_builder_destroy(builder);
    teardown();
    TEST_PASS();
}

TEST(test_w15_module_alias_scope_chain_reports_missing_member_precisely) {
    setup();
    EnumChainFixture fixture{};
    ASSERT(create_enum_chain_fixture(false, true, &fixture),
           "missing enum-member fixture creation failed");
    IRBuilder* builder = fixture.builder;
    ASSERT(builder != nullptr, "ir_builder_create failed");
    ASSERT(!fixture.build_succeeded,
           "IR build should fail when chained scope access points at a missing imported member");
    ASSERT(ir_builder_has_error(builder), "expected ir builder error");

    const char* error = ir_builder_get_error(builder);
    ASSERT(error != nullptr, "expected ir error text");
    ASSERT(strstr(error, "alias::Status::Missing") != nullptr,
           "expected chained alias scope member in error");
    ASSERT(strstr(error, "Cannot resolve scope access expression") == nullptr,
           "expected precise chained scope access error instead of generic fallback");

    ir_builder_destroy(builder);
    teardown();
    TEST_PASS();
}

TEST(test_w15_module_alias_scope_access_reports_missing_member_precisely) {
    setup();
    VJModuleLoader* loader = nullptr;
    ASTProgram* entry_program = nullptr;
    SymbolTable* entry_symbols = nullptr;
    ASSERT(create_missing_member_fixture("export let aliasSupportValue = 42;",
                                        "func main() { let value = alias::missing; }",
                                        &loader, &entry_program, &entry_symbols),
           "scope missing-member fixture creation failed");

    IRBuilder* builder = ir_builder_create("w15_module_alias_scope_access_missing_member");
    ASSERT(builder != nullptr, "ir_builder_create failed");
    ASSERT(!ir_builder_build_program(builder, entry_program, entry_symbols, loader),
           "IR build should fail when scope access points at a missing imported member");
    ASSERT(ir_builder_has_error(builder), "expected ir builder error");

    const char* error = ir_builder_get_error(builder);
    ASSERT(error != nullptr, "expected ir error text");
    ASSERT(strstr(error, "alias::missing") != nullptr || strstr(error, "alias.missing") != nullptr,
           "expected missing alias scope member in error");
    ASSERT(strstr(error, "stale semantic failure") == nullptr,
           "ready imported scope access must not reuse stale loader error");
    ASSERT(strstr(error, "Cannot resolve scope access expression") == nullptr,
           "expected precise single-hop scope access error instead of generic fallback");

    ir_builder_destroy(builder);
    teardown();
    TEST_PASS();
}

TEST(test_w15_module_alias_member_chain_reports_missing_member_precisely) {
    setup();
    VJModuleLoader* loader = nullptr;
    ASTProgram* entry_program = nullptr;
    SymbolTable* entry_symbols = nullptr;
    ASSERT(create_missing_member_fixture("export enum Status { Active, Inactive }",
                                        "func main() -> int { return alias.Status.Missing; }",
                                        &loader, &entry_program, &entry_symbols),
           "member-chain missing-member fixture creation failed");

    IRBuilder* builder = ir_builder_create("w15_module_alias_member_chain_missing_member");
    ASSERT(builder != nullptr, "ir_builder_create failed");
    ASSERT(!ir_builder_build_program(builder, entry_program, entry_symbols, loader),
           "IR build should fail when member-chain access points at a missing imported member");
    ASSERT(ir_builder_has_error(builder), "expected ir builder error");

    const char* error = ir_builder_get_error(builder);
    ASSERT(error != nullptr, "expected ir error text");
    ASSERT(strstr(error, "alias.Status.Missing") != nullptr,
           "expected missing alias member-chain member in error");
    ASSERT(strstr(error, "stale semantic failure") == nullptr,
           "ready imported member-chain access must not reuse stale loader error");
    ASSERT(strstr(error, "Struct 'Status' has no member or method") == nullptr,
           "expected precise member-chain error instead of generic struct fallback");

    ir_builder_destroy(builder);
    teardown();
    TEST_PASS();
}

TEST(test_w15_module_alias_scope_chain_method_call_uses_loader_owned_module) {
    setup();
    ImportedMethodFixture fixture{};
    ASSERT(create_ready_imported_method_fixture(
               "func main() -> int { return alias::Direction::code(alias::Direction::South); }",
               "w15_module_alias_scope_chain_method_call", &fixture),
           "scope-chain method fixture creation failed");
    IRBuilder* builder = fixture.builder;
    IRModule* module = fixture.module;
    ASSERT(module != nullptr, "IR module missing");

    int const method_index = find_function_index_by_suffix(module, "::Direction::code");
    int const main_index = find_function_index_by_suffix(module, "main");
    ASSERT(method_index >= 0, "expected imported chained scope-access method IR");
    ASSERT(main_index >= 0, "expected root main IR");
    ASSERT(method_index < main_index,
           "imported chained scope-access method IR should be scheduled before root main");

    ASSERT(imported_method_call_uses_canonical_owner(module),
           "module chained scope-access method calls should use the loader-owned canonical imported module path");

    ir_builder_destroy(builder);
    teardown();
    TEST_PASS();
}

TEST(test_w15_module_alias_member_chain_method_call_uses_loader_owned_module) {
    setup();
    ImportedMethodFixture fixture{};
    ASSERT(create_ready_imported_method_fixture(
               "func main() -> int { return alias.Direction.code(alias.Direction.South); }",
               "w15_module_alias_member_chain_method_call", &fixture),
           "member-chain method fixture creation failed");
    IRBuilder* builder = fixture.builder;
    IRModule* module = fixture.module;
    ASSERT(module != nullptr, "IR module missing");

    int const method_index = find_function_index_by_suffix(module, "::Direction::code");
    int const main_index = find_function_index_by_suffix(module, "main");
    ASSERT(method_index >= 0, "expected imported dot-chain method IR");
    ASSERT(main_index >= 0, "expected root main IR");
    ASSERT(method_index < main_index,
           "imported dot-chain method IR should be scheduled before root main");

    ASSERT(imported_method_call_uses_canonical_owner(module),
           "module dot-chain method calls should use the loader-owned canonical imported module path");

    ir_builder_destroy(builder);
    teardown();
    TEST_PASS();
}

TEST(test_w15_module_alias_scope_chain_method_call_rejects_errored_cached_module_symbol_data) {
    setup();
    ErroredImportedMethodFixture fixture{};
    ASSERT(create_errored_imported_method_fixture(
               "func main() -> int { return alias::Direction::code(alias::Direction::South); }",
               "/project/pkg.vj", true, "w15_module_alias_scope_chain_method_call_error",
               &fixture),
           "errored scope-chain method fixture creation failed");
    IRBuilder* builder = fixture.builder;
    ASSERT(builder != nullptr, "ir_builder_create failed");
    ASSERT(!ir_builder_build_program(builder, fixture.entry_program, fixture.entry_symbols,
                                     fixture.loader),
           "IR build should fail when chained scope-access method calls point at errored cached module");
    ASSERT(ir_builder_has_error(builder), "expected ir builder error");

    const char* error = ir_builder_get_error(builder);
    ASSERT(error != nullptr, "expected ir error text");
    ASSERT(strstr(error, "alias::Direction::code") != nullptr,
           "expected chained alias method call in error");
    ASSERT(strstr(error, "stale semantic failure") != nullptr,
           "expected loader-owned stale-module error propagation");

    ir_builder_destroy(builder);
    teardown();
    TEST_PASS();
}

TEST(test_w15_module_alias_scope_chain_method_call_prefers_loader_owned_error_with_noncached_module_path_variant) {
    setup();
    ErroredImportedMethodFixture fixture{};
    ASSERT(create_errored_imported_method_fixture(
               "func main() -> int { return alias::Direction::code(alias::Direction::South); }",
               "/project/sub/../pkg.vj", false,
               "w15_module_alias_scope_chain_method_call_error_noncached_variant", &fixture),
           "noncached scope-chain method-call fixture creation failed");
    IRBuilder* builder = fixture.builder;
    ASSERT(!ir_builder_build_program(builder, fixture.entry_program, fixture.entry_symbols,
                                     fixture.loader),
           "IR build should fail when chained scope-access method calls resolve through a noncanonical module-path variant to an errored loader-owned module");
    ASSERT(ir_builder_has_error(builder), "expected ir builder error");

    const char* error = ir_builder_get_error(builder);
    ASSERT(error != nullptr, "expected ir error text");
    ASSERT(strstr(error, "alias::Direction::code") != nullptr,
           "expected chained alias method call in error");
    ASSERT(strstr(error, "stale semantic failure") != nullptr,
           "expected canonical loader-owned stale-module error propagation");

    ir_builder_destroy(builder);
    teardown();
    TEST_PASS();
}

TEST(test_w15_module_alias_member_chain_method_call_rejects_errored_cached_module_symbol_data) {
    setup();
    ErroredImportedMethodFixture fixture{};
    ASSERT(create_errored_imported_method_fixture(
               "func main() -> int { return alias.Direction.code(alias.Direction.South); }",
               "/project/pkg.vj", true, "w15_module_alias_member_chain_method_call_error",
               &fixture),
           "errored member-chain method-call fixture creation failed");
    IRBuilder* builder = fixture.builder;
    ASSERT(!ir_builder_build_program(builder, fixture.entry_program, fixture.entry_symbols,
                                     fixture.loader),
           "IR build should fail when dot-chain method calls point at errored cached module");
    ASSERT(ir_builder_has_error(builder), "expected ir builder error");

    const char* error = ir_builder_get_error(builder);
    ASSERT(error != nullptr, "expected ir error text");
    ASSERT(strstr(error, "alias.Direction.code") != nullptr,
           "expected dot-chain alias method call in error");
    ASSERT(strstr(error, "stale semantic failure") != nullptr,
           "expected loader-owned stale-module error propagation");

    ir_builder_destroy(builder);
    teardown();
    TEST_PASS();
}

TEST(test_w15_module_alias_member_chain_method_call_prefers_loader_owned_error_with_noncached_module_path_variant) {
    setup();
    ErroredImportedMethodFixture fixture{};
    ASSERT(create_errored_imported_method_fixture(
               "func main() -> int { return alias.Direction.code(alias.Direction.South); }",
               "/project/sub/../pkg.vj", false,
               "w15_module_alias_member_chain_method_call_error_noncached_variant", &fixture),
           "noncached member-chain method-call fixture creation failed");
    IRBuilder* builder = fixture.builder;
    ASSERT(!ir_builder_build_program(builder, fixture.entry_program, fixture.entry_symbols,
                                     fixture.loader),
           "IR build should fail when dot-chain method calls resolve through a noncanonical module-path variant to an errored loader-owned module");
    ASSERT(ir_builder_has_error(builder), "expected ir builder error");

    const char* error = ir_builder_get_error(builder);
    ASSERT(error != nullptr, "expected ir error text");
    ASSERT(strstr(error, "alias.Direction.code") != nullptr,
           "expected dot-chain alias method call in error");
    ASSERT(strstr(error, "stale semantic failure") != nullptr,
           "expected canonical loader-owned stale-module error propagation");

    ir_builder_destroy(builder);
    teardown();
    TEST_PASS();
}

TEST(test_w15_module_alias_scope_chain_method_ref_uses_loader_owned_canonical_module_path) {
    setup();
    ImportedMethodFixture fixture{};
    ASSERT(create_ready_imported_method_fixture(
               "enum Direction { South }\n"
               "impl Direction { func code(self: Direction) -> int { return -1; } }\n"
               "func main() -> int { let callback = alias::Direction::code; "
               "return callback(alias::Direction::South); }",
               "w15_module_alias_scope_chain_method_ref_success", &fixture),
           "scope-chain method-ref fixture creation failed");
    ASSERT(imported_method_ref_uses_canonical_owner(fixture.module),
           "scope-chain method refs should use the loader-owned canonical module and ready signature");

    ir_builder_destroy(fixture.builder);
    teardown();
    TEST_PASS();
}

TEST(test_w15_module_alias_member_chain_method_ref_uses_loader_owned_canonical_module_path) {
    setup();
    ImportedMethodFixture fixture{};
    ASSERT(create_ready_imported_method_fixture(
               "enum Direction { South }\n"
               "impl Direction { func code(self: Direction) -> int { return -1; } }\n"
               "func main() -> int { let callback = alias.Direction.code; "
               "return callback(alias.Direction.South); }",
               "w15_module_alias_member_chain_method_ref_success", &fixture),
           "member-chain method-ref fixture creation failed");
    ASSERT(imported_method_ref_uses_canonical_owner(fixture.module),
           "member-chain method refs should use the loader-owned canonical module and ready signature");

    ir_builder_destroy(fixture.builder);
    teardown();
    TEST_PASS();
}

TEST(test_w15_module_alias_scope_chain_method_ref_rejects_errored_cached_module_symbol_data) {
    setup();
    ErroredImportedMethodFixture fixture{};
    ASSERT(create_errored_imported_method_fixture(
               "func main() -> int { let callback = alias::Direction::code; "
               "return callback(alias::Direction::South); }",
               "/project/pkg.vj", true, "w15_module_alias_scope_chain_method_ref_error",
               &fixture),
           "errored scope-chain method-ref fixture creation failed");
    IRBuilder* builder = fixture.builder;
    ASSERT(!ir_builder_build_program(builder, fixture.entry_program, fixture.entry_symbols,
                                     fixture.loader),
           "IR build should fail when chained method refs point at errored cached module");
    ASSERT(ir_builder_has_error(builder), "expected ir builder error");

    const char* error = ir_builder_get_error(builder);
    ASSERT(error != nullptr, "expected ir error text");
    ASSERT(strstr(error, "alias::Direction::code") != nullptr,
           "expected chained alias method ref in error");
    ASSERT(strstr(error, "stale semantic failure") != nullptr,
           "expected loader-owned stale-module error propagation");

    ir_builder_destroy(builder);
    teardown();
    TEST_PASS();
}

TEST(test_w15_module_alias_scope_chain_method_ref_prefers_loader_owned_error_with_noncached_module_path_variant) {
    setup();
    ErroredImportedMethodFixture fixture{};
    ASSERT(create_errored_imported_method_fixture(
               "func main() -> int { let callback = alias::Direction::code; "
               "return callback(alias::Direction::South); }",
               "/project/sub/../pkg.vj", false,
               "w15_module_alias_scope_chain_method_ref_error_noncached_variant", &fixture),
           "noncached scope-chain method-ref fixture creation failed");
    IRBuilder* builder = fixture.builder;
    ASSERT(!ir_builder_build_program(builder, fixture.entry_program, fixture.entry_symbols,
                                     fixture.loader),
           "IR build should fail when chained scope-access method refs resolve through a noncanonical module-path variant to an errored loader-owned module");
    ASSERT(ir_builder_has_error(builder), "expected ir builder error");

    const char* error = ir_builder_get_error(builder);
    ASSERT(error != nullptr, "expected ir error text");
    ASSERT(strstr(error, "alias::Direction::code") != nullptr,
           "expected chained alias method ref in error");
    ASSERT(strstr(error, "stale semantic failure") != nullptr,
           "expected canonical loader-owned stale-module error propagation");

    ir_builder_destroy(builder);
    teardown();
    TEST_PASS();
}

TEST(test_w15_module_alias_member_chain_method_ref_rejects_errored_cached_module_symbol_data) {
    setup();
    ErroredImportedMethodFixture fixture{};
    ASSERT(create_errored_imported_method_fixture(
               "func main() -> int { let callback = alias.Direction.code; "
               "return callback(alias.Direction.South); }",
               "/project/pkg.vj", true, "w15_module_alias_member_chain_method_ref_error",
               &fixture),
           "errored member-chain method-ref fixture creation failed");
    IRBuilder* builder = fixture.builder;
    ASSERT(!ir_builder_build_program(builder, fixture.entry_program, fixture.entry_symbols,
                                     fixture.loader),
           "IR build should fail when dot-chain method refs point at errored cached module");
    ASSERT(ir_builder_has_error(builder), "expected ir builder error");

    const char* error = ir_builder_get_error(builder);
    ASSERT(error != nullptr, "expected ir error text");
    ASSERT(strstr(error, "alias.Direction.code") != nullptr,
           "expected dot-chain alias method ref in error");
    ASSERT(strstr(error, "stale semantic failure") != nullptr,
           "expected loader-owned stale-module error propagation");

    ir_builder_destroy(builder);
    teardown();
    TEST_PASS();
}

TEST(test_w15_module_alias_member_chain_method_ref_prefers_loader_owned_error_with_noncached_module_path_variant) {
    setup();
    ErroredImportedMethodFixture fixture{};
    ASSERT(create_errored_imported_method_fixture(
               "func main() -> int { let callback = alias.Direction.code; "
               "return callback(alias.Direction.South); }",
               "/project/sub/../pkg.vj", false,
               "w15_module_alias_member_chain_method_ref_error_noncached_variant", &fixture),
           "noncached member-chain method-ref fixture creation failed");
    IRBuilder* builder = fixture.builder;
    ASSERT(!ir_builder_build_program(builder, fixture.entry_program, fixture.entry_symbols,
                                     fixture.loader),
           "IR build should fail when dot-chain method refs resolve through a noncanonical module-path variant to an errored loader-owned module");
    ASSERT(ir_builder_has_error(builder), "expected ir builder error");

    const char* error = ir_builder_get_error(builder);
    ASSERT(error != nullptr, "expected ir error text");
    ASSERT(strstr(error, "alias.Direction.code") != nullptr,
           "expected dot-chain alias method ref in error");
    ASSERT(strstr(error, "stale semantic failure") != nullptr,
           "expected canonical loader-owned stale-module error propagation");

    ir_builder_destroy(builder);
    teardown();
    TEST_PASS();
}

struct ImportedModuleSupportFixture {
    VJModuleLoader* loader;
    IRModule* module;
};

static bool create_ready_loader_stale_support_fixture(ImportedModuleSupportFixture* fixture) {
    if (fixture == nullptr) return false;
    VJModuleResolverConfig const loader_config = {
        .search_paths = nullptr,
        .search_path_count = 0,
        .std_lib_path = nullptr,
        .project_root = "/project",
        .allow_relative = true,
        .allow_absolute = true,
    };
    fixture->loader = module_loader_create(g_arena, &loader_config);
    if (fixture->loader == nullptr) return false;
    const char* canonical_path = "/project/pkg.vj";
    ASTProgram* ready_program = parse_source("export func readyExport() -> int { return 1 }");
    if (ready_program == nullptr) return false;
    SemanticAnalyzer* ready_analyzer = semantic_analyzer_create(nullptr, g_type_ctx, g_arena, fixture->loader);
    if (ready_analyzer == nullptr) return false;
    ready_analyzer->source_path = canonical_path;
    if (!semantic_analyze(ready_analyzer, ready_program)) return false;
    if (module_loader_register_cli_module(fixture->loader, canonical_path, ready_program,
                                          ready_analyzer->symbol_table, ready_analyzer) == nullptr) {
        return false;
    }
    ASTProgram* stale_program = parse_source("export func staleExport() -> int { return 2 }");
    if (stale_program == nullptr) return false;
    SemanticAnalyzer* stale_analyzer = semantic_analyzer_create(nullptr, g_type_ctx, g_arena, fixture->loader);
    if (stale_analyzer == nullptr) return false;
    stale_analyzer->source_path = canonical_path;
    if (!semantic_analyze(stale_analyzer, stale_program)) return false;
    VJModule* stale_module = module_create(g_arena, "pkg", 3, canonical_path,
                                           strlen(canonical_path));
    if (stale_module == nullptr) return false;
    stale_module->resolved_path = canonical_path;
    stale_module->resolved_path_length = strlen(canonical_path);
    stale_module->ast = stale_program;
    stale_module->semantic_symbol_table = stale_analyzer->symbol_table;
    stale_module->status = MODULE_STATUS_LOADED;
    stale_module->compile_phase = MODULE_COMPILE_PHASE_FINALIZED;
    ASTProgram* program = parse_source("func main() -> int { return 0 }");
    if (program == nullptr) return false;
    SymbolTable* symbols = symbol_table_create();
    if (symbols == nullptr) return false;
    SourceLocation const loc{};
    Symbol* alias = symbol_table_define(symbols, "alias", SYMBOL_MODULE, SYMBOL_FLAG_IMPORTED, loc);
    if (alias == nullptr) return false;
    alias->data = stale_module;
    alias->module_path = canonical_path;
    IRBuilder* builder = ir_builder_create("w15_loader_owned_module_support");
    if (builder == nullptr || !ir_builder_build_program(builder, program, symbols, fixture->loader)) {
        return false;
    }
    fixture->module = ir_builder_get_module(builder);
    return fixture->module != nullptr;
}

static bool create_stale_alias_without_ready_support_fixture(
    ImportedModuleSupportFixture* fixture) {
    if (fixture == nullptr) return false;
    VJModuleResolverConfig const loader_config = {
        .search_paths = nullptr,
        .search_path_count = 0,
        .std_lib_path = nullptr,
        .project_root = "/project",
        .allow_relative = true,
        .allow_absolute = true,
    };
    fixture->loader = module_loader_create(g_arena, &loader_config);
    if (fixture->loader == nullptr) return false;
    const char* canonical_path = "/project/pkg.vj";
    ASTProgram* stale_program = parse_source("export func staleExport() -> int { return 2 }");
    if (stale_program == nullptr) return false;
    SemanticAnalyzer* stale_analyzer = semantic_analyzer_create(nullptr, g_type_ctx, g_arena, fixture->loader);
    if (stale_analyzer == nullptr) return false;
    stale_analyzer->source_path = canonical_path;
    if (!semantic_analyze(stale_analyzer, stale_program)) return false;
    VJModule* stale_module = module_create(g_arena, "pkg", 3, canonical_path,
                                           strlen(canonical_path));
    if (stale_module == nullptr) return false;
    stale_module->resolved_path = canonical_path;
    stale_module->resolved_path_length = strlen(canonical_path);
    stale_module->ast = stale_program;
    stale_module->semantic_symbol_table = stale_analyzer->symbol_table;
    stale_module->status = MODULE_STATUS_LOADED;
    stale_module->compile_phase = MODULE_COMPILE_PHASE_FINALIZED;
    VJModule* errored_module = module_create(g_arena, "pkg", 3, canonical_path,
                                             strlen(canonical_path));
    if (errored_module == nullptr) return false;
    errored_module->resolved_path = canonical_path;
    errored_module->resolved_path_length = strlen(canonical_path);
    errored_module->status = MODULE_STATUS_ERROR;
    errored_module->compile_phase = MODULE_COMPILE_PHASE_SEMANTIC_BOUND;
    errored_module->error_message = const_cast<char*>("canonical loader failure");
    module_cache_add(fixture->loader->cache, errored_module);
    ASTProgram* entry_program = parse_source("func main() -> int { return 0 }");
    if (entry_program == nullptr) return false;
    SymbolTable* entry_symbols = symbol_table_create();
    if (entry_symbols == nullptr) return false;
    SourceLocation const loc{};
    Symbol* alias = symbol_table_define(entry_symbols, "alias", SYMBOL_MODULE,
                                        SYMBOL_FLAG_IMPORTED, loc);
    if (alias == nullptr) return false;
    alias->module_path = canonical_path;
    alias->data = stale_module;
    IRBuilder* builder = ir_builder_create("w15_ignore_stale_alias_module_support");
    if (builder == nullptr ||
        !ir_builder_build_program(builder, entry_program, entry_symbols, fixture->loader)) {
        return false;
    }
    fixture->module = ir_builder_get_module(builder);
    return fixture->module != nullptr;
}

static bool create_conflicting_stale_raw_path_fixture(ImportedModuleSupportFixture* fixture) {
    if (fixture == nullptr) return false;
    VJModuleResolverConfig const loader_config = {
        .search_paths = nullptr,
        .search_path_count = 0,
        .std_lib_path = nullptr,
        .project_root = "/project",
        .allow_relative = true,
        .allow_absolute = true,
    };
    fixture->loader = module_loader_create(g_arena, &loader_config);
    if (fixture->loader == nullptr) return false;
    const char* canonical_path = "/project/pkg.vj";
    const char* stale_path = "/project/stale.vj";
    ASTProgram* stale_program =
        parse_source("let leakedValue = 7\nfunc leakedHelper() -> int { return leakedValue }\n");
    if (stale_program == nullptr) return false;
    SemanticAnalyzer* stale_analyzer = semantic_analyzer_create(nullptr, g_type_ctx, g_arena, fixture->loader);
    if (stale_analyzer == nullptr) return false;
    stale_analyzer->source_path = stale_path;
    if (!semantic_analyze(stale_analyzer, stale_program)) return false;
    VJModule* stale_module = module_create(g_arena, "stale", 5, stale_path, strlen(stale_path));
    if (stale_module == nullptr) return false;
    stale_module->resolved_path = stale_path;
    stale_module->resolved_path_length = strlen(stale_path);
    stale_module->ast = stale_program;
    stale_module->semantic_symbol_table = stale_analyzer->symbol_table;
    stale_module->status = MODULE_STATUS_LOADED;
    stale_module->compile_phase = MODULE_COMPILE_PHASE_FINALIZED;
    ASTProgram* entry_program = parse_source("func main() -> int { return 0 }\n");
    if (entry_program == nullptr) return false;
    SymbolTable* entry_symbols = symbol_table_create();
    if (entry_symbols == nullptr) return false;
    SourceLocation const loc{};
    Symbol* alias = symbol_table_define(entry_symbols, "alias", SYMBOL_MODULE,
                                        SYMBOL_FLAG_IMPORTED, loc);
    if (alias == nullptr) return false;
    alias->data = stale_module;
    alias->module_path = canonical_path;
    IRBuilder* builder =
        ir_builder_create("w15_loader_owned_module_support_conflicting_stale_raw_path");
    if (builder == nullptr ||
        !ir_builder_build_program(builder, entry_program, entry_symbols, fixture->loader)) {
        return false;
    }
    fixture->module = ir_builder_get_module(builder);
    return fixture->module != nullptr;
}

TEST(test_w15_imported_module_support_prefers_ready_loader_module_over_stale_symbol_data) {
    setup();

    ImportedModuleSupportFixture fixture{};
    ASSERT(create_ready_loader_stale_support_fixture(&fixture),
           "ready/stale module support fixture creation failed");
    IRModule* module = fixture.module;
    ASSERT(module != nullptr, "IR module missing");
    ASSERT(find_function_index_by_suffix(module, "::readyExport") >= 0,
           "expected canonical ready-module support IR");
    ASSERT(find_function_index_by_suffix(module, "::staleExport") < 0,
           "stale symbol data must not drive imported module support IR");

    teardown();
    TEST_PASS();
}

TEST(test_w15_imported_module_support_ignores_stale_alias_symbol_without_loader_ready_module) {
    setup();

    ImportedModuleSupportFixture fixture{};
    ASSERT(create_stale_alias_without_ready_support_fixture(&fixture),
           "stale alias support fixture creation failed");
    IRModule* module = fixture.module;
    ASSERT(module != nullptr, "IR module missing");

    ASSERT(find_function_index_by_suffix(module, "::staleExport") < 0,
           "stale alias symbol data must not drive imported module support IR without loader-owned ready module");
    ASSERT(find_function_index_by_suffix(module, "main") >= 0, "expected root main IR");

    teardown();
    TEST_PASS();
}

TEST(test_w15_imported_module_support_ignores_conflicting_stale_raw_module_path) {
    setup();

    ImportedModuleSupportFixture fixture{};
    ASSERT(create_conflicting_stale_raw_path_fixture(&fixture),
           "conflicting stale raw-path fixture creation failed");
    IRModule* module = fixture.module;
    ASSERT(module != nullptr, "IR module missing");
    ASSERT(count_globals_by_suffix(module, "::leakedValue") == 0,
           "conflicting stale raw-module globals must not enter imported module support IR");
    ASSERT(find_function_index_by_suffix(module, "::leakedHelper") < 0,
           "conflicting stale raw-module helpers must not enter imported module support IR");

    teardown();
    TEST_PASS();
}

TEST(test_w15_optimizer_preserves_return) {
    setup();
    const char* source = "func main() -> int { return 1 + 2 + 3 }";
    ASTProgram* program = parse_source(source);
    ASSERT(program != nullptr, "program should parse");

    SemanticAnalyzer* analyzer = semantic_analyzer_create(nullptr, g_type_ctx, g_arena);
    ASSERT(semantic_analyze(analyzer, program), "semantic analysis failed");

    IRBuilder* builder = ir_builder_create("w15_opt");
    ASSERT(ir_builder_build_program(builder, program, analyzer->symbol_table, nullptr),
           "IR build failed");

    IRModule* module = ir_builder_get_module(builder);
    size_t const before = count_module_instructions(module);

    PassManager* pm = pass_manager_create();
    pass_manager_register_standard_passes(pm);

    pass_manager_run_level(pm, OPT_LEVEL_O0, module);
    ASSERT(module_has_return(module), "O0 should retain return");

    pass_manager_run_level(pm, OPT_LEVEL_O1, module);
    ASSERT(module_has_return(module), "O1 should retain return");

    pass_manager_run_level(pm, OPT_LEVEL_O2, module);
    ASSERT(module_has_return(module), "O2 should retain return");

    size_t const after = count_module_instructions(module);
    printf("\n    optimizer: instructions before=%zu after O2=%zu\n", before, after);

    pass_manager_destroy(pm);
    ir_builder_destroy(builder);
    teardown();
    TEST_PASS();
}

int main(void) {
    printf("=== Week 15 Midend Integration (Semantic + IR + Opt) ===\n\n");
    RUN_TEST(test_w15_semantic_error_undefined_type);
    RUN_TEST(test_w15_semantic_error_undefined_symbol);
    RUN_TEST(test_w15_semantic_valid_program);
    RUN_TEST(test_w15_ir_build_from_semantic);
    RUN_TEST(test_w15_ir_marks_http_handler_builtin_effects);
    RUN_TEST(test_w15_function_effect_metadata_reaches_ir_function_refs);
    RUN_TEST(test_w15_trusted_express_export_effect_uses_export_name_not_link_name);
    RUN_TEST(test_w15_public_path_wrapper_effect_metadata_is_trusted_and_propagated);
    RUN_TEST(test_w15_public_string_wrapper_effect_metadata_is_trusted_and_propagated);
    RUN_TEST(test_w15_public_math_wrapper_effect_metadata_is_trusted_and_conservative);
    RUN_TEST(test_w15_public_array_wrapper_effect_metadata_is_trusted_and_conservative);
    RUN_TEST(test_w15_public_bytes_wrapper_effect_metadata_is_trusted_and_conservative);
    RUN_TEST(test_w15_public_object_wrapper_effect_metadata_is_trusted_and_conservative);
    RUN_TEST(test_w15_public_collections_wrapper_effect_metadata_is_trusted_and_conservative);
    RUN_TEST(test_w15_public_markdown_wrapper_effect_metadata_is_trusted_and_conservative);
    RUN_TEST(test_w15_public_re_wrapper_effect_metadata_is_trusted_and_conservative);
    RUN_TEST(test_w15_public_process_blocking_effect_metadata_is_trusted_and_conservative);
    RUN_TEST(test_w15_public_time_sleep_blocking_effect_metadata_is_trusted_and_conservative);
    RUN_TEST(test_w15_public_net_http_get_blocking_effect_metadata_is_trusted_and_conservative);
    RUN_TEST(test_w15_public_fs_exists_blocking_effect_metadata_is_trusted_and_conservative);
    RUN_TEST(test_w15_public_fs_exists_result_blocking_effect_metadata_is_trusted_and_conservative);
    RUN_TEST(test_w15_public_fs_read_blocking_effect_metadata_is_trusted_and_conservative);
    RUN_TEST(test_w15_public_fs_write_effect_metadata_is_trusted_and_conservative);
    RUN_TEST(test_w15_public_fs_write_checked_effect_metadata_is_trusted_and_conservative);
    RUN_TEST(test_w15_public_fs_write_result_effect_metadata_is_trusted_and_conservative);
    RUN_TEST(test_w15_public_fs_append_effect_metadata_is_trusted_and_conservative);
    RUN_TEST(test_w15_public_fs_append_result_effect_metadata_is_trusted_and_conservative);
    RUN_TEST(test_w15_public_fs_open_effect_metadata_is_trusted_and_conservative);
    RUN_TEST(test_w15_public_fs_open_result_effect_metadata_is_trusted_and_conservative);
    RUN_TEST(test_w15_public_fs_open_dir_effect_metadata_is_trusted_and_conservative);
    RUN_TEST(test_w15_public_fs_open_dir_result_effect_metadata_is_trusted_and_conservative);
    RUN_TEST(test_w15_public_fs_close_effect_metadata_is_trusted_and_conservative);
    RUN_TEST(test_w15_public_fs_close_result_effect_metadata_is_trusted_and_conservative);
    RUN_TEST(test_w15_public_fs_read_chunk_effect_metadata_is_trusted_and_conservative);
    RUN_TEST(test_w15_public_fs_read_chunk_result_effect_metadata_is_trusted_and_conservative);
    RUN_TEST(test_w15_public_fs_write_chunk_effect_metadata_is_trusted_and_conservative);
    RUN_TEST(test_w15_public_fs_write_chunk_result_effect_metadata_is_trusted_and_conservative);
    RUN_TEST(test_w15_public_fs_flush_effect_metadata_is_trusted_and_conservative);
    RUN_TEST(test_w15_public_fs_flush_result_effect_metadata_is_trusted_and_conservative);
    RUN_TEST(test_w15_public_fs_seek_effect_metadata_is_trusted_and_conservative);
    RUN_TEST(test_w15_public_fs_seek_result_effect_metadata_is_trusted_and_conservative);
    RUN_TEST(test_w15_public_fs_tell_effect_metadata_is_trusted_and_conservative);
    RUN_TEST(test_w15_public_fs_tell_result_effect_metadata_is_trusted_and_conservative);
    RUN_TEST(test_w15_public_fs_eof_effect_metadata_is_trusted_and_conservative);
    RUN_TEST(test_w15_public_fs_eof_result_effect_metadata_is_trusted_and_conservative);
    RUN_TEST(test_w15_public_fs_is_open_result_effect_metadata_is_trusted_and_conservative);
    RUN_TEST(test_w15_public_fs_is_file_handle_result_effect_metadata_is_trusted_and_conservative);
    RUN_TEST(test_w15_public_fs_is_dir_handle_result_effect_metadata_is_trusted_and_conservative);
    RUN_TEST(test_w15_public_fs_is_open_effect_metadata_is_trusted_and_conservative);
    RUN_TEST(test_w15_public_fs_is_file_handle_effect_metadata_is_trusted_and_conservative);
    RUN_TEST(test_w15_public_fs_is_dir_handle_effect_metadata_is_trusted_and_conservative);
    RUN_TEST(test_w15_public_fs_read_dir_next_effect_metadata_is_trusted_and_conservative);
    RUN_TEST(test_w15_public_fs_delete_effect_metadata_is_trusted_and_conservative);
    RUN_TEST(test_w15_public_fs_delete_checked_effect_metadata_is_trusted_and_conservative);
    RUN_TEST(test_w15_public_fs_delete_result_effect_metadata_is_trusted_and_conservative);
    RUN_TEST(test_w15_public_fs_list_dir_effect_metadata_is_trusted_and_conservative);
    RUN_TEST(test_w15_public_fs_list_dir_checked_effect_metadata_is_trusted_and_conservative);
    RUN_TEST(test_w15_public_fs_list_dir_result_effect_metadata_is_trusted_and_conservative);
    RUN_TEST(test_w15_public_fs_mkdir_effect_metadata_is_trusted_and_conservative);
    RUN_TEST(test_w15_public_fs_mkdir_all_effect_metadata_is_trusted_and_conservative);
    RUN_TEST(test_w15_public_fs_mkdir_all_checked_effect_metadata_is_trusted_and_conservative);
    RUN_TEST(test_w15_public_fs_mkdir_all_result_effect_metadata_is_trusted_and_conservative);
    RUN_TEST(test_w15_public_fs_permissions_effect_metadata_is_trusted_and_conservative);
    RUN_TEST(test_w15_public_fs_permissions_checked_effect_metadata_is_trusted_and_conservative);
    RUN_TEST(test_w15_public_fs_permissions_result_effect_metadata_is_trusted_and_conservative);
    RUN_TEST(test_w15_public_fs_set_permissions_effect_metadata_is_trusted_and_conservative);
    RUN_TEST(test_w15_public_fs_set_permissions_checked_effect_metadata_is_trusted_and_conservative);
    RUN_TEST(test_w15_public_fs_set_permissions_result_effect_metadata_is_trusted_and_conservative);
    RUN_TEST(test_w15_public_fs_temp_file_effect_metadata_is_trusted_and_conservative);
    RUN_TEST(test_w15_public_fs_temp_file_checked_effect_metadata_is_trusted_and_conservative);
    RUN_TEST(test_w15_public_fs_temp_file_result_effect_metadata_is_trusted_and_conservative);
    RUN_TEST(test_w15_public_fs_temp_dir_effect_metadata_is_trusted_and_conservative);
    RUN_TEST(test_w15_public_fs_temp_dir_checked_effect_metadata_is_trusted_and_conservative);
    RUN_TEST(test_w15_public_fs_temp_dir_result_effect_metadata_is_trusted_and_conservative);
    RUN_TEST(test_w15_public_task_state_enum_contract);
    RUN_TEST(test_w15_public_net_http_response_state_enum_contract);
    RUN_TEST(test_w15_public_fs_temp_path_effect_metadata_is_trusted_and_conservative);
    RUN_TEST(test_w15_public_fs_read_checked_effect_metadata_is_trusted_and_conservative);
    RUN_TEST(test_w15_public_fs_read_result_effect_metadata_is_trusted_and_conservative);
    RUN_TEST(test_w15_imported_explicit_local_helper_precompiles_before_entrypoint);
    RUN_TEST(test_w15_same_module_explicit_local_helper_precompiles_before_main);
    RUN_TEST(test_w15_same_module_exported_function_precompiles_before_main);
    RUN_TEST(test_w15_llstar_exported_function_keeps_same_module_helper_visible);
    RUN_TEST(test_w15_same_module_impl_method_precompiles_before_exported_entry);
    RUN_TEST(test_w15_same_module_impl_method_reads_later_global_after_globals_phase);
    RUN_TEST(test_w15_root_program_mixed_helper_method_and_export_order_stays_deterministic);
    RUN_TEST(test_w15_root_program_top_level_runtime_init_emits_after_entry_phase_functions);
    RUN_TEST(test_w15_imported_inferred_local_helper_precompiles_before_entrypoint);
    RUN_TEST(test_w15_imported_entrypoint_callback_ref_precompiles_same_module_helper);
    RUN_TEST(test_w15_imported_callback_ref_rejects_conflicting_bound_identity);
    RUN_TEST(test_w15_imported_entry_phase_dependencies_precompile_before_entrypoint);
    RUN_TEST(test_w15_imported_global_initializers_queue_after_dependency_globals);
    RUN_TEST(test_w15_named_import_owner_modules_precompile_transitive_entrypoints);
    RUN_TEST(test_w15_two_hop_import_precompiles_transitive_entrypoints_before_main);
    RUN_TEST(test_w15_diamond_import_precompiles_shared_leaf_once_before_main);
    RUN_TEST(test_w15_module_alias_entrypoints_precompile_before_main);
    RUN_TEST(test_w15_module_alias_member_call_ignores_same_name_local_shadow);
    RUN_TEST(test_w15_module_alias_scope_call_ignores_same_name_local_shadow);
    RUN_TEST(test_w15_module_alias_call_rejects_errored_cached_module_symbol_data);
    RUN_TEST(test_w15_module_alias_scope_call_rejects_errored_cached_module_symbol_data);
    RUN_TEST(test_w15_module_alias_scope_call_prefers_loader_owned_error_with_noncached_module_path_variant);
    RUN_TEST(test_w15_module_alias_value_member_rejects_errored_cached_module_symbol_data);
    RUN_TEST(test_w15_module_alias_value_member_prefers_loader_owned_error_with_noncached_module_path_variant);
    RUN_TEST(test_w15_module_alias_scope_value_rejects_errored_cached_module_symbol_data);
    RUN_TEST(test_w15_module_alias_scope_value_prefers_loader_owned_error_with_noncached_module_path_variant);
    RUN_TEST(test_w15_module_alias_function_ref_rejects_errored_cached_module_symbol_data);
    RUN_TEST(test_w15_module_alias_function_ref_prefers_loader_owned_error_over_stale_qualified_symbol);
    RUN_TEST(test_w15_module_alias_function_ref_prefers_loader_owned_error_over_stale_qualified_symbol_with_noncached_module_path_variant);
    RUN_TEST(test_w15_module_alias_function_ref_prefers_loader_owned_ready_type_over_stale_qualified_symbol);
    RUN_TEST(test_w15_module_alias_scope_call_ignores_prefinalized_raw_module_owner);
    RUN_TEST(test_w15_module_alias_function_ref_prefers_loader_owned_error_when_alias_has_only_module_path);
    RUN_TEST(test_w15_module_alias_member_call_prefers_loader_owned_error_over_stale_qualified_symbol);
    RUN_TEST(test_w15_module_alias_member_call_prefers_loader_owned_error_over_stale_qualified_symbol_with_noncached_module_path_variant);
    RUN_TEST(test_w15_module_alias_missing_member_does_not_reuse_stale_loader_error);
    RUN_TEST(test_w15_module_alias_function_ref_uses_loader_owned_canonical_module_path);
    RUN_TEST(test_w15_module_alias_member_function_ref_uses_loader_owned_canonical_module_path);
    RUN_TEST(test_w15_module_alias_member_function_ref_prefers_loader_owned_error_over_stale_qualified_symbol);
    RUN_TEST(test_w15_module_alias_member_function_ref_prefers_loader_owned_error_over_stale_qualified_symbol_with_noncached_module_path_variant);
    RUN_TEST(test_w15_module_alias_member_function_ref_prefers_loader_owned_ready_type_over_stale_qualified_symbol);
    RUN_TEST(test_w15_module_alias_function_ref_prefers_module_symbol_canonical_path_over_stale_raw_module_path);
    RUN_TEST(test_w15_module_alias_function_ref_rejects_conflicting_stale_raw_module_path_without_canonical_ready_module);
    RUN_TEST(test_w15_module_alias_value_member_uses_loader_owned_canonical_module_path);
    RUN_TEST(test_w15_module_alias_scope_value_uses_loader_owned_canonical_module_path);
    RUN_TEST(test_w15_module_alias_scope_chain_enum_variant_builds_through_loader_owned_module);
    RUN_TEST(test_w15_module_alias_scope_chain_rejects_errored_cached_module_symbol_data);
    RUN_TEST(test_w15_module_alias_scope_chain_reports_missing_member_precisely);
    RUN_TEST(test_w15_module_alias_scope_access_reports_missing_member_precisely);
    RUN_TEST(test_w15_module_alias_member_chain_reports_missing_member_precisely);
    RUN_TEST(test_w15_module_alias_scope_chain_method_call_uses_loader_owned_module);
    RUN_TEST(test_w15_module_alias_member_chain_method_call_uses_loader_owned_module);
    RUN_TEST(test_w15_module_alias_scope_chain_method_call_rejects_errored_cached_module_symbol_data);
    RUN_TEST(test_w15_module_alias_scope_chain_method_call_prefers_loader_owned_error_with_noncached_module_path_variant);
    RUN_TEST(test_w15_module_alias_member_chain_method_call_rejects_errored_cached_module_symbol_data);
    RUN_TEST(test_w15_module_alias_member_chain_method_call_prefers_loader_owned_error_with_noncached_module_path_variant);
    RUN_TEST(test_w15_module_alias_scope_chain_method_ref_uses_loader_owned_canonical_module_path);
    RUN_TEST(test_w15_module_alias_member_chain_method_ref_uses_loader_owned_canonical_module_path);
    RUN_TEST(test_w15_module_alias_scope_chain_method_ref_rejects_errored_cached_module_symbol_data);
    RUN_TEST(test_w15_module_alias_scope_chain_method_ref_prefers_loader_owned_error_with_noncached_module_path_variant);
    RUN_TEST(test_w15_module_alias_member_chain_method_ref_rejects_errored_cached_module_symbol_data);
    RUN_TEST(test_w15_module_alias_member_chain_method_ref_prefers_loader_owned_error_with_noncached_module_path_variant);
    RUN_TEST(test_w15_imported_module_support_prefers_ready_loader_module_over_stale_symbol_data);
    RUN_TEST(test_w15_imported_module_support_ignores_stale_alias_symbol_without_loader_ready_module);
    RUN_TEST(test_w15_imported_module_support_ignores_conflicting_stale_raw_module_path);
    RUN_TEST(test_w15_optimizer_preserves_return);
    TEST_END();
}
