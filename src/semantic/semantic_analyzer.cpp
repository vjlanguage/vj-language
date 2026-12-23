/**
 * @file semantic_analyzer.c
 * @brief Multi-Pass Semantic Analysis Implementation
 * @author vjlanguage Team
 * @version 0.1.0
 * @date 2026
 */

// Include ast.hpp FIRST to get full type definitions before semantic_analyzer.h forward declarations
#include "../module/binary_stdlib.hpp"
#include "../utils/vj_alloc.hpp"
#include "vj/ast.hpp"
using enum ASTDeclType;
#include "vj/ast.hpp"
using enum ASTExprType;
#include "vj/ast.hpp"
using enum ASTStmtType;
#include "vj/token.hpp"
#include "vj/lexer/token.hpp"
#include "vj/arena.hpp"
#include "vj/hashtable.hpp"
#include "vj/type_guard.hpp"
#include "vj/type_checker.hpp"
#include "vj/type_view.hpp"
#include "vj/checked_function_parameters.hpp"
#include "vj/semantic_analyzer.hpp"
#include "vj/package_compilation.hpp"
#include "vj/semantic/match_coverage.hpp"
#include "vj/comptime_eval.hpp"
#include "vj/macro_expand.hpp"
#include "vj/scope.hpp"
#include "vj/symbol_table.hpp"
#include "vj/semantic/symbol_table_enum_impl.hpp"
#include "vj/type.hpp"
#include "vj/compiler_host_identity.hpp"
#include "vj/source_task_contract.hpp"
#include "vj/checked_module_function.hpp"
#ifdef VJ_CPP_PRODUCT_EXECUTION
#include "vj/semantic/definite_initialization.hpp"
#endif
#include "vj/compiler_host_contract.hpp"
#include "../module/intrinsic_module_provider.hpp"

namespace vj::semantic {
bool type_struct_set_defining_module(TypeContext*, Type*, const char*);
bool type_struct_set_declaration_offset(Type*, size_t);
Type* type_interface(TypeContext*, const char*, size_t, TypeInterfaceMethod*, size_t,
                     TypeInterfaceField*, size_t, Type**, size_t, ASTInterfaceDecl*);
bool type_interface_set_defining_module(TypeContext*, Type*, const char*);
bool type_interface_set_declaration_offset(Type*, size_t);
Type* type_interface_generic(TypeContext*, const char*, size_t, TypeInterfaceMethod*, size_t,
                             TypeInterfaceField*, size_t, Type**, size_t, TypeParam*, size_t,
                             ASTInterfaceDecl*);
}

using enum TypeKind;
using enum TypeFlags;
#include "vj/module.hpp"
#include "vj/platform.hpp"

using enum Visibility;
using enum ASTPatternKind;
using vj::semantic::match_coverage::PatternCoverage;
using vj::semantic::match_coverage::PatternCoverageSet;
using vj::semantic::match_coverage::pattern_bindings_are_consistent;
using vj::semantic::match_coverage::check_pattern_covered;
using vj::semantic::match_coverage::coverage_add;

using enum ASTTypeExprKind;
using enum ASTWorkflowControlKind;

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <algorithm>
#include <bit>
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <new>
#include <string>
#include <unordered_map>
#include <vector>

#include "builtin_contract_types.hpp"
#include "fs_builtin_contracts.hpp"
#include "fs_function_effect_contracts.hpp"
#include "path_builtin_contracts.hpp"
#include "path_function_effect_contracts.hpp"
#include "process_builtin_contracts.hpp"
#include "time_builtin_contracts.hpp"
#include "args_builtin_contracts.hpp"
#include "log_builtin_contracts.hpp"
#include "bytes_builtin_contracts.hpp"
#include "bytes_function_effect_contracts.hpp"
#include "array_function_effect_contracts.hpp"
#include "object_function_effect_contracts.hpp"
#include "collections_function_effect_contracts.hpp"
#include "markdown_function_effect_contracts.hpp"
#include "process_function_effect_contracts.hpp"
#include "time_function_effect_contracts.hpp"
#include "re_function_effect_contracts.hpp"
#include "math_function_effect_contracts.hpp"
#include "gc_builtin_contracts.hpp"
#include "reflect_builtin_contracts.hpp"
// Keep the reflection contract table a direct build dependency of this unit.
#include "socket_builtin_contracts.hpp"
#include "host_builtin_contracts.hpp"
#include "mailbox_builtin_contracts.hpp"
#include "string_builtin_contracts.hpp"
#include "string_function_effect_contracts.hpp"
#include "json_builtin_contracts.hpp"
// Keep the network middleware contract table in the compiler translation unit
// so source-stdlib wrappers and the native lowering registry share one owner.
#include "net_http_builtin_contracts.hpp"
#include "net_function_effect_contracts.hpp"
#include "dispatch_builtin_contracts.hpp"
#include "vj/semantic_analyzer_impl.hpp"

#define semantic_config_default semantic_config_default_impl
#define semantic_analyzer_create semantic_analyzer_create_impl
#define semantic_analyzer_destroy semantic_analyzer_destroy_impl
#define semantic_analyzer_reset semantic_analyzer_reset_impl
#define semantic_register_builtins semantic_register_builtins_impl
#define semantic_prepare_source_context semantic_prepare_source_context_impl
#define semantic_analyze semantic_analyze_impl
#define semantic_materialize_function_body semantic_materialize_function_body_impl
#define semantic_materialize_function_bodies semantic_materialize_function_bodies_impl
#define semantic_run_pass semantic_run_pass_impl
#define semantic_pass_decl_collection semantic_pass_decl_collection_impl
#define semantic_pass_type_resolution semantic_pass_type_resolution_impl
#define semantic_pass_validation semantic_pass_validation_impl
#define semantic_add_error semantic_add_error_impl
#define semantic_add_error_symbol semantic_add_error_symbol_impl
#define semantic_add_error_at semantic_add_error_at_impl
#define semantic_has_errors semantic_has_errors_impl
#define semantic_analyzer_error_count semantic_analyzer_error_count_impl
#define semantic_warning_count semantic_warning_count_impl
#define semantic_first_error semantic_first_error_impl
#define semantic_print_errors semantic_print_errors_impl
#define semantic_get_pass_result semantic_get_pass_result_impl
#define semantic_pass_status_name semantic_pass_status_name_impl
#define semantic_pass_type_name semantic_pass_type_name_impl
#define semantic_get_stats semantic_get_stats_impl
#define semantic_print_stats semantic_print_stats_impl
#define semantic_print_pass_info semantic_print_pass_info_impl
#define semantic_print_profiling_report semantic_print_profiling_report_impl
#define semantic_get_profiling_report semantic_get_profiling_report_impl
#define semantic_get_pass_time_ms semantic_get_pass_time_ms_impl
#define semantic_get_total_time_ms semantic_get_total_time_ms_impl
#define semantic_is_pass_enabled semantic_is_pass_enabled_impl
#define semantic_should_stop semantic_should_stop_impl
#define semantic_enter_scope semantic_enter_scope_impl
#define semantic_exit_scope semantic_exit_scope_impl
#define semantic_current_scope semantic_current_scope_impl
#define semantic_resolve_type semantic_resolve_type_impl
#define semantic_analyze_lambda semantic_analyze_lambda_impl
#define semantic_infer_lambda_param_types semantic_infer_lambda_param_types_impl
#define semantic_infer_lambda_return_type semantic_infer_lambda_return_type_impl

namespace vj::semantic {

static void semantic_apply_param_arity(Type* function_type, ASTParam* params,
                                       size_t param_count) {
    size_t min_arity = 0;
    while (min_arity < param_count && !params[min_arity].default_expr &&
           !params[min_arity].is_variadic) {
        min_arity++;
    }
    type_function_set_min_arity(function_type, min_arity);
    if (function_type && function_type->kind == TYPE_FUNCTION && min_arity < param_count)
        function_type->as.function.default_parameters = params;
}

// ============================================================================
// Forward Declarations for Static Helper Functions
// ============================================================================

static void semantic_collect_decl(SemanticAnalyzer* analyzer, ASTDecl* decl);
static bool semantic_bind_pending_imports(SemanticAnalyzer* analyzer);
static bool semantic_try_bind_package_import(SemanticAnalyzer* analyzer,
                                              ASTDecl* import_declaration);
static bool semantic_admit_package_indexed_owners(SemanticAnalyzer* analyzer);
static void semantic_resolve_decl(SemanticAnalyzer* analyzer, ASTDecl* decl,
                                  bool signatures_only = false);
static void semantic_resolve_expr_types(SemanticAnalyzer* analyzer, ASTExpr* expr);
static void semantic_resolve_stmt_types(SemanticAnalyzer* analyzer, ASTStmt* stmt);
static void semantic_validate_decl(SemanticAnalyzer* analyzer, ASTDecl* decl,
                                   bool validate_workflow);

static bool semantic_program_requires_workflow_validation(ASTProgram* program) {
    if (!program) return false;
    bool required = false;
    ASTVisitor visitor{};
    ast_visitor_init(&visitor);
    visitor.visit_stmt = [&](ASTStmt* statement, void*) {
        if (!statement) return ASTVisitorResult::AST_VISIT_CONTINUE;
        if (statement->type == STMT_BLOCK &&
            statement->as.block.workflow_control != AST_WORKFLOW_CONTROL_NONE) {
            required = true;
            return ASTVisitorResult::AST_VISIT_STOP;
        }
        if (statement->type == STMT_RETURN &&
            (statement->as.return_stmt.is_workflow_output ||
             statement->as.return_stmt.is_workflow_publish ||
             statement->as.return_stmt.is_workflow_artifact)) {
            required = true;
            return ASTVisitorResult::AST_VISIT_STOP;
        }
        return ASTVisitorResult::AST_VISIT_CONTINUE;
    };
    visitor.visit_decl = [&](ASTDecl* declaration, void*) {
        if (declaration && declaration->type == ASTDeclType::DECL_VARIABLE &&
            declaration->as.var.is_workflow_input) {
            required = true;
            return ASTVisitorResult::AST_VISIT_STOP;
        }
        return ASTVisitorResult::AST_VISIT_CONTINUE;
    };
    ast_visitor_visit_program(&visitor, program, nullptr);
    return required;
}
static void validate_impl_decl(SemanticAnalyzer* analyzer, ASTImplDecl* impl_decl,
                               Location location);
static Type* semantic_build_imported_function_type(SemanticAnalyzer* analyzer, VJModule* module,
                                                   ASTFuncDecl* func_decl);
static bool semantic_has_concrete_function_signature(Type* type);
static void semantic_import_enum_variants(SemanticAnalyzer* analyzer, VJModule* owner,
                                          const VJModuleSymbol* sym_info,
                                          const char* local_type_name, SourceLocation location);
static void semantic_import_impl_methods_for_struct(
    SemanticAnalyzer* analyzer, VJModule* owner, ASTStructDecl* struct_decl,
    const char* local_type_name, SourceLocation location);
static void semantic_import_extension_methods_for_struct(
    SemanticAnalyzer* analyzer, VJModule* extension_owner, Type* receiver_type,
    const char* local_type_name, SourceLocation location);
static void semantic_infer_named_function_param_types(SemanticAnalyzer* analyzer,
                                                      ASTProgram* program);
static ASTDecl* semantic_unwrap_export_decl(ASTDecl* decl);
static ASTFuncDecl* semantic_decl_as_function(ASTDecl* decl);
static bool semantic_debug_enabled(const char* env_name);
static bool semantic_debug_watch_name(const char* name, size_t name_len);
static bool semantic_debug_watch_module(const char* module_path);
static const char* semantic_arena_strdup(Arena* arena, const char* value);
static bool semantic_stdlib_dir_has_core_modules(const char* stdlib_dir);
static const char* semantic_find_project_root(Arena* arena, const char* source_path);
static const char* semantic_resolve_default_stdlib_path(Arena* arena, const char* explicit_path = nullptr);
static const char* semantic_project_root_from_stdlib(Arena* arena, const char* stdlib_path);
static bool semantic_should_defer_function_body(const SemanticAnalyzer* analyzer,
                                                ASTDecl* declaration);
static VJModule* semantic_resolve_module_symbol_module(SemanticAnalyzer* analyzer,
                                                       const Symbol* module_sym);
static VJModule* semantic_resolve_module_symbol_module_from_path(SemanticAnalyzer* analyzer,
                                                                 const Symbol* module_sym,
                                                                 const char* from_path);
static Type* resolve_type_from_module_context(SemanticAnalyzer* analyzer, VJModule* module,
                                              const char* type_name, size_t name_len,
                                              HashTable* visited_modules);
static Type* semantic_try_get_imported_symbol_type(SemanticAnalyzer* analyzer, Symbol* sym);
static Type* semantic_try_get_imported_symbol_type_from_path(SemanticAnalyzer* analyzer, Symbol* sym,
                                                             const char* from_path);
static Type* semantic_resolve_type_expr(SemanticAnalyzer* analyzer, ASTTypeExpr* type_expr);
static Type* semantic_resolve_type_expr_from_module(SemanticAnalyzer* analyzer, VJModule* module,
                                                    ASTTypeExpr* type_expr,
                                                    HashTable* visited_modules);
static bool semantic_attach_interface_bases(SemanticAnalyzer* analyzer,
                                            const ASTInterfaceDecl* interface_decl,
                                            Type* interface_type);

static bool semantic_validate_applied_type_arity(SemanticAnalyzer* analyzer, Type* base_type,
                                                 size_t arg_count, Location location) {
    if (!analyzer || !base_type ||
        !(vj::TypeView(base_type).flags() & TYPE_FLAG_GENERIC)) {
        return true;
    }

    auto const base_view = vj::TypeView(base_type);
    TypeParam const* params = nullptr;
    size_t param_count = 0;
    const char* type_name = "generic type";
    if (auto const* structure = base_view.as_struct()) {
        params = structure->type_params;
        param_count = structure->type_param_count;
        type_name = structure->name ? structure->name : type_name;
    } else if (auto const* alias = base_view.as_alias()) {
        params = alias->type_params;
        param_count = alias->type_param_count;
        type_name = alias->name ? alias->name : type_name;
    } else if (auto const* interface_type = base_view.as_interface()) {
        params = interface_type->type_params;
        param_count = interface_type->type_param_count;
        type_name = interface_type->name ? interface_type->name : type_name;
    } else {
        return true;
    }

    size_t required_count = 0;
    for (size_t i = 0; i < param_count; ++i) {
        if (!params[i].default_type) {
            required_count = i + 1;
        }
    }
    if (arg_count >= required_count && arg_count <= param_count) {
        return true;
    }

    char message[256];
    if (required_count == param_count) {
        snprintf(message, sizeof(message),
                 "Generic type '%s' expects exactly %zu type argument%s, got %zu", type_name,
                 param_count, param_count == 1 ? "" : "s", arg_count);
    } else {
        snprintf(message, sizeof(message),
                 "Generic type '%s' expects between %zu and %zu type arguments, got %zu",
                 type_name, required_count, param_count, arg_count);
    }
    for (const SemanticError* error = analyzer->errors; error; error = error->next) {
        if (error->code == SEMANTIC_ERR_TYPE_MISMATCH &&
            error->line == (uint32_t)location.line &&
            error->column == (uint32_t)location.column && error->message &&
            strcmp(error->message, message) == 0) {
            return false;
        }
    }
    semantic_add_error(analyzer, SEMANTIC_ERR_TYPE_MISMATCH, SEMANTIC_SEVERITY_ERROR, message,
                       (uint32_t)location.line, (uint32_t)location.column);
    return false;
}



static VJModule* semantic_load_symbol_owner_module_from_path(SemanticAnalyzer* analyzer,
                                                             const Symbol* sym,
                                                             const char* from_path) {
    if (!analyzer || !sym) {
        return nullptr;
    }
    return module_loader_resolve_imported_symbol_owner(
        (VJModuleLoader*)analyzer->module_loader, sym,
        from_path ? from_path : analyzer->source_path, nullptr);
}

static VJModule* semantic_load_symbol_owner_module(SemanticAnalyzer* analyzer, const Symbol* sym) {
    return semantic_load_symbol_owner_module_from_path(analyzer, sym, analyzer ? analyzer->source_path
                                                                               : nullptr);
}
static bool semantic_struct_needs_rebuild(Type* type);

static const char* semantic_arena_strdup(Arena* arena, const char* value) {
    if (!arena || !value) {
        return nullptr;
    }

    const size_t value_len = strlen(value);
    char* copy = static_cast<char*>(arena_alloc(arena, value_len + 1));
    if (!copy) {
        return nullptr;
    }

    memcpy(copy, value, value_len + 1);
    return copy;
}

static bool semantic_stdlib_dir_has_core_modules(const char* stdlib_dir) {
    if (!stdlib_dir || stdlib_dir[0] == '\0') {
        return false;
    }
    const std::filesystem::path root(stdlib_dir);
    if (vj_binary_stdlib(root)) return true;
    std::error_code error;
    if (!std::filesystem::is_directory(root, error) || error) return false;
    const bool has_io = std::filesystem::is_regular_file(root / "io.vj", error) && !error;
    error.clear();
    const bool has_math = std::filesystem::is_regular_file(root / "math.vj", error) && !error;
    if (!has_io && !has_math) return false;
    error.clear();
    return std::filesystem::is_regular_file(root / "string.vj", error) && !error;
}

static bool semantic_project_root_has_markers(const char* candidate) {
    if (!candidate || candidate[0] == '\0') return false;

    char* manifest = vj_platform_path_join(candidate, "vj.json");
    char* packages = vj_platform_path_join(candidate, "vj_packages");
    char* stdlib = vj_platform_path_join(candidate, "stdlib/std");
    char* bundled_stdlib = vj_platform_path_join(candidate, "cpp-runtime/stdlib/std");
    const bool found = (manifest && vj_path_is_file(manifest)) ||
                       (packages && vj_path_is_dir(packages)) ||
                       (stdlib && vj_path_is_dir(stdlib)) ||
                       (bundled_stdlib && vj_path_is_dir(bundled_stdlib));
    vj_heap_free(manifest);
    vj_heap_free(packages);
    vj_heap_free(stdlib);
    vj_heap_free(bundled_stdlib);
    return found;
}

static const char* semantic_find_project_root(Arena* arena, const char* source_path) {
    if (!arena || !source_path || source_path[0] == '\0') return nullptr;

    char* candidate = vj_platform_path_dirname(source_path);
    if (!candidate) return nullptr;
    for (;;) {
        if (semantic_project_root_has_markers(candidate)) {
            const char* result = semantic_arena_strdup(arena, candidate);
            vj_heap_free(candidate);
            return result;
        }

        char* parent = vj_platform_path_dirname(candidate);
        if (!parent || strcmp(parent, candidate) == 0) {
            vj_heap_free(parent);
            vj_heap_free(candidate);
            return nullptr;
        }
        vj_heap_free(candidate);
        candidate = parent;
    }
}

static const char* semantic_project_root_from_stdlib(Arena* arena, const char* stdlib_path) {
    if (!arena || !stdlib_path || stdlib_path[0] == '\0') return nullptr;
    std::filesystem::path candidate(stdlib_path);
    if (vj_binary_stdlib(candidate)) {
        return semantic_arena_strdup(arena, candidate.parent_path().parent_path().string().c_str());
    }
    // The configured path owns the final `std/` directory. Walk upward until
    // the enclosing source/package root exposes its release or workspace
    // marker. This covers both repository `stdlib/std` and self-contained
    // bundles using `stdlib/std` or `cpp-runtime/stdlib/std`.
    for (int depth = 0; depth < 5 && !candidate.empty(); ++depth) {
        candidate = candidate.parent_path();
        if (candidate.empty()) break;
        const std::string value = candidate.string();
        if (semantic_project_root_has_markers(value.c_str()))
            return semantic_arena_strdup(arena, value.c_str());
    }
    return nullptr;
}

static const char* semantic_canonical_stdlib_path(Arena* arena, const char* candidate) {
    if (!semantic_stdlib_dir_has_core_modules(candidate)) {
        return nullptr;
    }
    std::error_code error;
    std::filesystem::path const canonical = std::filesystem::weakly_canonical(candidate, error);
    if (!error && !canonical.empty()) {
        return semantic_arena_strdup(arena, canonical.string().c_str());
    }
    return semantic_arena_strdup(arena, candidate);
}

static const char* semantic_resolve_default_stdlib_path(Arena* arena, const char* explicit_path) {
    const char* env_override = vj_platform_getenv("VJ_STDLIB_PATH");
    if (const char* resolved = semantic_canonical_stdlib_path(arena, env_override)) {
        return resolved;
    }
    if (const char* resolved = semantic_canonical_stdlib_path(arena, explicit_path)) {
        return resolved;
    }

    const char* exe_path = vj_platform_get_exe_path();
    if (exe_path && exe_path[0] != '\0') {
        char* exe_dir = vj_platform_path_dirname(exe_path);
        if (exe_dir) {
            char candidate[1024];
#ifdef VJ_CPP_PRODUCT_EXECUTION
            snprintf(candidate, sizeof(candidate), "%s/../cpp-runtime/stdlib/std", exe_dir);
#else
            snprintf(candidate, sizeof(candidate), "%s/../stdlib/std", exe_dir);
#endif
            vj_heap_free(exe_dir);
#ifdef VJ_CPP_PRODUCT_EXECUTION
            // A checked installed aggregate owns its virtual module paths even
            // when the build artifact also retains a source standard library.
            const std::filesystem::path sibling = std::filesystem::path(candidate).parent_path().parent_path().parent_path() / "stdlib/std";
            if (vj_binary_stdlib(sibling)) {
                if (const char* resolved = semantic_canonical_stdlib_path(arena, sibling.string().c_str())) {
                    return resolved;
                }
            }
#endif
            if (const char* resolved = semantic_canonical_stdlib_path(arena, candidate)) {
                return resolved;
            }
#ifdef VJ_CPP_PRODUCT_EXECUTION
            // A binary release uses a virtual module root at
            // `<bundle>/stdlib/std`, while the repository-backed image uses
            // `<bundle>/cpp-runtime/stdlib/std`.
            if (const char* resolved = semantic_canonical_stdlib_path(arena, sibling.string().c_str())) {
                return resolved;
            }
#endif
        }
    }

#ifdef VJ_CPP_PRODUCT_EXECUTION
    if (const char* resolved = semantic_canonical_stdlib_path(arena, "engine/vj/cpp/product/std")) {
#else
    if (const char* resolved = semantic_canonical_stdlib_path(arena, "engine/vj/cpp/std")) {
#endif
        return resolved;
    }

    return nullptr;
}

// ============================================================================
// Timing Utilities
// ============================================================================

static uint64_t nanotime(void) {
#ifdef _WIN32
    using Clock = std::chrono::steady_clock;
    return static_cast<uint64_t>(
        std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now().time_since_epoch())
            .count());
#else
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000000000ULL + (uint64_t)ts.tv_nsec;
#endif
}

// ============================================================================
// Default Configuration
// ============================================================================

SemanticConfig semantic_config_default(void) {
    SemanticConfig config{};
    config.run_declaration_collection = true;
    config.run_type_resolution = true;
    config.run_validation = true;
    config.stop_on_first_error = false;
    config.warnings_as_errors = false;
    config.show_all_errors = true;
    config.enable_profiling = true;
    config.defer_function_bodies = false;
    return config;
}

// ============================================================================
// String Duplication Helper (since arena_strdup doesn't exist)
// ============================================================================

static char* arena_strdup_helper(Arena* arena, const char* str) {
    if (!str) {
        return nullptr;
    }
    size_t const len = strlen(str) + 1;
    char* result = static_cast<char*>(arena_alloc(arena, len));
    if (result) {
        memcpy(result, str, len);
    }
    return result;
}

static ASTDecl* semantic_unwrap_export_decl(ASTDecl* decl) {
    if (!decl || decl->type != DECL_EXPORT || !decl->as.export_decl) {
        return decl;
    }

    VJExportDecl const* export_decl = decl->as.export_decl;
    if (export_decl->kind != EXPORT_DECLARATION) {
        return decl;
    }

    return export_decl->as.decl.declaration ? export_decl->as.decl.declaration : decl;
}

static ASTFuncDecl* semantic_decl_as_function(ASTDecl* decl) {
    ASTDecl* inner_decl = semantic_unwrap_export_decl(decl);
    if (!inner_decl || inner_decl->type != DECL_FUNCTION) {
        return nullptr;
    }
    return &inner_decl->as.func;
}

static bool semantic_should_defer_function_body(const SemanticAnalyzer* analyzer,
                                                ASTDecl* declaration) {
    if (!analyzer || !declaration) {
        return false;
    }
    ASTDecl* inner = semantic_unwrap_export_decl(declaration);
    if (!inner || inner->type != DECL_FUNCTION) {
        return false;
    }
    const bool is_entry_function =
        (inner->as.func.name_length == 4 &&
         memcmp(inner->as.func.name, "main", 4) == 0) ||
        (inner->as.func.name_length == 8 &&
         memcmp(inner->as.func.name, "__vj_init", 8) == 0);
    if (!analyzer->config.defer_function_bodies || is_entry_function) {
        return false;
    }
    // Async declarations are admitted through their published wrapper
    // signature just like synchronous declarations. Their transformed
    // continuation bodies are materialized by the package session before
    // lowering, so dependency admission must not eagerly re-enter them.
    if (analyzer->body_materialization_target &&
        inner == semantic_unwrap_export_decl(analyzer->body_materialization_target)) {
        return false;
    }
    for (ASTDecl* target : analyzer->body_materialization_targets) {
        if (target && inner == semantic_unwrap_export_decl(target)) return false;
    }
    return true;
}

static bool semantic_is_body_materialization_target(const SemanticAnalyzer* analyzer,
                                                     ASTDecl* declaration) {
    if (!analyzer || !declaration) {
        return false;
    }
    ASTDecl* const inner = semantic_unwrap_export_decl(declaration);
    if (analyzer->body_materialization_target &&
        inner == semantic_unwrap_export_decl(analyzer->body_materialization_target)) {
        return true;
    }
    for (ASTDecl* target : analyzer->body_materialization_targets) {
        if (target && inner == semantic_unwrap_export_decl(target)) return true;
    }
    return false;
}

static bool semantic_debug_enabled(const char* env_name) {
    const char* enabled = vj_platform_getenv(env_name);
    return (enabled != nullptr) && strcmp(enabled, "1") == 0;
}

static bool semantic_debug_csv_matches(const char* csv, const char* value, size_t value_len) {
    if (!csv || !value || value_len == 0) {
        return false;
    }

    const char* cursor = csv;
    while (*cursor) {
        while (*cursor == ' ' || *cursor == '\t' || *cursor == ',') {
            cursor++;
        }
        const char* start = cursor;
        while (*cursor && *cursor != ',') {
            cursor++;
        }
        const char* end = cursor;
        while (end > start && (end[-1] == ' ' || end[-1] == '\t')) {
            end--;
        }
        size_t const token_len = (size_t)(end - start);
        if (token_len == value_len && memcmp(start, value, value_len) == 0) {
            return true;
        }
        if (*cursor == ',') {
            cursor++;
        }
    }

    return false;
}

static bool semantic_debug_watch_name(const char* name, size_t name_len) {
    if (!name || name_len == 0) {
        return false;
    }

    const char* watched = vj_platform_getenv("VJ_DEBUG_IMPORTED_TYPES_NAMES");
    if (!watched || watched[0] == '\0') {
        return true;
    }

    return semantic_debug_csv_matches(watched, name, name_len);
}

static bool semantic_debug_watch_module(const char* module_path) {
    const char* watched = vj_platform_getenv("VJ_DEBUG_IMPORTED_TYPES_MODULE");
    if (!watched || watched[0] == '\0') {
        return true;
    }
    if (!module_path || module_path[0] == '\0') {
        return false;
    }
    return strstr(module_path, watched) != nullptr;
}

static VJModule* semantic_resolve_module_symbol_module_from_path(SemanticAnalyzer* analyzer,
                                                                 const Symbol* module_sym,
                                                                 const char* from_path) {
    const char* source_path = from_path;
    if (!source_path && analyzer) {
        source_path = analyzer->source_path;
    }
    return module_loader_resolve_symbol_owner(
        analyzer ? (VJModuleLoader*)analyzer->module_loader : nullptr, module_sym,
        source_path, nullptr);
}

static VJModule* semantic_resolve_module_symbol_module(SemanticAnalyzer* analyzer,
                                                       const Symbol* module_sym) {
    return semantic_resolve_module_symbol_module_from_path(analyzer, module_sym,
                                                           analyzer ? analyzer->source_path
                                                                    : nullptr);
}

static bool semantic_has_concrete_function_signature(Type* type) {
    if (!type) {
        return false;
    }

    Type const* resolved = type_resolve(type);
    if (!resolved) {
        return false;
    }
    auto const resolved_view = vj::TypeView(resolved);
    auto const* function = resolved_view.as_function();
    if (!function) {
        return false;
    }

    if (!function->return_type) {
        return false;
    }

    Type const* return_type = type_resolve(function->return_type);
    if (!return_type) {
        return false;
    }
    auto const return_view = vj::TypeView(return_type);
    if (return_view.kind() == vj::TypeKindEnum::Any ||
        return_view.kind() == vj::TypeKindEnum::Unknown ||
        return_view.kind() == vj::TypeKindEnum::Error) {
        return false;
    }

    if (function->param_count > 0 && !function->param_types) {
        return false;
    }

    for (size_t i = 0; i < function->param_count; i++) {
        Type* param_type = function->param_types[i];
        if (!param_type) {
            return false;
        }
        Type const* resolved_param = type_resolve(param_type);
        if (!resolved_param) {
            return false;
        }
        auto const param_view = vj::TypeView(resolved_param);
        if (param_view.kind() == vj::TypeKindEnum::Any ||
            param_view.kind() == vj::TypeKindEnum::Unknown ||
            param_view.kind() == vj::TypeKindEnum::Error) {
            return false;
        }
    }

    return true;
}

static bool semantic_function_symbol_matches_decl(SemanticAnalyzer* analyzer, VJModule* module,
                                                  ASTFuncDecl* func_decl, Type* candidate) {
    if (!analyzer || !func_decl || !candidate) {
        return false;
    }

    Type const* resolved_candidate = type_resolve(candidate);
    if (!resolved_candidate) {
        return false;
    }
    auto const candidate_view = vj::TypeView(resolved_candidate);
    auto const* candidate_function = candidate_view.as_function();
    if (!candidate_function) {
        return false;
    }

    if (candidate_function->param_count != func_decl->param_count ||
        candidate_function->is_variadic != func_decl->is_variadic) {
        return false;
    }

    HashTable* visited = hashtable_create(16);

    bool matches = true;
    for (size_t i = 0; i < func_decl->param_count; i++) {
        Type const* expected_param = nullptr;
        ASTParam const* param = &func_decl->params[i];
        if (param->type_expr) {
            expected_param = semantic_resolve_type_expr_from_module(analyzer, module,
                                                                    param->type_expr, visited);
        } else if (param->type_name && param->type_name_length > 0) {
            expected_param = resolve_type_from_module_context(analyzer, module, param->type_name,
                                                              param->type_name_length, visited);
            if ((!expected_param ||
                 vj::TypeView(expected_param).kind() == vj::TypeKindEnum::Error) &&
                param->type_name) {
                expected_param =
                    semantic_resolve_type(analyzer, param->type_name, param->type_name_length);
            }
        }

        if (expected_param && vj::TypeView(expected_param).kind() != vj::TypeKindEnum::Error &&
            !type_equal(expected_param, candidate_function->param_types[i])) {
            matches = false;
            break;
        }
    }

    if (matches) {
        Type const* expected_return = type_void(analyzer->type_ctx);
        if (func_decl->return_type_expr) {
            expected_return = semantic_resolve_type_expr_from_module(analyzer, module,
                                                                     func_decl->return_type_expr,
                                                                     visited);
        } else if (func_decl->return_type && func_decl->return_type_length > 0) {
            Type const* resolved = resolve_type_from_module_context(
                analyzer, module, func_decl->return_type, func_decl->return_type_length, visited);
            if (resolved && vj::TypeView(resolved).kind() != vj::TypeKindEnum::Error) {
                expected_return = resolved;
            }
        }

        if (expected_return &&
            vj::TypeView(expected_return).kind() != vj::TypeKindEnum::Error &&
            !type_equal(expected_return, candidate_function->return_type)) {
            matches = false;
        }
    }

    if (visited) {
        hashtable_destroy(visited);
    }

    return matches;
}

static bool func_decl_has_untyped_params(ASTFuncDecl* func_decl) {
    if (!func_decl || func_decl->param_count == 0) {
        return false;
    }

    for (size_t i = 0; i < func_decl->param_count; i++) {
        ASTParam const* param = &func_decl->params[i];
        if (!param->type_expr && (!param->type_name || param->type_name_length == 0)) {
            return true;
        }
    }

    return false;
}

static Type* semantic_lookup_callable_type_for_inference(SemanticAnalyzer* analyzer,
                                                         ASTExpr* callee) {
    if (!analyzer || !callee) {
        return nullptr;
    }

    if (callee->type == EXPR_IDENTIFIER) {
        const char* callee_name = callee->as.identifier.name;
        size_t const callee_len = callee->as.identifier.length;
        char name_buffer[512];
        if (!callee_name || callee_len == 0 || callee_len >= sizeof(name_buffer)) {
            return nullptr;
        }

        memcpy(name_buffer, callee_name, callee_len);
        name_buffer[callee_len] = '\0';

        Symbol const* sym = symbol_table_lookup(analyzer->symbol_table, name_buffer);
        if (sym && sym->type && !type_is_error(sym->type)) {
            Type* resolved = type_resolve(sym->type);
            if (resolved && vj::TypeView(resolved).as_function()) {
                return resolved;
            }
        }
        return nullptr;
    }

    if (callee->type == EXPR_MEMBER && callee->as.member.object &&
        callee->as.member.object->type == EXPR_IDENTIFIER && callee->as.member.member) {
        const char* object_name = callee->as.member.object->as.identifier.name;
        size_t const object_len = callee->as.member.object->as.identifier.length;
        const char* member_name = callee->as.member.member;
        size_t const member_len = callee->as.member.member_length;
        char qualified_name[512];

        if (!object_name || !member_name || object_len == 0 || member_len == 0) {
            return nullptr;
        }

        int const written = snprintf(qualified_name, sizeof(qualified_name), "%.*s::%.*s",
                                     (int)object_len, object_name, (int)member_len, member_name);
        if (written <= 0 || (size_t)written >= sizeof(qualified_name)) {
            return nullptr;
        }

        Symbol const* sym = symbol_table_lookup(analyzer->symbol_table, qualified_name);
        if (sym && sym->type && !type_is_error(sym->type)) {
            Type* resolved = type_resolve(sym->type);
            if (resolved && vj::TypeView(resolved).as_function()) {
                return resolved;
            }
        }

    }

    return nullptr;
}

static void semantic_try_infer_named_function_from_expected(SemanticAnalyzer* analyzer,
                                                            ASTExpr* arg_expr,
                                                            Type* expected_type) {
    if (!analyzer || !arg_expr || !expected_type || arg_expr->type != EXPR_IDENTIFIER) {
        return;
    }

    Type const* resolved_expected = type_resolve(expected_type);
    if (!resolved_expected) {
        return;
    }
    auto const expected_view = vj::TypeView(resolved_expected);
    auto const* expected_function = expected_view.as_function();
    if (!expected_function) {
        return;
    }

    char func_name_buf[256];
    size_t const func_name_len = arg_expr->as.identifier.length < sizeof(func_name_buf) - 1
                                     ? arg_expr->as.identifier.length
                                     : sizeof(func_name_buf) - 1;
    memcpy(func_name_buf, arg_expr->as.identifier.name, func_name_len);
    func_name_buf[func_name_len] = '\0';

    Symbol* func_sym = symbol_table_lookup(analyzer->symbol_table, func_name_buf);
    if (!func_sym || !func_sym->declaration) {
        return;
    }

    ASTFuncDecl* func_decl = semantic_decl_as_function(func_sym->declaration);
    if (!func_decl || !func_decl_has_untyped_params(func_decl) ||
        func_decl->param_count != expected_function->param_count) {
        return;
    }

    if (semantic_debug_enabled("VJ_DEBUG_NAMED_INFER")) {
        char expected_buf[256];
        type_to_string(resolved_expected, expected_buf, sizeof(expected_buf));
        fprintf(stderr, "[named-infer] target=%s expected=%s params=%zu\n", func_name_buf,
                expected_buf, func_decl->param_count);
    }

    std::vector<Type*> inferred_param_types(func_decl->param_count, nullptr);

    for (size_t i = 0; i < func_decl->param_count; i++) {
        ASTParam const* param = &func_decl->params[i];
        Type* param_type = nullptr;

        if (param->type_expr) {
            param_type = semantic_resolve_type_expr(analyzer, param->type_expr);
        } else if (param->type_name && param->type_name_length > 0) {
            param_type = semantic_resolve_type(analyzer, param->type_name, param->type_name_length);
        } else {
            param_type = expected_function->param_types[i];
        }

        if (!param_type || type_is_error(param_type)) {
            param_type = type_any(analyzer->type_ctx);
        }

        inferred_param_types[i] = param_type;
    }

    Type* return_type = type_void(analyzer->type_ctx);
    if (func_decl->return_type_expr) {
        return_type = semantic_resolve_type_expr(analyzer, func_decl->return_type_expr);
    } else if (func_decl->return_type && func_decl->return_type_length > 0) {
        return_type =
            semantic_resolve_type(analyzer, func_decl->return_type, func_decl->return_type_length);
    }
    if (!return_type || type_is_error(return_type)) {
        return_type = expected_function->return_type
                          ? expected_function->return_type
                          : type_void(analyzer->type_ctx);
    }

    Type* inferred_func_type = type_function(analyzer->type_ctx, inferred_param_types.data(),
                                             func_decl->param_count, return_type,
                                             func_decl->is_variadic);
    semantic_apply_param_arity(inferred_func_type, func_decl->params,
                               func_decl->param_count);
    symbol_set_type(func_sym, inferred_func_type);

    if (semantic_debug_enabled("VJ_DEBUG_NAMED_INFER")) {
        char inferred_buf[256];
        type_to_string(inferred_func_type, inferred_buf, sizeof(inferred_buf));
        fprintf(stderr, "[named-infer] applied=%s type=%s\n", func_name_buf, inferred_buf);
    }
}

static void semantic_scan_expr_for_named_function_inference(SemanticAnalyzer* analyzer,
                                                            ASTExpr* expr);

static void semantic_scan_stmt_for_named_function_inference(SemanticAnalyzer* analyzer,
                                                            ASTStmt* stmt) {
    if (!analyzer || !stmt) {
        return;
    }

    switch (stmt->type) {
        case STMT_BLOCK:
            for (size_t i = 0; i < stmt->as.block.count; i++) {
                semantic_scan_stmt_for_named_function_inference(analyzer,
                                                                stmt->as.block.statements[i]);
            }
            if (stmt->as.block.workflow_control == AST_WORKFLOW_CONTROL_CHOOSE) {
                for (size_t i = 0; i < stmt->as.block.workflow_choice_arm_count; ++i) {
                    const ASTWorkflowChoiceArm& arm = stmt->as.block.workflow_choice_arms[i];
                    semantic_scan_expr_for_named_function_inference(analyzer, arm.condition);
                    semantic_scan_stmt_for_named_function_inference(analyzer, arm.body);
                }
            }
            break;
        case STMT_EXPRESSION:
            semantic_scan_expr_for_named_function_inference(analyzer, stmt->as.expression.expr);
            break;
        case STMT_IF:
            semantic_scan_expr_for_named_function_inference(analyzer, stmt->as.if_stmt.condition);
            semantic_scan_stmt_for_named_function_inference(analyzer, stmt->as.if_stmt.then_branch);
            semantic_scan_stmt_for_named_function_inference(analyzer, stmt->as.if_stmt.else_branch);
            break;
        case STMT_WHILE:
            semantic_scan_expr_for_named_function_inference(analyzer,
                                                            stmt->as.while_stmt.condition);
            semantic_scan_stmt_for_named_function_inference(analyzer, stmt->as.while_stmt.body);
            break;
        case STMT_FOR:
            if (stmt->as.for_stmt.init) {
                semantic_scan_stmt_for_named_function_inference(analyzer, stmt->as.for_stmt.init);
            }
            semantic_scan_expr_for_named_function_inference(analyzer, stmt->as.for_stmt.condition);
            semantic_scan_expr_for_named_function_inference(analyzer, stmt->as.for_stmt.increment);
            semantic_scan_stmt_for_named_function_inference(analyzer, stmt->as.for_stmt.body);
            break;
        case STMT_RETURN:
            semantic_scan_expr_for_named_function_inference(analyzer, stmt->as.return_stmt.value);
            break;
        case STMT_DECL:
            if (stmt->as.decl_stmt.decl && stmt->as.decl_stmt.decl->type == DECL_VARIABLE) {
                semantic_scan_expr_for_named_function_inference(
                    analyzer, stmt->as.decl_stmt.decl->as.var.initializer);
            } else if (stmt->as.decl_stmt.decl &&
                       stmt->as.decl_stmt.decl->type == DECL_DESTRUCTURE) {
                semantic_scan_expr_for_named_function_inference(
                    analyzer, stmt->as.decl_stmt.decl->as.destruct.initializer);
            }
            break;
        default:
            break;
    }
}

static void semantic_scan_expr_for_named_function_inference(SemanticAnalyzer* analyzer,
                                                            ASTExpr* expr) {
    if (!analyzer || !expr) {
        return;
    }

    switch (expr->type) {
        case EXPR_CALL: {
            ASTCallExpr const* call = &expr->as.call;
            Type const* callee_type =
                semantic_lookup_callable_type_for_inference(analyzer, call->callee);
            if (callee_type) {
                auto const* function = vj::TypeView(callee_type).as_function();
                if (!function) {
                    break;
                }
                for (size_t i = 0; i < call->arg_count &&
                                   i < function->param_count;
                     i++) {
                    if (!function->param_types || !function->param_types[i]) {
                        continue;
                    }
                    semantic_try_infer_named_function_from_expected(
                        analyzer, call->arguments[i], function->param_types[i]);
                }
            }
            semantic_scan_expr_for_named_function_inference(analyzer, call->callee);
            for (size_t i = 0; i < call->arg_count; i++) {
                semantic_scan_expr_for_named_function_inference(analyzer, call->arguments[i]);
            }
            break;
        }
        case EXPR_BINARY:
            semantic_scan_expr_for_named_function_inference(analyzer, expr->as.binary.left);
            semantic_scan_expr_for_named_function_inference(analyzer, expr->as.binary.right);
            break;
        case EXPR_UNARY:
            semantic_scan_expr_for_named_function_inference(analyzer, expr->as.unary.operand);
            break;
        case EXPR_GROUPING:
            semantic_scan_expr_for_named_function_inference(analyzer, expr->as.grouping.expr);
            break;
        case EXPR_ASSIGNMENT:
            semantic_scan_expr_for_named_function_inference(analyzer, expr->as.assign.target);
            semantic_scan_expr_for_named_function_inference(analyzer, expr->as.assign.value);
            break;
        case EXPR_MEMBER:
            semantic_scan_expr_for_named_function_inference(analyzer, expr->as.member.object);
            break;
        case EXPR_INDEX:
            semantic_scan_expr_for_named_function_inference(analyzer, expr->as.index.array);
            semantic_scan_expr_for_named_function_inference(analyzer, expr->as.index.index);
            break;
        case EXPR_ARRAY:
            for (size_t i = 0; i < expr->as.array.count; i++) {
                semantic_scan_expr_for_named_function_inference(analyzer,
                                                                expr->as.array.elements[i]);
            }
            break;
        case EXPR_STRUCT:
            for (size_t i = 0; i < expr->as.struct_lit.field_count; i++) {
                semantic_scan_expr_for_named_function_inference(analyzer,
                                                                expr->as.struct_lit.fields[i].value);
            }
            break;
        default:
            break;
    }
}

static void semantic_infer_named_function_param_types(SemanticAnalyzer* analyzer,
                                                      ASTProgram* program) {
    if (!analyzer || !program) {
        return;
    }

    auto* previous_scope = analyzer->symbol_table->current_scope;
    for (const auto& record : analyzer->declarations.entries()) {
        analyzer->symbol_table->current_scope = record.lexical_scope;
        ASTDecl const* decl = record.declaration;
        if (!decl) {
            continue;
        }

        if (decl->type == DECL_FUNCTION && decl->as.func.body) {
            semantic_scan_stmt_for_named_function_inference(analyzer, decl->as.func.body);
        } else if (decl->type == DECL_VARIABLE) {
            semantic_scan_expr_for_named_function_inference(analyzer, decl->as.var.initializer);
        } else if (decl->type == DECL_DESTRUCTURE) {
            semantic_scan_expr_for_named_function_inference(analyzer,
                                                            decl->as.destruct.initializer);
        }
    }
    analyzer->symbol_table->current_scope = previous_scope;
}

// ============================================================================
// Analyzer Lifecycle
// ============================================================================

SemanticAnalyzer* semantic_analyzer_create(const SemanticConfig* config, TypeContext* type_ctx,
                                           Arena* arena, VJModuleLoader* session_loader) {
    if (!type_ctx || !arena) {
        return nullptr;
    }

    SemanticAnalyzer* analyzer =
        static_cast<SemanticAnalyzer*>(arena_alloc(arena, sizeof(SemanticAnalyzer)));
    if (!analyzer) {
        return nullptr;
    }

    ::new (analyzer) SemanticAnalyzer{};

    // Use provided config or defaults
    if (config) {
        analyzer->config = *config;
    } else {
        analyzer->config = semantic_config_default();
    }

    analyzer->type_ctx = type_ctx;
    analyzer->arena = arena;

    // Create symbol table (no arguments needed)
    analyzer->symbol_table = symbol_table_create();
    if (!analyzer->symbol_table) {
        semantic_analyzer_destroy(analyzer);
        return nullptr;
    }

    if (session_loader) {
        analyzer->module_loader = session_loader;
        analyzer->canonical_stdlib_path = session_loader->config.std_lib_path;
    } else {
        // Create module loader with default config. Relative package roots are
        // resolved from the owning project root, which may be a nested package
        // such as vjblog/. Keep the installed standard-library package root
        // absolute when the application has its own manifest and project root.
        // NOLINTNEXTLINE(misc-const-correctness): the C ABI stores this as char**.
        static const char* default_search_paths[] = {"./vj_packages", "vj_packages",
                                                     "node_modules", "stdlib", "./stdlib", "."};
        VJModuleResolverConfig loader_config{};
        loader_config.std_lib_path = semantic_resolve_default_stdlib_path(arena, analyzer->config.std_lib_path);
        analyzer->canonical_stdlib_path = loader_config.std_lib_path;
        const char** search_paths = static_cast<const char**>(arena_alloc(arena, 7 * sizeof(char*)));
        if (!search_paths) {
            semantic_analyzer_destroy(analyzer);
            return nullptr;
        }
        if (loader_config.std_lib_path) {
            char* stdlib_package_root =
                vj_platform_path_dirname(loader_config.std_lib_path);
            // Prefer the installed sibling package root before repository-local
            // `stdlib/` fallbacks, otherwise an installed CLI can compile one
            // standard-library import from its artifact and another from the
            // working tree.
            // Besides invalidating cache identity, that split makes capability
            // ownership impossible to authenticate reliably.
            search_paths[0] = default_search_paths[0];
            search_paths[1] = default_search_paths[1];
            search_paths[2] = default_search_paths[2];
            search_paths[3] = stdlib_package_root
                                  ? semantic_arena_strdup(arena, stdlib_package_root)
                                  : nullptr;
            vj_heap_free(stdlib_package_root);
            search_paths[4] = default_search_paths[3];
            search_paths[5] = default_search_paths[4];
            search_paths[6] = default_search_paths[5];
        } else {
            for (size_t i = 0; i < 6; ++i) {
                search_paths[i] = default_search_paths[i];
            }
            search_paths[6] = nullptr;
        }
        loader_config.search_paths = search_paths;
        loader_config.search_path_count = search_paths[6] ? 7 : 6;
        loader_config.allow_relative = true;
        loader_config.allow_absolute = true;
        analyzer->module_loader = module_loader_create(arena, &loader_config);
        analyzer->owns_module_loader = true;
    }

    if (!analyzer->module_loader) {
        semantic_analyzer_destroy(analyzer);
        return nullptr;
    }

    // Initialize pass results
    for (int i = 0; i < SEMANTIC_PASS_COUNT; i++) {
        analyzer->pass_results[i].status = PASS_STATUS_NOT_STARTED;
    }

    return analyzer;
}

void semantic_analyzer_destroy(SemanticAnalyzer* analyzer) {
    if (!analyzer) return;
    if (analyzer->checked_export_surface) {
        module_free(analyzer->checked_export_surface);
        analyzer->checked_export_surface = nullptr;
    }
    // Standalone analyzers own their loader. Session analyzers only borrow it.
    if (analyzer->owns_module_loader && analyzer->module_loader) {
        module_loader_free(static_cast<VJModuleLoader*>(analyzer->module_loader));
        analyzer->module_loader = nullptr;
    }
    if (analyzer->symbol_table) {
        symbol_table_destroy(analyzer->symbol_table);
        analyzer->symbol_table = nullptr;
    }
    analyzer->~SemanticAnalyzer();
}

void semantic_analyzer_reset(SemanticAnalyzer* analyzer) {
    if (!analyzer) {
        return;
    }

    if (analyzer->checked_export_surface) {
        module_free(analyzer->checked_export_surface);
        analyzer->checked_export_surface = nullptr;
    }
    analyzer->checked_export_program = nullptr;
    // Reset error tracking
    analyzer->errors = nullptr;
    analyzer->errors_tail = nullptr;
    analyzer->error_count = 0;
    analyzer->warning_count = 0;
    analyzer->has_errors = false;
    analyzer->analysis_complete = false;
    analyzer->workflow_validation_scanned = false;
    analyzer->workflow_validation_required = false;
    analyzer->body_materialization_target = nullptr;
    analyzer->body_materialization_targets.clear();
    analyzer->declarations.clear();
    analyzer->checked_module_program = nullptr;
    analyzer->checked_module_edges.clear();
    analyzer->checked_call_facts.clear();
    analyzer->checked_call_fact_keys.clear();
    analyzer->checked_body_summaries.clear();
    analyzer->checked_global_summaries.clear();
    analyzer->pending_import_bindings.clear();

    // Reset pass results
    for (int i = 0; i < SEMANTIC_PASS_COUNT; i++) {
        analyzer->pass_results[i].status = PASS_STATUS_NOT_STARTED;
        analyzer->pass_results[i].error_count = 0;
        analyzer->pass_results[i].warning_count = 0;
        analyzer->pass_results[i].duration_ns = 0;
    }

    // Reset statistics
    memset(&analyzer->stats, 0, sizeof(AnalysisStats));

    // Note: symbol_table_reset doesn't exist, so we skip it
    // The symbol table will be reused with new scopes
}

// ============================================================================
// Builtin Registration
// ============================================================================

static Type* builtin_contract_return_type(TypeContext* tc, VJBuiltinContractReturnKind kind);

static const char* builtin_owner_module(const char* name) {
    if (!name || name[0] != '_') return nullptr;
    if (strcmp(name, "_getenv") == 0 || strcmp(name, "_setenv") == 0 ||
        strcmp(name, "_env_generation") == 0) return "std.env";
    if (strncmp(name, "_io_", 4) == 0) return "std.io";
    if (strncmp(name, "_math_", 6) == 0) return "std.math";
    if (strncmp(name, "_string_", 8) == 0) return "std.string";
    if (strncmp(name, "_array_", 7) == 0) return "std.array";
    if (strncmp(name, "_fs_", 4) == 0) return "std.fs";
    if (strncmp(name, "_path_", 6) == 0) return "std.path";
    if (strncmp(name, "_process_", 9) == 0) return "std.process";
    if (strncmp(name, "_args_", 6) == 0) return "std.args";
    if (strncmp(name, "_log_", 5) == 0) return "std.log";
    if (strncmp(name, "_bytes_", 7) == 0) return "std.bytes";
    if (strncmp(name, "_gc_", 4) == 0) return "std.gc";
    if (strncmp(name, "_reflect_", 9) == 0) return "std.reflect";
    if (strncmp(name, "_socket_", 8) == 0) return "std.socket";
    if (strncmp(name, "_host_", 6) == 0) return "std.host";
    if (strncmp(name, "_mailbox_", 9) == 0) return "std.mailbox";
    if (strncmp(name, "_time_", 6) == 0) return "std.time";
    if (strncmp(name, "_json_", 6) == 0) return "std.json";
    if (strncmp(name, "_regex_", 7) == 0) return "std.re";
    if (strncmp(name, "_crypto_", 8) == 0) return "std.crypto";
    if (strncmp(name, "_net_", 5) == 0) return "std.net";
    if (strncmp(name, "_markdown_", 10) == 0) return "std.markdown";
    if (strncmp(name, "_db_", 4) == 0) return "std.db";
    if (strcmp(name, "_call_fn") == 0 || strcmp(name, "_call_fn2") == 0 ||
        strcmp(name, "_call_fn2_direct") == 0 || strcmp(name, "_call_fn3_direct") == 0 ||
        strcmp(name, "_call_fn2_value") == 0 ||
        strcmp(name, "_request_scope_begin") == 0 ||
        strcmp(name, "_request_scope_end") == 0 ||
        strcmp(name, "_request_handler_scope_begin") == 0 ||
        strcmp(name, "_request_handler_scope_end") == 0 ||
        strcmp(name, "_middleware_continuation_begin") == 0 ||
        strcmp(name, "_middleware_next") == 0 ||
        strcmp(name, "_middleware_continuation_was_called") == 0 ||
        strcmp(name, "_middleware_continuation_end") == 0 ||
        strcmp(name, "_middleware_error_continuation_begin") == 0 ||
        strcmp(name, "_middleware_error_continuation_server_id") == 0 ||
        strcmp(name, "_middleware_error_continuation_conn_id") == 0 ||
        strcmp(name, "_middleware_error_continuation_end") == 0 ||
        strcmp(name, "_call_fn3") == 0 || strcmp(name, "_call_fn4") == 0 ||
        strcmp(name, "_call_handler") == 0 ||
        strcmp(name, "_handler_exists") == 0 || strncmp(name, "_dispatch_", 10) == 0) {
        return "std.dispatch";
    }
    // Event-loop natives before `_set_*` collections prefix (avoids stealing
    // names like a hypothetical `_set_timeout` under std.collections).
    if (strcmp(name, "_next_tick") == 0 || strcmp(name, "_queue_microtask") == 0 ||
        strncmp(name, "_event_loop_", 12) == 0) {
        return "std.eventLoop";
    }
    if (strncmp(name, "_map_", 5) == 0 || strncmp(name, "_set_", 5) == 0 ||
        strncmp(name, "_typed_map_", 11) == 0 || strncmp(name, "_typed_set_", 11) == 0 ||
        strncmp(name, "_vec_", 5) == 0) {
        return "std.collections";
    }
    if (strncmp(name, "_task_", 6) == 0) return "std.task";
    if (strncmp(name, "_promise_", 9) == 0) return "std.promise";
    return "@compiler.runtime";
}

/**
 * @brief Helper to register a single builtin function
 */
static void register_builtin_function(SemanticAnalyzer* analyzer, const char* name,
                                      Type* return_type, int arity,
                                      VJFunctionEffectMask effects =
                                          VJ_FUNCTION_EFFECT_UNKNOWN) {
    if (!analyzer || !analyzer->symbol_table || !name) {
        return;
    }

    SourceLocation const loc = source_location_create("<builtin>", 0, 0, 0);
    Symbol* sym = symbol_table_define(analyzer->symbol_table, name, SYMBOL_FUNCTION,
                                      SYMBOL_FLAG_BUILTIN | SYMBOL_FLAG_EXPORTED, loc);
    if (sym) {
        sym->module_path = builtin_owner_module(name);
        sym->function_effects = effects;
        // Create function type if we have type context
        if (analyzer->type_ctx && return_type) {
            // For variadic functions, we use a simple function type with any params
            // The VM handles the actual arity checking
            bool const is_variadic = (arity < 0);
            size_t const param_count = is_variadic ? 0 : (size_t)arity;
            std::vector<Type*> param_types(param_count, type_any(analyzer->type_ctx));
            Type* func_type = type_function(analyzer->type_ctx, param_types.data(), param_count,
                                            return_type, is_variadic);
            symbol_set_type(sym, func_type);
        }
        symbol_mark_initialized(sym);
    }
}

static void register_builtin_function_typed(SemanticAnalyzer* analyzer, const char* name,
                                            Type* return_type, Type** param_types,
                                            size_t param_count) {
    if (!analyzer || !analyzer->symbol_table || !analyzer->type_ctx || !name || !return_type) {
        return;
    }

    SourceLocation const loc = source_location_create("<builtin>", 0, 0, 0);
    Symbol* sym = symbol_table_define(analyzer->symbol_table, name, SYMBOL_FUNCTION,
                                      SYMBOL_FLAG_BUILTIN | SYMBOL_FLAG_EXPORTED, loc);
    if (!sym) {
        return;
    }
    sym->module_path = builtin_owner_module(name);
    Type* func_type =
        type_function(analyzer->type_ctx, param_types, param_count, return_type, false);
    symbol_set_type(sym, func_type);
    symbol_mark_initialized(sym);
}

// Task close is a compiler-private generic operation.  Keeping its public
// signature as Task<T> prevents the old any-shaped escape hatch while the
// checked CFG owns the actual TaskClose instruction and runtime semantics.
static bool register_builtin_task_close(SemanticAnalyzer* analyzer) {
    if (!analyzer || !analyzer->symbol_table || !analyzer->type_ctx) return false;
    TypeContext* tc = analyzer->type_ctx;
    Type* result = type_bool(tc);
    Type* variable = type_var_new(tc, "T");
    if (!result || !variable) return false;
    TypeParam parameter{.name = "T", .name_length = 1, .constraint = nullptr,
                        .default_type = nullptr, .ordinal = 0};
    Type* argument = type_task(tc, variable);
    Type* arguments[] = {argument};
    Type* signature = type_function_generic(tc, &parameter, 1, arguments, 1, result, false);
    if (!signature || !vj::semantic::bind_function_parameter_variables(*tc, *signature,
            std::span<Type* const>(&variable, 1))) return false;
    SourceLocation const loc = source_location_create("<builtin>", 0, 0, 0);
    Symbol* symbol = symbol_table_define(analyzer->symbol_table, "_task_close", SYMBOL_FUNCTION,
                                         SYMBOL_FLAG_BUILTIN | SYMBOL_FLAG_EXPORTED |
                                             SYMBOL_FLAG_COMPILER_PRIVATE, loc);
    if (!symbol) return false;
    symbol->module_path = "std.task";
    symbol_set_type(symbol, signature);
    symbol_mark_initialized(symbol);
    return true;
}

static bool register_builtin_task_is_ready(SemanticAnalyzer* analyzer) {
    if (!analyzer || !analyzer->symbol_table || !analyzer->type_ctx) return false;
    TypeContext* tc = analyzer->type_ctx;
    Type* result = type_bool(tc);
    Type* variable = type_var_new(tc, "T");
    if (!result || !variable) return false;
    TypeParam parameter{.name = "T", .name_length = 1, .constraint = nullptr,
                        .default_type = nullptr, .ordinal = 0};
    Type* argument = type_task(tc, variable);
    Type* arguments[] = {argument};
    Type* signature = type_function_generic(tc, &parameter, 1, arguments, 1, result, false);
    if (!signature || !vj::semantic::bind_function_parameter_variables(*tc, *signature,
            std::span<Type* const>(&variable, 1))) return false;
    SourceLocation const loc = source_location_create("<builtin>", 0, 0, 0);
    Symbol* symbol = symbol_table_define(analyzer->symbol_table, "_task_is_ready", SYMBOL_FUNCTION,
                                         SYMBOL_FLAG_BUILTIN | SYMBOL_FLAG_EXPORTED |
                                             SYMBOL_FLAG_COMPILER_PRIVATE, loc);
    if (!symbol) return false;
    symbol->module_path = "std.task";
    symbol_set_type(symbol, signature);
    symbol_mark_initialized(symbol);
    return true;
}

static bool register_builtin_event_loop_next_tick_enqueue(SemanticAnalyzer* analyzer) {
    if (!analyzer || !analyzer->symbol_table || !analyzer->type_ctx) return false;
    TypeContext* tc = analyzer->type_ctx;
    Type* callback_result = type_void(tc);
    Type* callback = type_function(tc, nullptr, 0, callback_result, false);
    Type* result = type_bool(tc);
    Type* parameters[] = {callback};
    Type* signature = type_function(tc, parameters, 1, result, false);
    if (!callback_result || !callback || !result || !signature) return false;
    SourceLocation const loc = source_location_create("<builtin>", 0, 0, 0);
    Symbol* symbol = symbol_table_define(analyzer->symbol_table, "_event_loop_next_tick_enqueue", SYMBOL_FUNCTION,
                                         SYMBOL_FLAG_BUILTIN | SYMBOL_FLAG_EXPORTED |
                                             SYMBOL_FLAG_COMPILER_PRIVATE, loc);
    if (!symbol) return false;
    symbol->module_path = "std.eventLoop";
    symbol_set_type(symbol, signature);
    symbol_mark_initialized(symbol);
    return true;
}

static bool register_builtin_event_loop_external_callback_enqueue(SemanticAnalyzer* analyzer) {
    if (!analyzer || !analyzer->symbol_table || !analyzer->type_ctx) return false;
    TypeContext* tc = analyzer->type_ctx;
    Type* callback_result = type_void(tc);
    Type* callback = type_function(tc, nullptr, 0, callback_result, false);
    Type* result = type_bool(tc);
    Type* parameters[] = {callback};
    Type* signature = type_function(tc, parameters, 1, result, false);
    if (!callback_result || !callback || !result || !signature) return false;
    SourceLocation const loc = source_location_create("<builtin>", 0, 0, 0);
    Symbol* symbol = symbol_table_define(analyzer->symbol_table, "_event_loop_external_callback_enqueue", SYMBOL_FUNCTION,
                                         SYMBOL_FLAG_BUILTIN | SYMBOL_FLAG_EXPORTED |
                                             SYMBOL_FLAG_COMPILER_PRIVATE, loc);
    if (!symbol) return false;
    symbol->module_path = "std.eventLoop";
    symbol_set_type(symbol, signature);
    symbol_mark_initialized(symbol);
    return true;
}

static bool register_builtin_event_loop_next_tick_await(SemanticAnalyzer* analyzer) {
    if (!analyzer || !analyzer->symbol_table || !analyzer->type_ctx) return false;
    TypeContext* tc = analyzer->type_ctx;
    Type* callback_result = type_void(tc);
    Type* callback = type_function(tc, nullptr, 0, callback_result, false);
    Type* task_result = type_task(tc, callback_result);
    Type* parameters[] = {callback};
    Type* signature = type_function(tc, parameters, 1, task_result, false);
    if (!callback_result || !callback || !task_result || !signature) return false;
    SourceLocation const loc = source_location_create("<builtin>", 0, 0, 0);
    Symbol* symbol = symbol_table_define(analyzer->symbol_table, "_event_loop_next_tick_await", SYMBOL_FUNCTION,
                                         SYMBOL_FLAG_BUILTIN | SYMBOL_FLAG_EXPORTED |
                                             SYMBOL_FLAG_COMPILER_PRIVATE, loc);
    if (!symbol) return false;
    symbol->module_path = "std.eventLoop";
    symbol_set_type(symbol, signature);
    symbol_mark_initialized(symbol);
    return true;
}

static Type* builtin_contract_param_type(TypeContext* tc, VJBuiltinContractParamKind kind) {
    switch (kind) {
        case VJ_BUILTIN_PARAM_ANY:
            return type_any(tc);
        case VJ_BUILTIN_PARAM_BOOL:
            return type_bool(tc);
        case VJ_BUILTIN_PARAM_INT:
            return type_int(tc);
        case VJ_BUILTIN_PARAM_FLOAT:
            return type_float(tc);
        case VJ_BUILTIN_PARAM_STRING:
            return type_string(tc);
        default:
            return type_error(tc);
    }
}

static void register_builtin_contract_function(SemanticAnalyzer* analyzer,
                                               const VJBuiltinContractSpec* spec) {
    if (!analyzer || !analyzer->symbol_table || !analyzer->type_ctx || !spec || !spec->name) {
        return;
    }

    SourceLocation const loc = source_location_create("<builtin>", 0, 0, 0);
    Symbol* sym = symbol_table_lookup(analyzer->symbol_table, spec->name);
    if (sym && (sym->kind != SYMBOL_FUNCTION || !(sym->flags & SYMBOL_FLAG_BUILTIN))) return;
    if (!sym) {
        sym = symbol_table_define(analyzer->symbol_table, spec->name, SYMBOL_FUNCTION,
                                  SYMBOL_FLAG_BUILTIN | SYMBOL_FLAG_EXPORTED, loc);
    }
    if (!sym) {
        return;
    }
    sym->module_path = builtin_owner_module(spec->name);

    Type* return_type = builtin_contract_return_type(analyzer->type_ctx, spec->return_kind);
    bool const is_variadic = spec->is_variadic;
    size_t const param_count = spec->param_count > 0 ? (size_t)spec->param_count : 0;
    std::vector<Type*> param_types;

    if (param_count > 0) {
        param_types.resize(param_count);

        for (size_t i = 0; i < param_count; ++i) {
            param_types[i] =
                builtin_contract_param_type(analyzer->type_ctx, spec->semantic_param_kinds[i]);
        }
    }

    Type* func_type =
        type_function(analyzer->type_ctx, param_types.data(), param_count, return_type, is_variadic);
    symbol_set_type(sym, func_type);
    sym->function_effects = spec->function_effects;
    symbol_mark_initialized(sym);
}


/**
 * @brief Helper to register a single builtin variable
 */

/**
 * @brief Helper to register a single builtin type
 */
static void register_builtin_type(SemanticAnalyzer* analyzer, const char* name, Type* type) {
    if (!analyzer || !analyzer->symbol_table || !name) {
        return;
    }

    SourceLocation const loc = source_location_create("<builtin>", 0, 0, 0);
    Symbol* sym = symbol_table_define(analyzer->symbol_table, name, SYMBOL_TYPE,
                                      SYMBOL_FLAG_BUILTIN | SYMBOL_FLAG_EXPORTED, loc);
    if (sym && type) {
        symbol_set_type(sym, type);
        symbol_mark_initialized(sym);
    }
}

static Type* create_builtin_generic_collection_type(SemanticAnalyzer* analyzer,
                                                    const char* name,
                                                    size_t type_param_count) {
    if (!analyzer || !analyzer->type_ctx || !name || type_param_count == 0) {
        return nullptr;
    }

    std::vector<TypeParam> params(type_param_count);

    static const char* const param_names[] = {"K", "V"};
    for (size_t i = 0; i < type_param_count; ++i) {
        params[i].name = param_names[i];
        params[i].name_length = strlen(param_names[i]);
    }

    return type_struct_generic(analyzer->type_ctx, name, strlen(name), nullptr, 0,
                               params.data(), type_param_count);
}

static Type* builtin_contract_return_type(TypeContext* tc, VJBuiltinContractReturnKind kind) {
    switch (kind) {
        case VJ_BUILTIN_RET_BOOL:
            return type_bool(tc);
        case VJ_BUILTIN_RET_INT:
            return type_int(tc);
        case VJ_BUILTIN_RET_STRING:
            return type_string(tc);
        case VJ_BUILTIN_RET_ANY:
            return type_any(tc);
        case VJ_BUILTIN_RET_OBJECT:
            return type_object(tc);
        case VJ_BUILTIN_RET_ANY_ARRAY:
            return type_array(tc, type_any(tc), -1);
        case VJ_BUILTIN_RET_STRING_ARRAY:
            return type_array(tc, type_string(tc), -1);
        default:
            return type_error(tc);
    }
}

#ifdef VJ_CPP_PRODUCT_EXECUTION
// Imported nominal identities and all source signatures must exist before host
// types are published. Bodies are checked only after this phase succeeds.
Type* resolve_compiler_host_nominal_type(VJModuleLoader* loader, VJCompilerHostType identity) {
    const auto* node = vj_compiler_host_type_node(identity);
    if (!loader || !node || (node->kind != VJCompilerHostTypeKind::Nominal && node->kind != VJCompilerHostTypeKind::Enum)) return nullptr;
    auto* owner = module_loader_get_semantic_ready_module(loader, node->owner_module);
    if (!owner || !owner->semantic_symbol_table) return nullptr;
    auto* exported = module_get_symbol(owner, node->nominal_name, strlen(node->nominal_name));
    if (!exported || !exported->is_type) return nullptr;
    auto* declaration = semantic_unwrap_export_decl(exported->declaration);
    if (!declaration || declaration->type != (node->kind == VJCompilerHostTypeKind::Enum ? DECL_ENUM : DECL_STRUCT)) return nullptr;
    auto* symbol = symbol_table_lookup(static_cast<SymbolTable*>(owner->semantic_symbol_table),
        node->nominal_name);
    Type* type = symbol ? type_resolve(symbol->type) : nullptr;
    auto* nominal = type ? vj::TypeView(type).as_struct() : nullptr;
    if (!nominal || !nominal->defining_module_path || !owner->resolved_path ||
        strcmp(nominal->defining_module_path, owner->resolved_path) != 0 ||
        !nominal->has_declaration_offset || nominal->declaration_offset != declaration->location.offset ||
        nominal->name_length != strlen(node->nominal_name) ||
        memcmp(nominal->name, node->nominal_name, nominal->name_length) != 0) return nullptr;
    return type;
}

// A publication owns one resolved graph. Host descriptors contain no inference
// variables; imported nominal nodes retain their checked declaration identity.
// The owner cannot outlive the analyzer arena or cross a module checking phase.
class CompilerHostTypeResolver final {
public:
    explicit CompilerHostTypeResolver(SemanticAnalyzer* analyzer) : analyzer_(analyzer) {}

    Type* resolve(VJCompilerHostType identity) {
        auto* analyzer = analyzer_;
        auto& resolved = resolved_;
        if (!analyzer || !analyzer->type_ctx) return nullptr;
        const auto resolve = [&](const auto& self, VJCompilerHostType current) -> Type* {
            const auto* node = vj_compiler_host_type_node(current);
            if (!node) return nullptr;
            const auto index = static_cast<std::uint32_t>(current) - 1;
            if (resolved[index]) return resolved[index];
            Type* result = nullptr;
            switch (node->kind) {
            case VJCompilerHostTypeKind::String: result = type_string(analyzer->type_ctx); break;
            case VJCompilerHostTypeKind::Any: result = type_any(analyzer->type_ctx); break;
            case VJCompilerHostTypeKind::Object: result = type_object(analyzer->type_ctx); break;
            case VJCompilerHostTypeKind::Bool: result = type_bool(analyzer->type_ctx); break;
            case VJCompilerHostTypeKind::Void: result = type_void(analyzer->type_ctx); break;
            case VJCompilerHostTypeKind::Int: result = type_int(analyzer->type_ctx); break;
            case VJCompilerHostTypeKind::Float: result = type_float(analyzer->type_ctx); break;
            case VJCompilerHostTypeKind::Bytes: result = analyzer->type_ctx->type_bytes; break;
            case VJCompilerHostTypeKind::Array:
            case VJCompilerHostTypeKind::Nullable:
            case VJCompilerHostTypeKind::Task: {
                Type* inner = self(self, node->child);
                if (!inner) return nullptr;
                if (node->kind == VJCompilerHostTypeKind::Array)
                    result = type_array(analyzer->type_ctx, inner, -1);
                else if (node->kind == VJCompilerHostTypeKind::Nullable)
                    result = type_nullable(analyzer->type_ctx, inner);
                else result = type_task(analyzer->type_ctx, inner);
                break;
            }
            case VJCompilerHostTypeKind::Function: {
                Type* returned = self(self, node->child);
                if (!returned) return nullptr;
                std::vector<Type*> parameters;
                parameters.reserve(node->parameters.size());
                for (const auto parameter : node->parameters) {
                    Type* type = self(self, parameter);
                    if (!type) return nullptr;
                    parameters.push_back(type);
                }
                result = type_function(analyzer->type_ctx, parameters.data(),
                    parameters.size(), returned, false);
                break;
            }
            case VJCompilerHostTypeKind::Nominal:
            case VJCompilerHostTypeKind::Enum:
                result = resolve_compiler_host_nominal_type(
                    static_cast<VJModuleLoader*>(analyzer->module_loader), current);
                break;
            }
            resolved[index] = result;
            return result;
        };
        return resolve(resolve, identity);
    }

private:
    SemanticAnalyzer* analyzer_;
    std::array<Type*, std::size(vj_compiler_host_type_nodes)> resolved_{};
};

class CompilerHostDeclarationPublisher final {
public:
    explicit CompilerHostDeclarationPublisher(SemanticAnalyzer* analyzer)
        : analyzer_(analyzer), types_(analyzer) {}

    bool publish(const VJCompilerHostContract& declaration, const char* source_owner) {
        for (const auto dependency : declaration.required_nominals) {
            if (types_.resolve(dependency)) continue;
            semantic_add_error(analyzer_, SEMANTIC_ERR_UNDEFINED_TYPE, SEMANTIC_SEVERITY_ERROR,
                "Compiler host dependency requires a canonical checked declaration", 0, 0);
            return false;
        }
        // Source declarations and explicit imports keep their lexical ownership.
        if (symbol_table_lookup(analyzer_->symbol_table, declaration.name)) return true;
        params_.clear();
        params_.reserve(declaration.parameters.size());
        for (const auto parameter : declaration.parameters)
            params_.push_back(types_.resolve(parameter));
        Type* returned = types_.resolve(declaration.result);
        if (!returned || std::find(params_.begin(), params_.end(), nullptr) != params_.end()) {
            semantic_add_error(analyzer_, SEMANTIC_ERR_UNDEFINED_TYPE, SEMANTIC_SEVERITY_ERROR,
                "Compiler host contract requires finalized canonical types", 0, 0);
            return false;
        }
        register_builtin_function_typed(analyzer_, declaration.name,
            returned, params_.data(), declaration.arity);
        Symbol* symbol = symbol_table_lookup(analyzer_->symbol_table, declaration.name);
        if (!symbol || !symbol->type || !symbol_has_flags(symbol, SYMBOL_FLAG_BUILTIN)) {
            semantic_add_error(analyzer_, SEMANTIC_ERR_INTERNAL, SEMANTIC_SEVERITY_ERROR,
                "Compiler host declaration publication failed", 0, 0);
            return false;
        }
        symbol->compiler_host_identity = static_cast<uint32_t>(declaration.identity);
        symbol->module_path = source_owner;
        if (!analyzer_->declarations.publish_compiler_host(symbol)) {
            semantic_add_error(analyzer_, SEMANTIC_ERR_INTERNAL, SEMANTIC_SEVERITY_ERROR,
                "Compiler host binding publication conflicts with its checked owner", 0, 0);
            return false;
        }
        return true;
    }

private:
    SemanticAnalyzer* analyzer_;
    CompilerHostTypeResolver types_;
    std::vector<Type*> params_;
};

static bool semantic_publish_core_prelude(SemanticAnalyzer* analyzer) {
    CompilerHostDeclarationPublisher publisher(analyzer);
    for (const auto& declaration : vj_compiler_host_contracts()) {
        if (declaration.publication != VJCompilerHostPublication::CorePrelude) continue;
        // Core globals have no source module. Their contract identity, not a
        // legacy name or manually restated signature, authorizes execution.
        if (!publisher.publish(declaration, nullptr)) return false;
    }
    return register_builtin_task_close(analyzer) && register_builtin_task_is_ready(analyzer) &&
        register_builtin_event_loop_next_tick_enqueue(analyzer) &&
        register_builtin_event_loop_external_callback_enqueue(analyzer) &&
        register_builtin_event_loop_next_tick_await(analyzer);
}

static bool semantic_publish_compiler_hosts(SemanticAnalyzer* analyzer) {
    CompilerHostDeclarationPublisher publisher(analyzer);
    for (const auto& declaration : vj_compiler_host_contracts()) {
        if (declaration.publication != VJCompilerHostPublication::SourceIntrinsic) continue;
        const char* source_owner = vj_compiler_host_source_owner(declaration.module);
        if (!source_owner) {
            semantic_add_error(analyzer, SEMANTIC_ERR_INTERNAL, SEMANTIC_SEVERITY_ERROR,
                "Compiler host capability has no declared source owner", 0, 0);
            return false;
        }
        const auto ready = [analyzer](const char* owner) {
            auto* loader = static_cast<VJModuleLoader*>(analyzer->module_loader);
            return loader && module_loader_get_semantic_ready_module(loader, owner);
        };
        if (!vj_compiler_host_type_available(declaration.result, ready) ||
            std::any_of(declaration.parameters.begin(), declaration.parameters.end(),
                [&](auto type) { return !vj_compiler_host_type_available(type, ready); }) ||
            std::any_of(declaration.required_nominals.begin(), declaration.required_nominals.end(),
                [&](auto type) { return !vj_compiler_host_type_available(type, ready); })) continue;
        if (!publisher.publish(declaration, source_owner)) return false;
    }
    return true;
}

#endif

bool semantic_publish_compiler_host_contracts(SemanticAnalyzer* analyzer) {
#ifdef VJ_CPP_PRODUCT_EXECUTION
    return semantic_publish_compiler_hosts(analyzer);
#else
    (void)analyzer;
    return true;
#endif
}

bool semantic_register_builtins(SemanticAnalyzer* analyzer) { // NOLINT(readability-function-size): builtin registration is one exhaustive semantic environment pass.
    if (!analyzer || !analyzer->type_ctx) {
        return false;
    }

    TypeContext* tc = analyzer->type_ctx;

    // Get primitive types from type context
    Type* void_type = type_void(tc);
    Type* int_type = type_int(tc);
    Type* float_type = type_float(tc);
    Type* bool_type = type_bool(tc);
    Type* string_type = type_string(tc);
    Type* any_type = type_any(tc);
    Type* object_type = type_object(tc);

    // Register builtin types
    register_builtin_type(analyzer, "int", int_type);
    register_builtin_type(analyzer, "float", float_type);
    register_builtin_type(analyzer, "bool", bool_type);
    register_builtin_type(analyzer, "string", string_type);
#ifdef VJ_CPP_PRODUCT_EXECUTION
    register_builtin_type(analyzer, "Bytes", analyzer->type_ctx->type_bytes);
#endif
    register_builtin_type(analyzer, "void", void_type);
    register_builtin_type(analyzer, "any", any_type);
    register_builtin_type(analyzer, "object", object_type);

    // Typed collection names are semantic generic types. Their runtime
    // operations are registered separately; keeping the type entry here
    // prevents Map<K,V>/Set<T> from degrading to an untyped integer handle.
    Type* map_type = create_builtin_generic_collection_type(analyzer, "Map", 2);
    Type* set_type = create_builtin_generic_collection_type(analyzer, "Set", 1);
    register_builtin_type(analyzer, "Map", map_type);
    register_builtin_type(analyzer, "Set", set_type);

#ifdef VJ_CPP_PRODUCT_EXECUTION
    if (!semantic_publish_core_prelude(analyzer)) return false;
    const char* stdlib_root = analyzer->canonical_stdlib_path;
    const char* source_path = analyzer->source_path;
    bool trusted_stdlib_source = false;
    if (stdlib_root && source_path) {
        const std::string_view root(stdlib_root);
        const std::string_view source(source_path);
        trusted_stdlib_source = source.size() > root.size() &&
            source.starts_with(root) && source[root.size()] == '/';
    }
    if (!trusted_stdlib_source && source_path) {
        const std::string_view source(source_path);
        trusted_stdlib_source = source.rfind("/engine/vj/cpp/std/") != std::string_view::npos ||
                                source.rfind("/engine/vj/cpp/product/std/") != std::string_view::npos ||
                                source.rfind("/stdlib/std/") != std::string_view::npos;
    }
    if (!trusted_stdlib_source) return true;
    // The C++ stdlib still implements part of its API through private legacy
    // runtime calls. Register those declarations only in source analyzers
    // beneath the configured stdlib root; application modules use the checked
    // compiler-host prelude above.
#endif
    // Legacy builtin signatures remain available to their owning stdlib
    // analyzers while product application modules stay on checked contracts.
    register_builtin_function(analyzer, "print", void_type, -1);
    register_builtin_function(analyzer, "println", void_type, -1);
    register_builtin_function(analyzer, "eprint", void_type, -1);
    register_builtin_function(analyzer, "eprintln", void_type, -1);
    register_builtin_function(analyzer, "flush", void_type, 0);
    register_builtin_function(analyzer, "clear", void_type, 0);
    register_builtin_function(analyzer, "readln", string_type, 0);
    register_builtin_function(analyzer, "assert", void_type, -1);
    register_builtin_function(analyzer, "clock", float_type, 0);
    register_builtin_function(analyzer, "type", string_type, 1);
    register_builtin_function(analyzer, "len", int_type, 1);
    register_builtin_function(analyzer, "push", any_type, 2);
    register_builtin_function(analyzer, "pop", any_type, 1);
    register_builtin_function(analyzer, "array", any_type, 1);
    register_builtin_function(analyzer, "str", string_type, 1);
    register_builtin_function(analyzer, "map_new", int_type, 0);
    register_builtin_function(analyzer, "map_set", bool_type, 3);
    register_builtin_function(analyzer, "map_get", string_type, 2);
    register_builtin_function(analyzer, "map_has", bool_type, 2);
    register_builtin_function(analyzer, "map_remove", bool_type, 2);
    register_builtin_function(analyzer, "map_size", int_type, 1);
    register_builtin_function(analyzer, "map_keys", string_type, 1);
    register_builtin_function(analyzer, "map_values", string_type, 1);
    register_builtin_function(analyzer, "map_clear", bool_type, 1);
    register_builtin_function(analyzer, "map_free", bool_type, 1);
    register_builtin_function(analyzer, "set_new", int_type, 0);
    register_builtin_function(analyzer, "set_add", bool_type, 2);
    register_builtin_function(analyzer, "set_has", bool_type, 2);
    register_builtin_function(analyzer, "set_remove", bool_type, 2);
    register_builtin_function(analyzer, "set_size", int_type, 1);
    register_builtin_function(analyzer, "set_values", string_type, 1);
    register_builtin_function(analyzer, "set_clear", bool_type, 1);
    register_builtin_function(analyzer, "set_free", bool_type, 1);
    register_builtin_function(analyzer, "vec_new", int_type, 0);
    register_builtin_function(analyzer, "vec_push", bool_type, 2);
    register_builtin_function(analyzer, "vec_pop", string_type, 1);
    register_builtin_function(analyzer, "vec_get", string_type, 2);
    register_builtin_function(analyzer, "vec_set", bool_type, 3);
    register_builtin_function(analyzer, "vec_size", int_type, 1);
    register_builtin_function(analyzer, "vec_remove", bool_type, 2);
    register_builtin_function(analyzer, "vec_clear", bool_type, 1);
    register_builtin_function(analyzer, "vec_contains", bool_type, 2);
    register_builtin_function(analyzer, "vec_capacity", int_type, 1);
    register_builtin_function(analyzer, "vec_free", bool_type, 1);

    // The legacy VM owns these declarations. C++ host capabilities are published
    // separately from checked intrinsic contracts after nominal dependencies exist.
    // Typed collection primitives preserve arbitrary VJ values. The public
    // std.collections wrappers provide the readable camelCase API.
    register_builtin_function(analyzer, "_typed_map_new", int_type, 0);
    register_builtin_function(analyzer, "_typed_map_set", bool_type, 3);
    register_builtin_function(analyzer, "_typed_map_get", any_type, 2);
    register_builtin_function(analyzer, "_typed_map_has", bool_type, 2);
    register_builtin_function(analyzer, "_typed_map_remove", bool_type, 2);
    register_builtin_function(analyzer, "_typed_map_size", int_type, 1);
    register_builtin_function(analyzer, "_typed_map_keys", type_array(analyzer->type_ctx, any_type, -1), 1);
    register_builtin_function(analyzer, "_typed_map_values", type_array(analyzer->type_ctx, any_type, -1), 1);
    register_builtin_function(analyzer, "_typed_map_entries", type_array(analyzer->type_ctx, any_type, -1), 1);
    register_builtin_function(analyzer, "_typed_map_clear", bool_type, 1);
    register_builtin_function(analyzer, "_typed_map_free", bool_type, 1);
    register_builtin_function(analyzer, "_typed_map_equal", bool_type, 2);
    register_builtin_function(analyzer, "_typed_set_new", int_type, 0);
    register_builtin_function(analyzer, "_typed_set_add", bool_type, 2);
    register_builtin_function(analyzer, "_typed_set_has", bool_type, 2);
    register_builtin_function(analyzer, "_typed_set_remove", bool_type, 2);
    register_builtin_function(analyzer, "_typed_set_size", int_type, 1);
    register_builtin_function(analyzer, "_typed_set_values", type_array(analyzer->type_ctx, any_type, -1), 1);
    register_builtin_function(analyzer, "_typed_set_clear", bool_type, 1);
    register_builtin_function(analyzer, "_typed_set_free", bool_type, 1);
    register_builtin_function(analyzer, "_typed_set_equal", bool_type, 2);

    register_builtin_function(analyzer, "_getenv", string_type, 1);
    register_builtin_function(analyzer, "_setenv", bool_type, 2);
    register_builtin_function(analyzer, "_env_generation", int_type, 0);



    // I/O functions (variadic: -1)

    // I/O functions (std.io module - _io_ prefixed for module calls)
    register_builtin_function(analyzer, "_io_print", void_type, -1);
    register_builtin_function(analyzer, "_io_println", void_type, -1);
    register_builtin_function(analyzer, "_io_eprint", void_type, -1);
    register_builtin_function(analyzer, "_io_eprintln", void_type, -1);
    register_builtin_function(analyzer, "_io_flush", void_type, 0);
    register_builtin_function(analyzer, "_io_clear", void_type, 0);
    register_builtin_function(analyzer, "_io_readln", string_type, 0);

    // Testing & Debugging functions

    // System functions

    // Reflection functions

    // Array functions

    // Conversion functions

    // Math functions (std.math - _math_ prefixed for module calls)
    register_builtin_function(analyzer, "_math_sin", float_type, 1);
    register_builtin_function(analyzer, "_math_cos", float_type, 1);
    register_builtin_function(analyzer, "_math_tan", float_type, 1);
    register_builtin_function(analyzer, "_math_sqrt", float_type, 1);
    register_builtin_function(analyzer, "_math_pow", float_type, 2);
    register_builtin_function(analyzer, "_math_abs", float_type, 1);
    register_builtin_function(analyzer, "_math_abs_int", int_type, 1);
    register_builtin_function(analyzer, "_math_floor", float_type, 1);
    register_builtin_function(analyzer, "_math_ceil", float_type, 1);
    register_builtin_function(analyzer, "_math_round", float_type, 1);
    register_builtin_function(analyzer, "_math_min", float_type, -1);
    register_builtin_function(analyzer, "_math_max", float_type, -1);
    register_builtin_function(analyzer, "_math_ln", float_type, 1);
    register_builtin_function(analyzer, "_math_log10", float_type, 1);
    register_builtin_function(analyzer, "_math_log2", float_type, 1);
    register_builtin_function(analyzer, "_math_exp", float_type, 1);
    register_builtin_function(analyzer, "_math_atan", float_type, 1);
    register_builtin_function(analyzer, "_math_asin", float_type, 1);
    register_builtin_function(analyzer, "_math_acos", float_type, 1);
    register_builtin_function(analyzer, "_math_seed", bool_type, 1);
    register_builtin_function(analyzer, "_math_random", float_type, 0);
    register_builtin_function(analyzer, "_math_random_int", int_type, 2);

    // String functions (std.string - _string_ prefixed for module calls)
    Type* string_length_params[] = {string_type};
    register_builtin_function_typed(analyzer, "_string_len", int_type, string_length_params, 1);
    if (Symbol* string_length = symbol_table_lookup(analyzer->symbol_table, "_string_len")) {
        string_length->compiler_host_identity = static_cast<uint32_t>(
            VJCompilerHostIdentity::StringHostScalarLength);
    }
    Type* integer_string_params[] = {int_type};
    register_builtin_function_typed(analyzer, "_string_str", string_type, integer_string_params, 1);
    if (Symbol* integer_string = symbol_table_lookup(analyzer->symbol_table, "_string_str")) {
        integer_string->compiler_host_identity = static_cast<uint32_t>(
            VJCompilerHostIdentity::StringIntegerToString);
    }
    Type* float_string_params[] = {float_type};
    register_builtin_function_typed(analyzer, "_string_str_float", string_type, float_string_params, 1);
    if (Symbol* float_string = symbol_table_lookup(analyzer->symbol_table, "_string_str_float")) {
        float_string->compiler_host_identity = static_cast<uint32_t>(
            VJCompilerHostIdentity::StringFloatToString);
    }
    register_builtin_function(analyzer, "_string_concat", string_type, 2);
    register_builtin_function(analyzer, "_string_substring", string_type, 3);
    register_builtin_function(analyzer, "_string_index_of", int_type, 2);
    register_builtin_function(analyzer, "_string_replace", string_type, 3);
    register_builtin_function(analyzer, "_string_to_upper", string_type, 1);
    register_builtin_function(analyzer, "_string_to_lower", string_type, 1);
    register_builtin_function(analyzer, "_string_normalize", string_type, 2);
    register_builtin_function(analyzer, "_string_trim", string_type, 1);
    register_builtin_function(analyzer, "_string_split", any_type, 2);
    register_builtin_function(analyzer, "_string_starts_with", bool_type, 2);
    register_builtin_function(analyzer, "_string_ends_with", bool_type, 2);
    register_builtin_function(analyzer, "_string_contains", bool_type, 2);
    for (size_t i = 0; i < vj_string_builtin_contract_count; ++i) {
        const VJBuiltinContractSpec* spec = &vj_string_builtin_contracts[i];
        register_builtin_contract_function(analyzer, spec);
    }
    Type* string_parts_param[] = {type_array(analyzer->type_ctx, string_type, -1)};
    if (Symbol* string_concat_parts = symbol_table_lookup(analyzer->symbol_table,
            "_string_concat_parts")) {
        Type* signature = type_function(analyzer->type_ctx, string_parts_param, 1,
                                        string_type, false);
        symbol_set_type(string_concat_parts, signature);
    }
    const std::pair<const char*, VJCompilerHostIdentity> checked_string_hosts[] = {
        {"_string_concat", VJCompilerHostIdentity::StringHostConcat},
        {"_string_callable_name", VJCompilerHostIdentity::StringCallableName},
        {"_string_concat_parts", VJCompilerHostIdentity::StringHostConcatParts},
        {"_string_normalize", VJCompilerHostIdentity::StringHostNormalize},
        {"_string_substring", VJCompilerHostIdentity::StringHostSliceScalars},
        {"_string_index_of", VJCompilerHostIdentity::StringHostIndexOf},
        {"_string_replace", VJCompilerHostIdentity::StringHostReplace},
        {"_string_to_upper", VJCompilerHostIdentity::StringHostToUpper},
        {"_string_to_lower", VJCompilerHostIdentity::StringHostToLower},
        {"_string_trim", VJCompilerHostIdentity::StringHostTrim},
        {"_string_split", VJCompilerHostIdentity::StringHostSplit},
        {"_string_starts_with", VJCompilerHostIdentity::StringHostStartsWith},
        {"_string_ends_with", VJCompilerHostIdentity::StringHostEndsWith},
        {"_string_contains", VJCompilerHostIdentity::StringHostContains},
    };
    for (const auto& [name, identity] : checked_string_hosts) {
        if (Symbol* symbol = symbol_table_lookup(analyzer->symbol_table, name))
            symbol->compiler_host_identity = static_cast<uint32_t>(identity);
    }

    // Array functions (std.array - _array_ prefixed for module calls)
    register_builtin_function(analyzer, "_array_len", int_type, 1);
    register_builtin_function(analyzer, "_array_new", type_array(analyzer->type_ctx, any_type, -1),
                              0);
    register_builtin_function(analyzer, "_array_reserve", any_type, 2);
    register_builtin_function(analyzer, "_array_push", any_type, 2);
    register_builtin_function(analyzer, "_array_concat", any_type, 2);
    register_builtin_function(analyzer, "_array_pop", any_type, 1);
    register_builtin_function(analyzer, "_array_get", any_type, 2);
    register_builtin_function(analyzer, "_array_get_at", any_type, 2);
    register_builtin_function(analyzer, "_array_set", any_type, 3);
    register_builtin_function(analyzer, "_array_contains", bool_type, 2);
    register_builtin_function(analyzer, "_array_reverse", any_type, 1);
    register_builtin_function(analyzer, "_array_sort", any_type, 1);

    // File System functions (std.fs)
    for (size_t i = 0; i < vj_fs_builtin_contract_count; ++i) {
        const VJBuiltinContractSpec* spec = &vj_fs_builtin_contracts[i];
        register_builtin_contract_function(analyzer, spec);
    }

    // Lexical path functions (std.path)
    for (size_t i = 0; i < vj_path_builtin_contract_count; ++i) {
        const VJBuiltinContractSpec* spec = &vj_path_builtin_contracts[i];
        register_builtin_contract_function(analyzer, spec);
    }

    // Process functions (std.process)
    for (size_t i = 0; i < vj_process_builtin_contract_count; ++i) {
        const VJBuiltinContractSpec* spec = &vj_process_builtin_contracts[i];
        register_builtin_contract_function(analyzer, spec);
    }

    // Argv snapshot (std.args)
#ifndef VJ_CPP_PRODUCT_EXECUTION
    for (size_t i = 0; i < vj_args_builtin_contract_count; ++i) {
        const VJBuiltinContractSpec* spec = &vj_args_builtin_contracts[i];
        register_builtin_contract_function(analyzer, spec);
    }
#endif

    // Structured logging bridge (std.log)
    for (size_t i = 0; i < vj_log_builtin_contract_count; ++i) {
        const VJBuiltinContractSpec* spec = &vj_log_builtin_contracts[i];
        register_builtin_contract_function(analyzer, spec);
    }

    // Binary bytes (std.bytes)
    for (size_t i = 0; i < vj_bytes_builtin_contract_count; ++i) {
        const VJBuiltinContractSpec* spec = &vj_bytes_builtin_contracts[i];
        register_builtin_contract_function(analyzer, spec);
    }

    // Read-only runtime introspection (std.reflect), including public
    // function-signature descriptors and the L3 callable authorization gate.
    for (size_t i = 0; i < vj_reflect_builtin_contract_count; ++i) {
        const VJBuiltinContractSpec* spec = &vj_reflect_builtin_contracts[i];
        register_builtin_contract_function(analyzer, spec);
    }

    // Socket functions (std.socket)
    for (size_t i = 0; i < vj_socket_builtin_contract_count; ++i) {
        const VJBuiltinContractSpec* spec = &vj_socket_builtin_contracts[i];
        register_builtin_contract_function(analyzer, spec);
    }

    // Host functions (std.host / raylib Phase A)
    for (size_t i = 0; i < vj_host_builtin_contract_count; ++i) {
        const VJBuiltinContractSpec* spec = &vj_host_builtin_contracts[i];
        register_builtin_contract_function(analyzer, spec);
    }

    // Mailbox functions (std.mailbox Phase A API shape; CAF Phase B)
    for (size_t i = 0; i < vj_mailbox_builtin_contract_count; ++i) {
        const VJBuiltinContractSpec* spec = &vj_mailbox_builtin_contracts[i];
        register_builtin_contract_function(analyzer, spec);
    }

    // Time functions (std.time)
    register_builtin_function(analyzer, "_time_now", int_type, 0);
    register_builtin_function(analyzer, "_time_nowMs", float_type, 0);
    register_builtin_function(analyzer, "_time_epoch", int_type, 0);
    for (size_t i = 0; i < vj_time_builtin_contract_count; ++i) {
        const VJBuiltinContractSpec* spec = &vj_time_builtin_contracts[i];
        register_builtin_contract_function(analyzer, spec);
    }
    register_builtin_function(analyzer, "_time_format", string_type, 2);
    register_builtin_function(analyzer, "_time_parse", int_type, 2);
    register_builtin_function(analyzer, "_time_format_utc", string_type, 2);
    register_builtin_function(analyzer, "_time_parse_utc", int_type, 2);
    register_builtin_function(analyzer, "_time_year", int_type, 0);
    register_builtin_function(analyzer, "_time_month", int_type, 0);
    register_builtin_function(analyzer, "_time_day", int_type, 0);
    register_builtin_function(analyzer, "_time_hour", int_type, 0);
    register_builtin_function(analyzer, "_time_minute", int_type, 0);
    register_builtin_function(analyzer, "_time_second", int_type, 0);

    // JSON functions (std.json runtime surface)
    for (size_t i = 0; i < vj_json_builtin_contract_count; ++i) {
        const VJBuiltinContractSpec* spec = &vj_json_builtin_contracts[i];
        register_builtin_contract_function(analyzer, spec);
        if (!spec->name) continue;
        for (const auto& host : vj_compiler_host_contracts()) {
            if (host.module != vj_json_host_module ||
                (strcmp(host.name, spec->name) != 0 &&
                 (!host.source_alias || strcmp(host.source_alias, spec->name) != 0))) continue;
            if (Symbol* symbol = symbol_table_lookup(analyzer->symbol_table, spec->name))
                symbol->compiler_host_identity = static_cast<std::uint32_t>(host.identity);
            break;
        }
    }

    // Regex functions (std.re)
    register_builtin_function(analyzer, "_regex_new", int_type, -1);
    register_builtin_function(analyzer, "_regex_test", bool_type, 2);
    register_builtin_function(analyzer, "_regex_free", bool_type, 1);
    register_builtin_function(analyzer, "_regex_match", string_type, 2);
    register_builtin_function(analyzer, "_regex_find_all", any_type, 2);
    register_builtin_function(analyzer, "_regex_replace", string_type, 3);
    register_builtin_function(analyzer, "_regex_replace_all", string_type, 3);
    register_builtin_function(analyzer, "_regex_split", any_type, 2);

    // Crypto functions (std.crypto)
    register_builtin_function(analyzer, "_crypto_sha256_hex", string_type, 1);
    register_builtin_function(analyzer, "_crypto_ed25519_keypair", string_type, 0);
    register_builtin_function(analyzer, "_crypto_jwt_sign_eddsa", string_type, -1);
    register_builtin_function(analyzer, "_crypto_jwt_header_kid", string_type, 1);
    register_builtin_function(analyzer, "_crypto_jwt_payload_json", string_type, 1);
    register_builtin_function(analyzer, "_crypto_jwt_verify_eddsa", bool_type, 2);
    register_builtin_function(analyzer, "_crypto_jwt_validate_eddsa", int_type, -1);
    register_builtin_function(analyzer, "_crypto_jwt_verify_hs256", bool_type, 2);
    register_builtin_function(analyzer, "_crypto_jwt_verify_hs384", bool_type, 2);
    register_builtin_function(analyzer, "_crypto_jwt_verify_hs512", bool_type, 2);
    register_builtin_function(analyzer, "_crypto_jwt_verify_rs256", bool_type, 2);
    register_builtin_function(analyzer, "_crypto_jwt_sign_rs256", string_type, -1);
    register_builtin_function(analyzer, "_crypto_rsa_oaep_encrypt", string_type, -1);
    register_builtin_function(analyzer, "_crypto_rsa_oaep_decrypt", string_type, -1);
    register_builtin_function(analyzer, "_crypto_rsa_oaep_sha1_encrypt", string_type, -1);
    register_builtin_function(analyzer, "_crypto_rsa_oaep_sha1_decrypt", string_type, -1);
    register_builtin_function(analyzer, "_crypto_rsa_pkcs1_encrypt", string_type, 2);
    register_builtin_function(analyzer, "_crypto_rsa_pkcs1_decrypt", string_type, 3);
    register_builtin_function(analyzer, "_crypto_bcrypt_hash", string_type, 2);
    register_builtin_function(analyzer, "_crypto_bcrypt_verify", bool_type, 2);
    register_builtin_function(analyzer, "_crypto_nanoid", string_type, 0);
    register_builtin_function(analyzer, "_crypto_uuid", string_type, 0);
    register_builtin_function(analyzer, "_crypto_random_bytes", any_type, 1);

    // Network / Express request-state builtins share one contract table so
    // native worker-loop additions, including HTTP timeout entrypoints and
    // request-frame parameter accessors, are
    // rebuilt with the semantic registry.
    // stdlib wrappers and semantic registration cannot silently drift apart.
    for (size_t i = 0; i < vj_net_http_builtin_contract_count; ++i) {
        const VJBuiltinContractSpec* spec = &vj_net_http_builtin_contracts[i];
        register_builtin_contract_function(analyzer, spec);
    }

    // Markdown functions (std.markdown module)
    register_builtin_function(analyzer, "_markdown_render_html", string_type, 1);

    // Database functions (std.db module)
    register_builtin_function(analyzer, "_db_connect", int_type, 1);
    register_builtin_function(analyzer, "_db_connect_checked", int_type, 1);
    register_builtin_function(analyzer, "_db_exec_checked", int_type, 2);
    register_builtin_function(analyzer, "_db_exec_params_checked", int_type, 3);
    register_builtin_function(analyzer, "_db_query_checked", int_type, 2);
    {
        Type* db_checked_params_types[] = {int_type, string_type, any_type};
        register_builtin_function_typed(analyzer, "_db_query_params_checked", int_type,
                                        db_checked_params_types, 3);
    }
    register_builtin_function(analyzer, "_db_close", bool_type, 1);
    register_builtin_function(analyzer, "_db_error", string_type, 1);
    register_builtin_function(analyzer, "_db_version", string_type, 1);
    register_builtin_function(analyzer, "_db_exec", int_type, 2);
    register_builtin_function(analyzer, "_db_query", int_type, 2);
    register_builtin_function(analyzer, "_db_query_async", any_type, 2,
                              VJ_FUNCTION_EFFECT_ASYNC);
    register_builtin_function(analyzer, "_db_query_url_async", any_type, 2,
                              VJ_FUNCTION_EFFECT_ASYNC);
    {
        Type* db_url_params_types[] = {string_type, string_type, any_type};
        register_builtin_function_typed(analyzer, "_db_query_url_params_async", any_type,
                                        db_url_params_types, 3);
        Symbol* url_params = symbol_table_lookup(
            analyzer->symbol_table, "_db_query_url_params_async");
        if (url_params) url_params->function_effects = VJ_FUNCTION_EFFECT_ASYNC;
    }
    {
        Type* db_url_pair_types[] = {string_type, string_type, int_type, int_type};
        register_builtin_function_typed(analyzer,
                                        "_db_query_url_params_i64_pair_async",
                                        any_type, db_url_pair_types, 4);
        Symbol* db_url_pair = symbol_table_lookup(
            analyzer->symbol_table, "_db_query_url_params_i64_pair_async");
        if (db_url_pair) db_url_pair->function_effects = VJ_FUNCTION_EFFECT_ASYNC;
    }
    {
        Type* db_async_params_types[] = {int_type, string_type, any_type};
        register_builtin_function_typed(analyzer, "_db_query_params_async", any_type,
                                        db_async_params_types, 3);
        Symbol* async_params = symbol_table_lookup(
            analyzer->symbol_table, "_db_query_params_async");
        if (async_params) async_params->function_effects = VJ_FUNCTION_EFFECT_ASYNC;
    }
    {
        Type* db_async_i64_pair_types[] = {int_type, string_type, int_type, int_type};
        register_builtin_function_typed(analyzer, "_db_query_params_i64_pair_async", any_type,
                                        db_async_i64_pair_types, 4);
        Symbol* async_pair = symbol_table_lookup(
            analyzer->symbol_table, "_db_query_params_i64_pair_async");
        if (async_pair) async_pair->function_effects = VJ_FUNCTION_EFFECT_ASYNC;
    }
    register_builtin_function(analyzer, "_db_exec_async", any_type, 2,
                              VJ_FUNCTION_EFFECT_ASYNC);
    register_builtin_function(analyzer, "_db_exec_url_async", any_type, 2,
                              VJ_FUNCTION_EFFECT_ASYNC);
    {
        Type* db_exec_url_params_types[] = {string_type, string_type, any_type};
        register_builtin_function_typed(analyzer, "_db_exec_url_params_async", any_type,
                                        db_exec_url_params_types, 3);
        Symbol* async_url_params = symbol_table_lookup(
            analyzer->symbol_table, "_db_exec_url_params_async");
        if (async_url_params) async_url_params->function_effects = VJ_FUNCTION_EFFECT_ASYNC;
    }
    {
        Type* db_exec_async_params_types[] = {int_type, string_type, any_type};
        register_builtin_function_typed(analyzer, "_db_exec_params_async", any_type,
                                        db_exec_async_params_types, 3);
        Symbol* async_exec_params = symbol_table_lookup(
            analyzer->symbol_table, "_db_exec_params_async");
        if (async_exec_params) async_exec_params->function_effects = VJ_FUNCTION_EFFECT_ASYNC;
    }
    {
        Type* db_params_types[] = {int_type, string_type, any_type};
        register_builtin_function_typed(analyzer, "_db_exec_params", int_type, db_params_types, 3);
        register_builtin_function_typed(analyzer, "_db_query_params", int_type, db_params_types, 3);
    }
    register_builtin_function(analyzer, "_db_next", bool_type, 1);
    register_builtin_function(analyzer, "_db_next_checked", any_type, 1);
    register_builtin_function(analyzer, "_db_col_count", int_type, 1);
    register_builtin_function(analyzer, "_db_col_name", string_type, 2);
    register_builtin_function(analyzer, "_db_get_str", string_type, 2);
    register_builtin_function(analyzer, "_db_get_str_checked", any_type, 2);
    register_builtin_function(analyzer, "_db_get_int", int_type, 2);
    register_builtin_function(analyzer, "_db_get_int_checked", any_type, 2);
    register_builtin_function(analyzer, "_db_get_double_checked", any_type, 2);
    register_builtin_function(analyzer, "_db_get_bool_checked", any_type, 2);
    register_builtin_function(analyzer, "_db_get_blob_checked", any_type, 2);
    register_builtin_function(analyzer, "_db_result_free", bool_type, 1);
    register_builtin_function(analyzer, "_db_last_insert_id", int_type, 1);
    register_builtin_function(analyzer, "_db_begin", bool_type, 1);
    register_builtin_function(analyzer, "_db_commit", bool_type, 1);
    register_builtin_function(analyzer, "_db_rollback", bool_type, 1);
    // Public pool
    register_builtin_function(analyzer, "_db_pool_create", int_type, 3);
    register_builtin_function(analyzer, "_db_pool_acquire", int_type, 1);
    register_builtin_function(analyzer, "_db_pool_release", bool_type, 2);
    register_builtin_function(analyzer, "_db_pool_destroy", bool_type, 1);
    register_builtin_function(analyzer, "_db_is_pool", bool_type, 1);
    // Public statements
    register_builtin_function(analyzer, "_db_prepare", int_type, 2);
    register_builtin_function(analyzer, "_db_stmt_exec", int_type, 1);
    {
        Type* stmt_params_types[] = {int_type, any_type};
        register_builtin_function_typed(analyzer, "_db_stmt_exec_params", int_type, stmt_params_types, 2);
        register_builtin_function_typed(analyzer, "_db_stmt_query_params", int_type, stmt_params_types, 2);
    }
    register_builtin_function(analyzer, "_db_stmt_query", int_type, 1);
    register_builtin_function(analyzer, "_db_stmt_free", bool_type, 1);
    register_builtin_function(analyzer, "_db_is_statement", bool_type, 1);

    // Collections functions (std.collections module)
    // HashMap
    register_builtin_function(analyzer, "_map_new", int_type, 0);
    register_builtin_function(analyzer, "_map_set", bool_type, 3);
    register_builtin_function(analyzer, "_map_get", string_type, 2);
    register_builtin_function(analyzer, "_map_has", bool_type, 2);
    register_builtin_function(analyzer, "_map_remove", bool_type, 2);
    register_builtin_function(analyzer, "_map_size", int_type, 1);
    register_builtin_function(analyzer, "_map_keys", string_type, 1);
    register_builtin_function(analyzer, "_map_values", string_type, 1);
    register_builtin_function(analyzer, "_map_clear", bool_type, 1);
    register_builtin_function(analyzer, "_map_free", bool_type, 1);
    // HashMap (non-underscore aliases for module imports)
    // HashSet
    register_builtin_function(analyzer, "_set_new", int_type, 0);
    register_builtin_function(analyzer, "_set_add", bool_type, 2);
    register_builtin_function(analyzer, "_set_has", bool_type, 2);
    register_builtin_function(analyzer, "_set_remove", bool_type, 2);
    register_builtin_function(analyzer, "_set_size", int_type, 1);
    register_builtin_function(analyzer, "_set_values", string_type, 1);
    register_builtin_function(analyzer, "_set_clear", bool_type, 1);
    register_builtin_function(analyzer, "_set_free", bool_type, 1);
    // HashSet (non-underscore aliases for module imports)
    // Vector
    register_builtin_function(analyzer, "_vec_new", int_type, 0);
    register_builtin_function(analyzer, "_vec_push", bool_type, 2);
    register_builtin_function(analyzer, "_vec_pop", string_type, 1);
    register_builtin_function(analyzer, "_vec_get", string_type, 2);
    register_builtin_function(analyzer, "_vec_set", bool_type, 3);
    register_builtin_function(analyzer, "_vec_size", int_type, 1);
    register_builtin_function(analyzer, "_vec_remove", bool_type, 2);
    register_builtin_function(analyzer, "_vec_clear", bool_type, 1);
    register_builtin_function(analyzer, "_vec_contains", bool_type, 2);
    register_builtin_function(analyzer, "_vec_capacity", int_type, 1);
    register_builtin_function(analyzer, "_vec_free", bool_type, 1);
    // Vector (non-underscore aliases for module imports)

    for (size_t i = 0; i < vj_dispatch_builtin_contract_count; ++i) {
        const VJBuiltinContractSpec* spec = &vj_dispatch_builtin_contracts[i];
        register_builtin_contract_function(analyzer, spec);
    }

    register_builtin_function(analyzer, "_task_pump", int_type, 1);
    register_builtin_function(analyzer, "_task_is_owner_thread", bool_type, 0);
    register_builtin_function(analyzer, "_next_tick", bool_type, 1);
    register_builtin_function(analyzer, "_queue_microtask", bool_type, 1);
    register_builtin_function(analyzer, "_event_loop_set_timeout", bool_type, 2);
    register_builtin_function(analyzer, "_event_loop_set_immediate", bool_type, 1);
    register_builtin_function(analyzer, "_event_loop_drain_once", int_type, 0);
    register_builtin_function(analyzer, "_event_loop_drain_until_idle", int_type, 0);
    register_builtin_function(analyzer, "_event_loop_next_tick_pending", int_type, 0);
    register_builtin_function(analyzer, "_event_loop_microtask_pending", int_type, 0);
    // Promise constructors return tagged language values, not raw integers.
    register_builtin_function(analyzer, "_promise_new", any_type, 0);
    register_builtin_function(analyzer, "_promise_resolve", bool_type, 2);
    register_builtin_function(analyzer, "_promise_reject", bool_type, 2);
    register_builtin_function(analyzer, "_promise_then", any_type, 3);
    register_builtin_function(analyzer, "_promise_finally", any_type, 2);
    register_builtin_function(analyzer, "_promise_state", string_type, 1);
    register_builtin_function(analyzer, "_promise_result", any_type, 1);
    register_builtin_function(analyzer, "_promise_is_promise", bool_type, 1);
    register_builtin_function(analyzer, "_promise_from_async_body", any_type, 1,
                              VJ_FUNCTION_EFFECT_ASYNC);
    register_builtin_function(analyzer, "_promise_from_async_tail_call", any_type, 1);
    register_builtin_function(analyzer, "_promise_await_call", any_type, 1,
                              VJ_FUNCTION_EFFECT_ASYNC);
    register_builtin_function(analyzer, "_promise_wait_settled", any_type, 1);
    register_builtin_function(analyzer, "_promise_await_value", any_type, 1,
                              VJ_FUNCTION_EFFECT_ASYNC);
    Type* task_any_type = type_task(analyzer->type_ctx, any_type);
    Type* task_int_type = type_task(analyzer->type_ctx, int_type);
    register_builtin_function(analyzer, "_task_spawn", task_any_type, 1);
    register_builtin_function(analyzer, "_task_spawn_opts", task_any_type, 3);
    register_builtin_function(analyzer, "_task_timer", task_int_type, 1);
    register_builtin_function(analyzer, "_task_pool_result", task_int_type, 1);
    register_builtin_function(analyzer, "_task_tcp_loopback", task_int_type, 0);
    register_builtin_function(analyzer, "_task_udp_loopback", task_int_type, 0);
    register_builtin_function(analyzer, "_task_is_task", bool_type, 1);
    register_builtin_function(analyzer, "_task_close", bool_type, 1);
    register_builtin_function(analyzer, "_task_state", int_type, 1);
    register_builtin_function(analyzer, "_task_wait_for", any_type, 2);
    register_builtin_function(analyzer, "_task_cancel", bool_type, 1);
    register_builtin_function(analyzer, "_task_is_cancelled", bool_type, 1);
    register_builtin_function(analyzer, "_task_create_cancellation_token", any_type, 0);
    register_builtin_function(analyzer, "_task_create_cancellation_token_after", any_type, 1);
    register_builtin_function(analyzer, "_task_is_cancellation_token", bool_type, 1);
    register_builtin_function(analyzer, "_task_cancel_token", bool_type, 1);
    register_builtin_function(analyzer, "_task_is_token_cancelled", bool_type, 1);
    register_builtin_function(analyzer, "_task_close_cancellation_token", bool_type, 1);

    // GC diagnostics remain owned by the legacy VM until the component
    // execution callable contract is implemented.
    for (size_t i = 0; i < vj_gc_builtin_contract_count; ++i) {
        const VJBuiltinContractSpec* spec = &vj_gc_builtin_contracts[i];
        register_builtin_contract_function(analyzer, spec);
    }

    return true;
}

// ============================================================================
// Error Handling
// ============================================================================

void semantic_add_error(SemanticAnalyzer* analyzer, SemanticErrorCode code,
                        SemanticSeverity severity, const char* message, uint32_t line,
                        uint32_t column) {
    semantic_add_error_at(analyzer, code, severity, analyzer ? analyzer->source_path : nullptr,
                          nullptr, message, line, column);
}

void semantic_add_error_symbol(SemanticAnalyzer* analyzer, SemanticErrorCode code,
                               SemanticSeverity severity, const char* symbol_name,
                               const char* message, uint32_t line, uint32_t column) {
    semantic_add_error_at(analyzer, code, severity, analyzer ? analyzer->source_path : nullptr,
                          symbol_name, message, line, column);
}

void semantic_add_error_at(SemanticAnalyzer* analyzer, SemanticErrorCode code,
                           SemanticSeverity severity, const char* file_path,
                           const char* symbol_name, const char* message, uint32_t line,
                           uint32_t column) {
    if (!analyzer) {
        return;
    }

    // VLDD-003: transitive import failure can re-surface the same dependency
    // diagnostic through many importers. Keep one copy per span/message.
    for (const SemanticError* existing = analyzer->errors; existing; existing = existing->next) {
        if (existing->line != line || existing->column != column || existing->code != code ||
            existing->severity != severity) {
            continue;
        }
        const char* existing_path = existing->file_path ? existing->file_path : "";
        const char* new_path = file_path ? file_path : "";
        const char* existing_msg = existing->message ? existing->message : "";
        const char* new_msg = message ? message : "";
        if (strcmp(existing_path, new_path) == 0 && strcmp(existing_msg, new_msg) == 0) {
            return;
        }
    }

    SemanticError* error =
        static_cast<SemanticError*>(arena_alloc(analyzer->arena, sizeof(SemanticError)));
    if (!error) {
        return;
    }

    error->code = code;
    error->severity = severity;
    error->message = arena_strdup_helper(analyzer->arena, message);
    error->symbol_name = symbol_name ? arena_strdup_helper(analyzer->arena, symbol_name) : nullptr;
    error->file_path = file_path ? arena_strdup_helper(analyzer->arena, file_path) : nullptr;
    error->line = line;
    error->column = column;
    error->pass = analyzer->current_pass;
    error->next = nullptr;

    // Add to error list
    if (analyzer->errors_tail) {
        analyzer->errors_tail->next = error;
    } else {
        analyzer->errors = error;
    }
    analyzer->errors_tail = error;

    // Update counts
    if (severity == SEMANTIC_SEVERITY_ERROR ||
        (severity == SEMANTIC_SEVERITY_WARNING && analyzer->config.warnings_as_errors)) {
        analyzer->error_count++;
        analyzer->has_errors = true;
    } else {
        analyzer->warning_count++;
    }

    // Update pass error counts
    if (analyzer->current_pass < SEMANTIC_PASS_COUNT) {
        if (severity == SEMANTIC_SEVERITY_ERROR) {
            analyzer->pass_results[analyzer->current_pass].error_count++;
            analyzer->stats.pass_stats[analyzer->current_pass].errors_found++;
        } else {
            analyzer->pass_results[analyzer->current_pass].warning_count++;
            analyzer->stats.pass_stats[analyzer->current_pass].warnings_found++;
        }
    }
}

bool semantic_has_errors(const SemanticAnalyzer* analyzer) {
    return analyzer ? analyzer->has_errors : false;
}

size_t semantic_analyzer_error_count(const SemanticAnalyzer* analyzer) {
    return analyzer ? analyzer->error_count : 0;
}

size_t semantic_warning_count(const SemanticAnalyzer* analyzer) {
    return analyzer ? analyzer->warning_count : 0;
}

const SemanticError* semantic_first_error(const SemanticAnalyzer* analyzer) {
    return analyzer ? analyzer->errors : nullptr;
}

static SemanticSeverity semantic_severity_from_type_error(TypeErrorSeverity severity) {
    if (severity == TYPE_ERROR_WARNING) {
        return SEMANTIC_SEVERITY_WARNING;
    }
    return SEMANTIC_SEVERITY_ERROR;
}

// Local mapping for semantic_analyzer error codes to string names
// This is for internal use only - different from semantic_error.c's version
static const char* local_error_code_name(SemanticErrorCode code) {
    switch (code) {
        case SEMANTIC_ERR_NONE:
            return "None";
        case SEMANTIC_ERR_DUPLICATE_DECLARATION:
            return "DuplicateDeclaration";
        case SEMANTIC_ERR_INVALID_DECLARATION:
            return "InvalidDeclaration";
        case SEMANTIC_ERR_UNDEFINED_TYPE:
            return "UndefinedType";
        case SEMANTIC_ERR_TYPE_MISMATCH:
            return "TypeMismatch";
        case SEMANTIC_ERR_UNDEFINED_SYMBOL:
            return "UndefinedSymbol";
        case SEMANTIC_ERR_INVALID_OPERATION:
            return "InvalidOperation";
        case SEMANTIC_ERR_INTERNAL:
            return "InternalError";
        default:
            return "Unknown";
    }
}

void semantic_print_errors(const SemanticAnalyzer* analyzer) {
    if (!analyzer || !analyzer->errors) {
        return;
    }

    const SemanticError* error = analyzer->errors;
    while (error) {
        const char* severity = "info";
        if (error->severity == SEMANTIC_SEVERITY_ERROR) {
            severity = "error";
        } else if (error->severity == SEMANTIC_SEVERITY_WARNING) {
            severity = "warning";
        }
        const char* pass_name = semantic_pass_type_name(error->pass);

        if (error->symbol_name) {
            fprintf(stderr, "%s:%u:%u: %s [%s]: %s: %s\n", pass_name, error->line, error->column,
                    severity, local_error_code_name(error->code), error->symbol_name,
                    error->message ? error->message : "");
        } else {
            fprintf(stderr, "%s:%u:%u: %s [%s]: %s\n", pass_name, error->line, error->column,
                    severity, local_error_code_name(error->code),
                    error->message ? error->message : "");
        }

        error = error->next;
    }
}

// ============================================================================
// Scope Management
// ============================================================================

Scope* semantic_enter_scope(SemanticAnalyzer* analyzer, ScopeType type, const char* name) {
    if (!analyzer || !analyzer->symbol_table) {
        return nullptr;
    }
    return symbol_table_enter_scope(analyzer->symbol_table, type, name);
}

void semantic_exit_scope(SemanticAnalyzer* analyzer) {
    if (!analyzer || !analyzer->symbol_table) {
        return;
    }
    symbol_table_exit_scope(analyzer->symbol_table);
}

Scope* semantic_current_scope(const SemanticAnalyzer* analyzer) {
    if (!analyzer || !analyzer->symbol_table) {
        return nullptr;
    }
    return symbol_table_current_scope(analyzer->symbol_table);
}

// ============================================================================
// Utility Functions
// ============================================================================

bool semantic_is_pass_enabled(const SemanticAnalyzer* analyzer, SemanticPassType pass) {
    if (!analyzer) {
        return false;
    }

    switch (pass) {
        case SEMANTIC_PASS_DECL_COLLECTION:
            return analyzer->config.run_declaration_collection;
        case SEMANTIC_PASS_TYPE_RESOLUTION:
            return analyzer->config.run_type_resolution;
        case SEMANTIC_PASS_VALIDATION:
            return analyzer->config.run_validation;
        default:
            return false;
    }
}

bool semantic_should_stop(const SemanticAnalyzer* analyzer) {
    return analyzer ? analyzer->config.stop_on_first_error && analyzer->has_errors : false;
}

const PassResult* semantic_get_pass_result(const SemanticAnalyzer* analyzer,
                                           SemanticPassType pass) {
    if (!analyzer || pass >= SEMANTIC_PASS_COUNT) {
        return nullptr;
    }
    return &analyzer->pass_results[pass];
}

const char* semantic_pass_status_name(PassStatus status) {
    switch (status) {
        case PASS_STATUS_NOT_STARTED:
            return "NOT_STARTED";
        case PASS_STATUS_IN_PROGRESS:
            return "IN_PROGRESS";
        case PASS_STATUS_COMPLETED:
            return "COMPLETED";
        case PASS_STATUS_FAILED:
            return "FAILED";
        case PASS_STATUS_SKIPPED:
            return "SKIPPED";
        default:
            return "UNKNOWN";
    }
}

const char* semantic_pass_type_name(SemanticPassType pass) {
    switch (pass) {
        case SEMANTIC_PASS_DECL_COLLECTION:
            return "DeclCollection";
        case SEMANTIC_PASS_TYPE_RESOLUTION:
            return "TypeResolution";
        case SEMANTIC_PASS_VALIDATION:
            return "Validation";
        default:
            return "Unknown";
    }
}

const AnalysisStats* semantic_get_stats(const SemanticAnalyzer* analyzer) {
    return analyzer ? &analyzer->stats : nullptr;
}

void semantic_print_stats(const SemanticAnalyzer* analyzer) {
    if (!analyzer) {
        return;
    }

    printf("\n=== Semantic Analysis Statistics ===\n");

    if (analyzer->config.enable_profiling) {
        printf("Total time: %.2f ms\n",
               static_cast<double>(analyzer->stats.total_duration_ns) / 1000000.0);
    }

    printf("Errors: %zu\n", analyzer->stats.total_errors);
    printf("Warnings: %zu\n", analyzer->stats.total_warnings);

    printf("\n--- Per-Pass Statistics ---\n");
    for (int i = 0; i < SEMANTIC_PASS_COUNT; i++) {
        const char* pass_name = semantic_pass_type_name((SemanticPassType)i);
        const PassStats* stats = &analyzer->stats.pass_stats[i];

        if (stats->duration_ns > 0 || stats->declarations_processed > 0) {
            printf("%s:\n", pass_name);
            if (analyzer->config.enable_profiling) {
                printf("  Time: %.2f ms\n",
                       static_cast<double>(stats->duration_ns) / 1000000.0);
            }
            printf("  Declarations: %zu\n", stats->declarations_processed);
            printf("  Statements: %zu\n", stats->statements_checked);
            printf("  Expressions: %zu\n", stats->expressions_checked);
            printf("  Errors: %zu\n", stats->errors_found);
            printf("  Warnings: %zu\n", stats->warnings_found);
        }
    }
}

void semantic_print_pass_info(const SemanticAnalyzer* analyzer) {
    if (!analyzer) {
        return;
    }

    printf("\n=== Pass Execution Information ===\n");
    for (int i = 0; i < SEMANTIC_PASS_COUNT; i++) {
        const PassResult* result = &analyzer->pass_results[i];
        const char* pass_name = semantic_pass_type_name((SemanticPassType)i);

        printf("%s: %s", pass_name, semantic_pass_status_name(result->status));

        if (result->duration_ns > 0) {
        printf(" (%.2f ms)", static_cast<double>(result->duration_ns) / 1000000.0);
        }

        if (result->error_count > 0 || result->warning_count > 0) {
            printf(" [%zu errors, %zu warnings]", result->error_count, result->warning_count);
        }

        printf("\n");
    }
}

void semantic_print_profiling_report(const SemanticAnalyzer* analyzer) {
    if (!analyzer) {
        return;
    }

    if (!analyzer->config.enable_profiling) {
        printf("Profiling is not enabled.\n");
        return;
    }

    printf("\n");
    printf("╔════════════════════════════════════════════════════════════════╗\n");
    printf("║          Semantic Analysis Profiling Report                   ║\n");
    printf("╚════════════════════════════════════════════════════════════════╝\n");
    printf("\n");

    // Overall timing
    double const total_ms =
        static_cast<double>(analyzer->stats.total_duration_ns) / 1000000.0;
    printf("Total Analysis Time: %.3f ms\n\n", total_ms);

    // Per-pass breakdown
    printf("Pass Breakdown:\n");
    printf("┌──────────────────────────┬──────────┬──────────┬────────────┐\n");
    printf("│ Pass                     │ Time(ms) │ Percent  │ Status     │\n");
    printf("├──────────────────────────┼──────────┼──────────┼────────────┤\n");

    for (int i = 0; i < SEMANTIC_PASS_COUNT; i++) {
        const PassResult* result = &analyzer->pass_results[i];
        const PassStats* stats = &analyzer->stats.pass_stats[i];
        const char* pass_name = semantic_pass_type_name((SemanticPassType)i);
        const char* status = semantic_pass_status_name(result->status);

        double const pass_ms = static_cast<double>(stats->duration_ns) / 1000000.0;
        double const percent = (total_ms > 0) ? (pass_ms / total_ms * 100.0) : 0.0;

        printf("│ %-24s │ %8.3f │ %7.2f%% │ %-10s │\n", pass_name, pass_ms, percent, status);
    }
    printf("└──────────────────────────┴──────────┴──────────┴────────────┘\n\n");

    // Work breakdown
    printf("Work Breakdown:\n");
    printf("┌──────────────────────────┬──────────┬──────────┬──────────┐\n");
    printf("│ Pass                     │ Decls    │ Stmts    │ Exprs    │\n");
    printf("├──────────────────────────┼──────────┼──────────┼──────────┤\n");

    for (int i = 0; i < SEMANTIC_PASS_COUNT; i++) {
        const PassStats* stats = &analyzer->stats.pass_stats[i];
        const char* pass_name = semantic_pass_type_name((SemanticPassType)i);

        if (stats->declarations_processed > 0 || stats->statements_checked > 0 ||
            stats->expressions_checked > 0) {
            printf("│ %-24s │ %8zu │ %8zu │ %8zu │\n", pass_name, stats->declarations_processed,
                   stats->statements_checked, stats->expressions_checked);
        }
    }
    printf("└──────────────────────────┴──────────┴──────────┴──────────┘\n\n");

    // Performance metrics
    size_t total_decls = 0;
    size_t total_stmts = 0;
    size_t total_exprs = 0;

    for (int i = 0; i < SEMANTIC_PASS_COUNT; i++) {
        const PassStats* stats = &analyzer->stats.pass_stats[i];
        total_decls += stats->declarations_processed;
        total_stmts += stats->statements_checked;
        total_exprs += stats->expressions_checked;
    }

    printf("Performance Metrics:\n");
    if (total_ms > 0) {
            printf("  Declarations/ms: %.1f\n",
                   static_cast<double>(total_decls) / total_ms);
            printf("  Statements/ms:   %.1f\n",
                   static_cast<double>(total_stmts) / total_ms);
            printf("  Expressions/ms:  %.1f\n",
                   static_cast<double>(total_exprs) / total_ms);
    }

    printf("\n");
}

size_t semantic_get_profiling_report(const SemanticAnalyzer* analyzer, char* buffer,
                                     size_t buffer_size) {
    if (!analyzer || !buffer || buffer_size == 0) {
        return 0;
    }

    if (!analyzer->config.enable_profiling) {
        return snprintf(buffer, buffer_size, "Profiling not enabled");
    }

    size_t offset = 0;
    double const total_ms =
        static_cast<double>(analyzer->stats.total_duration_ns) / 1000000.0;

    offset += snprintf(buffer + offset, buffer_size - offset, "Total: %.3f ms\n", total_ms);

    for (int i = 0; i < SEMANTIC_PASS_COUNT && offset < buffer_size; i++) {
        const PassStats* stats = &analyzer->stats.pass_stats[i];
        const char* pass_name = semantic_pass_type_name((SemanticPassType)i);
        double const pass_ms = static_cast<double>(stats->duration_ns) / 1000000.0;

        offset += snprintf(buffer + offset, buffer_size - offset, "%s: %.3f ms (%.1f%%)\n",
                           pass_name, pass_ms, (total_ms > 0) ? (pass_ms / total_ms * 100.0) : 0.0);
    }

    return offset;
}

double semantic_get_pass_time_ms(const SemanticAnalyzer* analyzer, SemanticPassType pass) {
    if (!analyzer || pass >= SEMANTIC_PASS_COUNT) {
        return 0.0;
    }

    return static_cast<double>(analyzer->stats.pass_stats[pass].duration_ns) / 1000000.0;
}

double semantic_get_total_time_ms(const SemanticAnalyzer* analyzer) {
    if (!analyzer) {
        return 0.0;
    }

    return static_cast<double>(analyzer->stats.total_duration_ns) / 1000000.0;
}

// ============================================================================
// Type Resolution Utility
// ============================================================================

/**
 * @brief Resolve a type from a module's context (for nested struct field types)
 *
 * This function handles the case where an imported struct has fields whose types
 * are defined in other modules that the source module imports.
 *
 * @param analyzer The semantic analyzer
 * @param module The source module containing the struct
 * @param type_name The type name to resolve
 * @param name_len Length of the type name
 * @param visited_modules HashTable tracking already-visited modules to prevent infinite recursion
 * @return The resolved type, or nullptr if not found
 */

static Type* semantic_build_imported_type_alias_type(SemanticAnalyzer* analyzer, VJModule* module,
                                                     ASTTypeAliasDecl* alias_decl);
static SymbolKind semantic_imported_symbol_kind(const VJModuleSymbol* sym_info);
static VJModule* semantic_imported_symbol_owner(SemanticAnalyzer* analyzer,
                                                VJModule* imported_module,
                                                const VJModuleSymbol* sym_info);
static Type* semantic_resolve_module_alias_decl(SemanticAnalyzer* analyzer, VJModule* module,
                                                ASTTypeAliasDecl* alias_decl,
                                                HashTable* visited_modules);
static ASTTypeAliasDecl* semantic_find_module_alias_decl(VJModule* module,
                                                         const char* name_buffer);

// Forward declaration for recursive struct type creation
static Type* create_struct_type_from_module(SemanticAnalyzer* analyzer, VJModule* module,
                                            ASTDecl* declaration, HashTable* visited_modules);
static Type* create_enum_type_from_module(SemanticAnalyzer* analyzer, VJModule* module,
                                          ASTDecl* declaration);

static Type* semantic_try_get_imported_symbol_type(SemanticAnalyzer* analyzer, Symbol* sym) {
    return semantic_try_get_imported_symbol_type_from_path(
        analyzer, sym, analyzer ? analyzer->source_path : nullptr);
}

static Type* semantic_try_get_imported_symbol_type_from_path(SemanticAnalyzer* analyzer, Symbol* sym,
                                                             const char* from_path) {
    if (!analyzer || !analyzer->module_loader || !sym || !sym->module_path || !sym->name) {
        return nullptr;
    }

    VJModule const* imported_module =
        semantic_load_symbol_owner_module_from_path(analyzer, sym, from_path);
    if (!imported_module || !imported_module->semantic_symbol_table) {
        return nullptr;
    }

    const char* lookup_name =
        (sym->link_name && sym->link_name[0] != '\0') ? sym->link_name : sym->name;
    Symbol const* imported_sym =
        symbol_table_lookup((SymbolTable*)imported_module->semantic_symbol_table, lookup_name);
    if (!imported_sym || !imported_sym->type ||
        vj::TypeView(imported_sym->type).kind() == vj::TypeKindEnum::Error) {
        return nullptr;
    }

    return imported_sym->type;
}

static Type* resolve_type_from_module_context(SemanticAnalyzer* analyzer, VJModule* module, // NOLINT(readability-function-size): imported type resolution preserves one module-context lookup contract.
                                              const char* type_name, size_t name_len,
                                              HashTable* visited_modules) {
    if (!analyzer || !module || !type_name || name_len == 0) {
        return nullptr;
    }

    // Check for primitive types first
    if (strncmp(type_name, "int", name_len) == 0 && name_len == 3) {
        return type_int(analyzer->type_ctx);
    }
    if (strncmp(type_name, "float", name_len) == 0 && name_len == 5) {
        return type_float(analyzer->type_ctx);
    }
    if (strncmp(type_name, "bool", name_len) == 0 && name_len == 4) {
        return type_bool(analyzer->type_ctx);
    }
    if (strncmp(type_name, "string", name_len) == 0 && name_len == 6) {
        return type_string(analyzer->type_ctx);
    }
    if (strncmp(type_name, "void", name_len) == 0 && name_len == 4) {
        return type_void(analyzer->type_ctx);
    }
    if (strncmp(type_name, "null", name_len) == 0 && name_len == 4) {
        return type_null(analyzer->type_ctx);
    }
    if (strncmp(type_name, "any", name_len) == 0 && name_len == 3) {
        return type_any(analyzer->type_ctx);
    }
    if (strncmp(type_name, "object", name_len) == 0 && name_len == 6) {
        return type_object(analyzer->type_ctx);
    }

    const char* dot = static_cast<const char*>(memchr(type_name, '.', name_len));
    if (dot) {
        size_t const ns_len = (size_t)(dot - type_name);
        size_t const member_len = name_len - ns_len - 1;
        if (ns_len > 0 && member_len > 0) {
            char ns_name[256];
            char member_name[256];
            size_t const ns_copy_len = ns_len < sizeof(ns_name) - 1 ? ns_len : sizeof(ns_name) - 1;
            size_t const member_copy_len =
                member_len < sizeof(member_name) - 1 ? member_len : sizeof(member_name) - 1;
            memcpy(ns_name, type_name, ns_copy_len);
            ns_name[ns_copy_len] = '\0';
            memcpy(member_name, dot + 1, member_copy_len);
            member_name[member_copy_len] = '\0';

            if (module->semantic_symbol_table) {
                Symbol const* ns_sym =
                    symbol_table_lookup((SymbolTable*)module->semantic_symbol_table, ns_name);
                VJModule* ns_module = semantic_resolve_module_symbol_module_from_path(
                    analyzer, ns_sym, module->resolved_path ? module->resolved_path : analyzer->source_path);
                if (ns_module) {
                    if (ns_module->semantic_symbol_table) {
                        Symbol* member_sym = symbol_table_lookup(
                            (SymbolTable*)ns_module->semantic_symbol_table, member_name);
                        if (member_sym && member_sym->kind == SYMBOL_TYPE_ALIAS) {
                            // Reuse a previously built alias Type* so struct fields that
                            // mention jsonValue.JsonValue (etc.) keep one identity.
                            if (member_sym->type &&
                                vj::TypeView(member_sym->type).kind() != vj::TypeKindEnum::Error &&
                                vj::TypeView(member_sym->type).kind() != vj::TypeKindEnum::Any &&
                                vj::TypeView(member_sym->type).kind() != vj::TypeKindEnum::Unknown) {
                                return member_sym->type;
                            }
                            ASTTypeAliasDecl* alias_decl =
                                semantic_find_module_alias_decl(ns_module, member_name);
                            VJModule* alias_owner = nullptr;
                            if (ns_module->symbol_table) {
                                VJModuleSymbol const* member_info = static_cast<VJModuleSymbol*>(
                                    hashtable_get(ns_module->symbol_table, member_name));
                                if (member_info) {
                                    alias_owner = semantic_imported_symbol_owner(
                                        analyzer, ns_module, member_info);
                                }
                            }
                            Type* alias_type = semantic_build_imported_type_alias_type(
                                analyzer, alias_owner ? alias_owner : ns_module, alias_decl);
            if (alias_type &&
                vj::TypeView(alias_type).kind() != vj::TypeKindEnum::Error &&
                vj::TypeView(alias_type).kind() != vj::TypeKindEnum::Any &&
                vj::TypeView(alias_type).kind() != vj::TypeKindEnum::Unknown) {
                member_sym->type = alias_type;
                return alias_type;
            }
                        }
                        if (member_sym && member_sym->type &&
                            vj::TypeView(member_sym->type).kind() != vj::TypeKindEnum::Error &&
                            vj::TypeView(member_sym->type).kind() != vj::TypeKindEnum::Any &&
                            vj::TypeView(member_sym->type).kind() != vj::TypeKindEnum::Unknown) {
                            return member_sym->type;
                        }
                    }
                    if (ns_module->symbol_table) {
                        VJModuleSymbol const* member_info = static_cast<VJModuleSymbol*>(
                            hashtable_get(ns_module->symbol_table, member_name));
                        if (member_info && member_info->is_type && member_info->declaration) {
                            VJModule const* owner =
                                semantic_imported_symbol_owner(analyzer, ns_module, member_info);
                            const char* owner_name = member_info->link_name
                                                         ? member_info->link_name
                                                         : member_info->name;
                            if (owner && owner->semantic_symbol_table && owner_name) {
                                Symbol const* owner_symbol = symbol_table_lookup(
                                    static_cast<SymbolTable*>(owner->semantic_symbol_table),
                                    owner_name);
                                if (owner_symbol && owner_symbol->type &&
                                    vj::TypeView(owner_symbol->type).kind() !=
                                        vj::TypeKindEnum::Error &&
                                    vj::TypeView(owner_symbol->type).kind() !=
                                        vj::TypeKindEnum::Any &&
                                    vj::TypeView(owner_symbol->type).kind() !=
                                        vj::TypeKindEnum::Unknown) {
                                    return owner_symbol->type;
                                }
                            }
                            ASTDecl* type_decl = member_info->declaration;
                            if (type_decl->type == DECL_STRUCT) {
                                return create_struct_type_from_module(
                                    analyzer, ns_module, type_decl,
                                    visited_modules);
                            }
                            if (type_decl->type == DECL_ENUM) {
                                return type_int(analyzer->type_ctx);
                            }
                            if (type_decl->type == DECL_TYPE_ALIAS) {
                                return semantic_build_imported_type_alias_type(
                                    analyzer, ns_module, &type_decl->as.type_alias);
                            }
                        }
                    }
                }
            }
        }
    }

    // Create null-terminated name for lookups
    char name_buffer[256];
    size_t const copy_len = name_len < sizeof(name_buffer) - 1 ? name_len : sizeof(name_buffer) - 1;
    memcpy(name_buffer, type_name, copy_len);
    name_buffer[copy_len] = '\0';

    bool const debug_watch = semantic_debug_enabled("VJ_DEBUG_IMPORTED_TYPES") &&
                             (module != nullptr) && (module->resolved_path != nullptr) &&
                             semantic_debug_watch_module(module->resolved_path) &&
                             semantic_debug_watch_name(type_name, name_len);

    // Prefer the defining module's own resolved semantic symbols first.
    // Imported function signatures must be rebuilt from the defining module's
    // type world, not from the caller's partially imported aliases.
    if (module->semantic_symbol_table) {
        Symbol* module_sym =
            symbol_table_lookup((SymbolTable*)module->semantic_symbol_table, name_buffer);
        if (module_sym && module_sym->type &&
            vj::TypeView(module_sym->type).kind() != vj::TypeKindEnum::Error) {
            // The semantic pack already contains the defining module's
            // resolved type identity. Do not resolve its owner or walk every
            // transitive import again for each occurrence of the same
            // interface type during startup.
            const auto module_type_kind = vj::TypeView(module_sym->type).kind();
            const bool incomplete_interface_type =
                module_type_kind == vj::TypeKindEnum::Any ||
                module_type_kind == vj::TypeKindEnum::Unknown;
            if (module->semantic_interface_only && !incomplete_interface_type) {
                return module_sym->type;
            }
            VJModule* owner_module = semantic_load_symbol_owner_module_from_path(
                analyzer, module_sym, module->resolved_path ? module->resolved_path : analyzer->source_path);
            Type* imported_type = semantic_try_get_imported_symbol_type_from_path(
                analyzer, module_sym, module->resolved_path ? module->resolved_path : analyzer->source_path);
            if (imported_type &&
                vj::TypeView(imported_type).kind() != vj::TypeKindEnum::Error) {
                module_sym->type = imported_type;
            }

            if (module_sym->kind == SYMBOL_TYPE_ALIAS) {
                // Recursive exported aliases (export type T = ... | [T]) are already
                // resolved in the defining module. Re-resolving the AST body here
                // re-enters this lookup for `T` and overflows the stack.
                auto const* module_alias =
                    module_sym->type ? vj::TypeView(module_sym->type).as_alias() : nullptr;
                if (module_alias && module_alias->is_resolved) {
                    if (debug_watch) {
                        char type_buf[256];
                        type_to_string(module_sym->type, type_buf, sizeof(type_buf));
                        fprintf(stderr,
                                "[imported-type-debug] module=%s name=%s source=module-semantic-alias reused=%s\n",
                                module->resolved_path, name_buffer, type_buf);
                    }
                    return module_sym->type;
                }
                ASTTypeAliasDecl* alias_decl = semantic_find_module_alias_decl(module, name_buffer);
                Type* resolved_alias = semantic_resolve_module_alias_decl(
                    analyzer, module, alias_decl, visited_modules);
                if (resolved_alias &&
                    vj::TypeView(resolved_alias).kind() != vj::TypeKindEnum::Error) {
                    auto const* module_alias_view = module_sym->type
                                                        ? vj::TypeView(module_sym->type).as_alias()
                                                        : nullptr;
                    if (module_alias_view) {
                        auto* module_alias_data = const_cast<TypeAlias*>(module_alias_view);
                        module_alias_data->aliased_type = resolved_alias;
                        module_alias_data->is_resolved = true;
                        return module_sym->type;
                    }
                    module_sym->type = resolved_alias;
                    if (debug_watch) {
                        char type_buf[256];
                        type_to_string(resolved_alias, type_buf, sizeof(type_buf));
                        fprintf(stderr,
                                "[imported-type-debug] module=%s name=%s source=module-semantic-alias rebuilt=%s\n",
                                module->resolved_path, name_buffer, type_buf);
                    }
                    return resolved_alias;
                }
            }

            Type* resolved_module_sym = type_resolve(module_sym->type);
            if (owner_module) {
                auto const resolved_kind =
                    resolved_module_sym ? vj::TypeView(resolved_module_sym).kind()
                                        : vj::TypeKindEnum::Error;
                bool const needs_owner_rebuild =
                    (resolved_module_sym == nullptr) ||
                    resolved_kind == vj::TypeKindEnum::Any ||
                    resolved_kind == vj::TypeKindEnum::Unknown ||
                    (resolved_kind == vj::TypeKindEnum::Struct &&
                     semantic_struct_needs_rebuild(resolved_module_sym));
                if (needs_owner_rebuild) {
                    Type* rebuilt = nullptr;
                    if (owner_module->symbol_table) {
                        VJModuleSymbol const* owner_entry = static_cast<VJModuleSymbol*>(
                            hashtable_get(owner_module->symbol_table, name_buffer));
                        if (owner_entry && owner_entry->is_type && owner_entry->declaration) {
                            ASTDecl* owner_decl =
                                semantic_unwrap_export_decl(owner_entry->declaration);
                            if (owner_decl && owner_decl->type == DECL_STRUCT) {
                                rebuilt = create_struct_type_from_module(
                                    analyzer, owner_module, owner_decl,
                                    visited_modules);
                            }
                        }
                    }
                    if (rebuilt) {
                        module_sym->type = rebuilt;
                        return rebuilt;
                    }
                }
            }
            if (resolved_module_sym &&
                vj::TypeView(resolved_module_sym).kind() == vj::TypeKindEnum::Struct &&
                type_struct_field_count(resolved_module_sym) == 0 && module &&
                module->symbol_table) {
                VJModuleSymbol const* module_entry =
                    static_cast<VJModuleSymbol*>(hashtable_get(module->symbol_table, name_buffer));
                if (module_entry && module_entry->is_type && module_entry->declaration) {
                    ASTDecl* type_decl = semantic_unwrap_export_decl(module_entry->declaration);
                    if (type_decl && type_decl->type == DECL_STRUCT) {
                        Type* rebuilt = create_struct_type_from_module(
                            analyzer, module, type_decl, visited_modules);
                        if (rebuilt) {
                            if (debug_watch) {
                                char type_buf[256];
                                type_to_string(rebuilt, type_buf, sizeof(type_buf));
                                fprintf(stderr,
                                        "[imported-type-debug] module=%s name=%s source=module-semantic-struct rebuilt=%s\n",
                                        module->resolved_path, name_buffer, type_buf);
                            }
                            module_sym->type = rebuilt;
                            return rebuilt;
                        }
                    }
                }
            }

            if (module && module->symbol_table) {
                VJModuleSymbol const* module_entry =
                    static_cast<VJModuleSymbol*>(hashtable_get(module->symbol_table, name_buffer));
                if (module_entry && module_entry->is_type && module_entry->declaration) {
                    ASTDecl* type_decl = semantic_unwrap_export_decl(module_entry->declaration);
                    if (type_decl && type_decl->type == DECL_STRUCT) {
                        bool const needs_rebuild =
                            (resolved_module_sym == nullptr) ||
                            vj::TypeView(resolved_module_sym).kind() == vj::TypeKindEnum::Any ||
                            vj::TypeView(resolved_module_sym).kind() ==
                                vj::TypeKindEnum::Unknown ||
                            semantic_struct_needs_rebuild(resolved_module_sym);
                        if (needs_rebuild) {
                            Type* rebuilt = create_struct_type_from_module(
                                analyzer, module, type_decl, visited_modules);
                            if (rebuilt) {
                                if (debug_watch) {
                                    char type_buf[256];
                                    type_to_string(rebuilt, type_buf, sizeof(type_buf));
                                    fprintf(stderr,
                                            "[imported-type-debug] module=%s name=%s source=module-semantic-struct rebuilt=%s\n",
                                            module->resolved_path, name_buffer, type_buf);
                                }
                                module_sym->type = rebuilt;
                                return rebuilt;
                            }
                        }
                    }
                }
            }

            if (debug_watch) {
                char type_buf[256];
                type_to_string(module_sym->type, type_buf, sizeof(type_buf));
                fprintf(stderr,
                        "[imported-type-debug] module=%s name=%s source=module-semantic resolved=%s\n",
                        module->resolved_path, name_buffer, type_buf);
            }
            return resolved_module_sym ? resolved_module_sym : module_sym->type;
        }
    }

    // Check if this module exports the type.
    if (module->symbol_table) {
        VJModuleSymbol const* sym_info =
            static_cast<VJModuleSymbol*>(hashtable_get(module->symbol_table, name_buffer));
        if (sym_info && sym_info->is_type && sym_info->declaration) {
            ASTDecl* type_decl = sym_info->declaration;
            if (type_decl->type == DECL_STRUCT) {
                Type* resolved =
                    create_struct_type_from_module(analyzer, module, type_decl,
                                                   visited_modules);
                if (debug_watch && resolved) {
                    char type_buf[256];
                    type_to_string(resolved, type_buf, sizeof(type_buf));
                    fprintf(stderr,
                            "[imported-type-debug] module=%s name=%s source=module-export-struct resolved=%s\n",
                            module->resolved_path, name_buffer, type_buf);
                }
                return resolved;
            }
            if (type_decl->type == DECL_ENUM) {
                if (debug_watch) {
                    fprintf(stderr,
                            "[imported-type-debug] module=%s name=%s source=module-export-enum "
                            "resolved=int\n",
                            module->resolved_path, name_buffer);
                }
                return type_int(analyzer->type_ctx);  // Enums are represented as ints
            }
            if (type_decl->type == DECL_TYPE_ALIAS) {
                Type* resolved = semantic_build_imported_type_alias_type(analyzer, module,
                                                                         &type_decl->as.type_alias);
                if (debug_watch && resolved) {
                    char type_buf[256];
                    type_to_string(resolved, type_buf, sizeof(type_buf));
                    fprintf(stderr,
                            "[imported-type-debug] module=%s name=%s source=module-export-alias "
                            "resolved=%s\n",
                            module->resolved_path, name_buffer, type_buf);
                }
                return resolved;
            }
        }
    }

    // Fall back to the caller's current symbol table only after the defining
    // module has had a chance to resolve the name itself.
    Symbol* existing = symbol_table_lookup(analyzer->symbol_table, name_buffer);
    if (existing && existing->type &&
        vj::TypeView(existing->type).kind() != vj::TypeKindEnum::Error) {
        auto const* existing_alias =
            existing->type ? vj::TypeView(existing->type).as_alias() : nullptr;
        if (existing->kind == SYMBOL_TYPE_ALIAS && existing_alias &&
            !existing_alias->is_resolved && module) {
            ASTTypeAliasDecl* alias_decl = semantic_find_module_alias_decl(module, name_buffer);
            Type* resolved_alias = semantic_resolve_module_alias_decl(
                analyzer, module, alias_decl, visited_modules);
            if (resolved_alias &&
                vj::TypeView(resolved_alias).kind() != vj::TypeKindEnum::Error) {
                existing->type = resolved_alias;
                if (debug_watch) {
                    char type_buf[256];
                    type_to_string(resolved_alias, type_buf, sizeof(type_buf));
                    fprintf(stderr,
                            "[imported-type-debug] module=%s name=%s source=current-alias resolved=%s\n",
                            module->resolved_path, name_buffer, type_buf);
                }
                return resolved_alias;
            }
        }
        if (debug_watch) {
            char type_buf[256];
            type_to_string(existing->type, type_buf, sizeof(type_buf));
            fprintf(stderr,
                    "[imported-type-debug] module=%s name=%s source=current-symbol resolved=%s\n",
                    module->resolved_path, name_buffer, type_buf);
        }
        return existing->type;
    }

    // Check the module's AST for struct declarations (for types defined locally but not exported)
    if (module->ast) {
        for (size_t i = 0; i < module->ast->decl_count; i++) {
            ASTDecl* decl = module->ast->declarations[i];
            if (!decl) {
                continue;
            }

            if (decl->type == DECL_STRUCT) {
                ASTStructDecl* struct_decl = &decl->as.struct_decl;
                if (struct_decl->name_length == name_len &&
                    memcmp(struct_decl->name, type_name, name_len) == 0) {
                    return create_struct_type_from_module(analyzer, module, decl,
                                                          visited_modules);
                }
            } else if (decl->type == DECL_TYPE_ALIAS) {
                ASTTypeAliasDecl* alias_decl = &decl->as.type_alias;
                if (alias_decl->name_length == name_len &&
                    memcmp(alias_decl->name, type_name, name_len) == 0) {
                    return semantic_build_imported_type_alias_type(analyzer, module, alias_decl);
                }
            }
        }
    }

    // Transitive resolution: check the module's own imports for the type.
    // This handles cases like: test.vj imports express/router, and
    // express/router imports express/request (which defines the Request type).
    // Without this, Request wouldn't be resolvable from router's context.
    if (module->ast && module->ast->import_count > 0 && visited_modules &&
        analyzer->module_loader) {
        // Mark current module as visited to prevent cycles
        if (module->resolved_path) {
            if (hashtable_get(visited_modules, module->resolved_path)) {
                return nullptr;  // Already visited, break cycle
            }
            hashtable_set(visited_modules, module->resolved_path, (void*)1);
        }

        for (size_t i = 0; i < module->ast->import_count; i++) {
            VJImportDecl const* imp = module->ast->imports[i];
            if (!imp || !imp->module_path || imp->module_path_length == 0) {
                continue;
            }

            // First honor local import aliases, e.g.:
            // import { App as _App } from "express/app";
            if (imp->kind == IMPORT_NAMED && imp->specifier_count > 0) {
                for (size_t s = 0; s < imp->specifier_count; s++) {
                    VJImportSpecifier const* spec = &imp->specifiers[s];
                    const char* local_name = spec->alias ? spec->alias : spec->name;
                    size_t const local_name_len =
                        spec->alias ? spec->alias_length : spec->name_length;
                    if (!local_name || local_name_len != name_len ||
                        memcmp(local_name, type_name, name_len) != 0) {
                        continue;
                    }

                    char alias_imp_path[512];
                    size_t const alias_plen = imp->module_path_length < sizeof(alias_imp_path) - 1
                                                  ? imp->module_path_length
                                                  : sizeof(alias_imp_path) - 1;
                    memcpy(alias_imp_path, imp->module_path, alias_plen);
                    alias_imp_path[alias_plen] = '\0';

                    const char* from_path = module->resolved_path ? module->resolved_path : nullptr;
                    VJModule* alias_module = module_loader_load(
                        (VJModuleLoader*)analyzer->module_loader, alias_imp_path, from_path);
                    if (!alias_module || !alias_module->ast) {
                        continue;
                    }

                    Type* resolved_alias = resolve_type_from_module_context(
                        analyzer, alias_module, spec->name, spec->name_length, visited_modules);
                    if (resolved_alias &&
                        vj::TypeView(resolved_alias).kind() != vj::TypeKindEnum::Error) {
                        return resolved_alias;
                    }
                }
            }

            // Get the module path as null-terminated string
            char imp_path[512];
            size_t const plen = imp->module_path_length < sizeof(imp_path) - 1
                                    ? imp->module_path_length
                                    : sizeof(imp_path) - 1;
            memcpy(imp_path, imp->module_path, plen);
            imp_path[plen] = '\0';

            // Load the transitively imported module
            const char* from_path = module->resolved_path ? module->resolved_path : nullptr;
            VJModule* trans_module =
                module_loader_load((VJModuleLoader*)analyzer->module_loader, imp_path, from_path);
            if (!trans_module || !trans_module->ast) {
                continue;
            }

            // Check if already visited (cycle detection)
            if (trans_module->resolved_path &&
                hashtable_get(visited_modules, trans_module->resolved_path)) {
                continue;
            }

            // Recursively resolve type from the transitive module
            Type* resolved = resolve_type_from_module_context(analyzer, trans_module, type_name,
                                                              name_len, visited_modules);
            if (resolved && vj::TypeView(resolved).kind() != vj::TypeKindEnum::Error) {
                return resolved;
            }
        }
    }

    return nullptr;  // Type not found
}

static Type* semantic_resolve_module_alias_decl(SemanticAnalyzer* analyzer, VJModule* module,
                                                ASTTypeAliasDecl* alias_decl,
                                                HashTable* visited_modules) {
    if (!analyzer || !alias_decl || !alias_decl->aliased_type) {
        return nullptr;
    }

    Type* resolved = semantic_resolve_type_expr_from_module(
        analyzer, module, alias_decl->aliased_type, visited_modules);
    if (!resolved || vj::TypeView(resolved).kind() == vj::TypeKindEnum::Error) {
        return nullptr;
    }
    return resolved;
}

static ASTTypeAliasDecl* semantic_find_module_alias_decl(VJModule* module,
                                                         const char* name_buffer) {
    if (!module || !module->symbol_table || !name_buffer) {
        return nullptr;
    }

    VJModuleSymbol const* module_entry =
        static_cast<VJModuleSymbol*>(hashtable_get(module->symbol_table, name_buffer));
    if (!module_entry || !module_entry->is_type || !module_entry->declaration) {
        return nullptr;
    }

    ASTDecl* type_decl = module_entry->declaration;
    if (type_decl->type != DECL_TYPE_ALIAS) {
        return nullptr;
    }

    return &type_decl->as.type_alias;
}

static void semantic_validate_type_param_defaults(SemanticAnalyzer* analyzer,
                                                  TypeParam* type_params,
                                                  size_t type_param_count,
                                                  Location location) {
    if (!analyzer || !type_params) {
        return;
    }

    for (size_t i = 0; i < type_param_count; i++) {
        TypeParam const* param = &type_params[i];
        if (!param->default_type || !param->constraint) {
            continue;
        }
        if (type_satisfies_constraint(analyzer->type_ctx, param->default_type,
                                      param->constraint)) {
            continue;
        }

        char default_name[128] = {0};
        char constraint_name[128] = {0};
        type_to_string(param->default_type, default_name, sizeof(default_name));
        type_to_string(param->constraint, constraint_name, sizeof(constraint_name));

        char message[256] = {0};
        snprintf(message, sizeof(message),
                 "Default type '%s' does not satisfy constraint '%s' for parameter '%.*s'",
                 default_name, constraint_name, (int)param->name_length,
                 param->name ? param->name : "?");
        semantic_add_error(analyzer, SEMANTIC_ERR_TYPE_MISMATCH, SEMANTIC_SEVERITY_ERROR,
                           message, (uint32_t)location.line, (uint32_t)location.column);
    }
}

/**
 * @brief Create a struct type from a module's struct declaration
 *
 * This resolves nested field types using the module's context.
 */
static Type* create_struct_type_from_module(SemanticAnalyzer* analyzer, VJModule* module,
                                            ASTDecl* declaration,
                                            HashTable* visited_modules) {
    if (!analyzer || !declaration || declaration->type != DECL_STRUCT) {
        return type_any(analyzer->type_ctx);
    }
    ASTStructDecl* struct_decl = &declaration->as.struct_decl;

    TypeParam* type_params = nullptr;
    size_t const type_param_count = struct_decl->type_param_count;
    if (type_param_count > 0 && struct_decl->type_params) {
        type_params = static_cast<TypeParam*>(
            arena_alloc(analyzer->arena, type_param_count * sizeof(TypeParam)));
        if (!type_params) {
            return type_any(analyzer->type_ctx);
        }
        memset(type_params, 0, type_param_count * sizeof(TypeParam));
        for (size_t i = 0; i < type_param_count; i++) {
            ASTTypeParam const* ast_param = &struct_decl->type_params[i];
            type_params[i].name = ast_param->name;
            type_params[i].name_length = ast_param->name_length;
            if (ast_param->constraint) {
                type_params[i].constraint = semantic_resolve_type_expr_from_module(
                    analyzer, module, ast_param->constraint, visited_modules);
            }
            if (ast_param->default_type) {
                type_params[i].default_type = semantic_resolve_type_expr_from_module(
                    analyzer, module, ast_param->default_type, visited_modules);
            }
        }
        semantic_validate_type_param_defaults(analyzer, type_params, type_param_count,
                                              Location{});
    }

    size_t const field_count = struct_decl->field_count;
    TypeField* fields = nullptr;

    if (field_count > 0) {
        fields =
            static_cast<TypeField*>(arena_alloc(analyzer->arena, field_count * sizeof(TypeField)));
        if (!fields) {
            return type_any(analyzer->type_ctx);
        }

        for (size_t f = 0; f < field_count; f++) {
            ASTStructFieldDecl const* ast_field = &struct_decl->fields[f];

            fields[f].name = ast_field->name;
            fields[f].name_length = ast_field->name_length;
            fields[f].is_optional = false;
            fields[f].is_readonly = ast_field->is_readonly;
            vj::semantic::type_field_set_default(fields[f], ast_field->default_value);

            // Resolve field type
            Type* field_type = type_any(analyzer->type_ctx);
            if (ast_field->type_expr) {
                if (ast_field->type_expr->kind == AST_TYPE_NAMED ||
                    ast_field->type_expr->kind == AST_TYPE_PRIMITIVE) {
                    const char* field_type_name = ast_field->type_expr->as.named.name;
                    size_t const field_type_len = ast_field->type_expr->as.named.length;

                    // First try to resolve from module context
                    Type* resolved = resolve_type_from_module_context(
                        analyzer, module, field_type_name, field_type_len, visited_modules);
                    if (resolved &&
                        vj::TypeView(resolved).kind() != vj::TypeKindEnum::Error) {
                        field_type = resolved;
                    } else {
                        // Fall back to current analyzer's resolution
                        char type_buffer[256];
                        size_t const type_len = field_type_len < sizeof(type_buffer) - 1
                                                    ? field_type_len
                                                    : sizeof(type_buffer) - 1;
                        memcpy(type_buffer, field_type_name, type_len);
                        type_buffer[type_len] = '\0';

                        field_type = semantic_resolve_type(analyzer, type_buffer, type_len);
                        if (!field_type ||
                            vj::TypeView(field_type).kind() == vj::TypeKindEnum::Error) {
                            // Still couldn't resolve - use any
                            field_type = type_any(analyzer->type_ctx);
                        }
                    }
                } else {
                    // Keep imported struct field resolution in the source module's
                    // type context for composite types too. Otherwise nested
                    // function/array/union members can resolve their inner named
                    // types against the current module and collapse imported
                    // param types to TYPE_ERROR/TYPE_ANY.
                    field_type = semantic_resolve_type_expr_from_module(
                        analyzer, module, ast_field->type_expr, visited_modules);
                    if (!field_type ||
                        vj::TypeView(field_type).kind() == vj::TypeKindEnum::Error) {
                        field_type = type_any(analyzer->type_ctx);
                    }
                }
            }
            fields[f].type = field_type;
        }
    }

    Type* result = type_param_count > 0 && type_params
        ? type_struct_generic(analyzer->type_ctx, struct_decl->name,
                              struct_decl->name_length, fields, field_count,
                              type_params, type_param_count)
        : type_struct(analyzer->type_ctx, struct_decl->name, struct_decl->name_length,
                      fields, field_count);
    const char* const owner_path = module && module->resolved_path
        ? module->resolved_path : analyzer->source_path;
    if (!result || !type_struct_set_defining_module(
            analyzer->type_ctx, result, owner_path) ||
        !type_struct_set_declaration_offset(result, declaration->location.offset) ||
        !type_struct_set_definition_declaration(result, declaration)) {
        return type_error(analyzer->type_ctx);
    }
    return result;
}

static Type* create_enum_type_from_module(SemanticAnalyzer* analyzer, VJModule* module,
                                          ASTDecl* declaration) {
    if (!analyzer || !declaration || declaration->type != DECL_ENUM) {
        return type_error(analyzer ? analyzer->type_ctx : nullptr);
    }

    ASTEnumDecl const* const enum_decl = &declaration->as.enum_decl;
    TypeParam* type_params = nullptr;
    size_t const type_param_count = enum_decl->type_param_count;
    if (type_param_count > 0 && enum_decl->type_params) {
        type_params = static_cast<TypeParam*>(
            arena_alloc(analyzer->arena, type_param_count * sizeof(TypeParam)));
        if (!type_params) {
            return type_error(analyzer->type_ctx);
        }
        memset(type_params, 0, type_param_count * sizeof(TypeParam));
        for (size_t index = 0; index < type_param_count; ++index) {
            ASTTypeParam const* const source = &enum_decl->type_params[index];
            TypeParam* const target = &type_params[index];
            target->name = source->name;
            target->name_length = source->name_length;
            if (source->constraint) {
                target->constraint = semantic_resolve_type_expr_from_module(
                    analyzer, module, source->constraint, nullptr);
            }
            if (source->default_type) {
                target->default_type = semantic_resolve_type_expr_from_module(
                    analyzer, module, source->default_type, nullptr);
            }
        }
        semantic_validate_type_param_defaults(analyzer, type_params, type_param_count,
                                              Location{});
    }

    Type* const result = type_param_count > 0 && type_params
        ? type_struct_generic(analyzer->type_ctx, enum_decl->name,
                              enum_decl->name_length, nullptr, 0,
                              type_params, type_param_count)
        : type_struct(analyzer->type_ctx, enum_decl->name,
                      enum_decl->name_length, nullptr, 0);
    if (result) result->as.structure.enum_declaration = enum_decl;
    const char* const owner_path = module && module->resolved_path
        ? module->resolved_path : analyzer->source_path;
    if (!result || !type_struct_set_defining_module(analyzer->type_ctx, result, owner_path) ||
        !type_struct_set_declaration_offset(result, declaration->location.offset) ||
        !type_struct_set_definition_declaration(result, declaration)) {
        return type_error(analyzer->type_ctx);
    }
    return result;
}

static bool semantic_struct_needs_rebuild(Type* type) {
    if (!type) {
        return false;
    }

    Type const* resolved = type_resolve(type);
    if (!resolved || !vj::TypeView(resolved).as_struct()) {
        return false;
    }

    size_t const field_count = type_struct_field_count(resolved);
    if (field_count == 0) {
        return true;
    }

    for (size_t i = 0; i < field_count; i++) {
        const TypeField* field = type_struct_field(resolved, i);
        if (!field || !field->type) {
            return true;
        }

        Type const* field_type = type_resolve(field->type);
        if (!field_type) {
            return true;
        }
        auto const field_view = vj::TypeView(field_type);
        if (field_view.kind() == vj::TypeKindEnum::Unknown ||
            field_view.kind() == vj::TypeKindEnum::Error) {
            return true;
        }
    }

    return false;
}

static Type* semantic_apply_implicit_type_defaults(SemanticAnalyzer* analyzer, Type* type) {
    if (!analyzer || !type || !(vj::TypeView(type).flags() & TYPE_FLAG_GENERIC)) {
        return type;
    }

    Type* instantiated = type_instantiate(analyzer->type_ctx, type, nullptr, 0, analyzer->parameter_assumptions);
    if (instantiated &&
        vj::TypeView(instantiated).kind() != vj::TypeKindEnum::Error) {
        return instantiated;
    }

    // A generic type without defaults remains a valid unresolved generic type
    // until a caller supplies explicit arguments.
    return type;
}

/**
 * @brief Resolve a type expression (ASTTypeExpr) to a Type
 */
static Type* semantic_resolve_type_expr(SemanticAnalyzer* analyzer, ASTTypeExpr* type_expr) { // NOLINT(readability-function-size): type-expression resolution is one exhaustive AST-kind dispatch.
    if (!analyzer || !type_expr) {
        return type_error(analyzer->type_ctx);
    }

    switch (type_expr->kind) {
        case AST_TYPE_NAMED:
        case AST_TYPE_PRIMITIVE:
        case AST_TYPE_GENERIC_PARAM: {
            // Simple named type - delegate to semantic_resolve_type
            Type* resolved = semantic_resolve_type(analyzer, type_expr->as.named.name,
                                                   type_expr->as.named.length);
            return semantic_apply_implicit_type_defaults(analyzer, resolved);
        }

        case AST_TYPE_ARRAY: {
            // Array type [T]
            Type* element_type =
                semantic_resolve_type_expr(analyzer, type_expr->as.array.element_type);
            if (!element_type ||
                vj::TypeView(element_type).kind() == vj::TypeKindEnum::Error) {
                return type_error(analyzer->type_ctx);
            }
            return type_array(analyzer->type_ctx, element_type, type_expr->as.array.size);
        }

        case AST_TYPE_FUNCTION: {
            // Function type (T1, T2) -> R
            Type* return_type = type_void(analyzer->type_ctx);
            if (type_expr->as.function.return_type) {
                return_type =
                    semantic_resolve_type_expr(analyzer, type_expr->as.function.return_type);
            }

            size_t const param_count = type_expr->as.function.param_count;
            std::vector<Type*> param_types(param_count);
            for (size_t i = 0; i < param_count; i++) {
                param_types[i] =
                    semantic_resolve_type_expr(analyzer, type_expr->as.function.param_types[i]);
            }

            return type_function(analyzer->type_ctx, param_types.data(), param_count, return_type,
                                 type_expr->as.function.is_variadic);
        }

        case AST_TYPE_UNION: {
            // Union type A | B | C
            size_t const variant_count = type_expr->as.union_type.member_count;
            std::vector<Type*> variants(variant_count);
            for (size_t i = 0; i < variant_count; i++) {
                variants[i] =
                    semantic_resolve_type_expr(analyzer, type_expr->as.union_type.members[i]);
            }
            return type_union(analyzer->type_ctx, variants.data(), variant_count, nullptr, 0);
        }

        case AST_TYPE_NULLABLE: {
            // Nullable type T?
            Type const* base_type =
                semantic_resolve_type_expr(analyzer, type_expr->as.nullable.inner);
            if (!base_type || vj::TypeView(base_type).kind() == vj::TypeKindEnum::Error) {
                return type_error(analyzer->type_ctx);
            }
            // Create a nullable version of the type
            Type* nullable = static_cast<Type*>(arena_alloc(analyzer->arena, sizeof(Type)));
            if (!nullable) {
                return type_error(analyzer->type_ctx);
            }
            *nullable = *base_type;
            nullable->flags |= TYPE_FLAG_NULLABLE;
            return nullable;
        }

        case AST_TYPE_POINTER: {
            // Pointer type *T
            Type* pointee = semantic_resolve_type_expr(analyzer, type_expr->as.pointer.pointee);
            if (!pointee || vj::TypeView(pointee).kind() == vj::TypeKindEnum::Error) {
                return type_error(analyzer->type_ctx);
            }
            return type_pointer(analyzer->type_ctx, pointee, true);
        }

        case AST_TYPE_REFERENCE: {
            Type* referenced =
                semantic_resolve_type_expr(analyzer, type_expr->as.pointer.pointee);
            if (!referenced ||
                vj::TypeView(referenced).kind() == vj::TypeKindEnum::Error) {
                return type_error(analyzer->type_ctx);
            }
            return type_reference(analyzer->type_ctx, referenced, false);
        }

        case AST_TYPE_APPLIED: {
#ifdef VJ_CPP_PRODUCT_EXECUTION
            if (vj_is_source_task_application(type_expr)) {
                if (type_expr->as.applied.arg_count != 1 || !type_expr->as.applied.type_args) {
                    semantic_add_error(analyzer, SEMANTIC_ERR_TYPE_MISMATCH,
                                       SEMANTIC_SEVERITY_ERROR, "Task requires exactly one result type",
                                       type_expr->location.line, type_expr->location.column);
                    return type_error(analyzer->type_ctx);
                }
                Type* result = semantic_resolve_type_expr(analyzer, type_expr->as.applied.type_args[0]);
                return type_is_error(result) ? result : vj::semantic::type_task(analyzer->type_ctx, result);
            }
#endif

            // Generic type application T<A, B>
            // Resolve base generic type
            Type* base_type = nullptr;
            if (type_expr->as.applied.base) {
                base_type = semantic_resolve_type_expr(analyzer, type_expr->as.applied.base);
            }

            if (!base_type ||
                vj::TypeView(base_type).kind() == vj::TypeKindEnum::Error) {
                return type_error(analyzer->type_ctx);
            }

            // Resolve type arguments
            size_t const arg_count = type_expr->as.applied.arg_count;
            std::vector<Type*> type_args(arg_count);

            for (size_t i = 0; i < arg_count; i++) {
                type_args[i] =
                    semantic_resolve_type_expr(analyzer, type_expr->as.applied.type_args[i]);
                if (!type_args[i] ||
                    vj::TypeView(type_args[i]).kind() == vj::TypeKindEnum::Error) {
                    return type_error(analyzer->type_ctx);
                }
            }

            if (!semantic_validate_applied_type_arity(analyzer, base_type, arg_count,
                                                      type_expr->location)) {
                return type_error(analyzer->type_ctx);
            }

            // Instantiate the generic type with the resolved type arguments
            Type* instantiated =
                type_instantiate(analyzer->type_ctx, base_type, type_args.data(), arg_count, analyzer->parameter_assumptions);
            if (!instantiated ||
                vj::TypeView(instantiated).kind() == vj::TypeKindEnum::Error) {
                // Surface constraint violation error if available
                if (analyzer->type_ctx->last_constraint_error.has_error) {
                    semantic_add_error(analyzer, SEMANTIC_ERR_TYPE_MISMATCH,
                                       SEMANTIC_SEVERITY_ERROR,
                                       analyzer->type_ctx->last_constraint_error.message,
                                       type_expr->location.line, type_expr->location.column);
                    analyzer->type_ctx->last_constraint_error.has_error = false;
                }
                return type_error(analyzer->type_ctx);
            }
            return instantiated;
        }

        default:
            return type_error(analyzer->type_ctx);
    }
}

static bool semantic_attach_interface_bases(SemanticAnalyzer* analyzer,
                                            const ASTInterfaceDecl* interface_decl,
                                            Type* interface_type) {
    if (!analyzer || !interface_decl || !interface_type) {
        return false;
    }
    auto const interface_view = vj::TypeView(interface_type);
    TypeInterface* info = interface_view.mutable_interface();
    if (!info) return false;
    info->base_interfaces = nullptr;
    info->base_count = interface_decl->base_count;
    if (interface_decl->base_count == 0) {
        return true;
    }

    Type** bases = static_cast<Type**>(arena_alloc(
        analyzer->arena, interface_decl->base_count * sizeof(Type*)));
    if (!bases) {
        info->base_count = 0;
        return false;
    }

    for (size_t i = 0; i < interface_decl->base_count; ++i) {
        Type* base = semantic_resolve_type_expr(analyzer,
                                                 interface_decl->base_interfaces[i]);
        if (!base || vj::TypeView(base).kind() == vj::TypeKindEnum::Error ||
            !vj::TypeView(base).as_interface()) {
            info->base_interfaces = nullptr;
            info->base_count = 0;
            return false;
        }
        bases[i] = base;
    }

    info->base_interfaces = bases;
    return true;
}

static Type* semantic_declaration_parameter_variable(SemanticAnalyzer* analyzer,
                                                       const ASTTypeParam* parameter) {
    if (!analyzer) return nullptr;
    if (!parameter || !parameter->name || !parameter->name_length) {
        semantic_add_error(analyzer,SEMANTIC_ERR_INTERNAL,SEMANTIC_SEVERITY_ERROR,
            "Declaration parameter has no name",0,0);
        return nullptr;
    }
    if (auto* existing=analyzer->declarations.parameter_variable(parameter)) return existing;
    const std::string name(parameter->name,parameter->name_length);
    auto* variable=type_var_new(analyzer->type_ctx,name.c_str());
    if (!variable || !analyzer->declarations.publish_parameter_variable(parameter,variable)) {
        semantic_add_error(analyzer,SEMANTIC_ERR_INTERNAL,SEMANTIC_SEVERITY_ERROR,
            "Cannot publish declaration parameter identity",0,0);
        return nullptr;
    }
    return variable;
}

class SemanticParameterAssumptions final {
    SemanticAnalyzer* analyzer_;
    std::size_t previous_;
public:
    explicit SemanticParameterAssumptions(SemanticAnalyzer* analyzer)
        :analyzer_(analyzer),previous_(analyzer->parameter_assumptions.size()) {}
    SemanticParameterAssumptions(const SemanticParameterAssumptions&)=delete;
    SemanticParameterAssumptions& operator=(const SemanticParameterAssumptions&)=delete;
    ~SemanticParameterAssumptions() { analyzer_->parameter_assumptions.resize(previous_); }
    bool add(const ASTTypeParam* parameters,std::size_t count) {
        if (count && !parameters) return false;
        for (std::size_t i=0;i<count;++i) {
            if (!parameters[i].constraint) continue;
            auto* variable=semantic_declaration_parameter_variable(analyzer_,&parameters[i]);
            auto* constraint=semantic_resolve_type_expr(analyzer_,parameters[i].constraint);
            if (!variable || !constraint || type_is_error(constraint)) return false;
            analyzer_->parameter_assumptions.push_back({variable,constraint});
        }
        return true;
    }
};


static Type* semantic_resolve_enum_payload_type(SemanticAnalyzer* analyzer,
                                                const ASTEnumDecl* enum_decl,
                                                ASTTypeExpr* type_expr) {
    if (!analyzer || !type_expr) {
        return type_error(analyzer ? analyzer->type_ctx : nullptr);
    }

    if ((type_expr->kind == AST_TYPE_NAMED || type_expr->kind == AST_TYPE_PRIMITIVE ||
         type_expr->kind == AST_TYPE_GENERIC_PARAM) && enum_decl) {
        for (size_t i = 0; i < enum_decl->type_param_count; ++i) {
            const ASTTypeParam* param = &enum_decl->type_params[i];
            if (param->name_length == type_expr->as.named.length &&
                strncmp(param->name, type_expr->as.named.name, param->name_length) == 0) {
                return semantic_declaration_parameter_variable(analyzer,param);
            }
        }
        return semantic_resolve_type_expr(analyzer, type_expr);
    }

    if (type_expr->kind == AST_TYPE_APPLIED) {
        Type* base = semantic_resolve_enum_payload_type(analyzer, enum_decl,
                                                        type_expr->as.applied.base);
        if (!base || vj::TypeView(base).kind() == vj::TypeKindEnum::Error) {
            return type_error(analyzer->type_ctx);
        }
        size_t const arg_count = type_expr->as.applied.arg_count;
        std::vector<Type*> args(arg_count);
        for (size_t i = 0; i < arg_count; ++i) {
            args[i] = semantic_resolve_enum_payload_type(
                analyzer, enum_decl, type_expr->as.applied.type_args[i]);
            if (!args[i] || vj::TypeView(args[i]).kind() == vj::TypeKindEnum::Error) {
                return type_error(analyzer->type_ctx);
            }
        }
        return type_instantiate(analyzer->type_ctx, base, args.data(), arg_count, analyzer->parameter_assumptions);
    }

    if (type_expr->kind == AST_TYPE_ARRAY) {
        Type* element_type = semantic_resolve_enum_payload_type(
            analyzer, enum_decl, type_expr->as.array.element_type);
        if (!element_type ||
            vj::TypeView(element_type).kind() == vj::TypeKindEnum::Error) {
            return type_error(analyzer->type_ctx);
        }
        return type_array(analyzer->type_ctx, element_type, type_expr->as.array.size);
    }

    return semantic_resolve_type_expr(analyzer, type_expr);
}

/**
 * @brief Resolve a type expression using import-module-local context first.
 */
static Type* semantic_resolve_type_expr_from_module(SemanticAnalyzer* analyzer, VJModule* module, // NOLINT(readability-function-size): imported type-expression resolution keeps module and generic context coupled.
                                                   ASTTypeExpr* type_expr,
                                                   HashTable* visited_modules) {
    if (!analyzer || !type_expr) {
        return type_error(analyzer->type_ctx);
    }

    switch (type_expr->kind) {
        case AST_TYPE_NAMED:
        case AST_TYPE_PRIMITIVE:
        case AST_TYPE_GENERIC_PARAM: {
            const char* type_name = type_expr->as.named.name;
            size_t const type_len = type_expr->as.named.length;

            if (type_len == 0 || !type_name) {
                return type_any(analyzer->type_ctx);
            }

            if (module) {
                Type* resolved = resolve_type_from_module_context(analyzer, module, type_name, type_len,
                                                                  visited_modules);
                if (resolved &&
                    vj::TypeView(resolved).kind() != vj::TypeKindEnum::Error) {
                    return semantic_apply_implicit_type_defaults(analyzer, resolved);
                }
            }

            Type* fallback = semantic_resolve_type(analyzer, type_name, type_len);
            if (fallback &&
                vj::TypeView(fallback).kind() != vj::TypeKindEnum::Error) {
                return semantic_apply_implicit_type_defaults(analyzer, fallback);
            }

            char type_buffer[256];
            size_t const type_buf_len =
                type_len < sizeof(type_buffer) - 1 ? type_len : sizeof(type_buffer) - 1;
            memcpy(type_buffer, type_name, type_buf_len);
            type_buffer[type_buf_len] = '\0';
            Type* builtin_like = type_from_typeof_name(analyzer->type_ctx, type_buffer);
            if (builtin_like) {
                return builtin_like;
            }

            return type_any(analyzer->type_ctx);
        }

        case AST_TYPE_ARRAY: {
            Type* element_type =
                semantic_resolve_type_expr_from_module(analyzer, module,
                                                      type_expr->as.array.element_type,
                                                      visited_modules);
            if (!element_type ||
                vj::TypeView(element_type).kind() == vj::TypeKindEnum::Error) {
                return type_error(analyzer->type_ctx);
            }
            return type_array(analyzer->type_ctx, element_type, type_expr->as.array.size);
        }

        case AST_TYPE_FUNCTION: {
            Type* return_type = type_void(analyzer->type_ctx);
            if (type_expr->as.function.return_type) {
                return_type = semantic_resolve_type_expr_from_module(
                    analyzer, module, type_expr->as.function.return_type, visited_modules);
            }

            size_t const param_count = type_expr->as.function.param_count;
            std::vector<Type*> param_types(param_count);
            for (size_t i = 0; i < param_count; i++) {
                param_types[i] = semantic_resolve_type_expr_from_module(
                    analyzer, module, type_expr->as.function.param_types[i], visited_modules);
            }

            return type_function(analyzer->type_ctx, param_types.data(), param_count, return_type,
                                 type_expr->as.function.is_variadic);
        }

        case AST_TYPE_UNION: {
            size_t const variant_count = type_expr->as.union_type.member_count;
            std::vector<Type*> variants(variant_count);
            for (size_t i = 0; i < variant_count; i++) {
                variants[i] =
                    semantic_resolve_type_expr_from_module(analyzer, module,
                                                          type_expr->as.union_type.members[i],
                                                          visited_modules);
            }
            return type_union(analyzer->type_ctx, variants.data(), variant_count, nullptr, 0);
        }

        case AST_TYPE_NULLABLE: {
            Type const* base_type = semantic_resolve_type_expr_from_module(
                analyzer, module, type_expr->as.nullable.inner, visited_modules);
            if (!base_type ||
                vj::TypeView(base_type).kind() == vj::TypeKindEnum::Error) {
                return type_error(analyzer->type_ctx);
            }
            Type* nullable = static_cast<Type*>(arena_alloc(analyzer->arena, sizeof(Type)));
            if (!nullable) {
                return type_error(analyzer->type_ctx);
            }
            *nullable = *base_type;
            nullable->flags |= TYPE_FLAG_NULLABLE;
            return nullable;
        }

        case AST_TYPE_POINTER: {
            Type* pointee =
                semantic_resolve_type_expr_from_module(analyzer, module, type_expr->as.pointer.pointee,
                                                      visited_modules);
            if (!pointee ||
                vj::TypeView(pointee).kind() == vj::TypeKindEnum::Error) {
                return type_error(analyzer->type_ctx);
            }
            return type_pointer(analyzer->type_ctx, pointee, true);
        }

        case AST_TYPE_REFERENCE: {
            Type* referenced = semantic_resolve_type_expr_from_module(
                analyzer, module, type_expr->as.pointer.pointee, visited_modules);
            if (!referenced ||
                vj::TypeView(referenced).kind() == vj::TypeKindEnum::Error) {
                return type_error(analyzer->type_ctx);
            }
            return type_reference(analyzer->type_ctx, referenced, false);
        }

        case AST_TYPE_APPLIED: {
#ifdef VJ_CPP_PRODUCT_EXECUTION
            if (vj_is_source_task_application(type_expr)) {
                if (type_expr->as.applied.arg_count != 1 || !type_expr->as.applied.type_args)
                    return type_error(analyzer->type_ctx);
                Type* result = semantic_resolve_type_expr_from_module(
                    analyzer, module, type_expr->as.applied.type_args[0], visited_modules);
                return type_is_error(result) ? result : vj::semantic::type_task(analyzer->type_ctx, result);
            }
#endif

            Type* base_type =
                semantic_resolve_type_expr_from_module(analyzer, module, type_expr->as.applied.base,
                                                      visited_modules);
            if (!base_type ||
                vj::TypeView(base_type).kind() == vj::TypeKindEnum::Error) {
                return type_error(analyzer->type_ctx);
            }

            size_t const arg_count = type_expr->as.applied.arg_count;
            std::vector<Type*> args(arg_count);
            for (size_t i = 0; i < arg_count; i++) {
                args[i] = semantic_resolve_type_expr_from_module(
                    analyzer, module, type_expr->as.applied.type_args[i], visited_modules);
                if (!args[i] ||
                    vj::TypeView(args[i]).kind() == vj::TypeKindEnum::Error) {
                    return type_error(analyzer->type_ctx);
                }
            }

            if (!semantic_validate_applied_type_arity(analyzer, base_type, arg_count,
                                                      type_expr->location)) {
                return type_error(analyzer->type_ctx);
            }

            Type* instantiated =
                type_instantiate(analyzer->type_ctx, base_type, args.data(), arg_count, analyzer->parameter_assumptions);
            if (!instantiated ||
                vj::TypeView(instantiated).kind() == vj::TypeKindEnum::Error) {
                if (analyzer->type_ctx && analyzer->type_ctx->last_constraint_error.has_error) {
                    semantic_add_error(
                        analyzer, SEMANTIC_ERR_TYPE_MISMATCH, SEMANTIC_SEVERITY_ERROR,
                        analyzer->type_ctx->last_constraint_error.message,
                        type_expr->location.line, type_expr->location.column);
                    analyzer->type_ctx->last_constraint_error.has_error = false;
                }
                return type_error(analyzer->type_ctx);
            }

            return instantiated;
        }
    }

    return type_any(analyzer->type_ctx);
}

/**
 * @brief Build function type for imported declarations with module-local type context support.
 */
static Type* semantic_build_imported_function_type(SemanticAnalyzer* analyzer, VJModule* module, // NOLINT(readability-function-size): imported function type construction is one ABI-preserving semantic pass.
                                                   ASTFuncDecl* func_decl) {
    if (!analyzer || !func_decl) {
        return type_any(analyzer ? analyzer->type_ctx : nullptr);
    }
    const auto cached = analyzer->imported_function_type_cache.find(func_decl);
    if (cached != analyzer->imported_function_type_cache.end()) {
        return cached->second;
    }
    if (analyzer->package_session) {
        if (Type* package_cached = analyzer->package_session->cached_imported_function_type(func_decl)) {
            analyzer->imported_function_type_cache.emplace(func_decl, package_cached);
            return package_cached;
        }
    }
    const auto cache_concrete_type = [&](Type* type) -> Type* {
        if (type && semantic_has_concrete_function_signature(type)) {
            analyzer->imported_function_type_cache.emplace(func_decl, type);
            if (analyzer->package_session)
                analyzer->package_session->cache_imported_function_type(func_decl, type);
        }
        return type;
    };
    // The package session can resolve a closed structural signature without
    // consulting a foreign module symbol table. Use it first; named identities
    // deliberately return unresolved and continue through the authenticated
    // owner path below.
    if (analyzer->package_session) {
        const auto primitive_annotation = [&](const char* spelling, size_t length) -> Type* {
            bool nullable = length > 0 && spelling[length - 1] == '?';
            size_t base_length = nullable ? length - 1 : length;
            Type* result = nullptr;
            if (base_length == 3 && std::memcmp(spelling, "int", 3) == 0) result = type_int(analyzer->type_ctx);
            else if (base_length == 5 && std::memcmp(spelling, "float", 5) == 0) result = type_float(analyzer->type_ctx);
            else if (base_length == 4 && std::memcmp(spelling, "bool", 4) == 0) result = type_bool(analyzer->type_ctx);
            else if (base_length == 6 && std::memcmp(spelling, "string", 6) == 0) result = type_string(analyzer->type_ctx);
            else if (base_length == 4 && std::memcmp(spelling, "void", 4) == 0) result = type_void(analyzer->type_ctx);
            else if (base_length == 4 && std::memcmp(spelling, "null", 4) == 0) result = type_null(analyzer->type_ctx);
            return result && nullable ? type_nullable(analyzer->type_ctx, result) : result;
        };
        std::vector<Type*> indexed_parameters;
        indexed_parameters.reserve(func_decl->param_count);
        bool complete = true;
        for (size_t index = 0; index < func_decl->param_count; ++index) {
            const ASTParam& parameter = func_decl->params[index];
            Type* parameter_type = nullptr;
            bool parameter_complete = false;
            if (parameter.type_expr) {
                parameter_type = analyzer->package_session->resolve_type_shape(
                    analyzer->type_ctx, parameter.type_expr, &parameter_complete);
            } else if (parameter.type_name && parameter.type_name_length > 0) {
                std::string name(parameter.type_name, parameter.type_name_length);
                parameter_type = primitive_annotation(name.data(), name.size());
                parameter_complete = parameter_type != nullptr;
            }
            if (!parameter_type || !parameter_complete) {
                complete = false;
                break;
            }
            indexed_parameters.push_back(parameter_type);
        }
        Type* indexed_return = nullptr;
        bool return_complete = false;
        if (complete && func_decl->return_type_expr) {
            indexed_return = analyzer->package_session->resolve_type_shape(
                analyzer->type_ctx, func_decl->return_type_expr, &return_complete);
        } else if (complete && func_decl->return_type && func_decl->return_type_length > 0) {
            std::string name(func_decl->return_type, func_decl->return_type_length);
            indexed_return = primitive_annotation(name.data(), name.size());
            return_complete = indexed_return != nullptr;
        } else if (complete) {
            indexed_return = type_void(analyzer->type_ctx);
            return_complete = true;
        }
        if (complete && return_complete && indexed_return) {
            return cache_concrete_type(type_function(
                analyzer->type_ctx, indexed_parameters.data(), indexed_parameters.size(),
                indexed_return, func_decl->is_variadic));
        }
    }
#ifdef VJ_CPP_PRODUCT_EXECUTION
    // Without a defining owner, only the closed shapes above are meaningful.
    // Resolving a foreign annotation in the importer's scope can capture an
    // unrelated same-name nominal and poison the session signature cache.
    if (analyzer->package_session && !module) return nullptr;
    if (module) {
        const auto* definition = vj::semantic::checked_module_function(module, func_decl);
        if (definition) return cache_concrete_type(definition->type);
        // An authenticated semantic-interface module intentionally has no
        // source-owned function body. Its symbol table is the checked
        // definition boundary, so continue through the interface-snapshot
        // lookup below instead of requiring a source owner that the pack
        // deliberately omits.
        if (module->semantic_interface_only) {
            // Fall through to the immutable signature lookup below.
        } else {
            const Location location = func_decl->body ? func_decl->body->location : Location{};
            semantic_add_error(analyzer, SEMANTIC_ERR_INTERNAL, SEMANTIC_SEVERITY_ERROR,
                "Imported function lacks a completely checked defining source owner",
                location.line, location.column);
            return type_error(analyzer->type_ctx);
        }
    }
#endif

    const char* import_profile_module =
        vj_platform_getenv("VJ_IMPORT_TYPE_PROFILE_MODULE");
    const bool profile_import_type = import_profile_module && analyzer->source_path &&
        strstr(analyzer->source_path, import_profile_module) != nullptr;
    const auto import_type_started = profile_import_type ? std::chrono::steady_clock::now()
        : std::chrono::steady_clock::time_point{};
    auto return_import_type = [&](Type* type, const char* mode) {
        if (profile_import_type) {
            const char* owner_path = module && module->resolved_path
                ? module->resolved_path : "<unknown>";
            std::fprintf(stderr,
                         "[VJ_IMPORT_TYPE_PROFILE] importer=%s owner=%s function=%.*s "
                         "mode=%s ms=%.3f\n",
                         analyzer->source_path, owner_path,
                         static_cast<int>(func_decl->name_length),
                         func_decl->name ? func_decl->name : "", mode,
                         std::chrono::duration<double, std::milli>(
                             std::chrono::steady_clock::now() - import_type_started).count());
        }
        return cache_concrete_type(type);
    };

    if (module && module->semantic_symbol_table && func_decl->name && func_decl->name_length > 0) {
        char func_name_buf[256];
        size_t const copy_len = func_decl->name_length < sizeof(func_name_buf) - 1
                                    ? func_decl->name_length
                                    : sizeof(func_name_buf) - 1;
        memcpy(func_name_buf, func_decl->name, copy_len);
        func_name_buf[copy_len] = '\0';

        Symbol const* resolved_func_sym =
            symbol_table_lookup((SymbolTable*)module->semantic_symbol_table, func_name_buf);
        if (resolved_func_sym && resolved_func_sym->type &&
            vj::TypeView(resolved_func_sym->type).kind() != vj::TypeKindEnum::Error) {
            Type const* resolved_type = type_resolve(resolved_func_sym->type);
            auto const* resolved_function = resolved_type
                                               ? vj::TypeView(resolved_type).as_function()
                                               : nullptr;
            // An authenticated semantic-interface module is already a
            // compiler-owned signature snapshot. Re-validating every
            // parameter and return type against the module's transitive AST
            // graph defeats the snapshot boundary and causes repeated cached
            // module loads for every imported function. Fully validated
            // source-module signatures are also immutable loader-owned
            // snapshots; their module arenas outlive every importing analyzer.
            if (module->semantic_interface_only && resolved_function &&
                semantic_has_concrete_function_signature(resolved_func_sym->type)) {
                // A packed declaration is an authenticated signature source,
                // but its synthesized AST still carries source-level
                // modifiers that must survive hydration. Reapply a nullable
                // return annotation when the restored function graph lost
                // that modifier at the intrinsic boundary.
                if (func_decl->return_type_expr &&
                    func_decl->return_type_expr->kind == AST_TYPE_NULLABLE &&
                    !(resolved_function->return_type->flags & TYPE_FLAG_NULLABLE)) {
                    Type* annotated_return = semantic_resolve_type_expr(
                        analyzer, func_decl->return_type_expr);
                    if (annotated_return &&
                        (annotated_return->flags & TYPE_FLAG_NULLABLE)) {
                        Type* corrected = type_function(
                            analyzer->type_ctx, resolved_function->param_types,
                            resolved_function->param_count, annotated_return,
                            resolved_function->is_variadic);
                        if (corrected) {
                            corrected->as.function.min_arity = resolved_function->min_arity;
                            corrected->flags = resolved_func_sym->type->flags;
                            return return_import_type(corrected, "interface-annotated");
                        }
                    }
                }
                return return_import_type(resolved_func_sym->type, "interface-snapshot");
            }
            if (module->semantic_signatures_validated && resolved_function &&
                semantic_has_concrete_function_signature(resolved_func_sym->type)) {
                return return_import_type(resolved_func_sym->type, "validated-signature");
            }
            if (module->semantic_interface_only && resolved_function &&
                resolved_function->return_type &&
                vj::TypeView(type_resolve(resolved_function->return_type)).kind() !=
                    vj::TypeKindEnum::Any &&
                vj::TypeView(type_resolve(resolved_function->return_type)).kind() !=
                    vj::TypeKindEnum::Unknown &&
                vj::TypeView(type_resolve(resolved_function->return_type)).kind() !=
                    vj::TypeKindEnum::Error) {
                return return_import_type(resolved_func_sym->type, "concrete-interface");
            }
            if (resolved_function &&
                resolved_function->param_count == func_decl->param_count &&
                resolved_function->is_variadic == func_decl->is_variadic &&
                semantic_has_concrete_function_signature(resolved_func_sym->type) &&
                semantic_function_symbol_matches_decl(analyzer, module, func_decl,
                                                      resolved_func_sym->type)) {
                return return_import_type(resolved_func_sym->type, "validated-match");
            }
        }
    }

    HashTable* visited = hashtable_create(16);

    size_t const param_count = func_decl->param_count;
    std::vector<Type*> param_types(param_count);
    for (size_t i = 0; i < param_count; i++) {
            ASTParam const* param = &func_decl->params[i];
            Type* pt = type_any(analyzer->type_ctx);

            if (param->type_expr) {
                pt = semantic_resolve_type_expr_from_module(analyzer, module, param->type_expr, visited);
                if (!pt || vj::TypeView(pt).kind() == vj::TypeKindEnum::Error) {
                    pt = type_any(analyzer->type_ctx);
                }
            } else if (param->type_name && param->type_name_length > 0) {
                pt = resolve_type_from_module_context(analyzer, module, param->type_name,
                                                     param->type_name_length, visited);
                if (!pt || vj::TypeView(pt).kind() == vj::TypeKindEnum::Error) {
                    pt = semantic_resolve_type(analyzer, param->type_name, param->type_name_length);
                }
                if (!pt || vj::TypeView(pt).kind() == vj::TypeKindEnum::Error) {
                    char tn[64];
                    size_t const tl = param->type_name_length < sizeof(tn) - 1
                                          ? param->type_name_length
                                          : sizeof(tn) - 1;
                    memcpy(tn, param->type_name, tl);
                    tn[tl] = '\0';
                    pt = type_from_typeof_name(analyzer->type_ctx, tn);
                }
                if (!pt) {
                    pt = type_any(analyzer->type_ctx);
                }
            }

        param_types[i] = pt;
    }

    Type* return_type = type_unknown(analyzer->type_ctx);
    if (func_decl->return_type_expr) {
        return_type = semantic_resolve_type_expr_from_module(analyzer, module,
                                                             func_decl->return_type_expr,
                                                             visited);
        if (!return_type ||
            vj::TypeView(return_type).kind() == vj::TypeKindEnum::Error) {
            return_type = type_unknown(analyzer->type_ctx);
        }
    } else if (func_decl->return_type && func_decl->return_type_length > 0) {
        Type* rt = resolve_type_from_module_context(analyzer, module, func_decl->return_type,
                                                    func_decl->return_type_length, visited);
        if (!rt || vj::TypeView(rt).kind() == vj::TypeKindEnum::Error) {
            rt = semantic_resolve_type(analyzer, func_decl->return_type, func_decl->return_type_length);
        }
        if (!rt || vj::TypeView(rt).kind() == vj::TypeKindEnum::Error) {
            char rtn[64];
            size_t const rl = func_decl->return_type_length < sizeof(rtn) - 1
                                  ? func_decl->return_type_length
                                  : sizeof(rtn) - 1;
            memcpy(rtn, func_decl->return_type, rl);
            rtn[rl] = '\0';
            rt = type_from_typeof_name(analyzer->type_ctx, rtn);
        }
        if (rt) {
            return_type = rt;
        }
    }


    if (visited) {
        hashtable_destroy(visited);
    }

#ifdef VJ_CPP_PRODUCT_EXECUTION
    // Imported callable signatures describe Task completion separately from the
    // source async body's return annotation, just like declaration checking.
    if (func_decl->is_async) return_type = vj::semantic::type_task(analyzer->type_ctx, return_type);
#endif
    Type* function_type = type_function(analyzer->type_ctx, param_types.data(), param_count,
                                        return_type, func_decl->is_variadic);
    semantic_apply_param_arity(function_type, func_decl->params, func_decl->param_count);
    return return_import_type(function_type, "reconstructed");
}

static Type* semantic_build_imported_type_alias_type(SemanticAnalyzer* analyzer, VJModule* module,
                                                     ASTTypeAliasDecl* alias_decl) {
    if (!analyzer || !alias_decl) {
        return type_any(analyzer ? analyzer->type_ctx : nullptr);
    }

    // Prefer the defining module's already-resolved alias Type* so recursive
    // `export type T = ... | [T]` imports do not re-enter body resolution.
    if (module && module->semantic_symbol_table && alias_decl->name &&
        alias_decl->name_length > 0) {
        char name_buffer[256];
        size_t const copy_len = alias_decl->name_length < sizeof(name_buffer) - 1
                                    ? alias_decl->name_length
                                    : sizeof(name_buffer) - 1;
        memcpy(name_buffer, alias_decl->name, copy_len);
        name_buffer[copy_len] = '\0';
        Symbol const* existing =
            symbol_table_lookup((SymbolTable*)module->semantic_symbol_table, name_buffer);
    if (existing && existing->type &&
        vj::TypeView(existing->type).kind() != vj::TypeKindEnum::Any &&
        vj::TypeView(existing->type).kind() != vj::TypeKindEnum::Unknown &&
        vj::TypeView(existing->type).kind() != vj::TypeKindEnum::Error) {
            auto const* alias = vj::TypeView(existing->type).as_alias();
            if (alias && alias->is_resolved) {
                return existing->type;
            }
        }
    }

    TypeParam* type_params = nullptr;
    size_t type_param_count = alias_decl->type_param_count;
    if (type_param_count > 0 && alias_decl->type_params) {
        type_params = static_cast<TypeParam*>(
            arena_alloc(analyzer->arena, sizeof(TypeParam) * type_param_count));
        if (!type_params) {
            type_param_count = 0;
        } else {
            for (size_t i = 0; i < type_param_count; i++) {
                type_params[i].name = alias_decl->type_params[i].name;
                type_params[i].name_length = alias_decl->type_params[i].name_length;
                type_params[i].constraint = nullptr;
                type_params[i].default_type = nullptr;
            }
        }
    }

    bool entered_alias_scope = false;
    if (type_param_count > 0 && alias_decl->type_params) {
        semantic_enter_scope(analyzer, SCOPE_BLOCK, alias_decl->name);
        entered_alias_scope = true;
        for (size_t i = 0; i < type_param_count; ++i) {
            ASTTypeParam const* param = &alias_decl->type_params[i];
            if (!param->name || param->name_length == 0) {
                continue;
            }
            char param_name[256];
            size_t const param_length = param->name_length < sizeof(param_name) - 1
                                            ? param->name_length
                                            : sizeof(param_name) - 1;
            memcpy(param_name, param->name, param_length);
            param_name[param_length] = '\0';
            SourceLocation const param_location = source_location_create(nullptr, 0, 0, 0);
            Symbol* param_symbol = symbol_table_define(
                analyzer->symbol_table, param_name, SYMBOL_TYPE_PARAM, SYMBOL_FLAG_NONE,
                param_location);
            if (param_symbol) {
                Type* param_type = type_var_new(analyzer->type_ctx, param_name);
                if (param_type) {
                    symbol_set_type(param_symbol, param_type);
                }
            }
        }
    }

    Type* aliased_type = nullptr;
    if (alias_decl->aliased_type) {
        HashTable* visited = hashtable_create(16);

        aliased_type = semantic_resolve_type_expr_from_module(
            analyzer, module, alias_decl->aliased_type, visited);

        if (visited) {
            hashtable_destroy(visited);
        }

        if ((!aliased_type ||
             vj::TypeView(aliased_type).kind() == vj::TypeKindEnum::Error ||
             vj::TypeView(aliased_type).kind() == vj::TypeKindEnum::Any ||
             vj::TypeView(aliased_type).kind() == vj::TypeKindEnum::Unknown) &&
            (alias_decl->aliased_type->kind == AST_TYPE_NAMED ||
             alias_decl->aliased_type->kind == AST_TYPE_PRIMITIVE ||
             alias_decl->aliased_type->kind == AST_TYPE_GENERIC_PARAM)) {
            const char* alias_name = alias_decl->aliased_type->as.named.name;
            size_t const alias_name_len = alias_decl->aliased_type->as.named.length;

            aliased_type = resolve_type_from_module_context(analyzer, module, alias_name,
                                                            alias_name_len, nullptr);
            if ((!aliased_type ||
                 vj::TypeView(aliased_type).kind() == vj::TypeKindEnum::Error ||
                 vj::TypeView(aliased_type).kind() == vj::TypeKindEnum::Any ||
                 vj::TypeView(aliased_type).kind() == vj::TypeKindEnum::Unknown) && alias_name &&
                alias_name_len > 0) {
                aliased_type =
                    semantic_resolve_type(analyzer, alias_name, alias_name_len);
            }
        }
    }

    if (entered_alias_scope) {
        semantic_exit_scope(analyzer);
    }


    if (!aliased_type ||
        vj::TypeView(aliased_type).kind() == vj::TypeKindEnum::Error ||
        vj::TypeView(aliased_type).kind() == vj::TypeKindEnum::Any ||
        vj::TypeView(aliased_type).kind() == vj::TypeKindEnum::Unknown) {
        return type_any(analyzer->type_ctx);
    }

    return type_alias(analyzer->type_ctx, alias_decl->name, alias_decl->name_length,
                      aliased_type, type_params, type_param_count);
}

static SymbolKind semantic_imported_symbol_kind(const VJModuleSymbol* sym_info) {
    if (!sym_info) {
        return SYMBOL_VARIABLE;
    }
    if (sym_info->is_module) {
        return SYMBOL_MODULE;
    }
    if (sym_info->is_function) {
        return SYMBOL_FUNCTION;
    }
    if (sym_info->is_variable) {
        return SYMBOL_VARIABLE;
    }
    if (sym_info->is_type && sym_info->declaration) {
        ASTDecl const* declaration = semantic_unwrap_export_decl(sym_info->declaration);
        if (!declaration) return SYMBOL_TYPE;
        switch (declaration->type) {
            case DECL_STRUCT:
                return SYMBOL_STRUCT;
            case DECL_ENUM:
                return SYMBOL_ENUM;
            case DECL_INTERFACE:
                return SYMBOL_INTERFACE;
            case DECL_TYPE_ALIAS:
                return SYMBOL_TYPE_ALIAS;
            default:
                return SYMBOL_TYPE;
        }
    }
    return SYMBOL_VARIABLE;
}

static VJModule* semantic_imported_symbol_owner(SemanticAnalyzer* analyzer,
                                                VJModule* imported_module,
                                                const VJModuleSymbol* sym_info) {
    if (!analyzer || !analyzer->module_loader || !sym_info ||
        !sym_info->origin_module_path || sym_info->origin_module_path_length == 0) {
        return imported_module;
    }
    VJModule* owner = module_loader_get_semantic_ready_module(
        static_cast<VJModuleLoader*>(analyzer->module_loader),
        sym_info->origin_module_path);
    // An authenticated interface pack is intentionally not semantic-ready in
    // the source-owner sense, but it is still the canonical definition
    // identity until demand-driven promotion. Preserve that owner so checked
    // bindings can be rebound when the body is later promoted.
    if (!owner) {
        owner = module_loader_get_cached(static_cast<VJModuleLoader*>(analyzer->module_loader),
                                         sym_info->origin_module_path);
    }
    return owner ? owner : imported_module;
}

static const Symbol* semantic_imported_function_definition(const VJModule* owner,
                                                          const ASTDecl* declaration,
                                                          const char* name) {
    if (!owner || !owner->semantic_symbol_table || !declaration || !name ||
        (!module_is_ready_for_semantic_reuse(owner) && !module_is_authenticated_executable_owner(owner))) return nullptr;
    for (const auto* candidate=symbol_table_lookup(static_cast<SymbolTable*>(owner->semantic_symbol_table),name);
         candidate;candidate=symbol_table_overload_next(candidate)) {
        if (candidate->kind!=SYMBOL_FUNCTION || candidate->declaration!=declaration) continue;
        if (candidate->definition_owner==owner) return candidate;
        if (!candidate->definition_owner && owner->semantic_analyzer) {
            const auto* record=owner->semantic_analyzer->declarations.find(declaration);
            if (record && record->symbol==candidate && record->signature_resolved && record->body_checked)
                return candidate;
        }
    }
    return nullptr;
}

static void semantic_set_imported_symbol_linkage(Symbol* symbol,
                                                 const VJModuleSymbol* sym_info,
                                                 VJModule* defining_owner) {
    if (!symbol || !sym_info) return;
    symbol->definition_owner = defining_owner &&
        (!sym_info->origin_module_path ||
         (defining_owner->resolved_path &&
          strcmp(defining_owner->resolved_path, sym_info->origin_module_path) == 0))
        ? defining_owner : nullptr;
    symbol->link_name = sym_info->link_name ? sym_info->link_name : sym_info->name;
    symbol->compiler_host_identity = sym_info->compiler_host_identity;
    if (sym_info->origin_module_path) {
        symbol->module_path = sym_info->origin_module_path;
    } else {
        symbol->module_path = defining_owner ? defining_owner->resolved_path : nullptr;
    }
    // Export tables carry the public declaration identity, while compiler
    // host capabilities live in the owner's semantic symbol table. Preserve
    // that identity across ordinary named imports so an intrinsic export is
    // still lowered as a host call instead of an executable source function.
    if (defining_owner && defining_owner->semantic_symbol_table) {
        const char* owner_name = sym_info->link_name ? sym_info->link_name : sym_info->name;
        const Symbol* owner_symbol = sym_info->is_function
            ? semantic_imported_function_definition(defining_owner,sym_info->declaration,owner_name)
            : owner_name
            ? symbol_table_lookup(static_cast<SymbolTable*>(defining_owner->semantic_symbol_table),
                                  owner_name)
            : nullptr;
        if (owner_symbol) {
            symbol->compiler_host_identity = owner_symbol->compiler_host_identity;
            symbol->function_effects = owner_symbol->function_effects;
            symbol->overload_index = owner_symbol->overload_index;
            if (owner_symbol->declaration) symbol->declaration = owner_symbol->declaration;
        }
    }
    // Intrinsic owners may be materialized through an interface clone before
    // the source owner table is promoted. The provider registry is the
    // canonical identity source, so recover the host identity by owner path
    // and exported link name instead of forcing every clone to retain it.
    if (symbol->compiler_host_identity == 0 && defining_owner &&
        defining_owner->resolved_path && symbol->link_name) {
        const VJIntrinsicModuleSource* intrinsic =
            vj_intrinsic_module_by_virtual_path(defining_owner->resolved_path);
        const VJIntrinsicFunction* exported = intrinsic
            ? vj_intrinsic_function_by_name(intrinsic, symbol->link_name,
                                            std::strlen(symbol->link_name))
            : nullptr;
        if (exported) {
            symbol->compiler_host_identity = static_cast<uint32_t>(exported->identity);
        }
    }
}

static void semantic_set_imported_function_effect(SemanticAnalyzer* analyzer, Symbol* symbol,
                                                   const char* exported_name,
                                                   size_t exported_name_length) {
    if (!analyzer || !analyzer->module_loader || !symbol ||
        symbol->kind != SYMBOL_FUNCTION || !symbol->module_path || !symbol->name) {
        return;
    }
    // An admitted declaration owns effects for every import spelling. Trusted
    // category tables must not overwrite that checked contract with UNKNOWN.
    const char* definition_name=symbol->link_name && *symbol->link_name?symbol->link_name:symbol->name;
    if (const auto* canonical=semantic_imported_function_definition(
            symbol->definition_owner,symbol->declaration,definition_name)) {
        symbol->function_effects=canonical->function_effects;
        return;
    }
    VJModuleResolverConfig const* config =
        &static_cast<VJModuleLoader*>(analyzer->module_loader)->config;
    if (!config->std_lib_path) {
        return;
    }
    const char* trusted_stdlib_path = analyzer->canonical_stdlib_path;
    if (!trusted_stdlib_path || strcmp(trusted_stdlib_path, config->std_lib_path) != 0) {
        trusted_stdlib_path = semantic_canonical_stdlib_path(
            analyzer->arena, config->std_lib_path);
    }
    if (!trusted_stdlib_path) {
        trusted_stdlib_path = config->std_lib_path;
    }
    std::string_view const public_name =
        (exported_name && exported_name_length > 0)
            ? std::string_view(exported_name, exported_name_length)
            : std::string_view(symbol->name);
    symbol->function_effects = vj_std_path_function_effect_for_trusted_export(
        trusted_stdlib_path, symbol->module_path, public_name);
    if (!vj_function_effect_is_known(symbol->function_effects)) {
        symbol->function_effects = vj_std_fs_function_effect_for_trusted_export(
            trusted_stdlib_path, symbol->module_path, public_name);
    }
    if (!vj_function_effect_is_known(symbol->function_effects)) {
        symbol->function_effects = vj_std_string_function_effect_for_trusted_export(
            trusted_stdlib_path, symbol->module_path, public_name);
    }
    if (!vj_function_effect_is_known(symbol->function_effects)) {
        symbol->function_effects = vj_std_math_function_effect_for_trusted_export(
            trusted_stdlib_path, symbol->module_path, public_name);
    }
    if (!vj_function_effect_is_known(symbol->function_effects)) {
        symbol->function_effects = vj_std_array_function_effect_for_trusted_export(
            trusted_stdlib_path, symbol->module_path, public_name);
    }
    if (!vj_function_effect_is_known(symbol->function_effects)) {
        symbol->function_effects = vj_std_bytes_function_effect_for_trusted_export(
            trusted_stdlib_path, symbol->module_path, public_name);
    }
    if (!vj_function_effect_is_known(symbol->function_effects)) {
        symbol->function_effects = vj_std_object_function_effect_for_trusted_export(
            trusted_stdlib_path, symbol->module_path, public_name);
    }
    if (!vj_function_effect_is_known(symbol->function_effects)) {
        symbol->function_effects = vj_std_collections_function_effect_for_trusted_export(
            trusted_stdlib_path, symbol->module_path, public_name);
    }
    if (!vj_function_effect_is_known(symbol->function_effects)) {
        symbol->function_effects = vj_std_markdown_function_effect_for_trusted_export(
            trusted_stdlib_path, symbol->module_path, public_name);
    }
    if (!vj_function_effect_is_known(symbol->function_effects)) {
        symbol->function_effects = vj_std_process_function_effect_for_trusted_export(
            trusted_stdlib_path, symbol->module_path, public_name);
    }
    if (!vj_function_effect_is_known(symbol->function_effects)) {
        symbol->function_effects = vj_std_time_function_effect_for_trusted_export(
            trusted_stdlib_path, symbol->module_path, public_name);
    }
    if (!vj_function_effect_is_known(symbol->function_effects)) {
        symbol->function_effects = vj_std_net_function_effect_for_trusted_export(
            trusted_stdlib_path, symbol->module_path, public_name);
    }
    if (!vj_function_effect_is_known(symbol->function_effects)) {
        symbol->function_effects = vj_std_re_function_effect_for_trusted_export(
            trusted_stdlib_path, symbol->module_path, public_name);
    }
}

static void semantic_set_imported_enum_declaration(Symbol* symbol,
                                                   const VJModuleSymbol* sym_info) {
    if (!symbol || !sym_info || !sym_info->is_type || !sym_info->declaration) return;
    ASTDecl* declaration = semantic_unwrap_export_decl(sym_info->declaration);
    if (declaration && declaration->type == DECL_ENUM) {
        symbol->enum_decl = &declaration->as.enum_decl;
    }
}

static Symbol* semantic_publish_named_import(SemanticAnalyzer* analyzer,
                                             const char* name, SymbolKind kind,
                                             uint32_t flags, SourceLocation location) {
    // Explicit imports shadow the importing scope's prelude. Reuse only a
    // local builtin slot; dependency and parent-scope symbols are never mutated.
    if (auto* existing = symbol_table_lookup_local(analyzer->symbol_table, name)) {
        if (!(existing->flags & SYMBOL_FLAG_BUILTIN)) return nullptr;
        symbol_rebind_builtin(existing, kind, flags, location);
        return existing;
    }
    return symbol_table_define(analyzer->symbol_table, name, kind, flags, location);
}

static bool semantic_try_bind_package_import(SemanticAnalyzer* analyzer,
                                              ASTDecl* import_declaration) {
    if (!analyzer || !analyzer->package_session || !import_declaration ||
        import_declaration->type != DECL_IMPORT || !import_declaration->as.import) {
        return false;
    }
    const VJImportDecl* import = import_declaration->as.import;
    if ((import->kind == IMPORT_NAMESPACE || import->kind == IMPORT_MODULE_ALIAS) &&
        import->module_path && import->module_path_length > 0) {
        if (import->module_path_length >= 4 &&
            std::memcmp(import->module_path, "std.", 4) == 0) {
            return false;
        }
        const char* alias = import->namespace_alias;
        std::size_t alias_length = import->namespace_alias_length;
        if ((!alias || alias_length == 0) && import->specifier_count > 0) {
            alias = import->specifiers[0].alias;
            alias_length = import->specifiers[0].alias_length;
        }
        if (!alias || alias_length == 0) return false;
        const std::string module_spelling(import->module_path, import->module_path_length);
        const char* canonical = analyzer->package_session->lookup_module_path(
            module_spelling.c_str(), analyzer->source_path);
        if (!canonical) return false;
        const std::string local_name(alias, alias_length);
        if (symbol_table_lookup_local(analyzer->symbol_table, local_name.c_str())) return false;
        const SourceLocation location = source_location_create(
            nullptr, static_cast<uint32_t>(import_declaration->location.line),
            static_cast<uint32_t>(import_declaration->location.column),
            static_cast<uint32_t>(import_declaration->location.offset));
        Symbol* symbol = symbol_table_define(analyzer->symbol_table, local_name.c_str(),
                                             SYMBOL_MODULE,
                                             SYMBOL_FLAG_IMPORTED | SYMBOL_FLAG_PACKAGE_INDEXED,
                                             location);
        if (!symbol) return false;
        symbol->module_path = semantic_arena_strdup(analyzer->arena, canonical);
        // If the dependency has already reached its checked owner state, bind
        // that identity while collecting this import. Dependency analyzers are
        // validated before the package entry publishes the final owner pass;
        // delaying this edge would force every qualified member expression
        // through loader resolution during validation.
        VJModule* admitted = analyzer->module_loader
            ? analyzer->package_session->lookup_loader_module(canonical) : nullptr;
        VJModule* owner = admitted && module_is_ready_for_semantic_reuse(admitted)
            ? module_loader_get_definition_owner(
                static_cast<VJModuleLoader*>(analyzer->module_loader), canonical)
            : nullptr;
        if (owner && module_is_ready_for_semantic_reuse(owner)) {
            symbol->definition_owner = owner;
            symbol->module = owner;
            const_cast<VJImportDecl*>(import)->resolved_module = owner;
        }
        symbol_mark_initialized(symbol);
        return true;
    }
    if (import->kind != IMPORT_NAMED || !import->specifiers || import->specifier_count == 0) {
        return false;
    }

    struct Candidate {
        const vj::PackageCompilationSession::Declaration* declaration;
        const char* local_name;
        std::size_t local_length;
        Type* type;
        SymbolKind kind;
    };
    std::vector<Candidate> candidates;
    candidates.reserve(import->specifier_count);
    const std::string module_spelling(import->module_path, import->module_path_length);
    const char* canonical_module = analyzer->package_session->lookup_module_path(
        module_spelling.c_str(), analyzer->source_path);
    if (!canonical_module) return false;
    for (std::size_t index = 0; index < import->specifier_count; ++index) {
        const VJImportSpecifier& spec = import->specifiers[index];
        const char* local_name = spec.alias ? spec.alias : spec.name;
        const std::size_t local_length = spec.alias ? spec.alias_length : spec.name_length;
        const auto* declaration = analyzer->package_session->lookup_export_canonical(
            canonical_module, spec.name, spec.name_length);
        if (!declaration || !declaration->declaration || !local_name || local_length == 0) {
            return false;
        }
        ASTDecl* unwrapped = semantic_unwrap_export_decl(declaration->declaration);
        if (!unwrapped) return false;
        Type* imported_type = nullptr;
        SymbolKind imported_kind = SYMBOL_VARIABLE;
        switch (unwrapped->type) {
            case DECL_FUNCTION:
                imported_kind = SYMBOL_FUNCTION;
                if (const char* origin = analyzer->package_session->origin_path(declaration)) {
                    const VJModule* owner = analyzer->package_session->definition_owner(origin);
                    if (const Symbol* definition = semantic_imported_function_definition(
                            owner, declaration->declaration, declaration->name.c_str())) {
                        imported_type = definition->type;
                    }
                }
                if (!imported_type) {
                    imported_type = semantic_build_imported_function_type(
                        analyzer, nullptr, &unwrapped->as.func);
                }
                if (!imported_type || vj::TypeView(type_resolve(imported_type)).kind() !=
                                              vj::TypeKindEnum::Function ||
                    !semantic_has_concrete_function_signature(imported_type)) {
                    return false;
                }
                break;
            case DECL_STRUCT:
                imported_kind = SYMBOL_STRUCT;
                break;
            case DECL_ENUM:
                imported_kind = SYMBOL_ENUM;
                break;
            case DECL_INTERFACE:
                imported_kind = SYMBOL_INTERFACE;
                break;
            case DECL_TYPE_ALIAS:
                imported_kind = SYMBOL_TYPE_ALIAS;
                break;
            case DECL_VARIABLE:
                imported_kind = SYMBOL_VARIABLE;
                break;
            default:
                return false;
        }
        if (imported_kind != SYMBOL_FUNCTION) {
            if (const char* origin = analyzer->package_session->origin_path(declaration)) {
                VJModule* owner = analyzer->package_session->definition_owner(origin);
                if (owner && owner->semantic_symbol_table) {
                    const Symbol* owner_symbol = symbol_table_lookup(
                        static_cast<SymbolTable*>(owner->semantic_symbol_table),
                        declaration->name.c_str());
                    if (owner_symbol && owner_symbol->type) imported_type = owner_symbol->type;
                }
            }
        }
        const auto* existing = symbol_table_lookup_local(analyzer->symbol_table,
                                      std::string(local_name, local_length).c_str());
        if (existing && !(existing->flags & SYMBOL_FLAG_BUILTIN)) {
            return false;
        }
        candidates.push_back({declaration, local_name, local_length, imported_type, imported_kind});
    }

    const SourceLocation location = source_location_create(
        nullptr, static_cast<uint32_t>(import_declaration->location.line),
        static_cast<uint32_t>(import_declaration->location.column),
        static_cast<uint32_t>(import_declaration->location.offset));
    for (const Candidate& candidate : candidates) {
        const std::string local_name(candidate.local_name, candidate.local_length);
        Symbol* symbol = semantic_publish_named_import(analyzer, local_name.c_str(),
                                             candidate.kind,
                                             SYMBOL_FLAG_IMPORTED | SYMBOL_FLAG_PACKAGE_INDEXED,
                                             location);
        if (!symbol) return false;
        symbol->declaration = candidate.declaration->declaration;
        symbol->link_name = semantic_arena_strdup(
            analyzer->arena, candidate.declaration->name.c_str());
        const char* origin = analyzer->package_session->origin_path(candidate.declaration);
        symbol->module_path = origin ? semantic_arena_strdup(analyzer->arena, origin) : nullptr;
        symbol->type = candidate.type;
        if (candidate.kind == SYMBOL_ENUM && origin) {
            VJModule* owner = analyzer->package_session->definition_owner(origin);
            const VJModuleSymbol* module_symbol = owner ? module_get_symbol(
                owner, candidate.declaration->name.c_str(), candidate.declaration->name.size()) : nullptr;
            ASTDecl* enum_decl = semantic_unwrap_export_decl(candidate.declaration->declaration);
            if (module_symbol && enum_decl && enum_decl->type == DECL_ENUM) {
                symbol->enum_decl = &enum_decl->as.enum_decl;
                semantic_import_enum_variants(analyzer, owner, module_symbol,
                                              symbol->name, location);
            }
        }
        if (candidate.kind == SYMBOL_FUNCTION) {
            semantic_set_imported_function_effect(
                analyzer, symbol, candidate.declaration->name.c_str(),
                candidate.declaration->name.size());
        }
        symbol_mark_initialized(symbol);
    }
    return true;
}

static bool semantic_admit_package_indexed_owners(SemanticAnalyzer* analyzer) {
    if (!analyzer || !analyzer->package_session || !analyzer->module_loader) return true;
    auto* loader = static_cast<VJModuleLoader*>(analyzer->module_loader);
    struct PendingImportedStruct final {
        VJModule* owner;
        ASTStructDecl* declaration;
        Type* type;
        const char* local_name;
        SourceLocation location;
    };
    std::vector<PendingImportedStruct> pending_imported_structs;
    const auto package_owner = [&](const char* canonical) -> VJModule* {
        if (!canonical || canonical[0] == '\0') return nullptr;
        return analyzer->package_session->definition_owner(canonical);
    };
    for (ASTDecl* import_declaration : analyzer->pending_import_bindings) {
        if (!import_declaration || !import_declaration->as.import) continue;
        const VJImportDecl* import = import_declaration->as.import;
        // Standard and intrinsic modules retain their authenticated host
        // contract owner. They are intentionally outside the application
        // package admission graph; the normal module path resolves them
        // against the installed semantic interface or intrinsic provider.
        if (import->module_path &&
            ((import->module_path_length >= 4 &&
              std::memcmp(import->module_path, "std.", 4) == 0) ||
             (import->module_path_length >= 10 &&
              std::memcmp(import->module_path, "intrinsic.", 10) == 0))) {
            continue;
        }
        const std::string module_spelling(import->module_path, import->module_path_length);
        VJModule* edge_owner = nullptr;
        if (import->kind == IMPORT_NAMESPACE || import->kind == IMPORT_MODULE_ALIAS) {
            const char* alias = import->namespace_alias;
            std::size_t alias_length = import->namespace_alias_length;
            if ((!alias || alias_length == 0) && import->specifier_count > 0) {
                alias = import->specifiers[0].alias;
                alias_length = import->specifiers[0].alias_length;
            }
            if (!alias || alias_length == 0) continue;
            Symbol* symbol = symbol_table_lookup_local(
                analyzer->symbol_table, std::string(alias, alias_length).c_str());
            if (!symbol || !(symbol->flags & SYMBOL_FLAG_PACKAGE_INDEXED)) continue;
            const char* canonical = analyzer->package_session->lookup_module_path(
                module_spelling.c_str(), analyzer->source_path);
            VJModule* owner = canonical ? package_owner(canonical) : nullptr;
            if (!owner || !module_is_ready_for_semantic_reuse(owner)) {
                const char* loader_error = module_loader_get_error(loader);
                const char* diagnostic = loader_error && loader_error[0] != '\0'
                    ? loader_error : "Package namespace owner admission failed";
                semantic_add_error(analyzer, SEMANTIC_ERR_UNDEFINED_SYMBOL,
                    SEMANTIC_SEVERITY_ERROR, diagnostic,
                    static_cast<uint32_t>(import_declaration->location.line),
                    static_cast<uint32_t>(import_declaration->location.column));
                return false;
            }
            // Package admission has already authenticated this canonical owner.
            // Preserve the identity on the namespace binding so qualified member
            // checks can use the checked graph directly instead of re-resolving
            // the owner through the loader on every access.
            symbol->definition_owner = owner;
            symbol->module = owner;
            symbol->module_path = owner->resolved_path;
            const_cast<VJImportDecl*>(import)->resolved_module = owner;
            edge_owner = owner;
            analyzer->checked_module_edges.push_back({import_declaration, edge_owner});
            continue;
        }
        if (import->kind != IMPORT_NAMED) continue;
        const char* canonical_module = analyzer->package_session->lookup_module_path(
            module_spelling.c_str(), analyzer->source_path);
        if (!canonical_module) {
            semantic_add_error(analyzer, SEMANTIC_ERR_UNDEFINED_SYMBOL,
                SEMANTIC_SEVERITY_ERROR, "Package import has no canonical module owner",
                static_cast<uint32_t>(import_declaration->location.line),
                static_cast<uint32_t>(import_declaration->location.column));
            return false;
        }
        for (std::size_t index = 0; index < import->specifier_count; ++index) {
            const VJImportSpecifier& spec = import->specifiers[index];
            const char* local_name = spec.alias ? spec.alias : spec.name;
            const std::size_t local_length = spec.alias ? spec.alias_length : spec.name_length;
            if (!local_name || local_length == 0) continue;
            Symbol* symbol = symbol_table_lookup_local(
                analyzer->symbol_table, std::string(local_name, local_length).c_str());
            if (!symbol || !(symbol->flags & SYMBOL_FLAG_PACKAGE_INDEXED)) continue;
            // Publish only for bindings admitted here; the ordinary path may
            // already own this import. The edge retains the imported facade,
            // independently of each symbol's terminal declaration owner.
            if (!edge_owner) {
                edge_owner = package_owner(canonical_module);
                if (!edge_owner || !module_is_ready_for_semantic_reuse(edge_owner)) {
                    semantic_add_error(analyzer, SEMANTIC_ERR_UNDEFINED_SYMBOL,
                        SEMANTIC_SEVERITY_ERROR, "Package import module owner admission failed",
                        static_cast<uint32_t>(import_declaration->location.line),
                        static_cast<uint32_t>(import_declaration->location.column));
                    return false;
                }
            }
            const auto* declaration = analyzer->package_session->lookup_export_canonical(
                canonical_module, spec.name, spec.name_length);
            const char* origin = declaration
                ? analyzer->package_session->origin_path(declaration) : nullptr;
            if (!declaration || !origin) {
                semantic_add_error(analyzer, SEMANTIC_ERR_UNDEFINED_SYMBOL,
                    SEMANTIC_SEVERITY_ERROR, "Package declaration has no defining module",
                    static_cast<uint32_t>(import_declaration->location.line),
                    static_cast<uint32_t>(import_declaration->location.column));
                return false;
            }
            VJModule* owner = package_owner(origin);
            if (!owner || !module_is_ready_for_semantic_reuse(owner)) {
                semantic_add_error(analyzer, SEMANTIC_ERR_UNDEFINED_SYMBOL,
                    SEMANTIC_SEVERITY_ERROR, "Package declaration owner admission failed",
                    static_cast<uint32_t>(import_declaration->location.line),
                    static_cast<uint32_t>(import_declaration->location.column));
                return false;
            }
            const auto& declarations = analyzer->package_session->declarations();
            const auto& defining_declaration = declarations[declaration->id];
            const char* link_name = defining_declaration.name.c_str();
            const VJModuleSymbol* module_symbol = module_get_symbol(
                owner, link_name, defining_declaration.name.size());
            const Symbol* owner_symbol = module_symbol && module_symbol->is_function
                ? semantic_imported_function_definition(owner,module_symbol->declaration,link_name)
                : module_symbol && owner->semantic_symbol_table
                ? symbol_table_lookup(static_cast<SymbolTable*>(owner->semantic_symbol_table), link_name)
                : nullptr;
            if (!module_symbol || !owner_symbol || !owner_symbol->type) {
                semantic_add_error(analyzer, SEMANTIC_ERR_UNDEFINED_SYMBOL,
                    SEMANTIC_SEVERITY_ERROR, "Package declaration owner has no checked symbol",
                    static_cast<uint32_t>(import_declaration->location.line),
                    static_cast<uint32_t>(import_declaration->location.column));
                return false;
            }
            symbol->definition_owner = owner;
            symbol->declaration = owner_symbol->declaration;
            symbol->link_name = owner_symbol->link_name ? owner_symbol->link_name : owner_symbol->name;
            symbol->module_path = owner->resolved_path;
            symbol->type = owner_symbol->type;
            symbol->compiler_host_identity = module_symbol->compiler_host_identity
                ? module_symbol->compiler_host_identity : owner_symbol->compiler_host_identity;
            symbol->function_effects = owner_symbol->function_effects;
            symbol->overload_index = owner_symbol->overload_index;
            symbol->link_name = owner_symbol->link_name ? owner_symbol->link_name : owner_symbol->name;
            ASTDecl* imported_decl = semantic_unwrap_export_decl(owner_symbol->declaration);
            const SourceLocation import_location = source_location_create(
                nullptr, static_cast<uint32_t>(import_declaration->location.line),
                static_cast<uint32_t>(import_declaration->location.column),
                static_cast<uint32_t>(import_declaration->location.offset));
            if (imported_decl && imported_decl->type == DECL_ENUM) {
                symbol->enum_decl = &imported_decl->as.enum_decl;
                semantic_import_enum_variants(analyzer, owner, module_symbol,
                                               symbol->name, import_location);
            } else if (imported_decl && imported_decl->type == DECL_STRUCT) {
                pending_imported_structs.push_back({
                    owner, &imported_decl->as.struct_decl, symbol->type,
                    symbol->name, import_location});
            }
        }
        if (edge_owner) analyzer->checked_module_edges.push_back({import_declaration, edge_owner});
    }

    for (const PendingImportedStruct& imported : pending_imported_structs) {
        semantic_import_impl_methods_for_struct(
            analyzer, imported.owner, imported.declaration,
            imported.local_name, imported.location);
        for (const CheckedModuleEdge& edge : analyzer->checked_module_edges) {
            const VJModule* const edge_owner = edge.definition_owner;
            if (!edge_owner || !edge_owner->resolved_path ||
                edge_owner == imported.owner) {
                continue;
            }
            VJModule* const extension_owner =
                analyzer->package_session->definition_owner(edge_owner->resolved_path);
            if (!extension_owner || extension_owner == imported.owner ||
                !module_is_ready_for_semantic_reuse(extension_owner)) {
                continue;
            }
            semantic_import_extension_methods_for_struct(
                analyzer, extension_owner, imported.type,
                imported.local_name, imported.location);
        }
    }
    return true;
}

static void semantic_publish_package_owner_symbol(Symbol* symbol, void* userdata) {
    auto* owner = static_cast<VJModule*>(userdata);
    if (!owner || !symbol || symbol->kind != SYMBOL_FUNCTION || !symbol->declaration ||
        !owner->resolved_path) return;
    // Imported functions already carry an authenticated defining owner from
    // their source or semantic interface. Rewriting that owner to the
    // importing package makes `std.httpRouter.parameter` look like a local
    // function and leaves checked lowering without the real declaration.
    if (symbol->definition_owner && symbol->definition_owner != owner) return;
    symbol->definition_owner = owner;
    symbol->module_path = owner->resolved_path;
}

static void semantic_publish_package_owner_identity(VJModule* owner) {
    if (!owner || !owner->semantic_symbol_table || !owner->resolved_path) return;
    symbol_table_foreach(static_cast<SymbolTable*>(owner->semantic_symbol_table),
                         semantic_publish_package_owner_symbol, owner);
}

static bool semantic_admit_package_indexed_package(SemanticAnalyzer* root) {
    if (!root || !root->package_session) return true;
    // Dependencies are finalized by the package session before entry analysis.
    // This phase only publishes their defining owners and the entry edges.
    for (const auto& module : root->package_session->modules()) {
        if (!module.loader_module || !module.loader_module->semantic_analyzer) continue;
        SemanticAnalyzer* analyzer = module.loader_module->semantic_analyzer;
        if (!semantic_admit_package_indexed_owners(analyzer)) return false;
        semantic_publish_package_owner_identity(module.loader_module);
    }
    return semantic_admit_package_indexed_owners(root);
}

static void semantic_import_enum_variants(SemanticAnalyzer* analyzer, VJModule* owner,
                                          const VJModuleSymbol* sym_info,
                                          const char* local_type_name,
                                          SourceLocation location) {
    if (!analyzer || !owner || !owner->semantic_symbol_table || !sym_info ||
        !local_type_name) {
        return;
    }

    const char* owner_name = sym_info->link_name ? sym_info->link_name : sym_info->name;
    size_t const owner_name_length =
        sym_info->link_name ? sym_info->link_name_length : sym_info->name_length;
    if (!owner_name || owner_name_length == 0) {
        return;
    }

    ASTDecl const* declaration = semantic_unwrap_export_decl(sym_info->declaration);
    if (!declaration || declaration->type != DECL_ENUM) {
        return;
    }
    ASTEnumDecl const* enum_decl = &declaration->as.enum_decl;
    for (size_t i = 0; i < enum_decl->variant_count; i++) {
        ASTEnumVariant const* variant = &enum_decl->variants[i];
        char owner_key[512];
        char local_key[512];
        int const owner_written =
            snprintf(owner_key, sizeof(owner_key), "%.*s::%.*s", (int)owner_name_length, owner_name,
                     (int)variant->name_length, variant->name);
        int const local_written =
            snprintf(local_key, sizeof(local_key), "%s::%.*s", local_type_name,
                     (int)variant->name_length, variant->name);
        if (owner_written <= 0 || (size_t)owner_written >= sizeof(owner_key) ||
            local_written <= 0 || (size_t)local_written >= sizeof(local_key) ||
            symbol_table_lookup(analyzer->symbol_table, local_key)) {
            continue;
        }

        Symbol const* source =
            symbol_table_lookup(static_cast<SymbolTable*>(owner->semantic_symbol_table), owner_key);
        Symbol* local_type = symbol_table_lookup(analyzer->symbol_table, local_type_name);
        Type* variant_type = source && source->kind == SYMBOL_ENUM_MEMBER
                                 ? source->type
                                 : (local_type ? local_type->type : nullptr);
        Symbol* imported = symbol_table_define(analyzer->symbol_table, local_key,
                                               SYMBOL_ENUM_MEMBER,
                                               SYMBOL_FLAG_IMPORTED, location);
        if (!imported) {
            continue;
        }
        imported->type = variant_type;
        imported->link_name = source && source->kind == SYMBOL_ENUM_MEMBER && source->link_name
                                  ? source->link_name
                                  : owner_key;
        imported->enum_decl = source && source->kind == SYMBOL_ENUM_MEMBER && source->enum_decl
                                  ? source->enum_decl
                                  : const_cast<ASTEnumDecl*>(enum_decl);
        imported->enum_variant = source && source->kind == SYMBOL_ENUM_MEMBER && source->enum_variant
                                     ? source->enum_variant
                                     : const_cast<ASTEnumVariant*>(variant);
        imported->enum_discriminant = source && source->kind == SYMBOL_ENUM_MEMBER
                                          ? source->enum_discriminant
                                          : i;
        imported->definition_owner = owner;
        imported->module_path = owner->resolved_path;
        symbol_mark_initialized(imported);
    }
}

static void semantic_import_impl_methods_for_struct(
    SemanticAnalyzer* analyzer, VJModule* owner, ASTStructDecl* struct_decl,
    const char* local_type_name, SourceLocation location) {
    if (!analyzer || !owner || !owner->ast || !owner->semantic_symbol_table || !struct_decl ||
        !local_type_name || local_type_name[0] == '\0') {
        return;
    }

    for (size_t method_index = 0; method_index < struct_decl->method_count; method_index++) {
        ASTDecl* method = struct_decl->methods[method_index];
        if (!method || method->type != DECL_FUNCTION) continue;

        char local_name[512];
        int const local_written =
            snprintf(local_name, sizeof(local_name), "%s::%.*s", local_type_name,
                     (int)method->as.func.name_length, method->as.func.name);
        if (local_written <= 0 || (size_t)local_written >= sizeof(local_name)) {
            continue;
        }

        Symbol* local_head = symbol_table_lookup_local(analyzer->symbol_table, local_name);
        bool already_imported = false;
        for (Symbol const* candidate = local_head; candidate;
             candidate = symbol_table_overload_next(candidate)) {
            if (candidate->definition_owner == owner && candidate->declaration == method) {
                already_imported = true;
                break;
            }
        }
        if (already_imported ||
            (local_head && (local_head->kind != SYMBOL_FUNCTION ||
                            local_head->definition_owner != owner))) {
            continue;
        }

        SourceLocation const method_location = location;
        Symbol* imported_symbol = local_head
            ? symbol_table_define_overload(analyzer->symbol_table, local_name,
                                           SYMBOL_FLAG_IMPORTED, method_location)
            : symbol_table_define(analyzer->symbol_table, local_name, SYMBOL_FUNCTION,
                                  SYMBOL_FLAG_IMPORTED, method_location);
        if (!imported_symbol) continue;

        imported_symbol->declaration = method;
        char source_name[512];
        int const source_written =
            snprintf(source_name, sizeof(source_name), "%.*s::%.*s", (int)struct_decl->name_length,
                     struct_decl->name, (int)method->as.func.name_length, method->as.func.name);
        Symbol const* source_symbol =
            (source_written > 0 && (size_t)source_written < sizeof(source_name))
                ? symbol_table_lookup(static_cast<SymbolTable*>(owner->semantic_symbol_table),
                                      source_name)
                : nullptr;
        while (source_symbol && source_symbol->declaration != method) {
            source_symbol = symbol_table_overload_next(source_symbol);
        }
        if (source_symbol && source_symbol->link_name) {
            imported_symbol->link_name = source_symbol->link_name;
        } else if (source_symbol) {
            imported_symbol->link_name = source_symbol->name;
        } else {
            imported_symbol->link_name = method->as.func.name;
        }
        imported_symbol->definition_owner = owner;
        imported_symbol->module_path = owner->resolved_path;
        if (source_symbol) {
            imported_symbol->compiler_host_identity = source_symbol->compiler_host_identity;
            imported_symbol->function_effects = source_symbol->function_effects;
            imported_symbol->overload_index = source_symbol->overload_index;
        }
        imported_symbol->type = semantic_build_imported_function_type(
            analyzer, owner, &method->as.func);
        symbol_mark_initialized(imported_symbol);
    }

    auto import_impl_methods = [&](ASTDecl* raw_declaration) {
        ASTDecl* declaration = semantic_unwrap_export_decl(raw_declaration);
        if (!declaration || declaration->type != DECL_IMPL) return;

        ASTImplDecl const* impl = &declaration->as.impl;
        if (!impl->type_name || impl->type_name_length != struct_decl->name_length ||
            memcmp(impl->type_name, struct_decl->name, struct_decl->name_length) != 0) return;

        for (size_t method_index = 0; method_index < impl->method_count; method_index++) {
            // NOLINTNEXTLINE(misc-const-correctness): method metadata is stored in Symbol::data.
            ASTDecl* method = impl->methods[method_index];
            if (!method || method->type != DECL_FUNCTION) continue;

            char source_name[512];
            int const source_written = snprintf(
                source_name, sizeof(source_name), "%.*s::%.*s", (int)struct_decl->name_length,
                struct_decl->name, (int)method->as.func.name_length, method->as.func.name);
            char local_name[512];
            int const local_written =
                snprintf(local_name, sizeof(local_name), "%s::%.*s", local_type_name,
                         (int)method->as.func.name_length, method->as.func.name);
            if (source_written <= 0 || (size_t)source_written >= sizeof(source_name) ||
                local_written <= 0 || (size_t)local_written >= sizeof(local_name)) {
                continue;
            }

            Symbol const* source_symbol = symbol_table_lookup(
                static_cast<SymbolTable*>(owner->semantic_symbol_table), source_name);
            while (source_symbol && source_symbol->declaration != method) {
                source_symbol = symbol_table_overload_next(source_symbol);
            }
            if (!source_symbol || !source_symbol->type ||
                vj::TypeView(source_symbol->type).kind() == vj::TypeKindEnum::Error) {
                continue;
            }

            Symbol* local_symbol = symbol_table_lookup_local(analyzer->symbol_table, local_name);
            bool already_imported = false;
            for (Symbol const* candidate = local_symbol; candidate;
                 candidate = symbol_table_overload_next(candidate)) {
                if (candidate->definition_owner == owner && candidate->declaration == method) {
                    already_imported = true;
                    break;
                }
            }
            if (already_imported ||
                (local_symbol && (local_symbol->kind != SYMBOL_FUNCTION ||
                                  local_symbol->definition_owner != owner))) {
                continue;
            }

            Symbol* imported_symbol = local_symbol
                ? (local_symbol->kind == SYMBOL_FUNCTION
                       ? symbol_table_define_overload(analyzer->symbol_table, local_name,
                                                      SYMBOL_FLAG_IMPORTED, location)
                       : nullptr)
                : symbol_table_define(analyzer->symbol_table, local_name, SYMBOL_FUNCTION,
                                      SYMBOL_FLAG_IMPORTED, location);
            if (!imported_symbol) continue;

            imported_symbol->type = source_symbol->type;
            imported_symbol->declaration = method;
            imported_symbol->link_name = source_symbol->link_name
                                              ? source_symbol->link_name
                                              : source_symbol->name;
            imported_symbol->definition_owner = owner;
            imported_symbol->module_path = owner->resolved_path;
            imported_symbol->compiler_host_identity = source_symbol->compiler_host_identity;
            imported_symbol->function_effects = source_symbol->function_effects;
            imported_symbol->overload_index = source_symbol->overload_index;
            symbol_mark_initialized(imported_symbol);
        }
    };

    for (size_t index = 0; index < owner->ast->decl_count; ++index) {
        import_impl_methods(owner->ast->declarations[index]);
    }
}

static void semantic_import_extension_methods_for_struct(
    SemanticAnalyzer* analyzer, VJModule* extension_owner, Type* receiver_type,
    const char* local_type_name, SourceLocation location) {
    if (!analyzer || !extension_owner || !extension_owner->ast ||
        !extension_owner->semantic_symbol_table || !receiver_type ||
        !local_type_name || local_type_name[0] == '\0') {
        return;
    }

    Type* const expected_receiver = type_resolve(receiver_type);
    auto* const extension_symbols =
        static_cast<SymbolTable*>(extension_owner->semantic_symbol_table);
    for (size_t declaration_index = 0;
         declaration_index < extension_owner->ast->decl_count; ++declaration_index) {
        ASTDecl* declaration =
            semantic_unwrap_export_decl(extension_owner->ast->declarations[declaration_index]);
        if (!declaration || declaration->type != DECL_IMPL) continue;

        const ASTImplDecl* const impl = &declaration->as.impl;
        if (!impl->type_name || impl->type_name_length == 0 ||
            impl->type_name_length >= 256) {
            continue;
        }
        char source_type_name[256];
        memcpy(source_type_name, impl->type_name, impl->type_name_length);
        source_type_name[impl->type_name_length] = '\0';
        Symbol const* target = symbol_table_lookup(extension_symbols, source_type_name);
        Type* const target_type = target && target->type ? type_resolve(target->type) : nullptr;
        if (target_type != expected_receiver) continue;

        for (size_t method_index = 0; method_index < impl->method_count; ++method_index) {
            ASTDecl* method = impl->methods[method_index];
            if (!method || method->type != DECL_FUNCTION) continue;

            char source_name[512];
            char local_name[512];
            int const source_written = snprintf(
                source_name, sizeof(source_name), "%.*s::%.*s",
                (int)impl->type_name_length, impl->type_name,
                (int)method->as.func.name_length, method->as.func.name);
            int const local_written = snprintf(
                local_name, sizeof(local_name), "%s::%.*s", local_type_name,
                (int)method->as.func.name_length, method->as.func.name);
            if (source_written <= 0 || (size_t)source_written >= sizeof(source_name) ||
                local_written <= 0 || (size_t)local_written >= sizeof(local_name)) {
                continue;
            }

            Symbol const* source_symbol =
                symbol_table_lookup(extension_symbols, source_name);
            while (source_symbol && source_symbol->declaration != method) {
                source_symbol = symbol_table_overload_next(source_symbol);
            }
            if (!source_symbol || !source_symbol->type ||
                vj::TypeView(source_symbol->type).kind() == vj::TypeKindEnum::Error) {
                continue;
            }

            Symbol* local_head = symbol_table_lookup_local(analyzer->symbol_table, local_name);
            bool already_imported = false;
            for (Symbol const* candidate = local_head; candidate;
                 candidate = symbol_table_overload_next(candidate)) {
                if (candidate->definition_owner == extension_owner &&
                    candidate->declaration == method) {
                    already_imported = true;
                    break;
                }
            }
            if (already_imported ||
                (local_head && (local_head->kind != SYMBOL_FUNCTION ||
                                local_head->definition_owner != extension_owner))) {
                continue;
            }

            Symbol* imported_symbol = local_head
                ? symbol_table_define_overload(analyzer->symbol_table, local_name,
                                               SYMBOL_FLAG_IMPORTED, location)
                : symbol_table_define(analyzer->symbol_table, local_name, SYMBOL_FUNCTION,
                                      SYMBOL_FLAG_IMPORTED, location);
            if (!imported_symbol) continue;

            imported_symbol->type = source_symbol->type;
            imported_symbol->declaration = method;
            imported_symbol->link_name = source_symbol->link_name
                                             ? source_symbol->link_name
                                             : source_symbol->name;
            imported_symbol->definition_owner = extension_owner;
            imported_symbol->module_path = extension_owner->resolved_path;
            imported_symbol->compiler_host_identity = source_symbol->compiler_host_identity;
            imported_symbol->function_effects = source_symbol->function_effects;
            imported_symbol->overload_index = source_symbol->overload_index;
            symbol_mark_initialized(imported_symbol);
        }
    }
}

static ASTStructDecl* semantic_imported_struct_decl_for_type(
    VJModule* owner, ASTDecl* declaration) {
    if (!owner || !owner->semantic_symbol_table || !declaration) return nullptr;

    ASTDecl* unwrapped = semantic_unwrap_export_decl(declaration);
    if (!unwrapped) return nullptr;
    if (unwrapped->type == DECL_STRUCT) return &unwrapped->as.struct_decl;
    if (unwrapped->type != DECL_TYPE_ALIAS) return nullptr;

    ASTTypeExpr* aliased_type = unwrapped->as.type_alias.aliased_type;
    if (aliased_type && aliased_type->kind == AST_TYPE_APPLIED) {
        aliased_type = aliased_type->as.applied.base;
    }
    if (!aliased_type || aliased_type->kind != AST_TYPE_NAMED || !aliased_type->as.named.name) {
        return nullptr;
    }

    char type_name[256];
    size_t const length = aliased_type->as.named.length < sizeof(type_name) - 1
                              ? aliased_type->as.named.length
                              : sizeof(type_name) - 1;
    memcpy(type_name, aliased_type->as.named.name, length);
    type_name[length] = '\0';
    Symbol const* target = symbol_table_lookup(
        static_cast<SymbolTable*>(owner->semantic_symbol_table), type_name);
    if (target && target->declaration) {
        ASTDecl* target_decl = semantic_unwrap_export_decl(target->declaration);
        if (target_decl && target_decl->type == DECL_STRUCT) {
            return &target_decl->as.struct_decl;
        }
    }

    for (size_t i = 0; i < owner->ast->decl_count; ++i) {
        ASTDecl* candidate = semantic_unwrap_export_decl(owner->ast->declarations[i]);
        if (candidate && candidate->type == DECL_STRUCT &&
            candidate->as.struct_decl.name_length == length &&
            memcmp(candidate->as.struct_decl.name, type_name, length) == 0) {
            return &candidate->as.struct_decl;
        }
    }
    return nullptr;
}

static VJModule* semantic_imported_type_owner(SemanticAnalyzer* analyzer, VJModule* owner,
                                              ASTDecl* declaration) {
    if (!analyzer || !analyzer->module_loader || !owner || !declaration) return owner;
    if (semantic_imported_struct_decl_for_type(owner, declaration)) return owner;

    for (size_t i = 0; i < owner->export_count; ++i) {
        VJExportDecl const* export_decl = &owner->exports[i];
        const char* path = nullptr;
        size_t path_length = 0;
        if (export_decl->kind == EXPORT_NAMED && export_decl->as.named.from_module) {
            path = export_decl->as.named.from_module;
            path_length = export_decl->as.named.from_module_length;
        }
        if (!path || path_length == 0) continue;

        VJModule* dependency = nullptr;
        if (analyzer->package_session) {
            const char* canonical = analyzer->package_session->lookup_module_path(
                path, owner->resolved_path);
            dependency = canonical
                ? analyzer->package_session->definition_owner(canonical)
                : nullptr;
        } else {
            dependency = module_loader_load(
                static_cast<VJModuleLoader*>(analyzer->module_loader), path, owner->resolved_path);
        }
        if (dependency && semantic_imported_struct_decl_for_type(dependency, declaration)) {
            return dependency;
        }
    }
    return owner;
}

static Type* semantic_imported_owner_type(VJModule* owner,
                                          const VJModuleSymbol* sym_info) {
    if (!owner || !owner->semantic_symbol_table || !sym_info ||
        (!sym_info->is_type && !sym_info->is_function)) {
        return nullptr;
    }
    const char* owner_name = sym_info->link_name ? sym_info->link_name : sym_info->name;
    if (!owner_name) {
        return nullptr;
    }
    Symbol const* owner_symbol = sym_info->is_function
        ? semantic_imported_function_definition(owner,sym_info->declaration,owner_name)
        : symbol_table_lookup(static_cast<SymbolTable*>(owner->semantic_symbol_table), owner_name);
    return owner_symbol && owner_symbol->type &&
                   vj::TypeView(owner_symbol->type).kind() != vj::TypeKindEnum::Error
               ? owner_symbol->type
               : nullptr;
}

Type* semantic_resolve_type(SemanticAnalyzer* analyzer, const char* type_name, size_t name_length) { // NOLINT(readability-function-size): named-type resolution is one exhaustive semantic lookup dispatch.
    if (!analyzer || !type_name) {
        return analyzer ? type_error(analyzer->type_ctx) : nullptr;
    }

    // Check for built-in types
    Type* type = nullptr;
    if (strncmp(type_name, "int", name_length) == 0) {
        type = type_int(analyzer->type_ctx);
    } else if (strncmp(type_name, "float", name_length) == 0) {
        type = type_float(analyzer->type_ctx);
    } else if (strncmp(type_name, "bool", name_length) == 0) {
        type = type_bool(analyzer->type_ctx);
    } else if (strncmp(type_name, "string", name_length) == 0) {
        type = type_string(analyzer->type_ctx);
    } else if (strncmp(type_name, "void", name_length) == 0) {
        type = type_void(analyzer->type_ctx);
    } else if (strncmp(type_name, "null", name_length) == 0) {
        type = type_null(analyzer->type_ctx);
    } else if (name_length == 3 && strncmp(type_name, "any", 3) == 0) {
        type = type_any(analyzer->type_ctx);
    } else if (name_length == 6 && strncmp(type_name, "object", 6) == 0) {
        type = type_object(analyzer->type_ctx);
    } else if (name_length == 7 && strncmp(type_name, "unknown", 7) == 0) {
        type = type_unknown(analyzer->type_ctx);
    } else if (strncmp(type_name, "never", name_length) == 0) {
        type = type_never(analyzer->type_ctx);
    }

    if (type) {
        return type;
    }

    const char* dot = static_cast<const char*>(memchr(type_name, '.', name_length));
    if (dot) {
        size_t const ns_len = (size_t)(dot - type_name);
        size_t const member_len = name_length - ns_len - 1;
        if (ns_len > 0 && member_len > 0) {
            char ns_name[256];
            char member_name[256];
            size_t const ns_copy_len = ns_len < sizeof(ns_name) - 1 ? ns_len : sizeof(ns_name) - 1;
            size_t const member_copy_len =
                member_len < sizeof(member_name) - 1 ? member_len : sizeof(member_name) - 1;
            memcpy(ns_name, type_name, ns_copy_len);
            ns_name[ns_copy_len] = '\0';
            memcpy(member_name, dot + 1, member_copy_len);
            member_name[member_copy_len] = '\0';

            Symbol const* ns_sym = symbol_table_lookup(analyzer->symbol_table, ns_name);
            VJModule* ns_module = semantic_resolve_module_symbol_module(analyzer, ns_sym);
            if (ns_module) {
                if (ns_module->semantic_symbol_table) {
                    Symbol const* member_sym = symbol_table_lookup(
                        (SymbolTable*)ns_module->semantic_symbol_table, member_name);
                    if (member_sym && member_sym->kind == SYMBOL_TYPE_ALIAS) {
                        ASTTypeAliasDecl* alias_decl =
                            semantic_find_module_alias_decl(ns_module, member_name);
                        Type* alias_type = semantic_build_imported_type_alias_type(
                            analyzer, ns_module, alias_decl);
                        if (alias_type) {
                            return alias_type;
                        }
                    }
                    if (member_sym && member_sym->type &&
                        vj::TypeView(member_sym->type).kind() != vj::TypeKindEnum::Error) {
                        return member_sym->type;
                    }
                }

                    if (ns_module->symbol_table) {
                        VJModuleSymbol const* member_info = static_cast<VJModuleSymbol*>(
                            hashtable_get(ns_module->symbol_table, member_name));
                        if (member_info && member_info->is_type && member_info->declaration) {
                            ASTDecl* member_type_decl =
                                semantic_unwrap_export_decl(member_info->declaration);
                            if (member_type_decl && member_type_decl->type == DECL_TYPE_ALIAS) {
                                VJModule* alias_owner = semantic_imported_symbol_owner(
                                    analyzer, ns_module, member_info);
                                Type* alias_type = semantic_build_imported_type_alias_type(
                                    analyzer, alias_owner ? alias_owner : ns_module,
                                    &member_type_decl->as.type_alias);
                                if (alias_type) {
                                    return alias_type;
                                }
                        }
                        VJModule const* owner =
                            semantic_imported_symbol_owner(analyzer, ns_module, member_info);
                        const char* owner_name = member_info->link_name
                                                     ? member_info->link_name
                                                     : member_info->name;
                        if (owner && owner->semantic_symbol_table && owner_name) {
                            Symbol const* owner_symbol = symbol_table_lookup(
                                static_cast<SymbolTable*>(owner->semantic_symbol_table),
                                owner_name);
                            if (owner_symbol && owner_symbol->type &&
                                vj::TypeView(owner_symbol->type).kind() !=
                                    vj::TypeKindEnum::Error) {
                                return owner_symbol->type;
                            }
                        }
                        ASTDecl* type_decl = semantic_unwrap_export_decl(member_info->declaration);
                        if (type_decl && type_decl->type == DECL_STRUCT) {
                            return create_struct_type_from_module(analyzer, ns_module,
                                                                  type_decl,
                                                                  nullptr);
                        }
                        if (type_decl && type_decl->type == DECL_ENUM) {
                            return create_enum_type_from_module(analyzer, ns_module,
                                                               type_decl);
                        }
                        if (type_decl && type_decl->type == DECL_TYPE_ALIAS) {
                            VJModule* alias_owner = semantic_imported_symbol_owner(
                                analyzer, ns_module, member_info);
                            return semantic_build_imported_type_alias_type(
                                analyzer, alias_owner ? alias_owner : ns_module,
                                &type_decl->as.type_alias);
                        }
                    }
                }
            }
        }
    }

    // Check for custom types (enums, structs, etc.) in symbol table
    char type_buffer[256];
    size_t const copy_len =
        name_length < sizeof(type_buffer) - 1 ? name_length : sizeof(type_buffer) - 1;
    memcpy(type_buffer, type_name, copy_len);
    type_buffer[copy_len] = '\0';

    Symbol* sym = symbol_table_lookup(analyzer->symbol_table, type_buffer);
    const Symbol* resolved_binding = symbol_table_lookup(
        static_cast<const SymbolTable*>(analyzer->symbol_table), type_buffer);
    if (resolved_binding && resolved_binding != sym) {
        // Accepted declarations are completely checked and retain their defining
        // owner. Candidate resolution borrows their canonical type; recovery
        // below belongs only to declarations in this candidate's table.
        switch (resolved_binding->kind) {
            case SYMBOL_ENUM:
            case SYMBOL_STRUCT:
            case SYMBOL_INTERFACE:
            case SYMBOL_TYPE:
            case SYMBOL_TYPE_ALIAS:
            case SYMBOL_TYPE_PARAM:
                return resolved_binding->type ? resolved_binding->type : type_error(analyzer->type_ctx);
            default:
                return type_error(analyzer->type_ctx);
        }
    }
    // Package imports are authenticated against the sealed package owner
    // before type resolution starts. Once that owner has published a concrete
    // type identity, never send the symbol back through the generic loader
    // recovery path. That path walks the defining module and its transitive
    // imports again for every field occurrence in the package graph.
    if (sym && (sym->flags & SYMBOL_FLAG_PACKAGE_INDEXED) && sym->type) {
        const auto kind = vj::TypeView(type_resolve(sym->type)).kind();
        if (kind != vj::TypeKindEnum::Error && kind != vj::TypeKindEnum::Any &&
            kind != vj::TypeKindEnum::Unknown) {
            return sym->type;
        }
    }
    // Imported semantic snapshots can restore the public import symbol before
    // its defining module's type graph has been rebound into the entry scope.
    // Resolve that ownership edge on demand even when the local import has no
    // usable Type yet; restricting this lookup to `sym->type != nullptr`
    // permanently turned snapshot-backed named types into undefined types.
    if (sym && (sym->flags & SYMBOL_FLAG_IMPORTED) && sym->module_path &&
        (!sym->type || vj::TypeView(sym->type).kind() == vj::TypeKindEnum::Error)) {
        Type* imported_type = semantic_try_get_imported_symbol_type(analyzer, sym);
        if (imported_type &&
            vj::TypeView(imported_type).kind() != vj::TypeKindEnum::Error) {
            sym->type = imported_type;
        }
    }
    if (sym && (sym->kind == SYMBOL_ENUM || sym->kind == SYMBOL_STRUCT ||
                sym->kind == SYMBOL_INTERFACE || sym->kind == SYMBOL_TYPE)) {
        if (sym->type) {
            Type* imported_type = semantic_try_get_imported_symbol_type(analyzer, sym);
            if (imported_type &&
                vj::TypeView(imported_type).kind() != vj::TypeKindEnum::Error) {
                sym->type = imported_type;
            }

            Type const* resolved = type_resolve(sym->type);
            auto const* resolved_struct =
                resolved ? vj::TypeView(resolved).as_struct() : nullptr;
            bool const has_struct_fields = resolved_struct && resolved_struct->fields &&
                                           resolved_struct->field_count > 0;

            if (!has_struct_fields && (sym->flags & SYMBOL_FLAG_IMPORTED) && sym->module_path &&
                analyzer->module_loader) {
                VJModule* imported_module = semantic_load_symbol_owner_module(analyzer, sym);
                if (imported_module && imported_module->semantic_symbol_table) {
                    Symbol const* imported_sym = symbol_table_lookup(
                        (SymbolTable*)imported_module->semantic_symbol_table, type_buffer);
                    if (imported_sym && imported_sym->type &&
                        vj::TypeView(imported_sym->type).kind() != vj::TypeKindEnum::Error) {
                        Type const* imported_resolved = type_resolve(imported_sym->type);
                        auto const* imported_struct = imported_resolved
                                                          ? vj::TypeView(imported_resolved).as_struct()
                                                          : nullptr;
                        bool const imported_has_struct_fields =
                            imported_struct && imported_struct->fields &&
                            imported_struct->field_count > 0;
                        if (imported_has_struct_fields) {
                            sym->type = imported_sym->type;
                            return sym->type;
                        }
                    }
                }

                if (imported_module) {
                    Type* rebuilt = nullptr;
                    if (imported_module->symbol_table) {
                        VJModuleSymbol const* module_entry = static_cast<VJModuleSymbol*>(
                            hashtable_get(imported_module->symbol_table, type_buffer));
                        if (module_entry && module_entry->is_type && module_entry->declaration) {
                            ASTDecl* type_decl = semantic_unwrap_export_decl(module_entry->declaration);
                            if (type_decl && type_decl->type == DECL_STRUCT) {
                                rebuilt = create_struct_type_from_module(
                                    analyzer, imported_module, type_decl,
                                    nullptr);
                            }
                        }
                    }

                    if (!rebuilt && imported_module->ast) {
                        for (size_t i = 0; i < imported_module->ast->decl_count; i++) {
                            ASTDecl* decl = imported_module->ast->declarations[i];
                            if (!decl) {
                                continue;
                            }
                            decl = semantic_unwrap_export_decl(decl);
                            if (!decl || decl->type != DECL_STRUCT) {
                                continue;
                            }
                            ASTStructDecl* struct_decl = &decl->as.struct_decl;
                            if (struct_decl->name_length == name_length &&
                                memcmp(struct_decl->name, type_name, name_length) == 0) {
                                rebuilt = create_struct_type_from_module(
                                    analyzer, imported_module, decl, nullptr);
                                break;
                            }
                        }
                    }

                    if (rebuilt) {
                        sym->type = rebuilt;
                        return rebuilt;
                    }
                }
            }

            return sym->type;
        }
    }

    // Check for interface types
    if (sym && sym->kind == SYMBOL_INTERFACE) {
        // Interface symbol found - create or return interface type
        if (sym->type) {
            return sym->type;
        }
        // Interface type not yet created - create it from AST declaration
        if (sym->interface_decl) {
            ASTInterfaceDecl* iface_decl = sym->interface_decl;
            // Create basic interface type without method types (those require full resolution)
            Type* iface_type =
                type_interface(analyzer->type_ctx, iface_decl->name, iface_decl->name_length,
                               nullptr, 0,  // methods (populated later)
                               nullptr, 0,  // fields (populated later)
                               nullptr, 0,  // base interfaces
                               iface_decl);
            sym->type = iface_type;
            semantic_attach_interface_bases(analyzer, iface_decl, iface_type);
            return iface_type;
        }
    }

    // Check for type alias
    if (sym && sym->kind == SYMBOL_TYPE_ALIAS) {
        if (sym->type) {
            // Keep generic aliases opaque until an applied type expression supplies
            // arguments. Returning the underlying generic body here would discard
            // the alias TypeParam ownership before type_instantiate() can substitute it.
            auto const* alias = vj::TypeView(sym->type).as_alias();
            if (alias && alias->is_resolved &&
                !(vj::TypeView(sym->type).flags() & TYPE_FLAG_GENERIC)) {
                return alias->aliased_type;
            }
            return sym->type;
        }
    }

    // Check for generic type parameter
    if (sym && sym->kind == SYMBOL_TYPE_PARAM) {
        // Return the type variable representing this type parameter
        if (sym->type) {
            return sym->type;
        }
        // Create a type variable for this type parameter
        Type* type_var = type_var_new(analyzer->type_ctx, type_buffer);
        if (type_var) {
            sym->type = type_var;
            return type_var;
        }
    }

    // Type not found
    return type_error(analyzer->type_ctx);
}

// ============================================================================
// async / await desugar (await → promise.awaitValue; async call → Promise)
// ============================================================================

static void async_await_rewrite_expr(Arena* arena, ASTExpr** expr_slot);
static void async_await_rewrite_stmt(Arena* arena, ASTStmt* stmt);
static void async_await_check_expr(SemanticAnalyzer* analyzer, ASTExpr* expr, bool in_async);
static void async_await_check_stmt(SemanticAnalyzer* analyzer, ASTStmt* stmt, bool in_async);
static bool async_await_desugar_func_decl(SemanticAnalyzer* analyzer, ASTProgram* program,
                                          ASTDecl* decl);


static ASTExpr* async_await_promise_member_call(Arena* arena, const char* member, size_t member_len,
                                                ASTExpr** args, size_t arg_count, Location loc) {
    ASTExpr* promise_id = ast_identifier(arena, "promise", 7, loc);
    ASTExpr* callee = ast_member_expr(arena, promise_id, member, member_len, loc);
    if (!promise_id || !callee) {
        return nullptr;
    }
    return ast_call_expr(arena, callee, args, arg_count, loc);
}

static ASTExpr* async_await_make_await_value_call(Arena* arena, ASTExpr* operand, Location loc) {
    ASTExpr** args = static_cast<ASTExpr**>(arena_alloc(arena, sizeof(ASTExpr*)));
    if (!args) {
        return nullptr;
    }
    args[0] = operand;
    return async_await_promise_member_call(arena, "awaitValue", 10, args, 1, loc);
}

static ASTExpr* async_await_make_from_async_body_call(Arena* arena, ASTExpr* callable,
                                                      Location loc) {
    ASTExpr** args = static_cast<ASTExpr**>(arena_alloc(arena, sizeof(ASTExpr*)));
    if (!args) {
        return nullptr;
    }
    args[0] = callable;
    return async_await_promise_member_call(arena, "fromAsyncBody", 13, args, 1, loc);
}

static ASTExpr* async_await_make_from_async_tail_call(Arena* arena, ASTExpr* operand,
                                                      Location loc) {
    if (!arena || !operand) return nullptr;
    // The tail adapter invokes the child once, catches a synchronous throw,
    // and adopts the returned Promise without creating a second resumable VM
    // task. The lambda keeps argument evaluation and the child call inside
    // the same compiler-authenticated boundary.
    ASTExpr* callable = ast_lambda_expr(arena, nullptr, 0, operand, nullptr, loc);
    if (!callable) return nullptr;
    ASTExpr** args = static_cast<ASTExpr**>(arena_alloc(arena, sizeof(ASTExpr*)));
    if (!args) return nullptr;
    args[0] = callable;
    return async_await_promise_member_call(arena, "fromAsyncTailCall", 17, args, 1, loc);
}

static ASTExpr* async_await_make_tail_call(Arena* arena, ASTExpr* operand, Location loc) {
    (void)arena;
    (void)loc;
    if (!arena || !operand || operand->type != EXPR_CALL) return nullptr;
    ASTExpr* const callee = operand->as.call.callee;
    if (callee && callee->type == EXPR_MEMBER && callee->as.member.object &&
        callee->as.member.object->type == EXPR_IDENTIFIER &&
        callee->as.member.object->as.identifier.length == 7 &&
        strncmp(callee->as.member.object->as.identifier.name, "promise", 7) == 0) {
        return nullptr;
    }
    // A pure tail `return await call()` has no local work after the await. The
    // outer async Promise already adopts a returned Promise at its settlement
    // boundary, matching V8's AsyncFunctionResolve/PromiseResolve behavior.
    // Returning the operand directly removes the synthetic lambda, awaitCall
    // native call, and second continuation boundary. Calls to Promise methods
    // remain on the ordinary awaitValue path because they are not async
    // function calls and may have distinct Promise semantics.
    return operand;
}

static char* async_await_mangle_body_name(Arena* arena, const char* name, size_t name_length) {
    const char* suffix = "$asyncBody";
    size_t const suffix_len = strlen(suffix);
    char* mangled = static_cast<char*>(arena_alloc(arena, name_length + suffix_len + 1));
    if (!mangled) {
        return nullptr;
    }
    memcpy(mangled, name, name_length);
    memcpy(mangled + name_length, suffix, suffix_len);
    mangled[name_length + suffix_len] = '\0';
    return mangled;
}

static void async_await_rewrite_expr(Arena* arena, ASTExpr** expr_slot) {
    if (!arena || !expr_slot || !*expr_slot) {
        return;
    }
    ASTExpr* expr = *expr_slot;
    switch (expr->type) {
        case EXPR_UNARY:
            async_await_rewrite_expr(arena, &expr->as.unary.operand);
            if (expr->as.unary.op == ASTTokenKind::KW_AWAIT && expr->as.unary.prefix) {
                ASTExpr* rewritten = nullptr;
                // Evaluate the operand before entering the await boundary.
                // This is the same ordering used by V8's async lowering: the
                // call itself executes now, and Await only receives its
                // resulting value/Promise. Keeping the call in the operand
                // also leaves one explicit IR await boundary in the async
                // body instead of hiding it behind a synthetic thunk.
                rewritten = async_await_make_await_value_call(
                    arena, expr->as.unary.operand, expr->location);
                if (rewritten) {
                    *expr_slot = rewritten;
                }
            }
            break;
        case EXPR_BINARY:
            async_await_rewrite_expr(arena, &expr->as.binary.left);
            async_await_rewrite_expr(arena, &expr->as.binary.right);
            break;
        case EXPR_TERNARY:
            async_await_rewrite_expr(arena, &expr->as.ternary.condition);
            async_await_rewrite_expr(arena, &expr->as.ternary.then_expr);
            async_await_rewrite_expr(arena, &expr->as.ternary.else_expr);
            break;
        case EXPR_CALL:
            async_await_rewrite_expr(arena, &expr->as.call.callee);
            for (size_t i = 0; i < expr->as.call.arg_count; i++) {
                async_await_rewrite_expr(arena, &expr->as.call.arguments[i]);
            }
            break;
        case EXPR_INDEX:
            async_await_rewrite_expr(arena, &expr->as.index.array);
            async_await_rewrite_expr(arena, &expr->as.index.index);
            break;
        case EXPR_MEMBER:
            async_await_rewrite_expr(arena, &expr->as.member.object);
            break;
        case EXPR_SCOPE_ACCESS:
            async_await_rewrite_expr(arena, &expr->as.scope.object);
            break;
        case EXPR_ASSIGNMENT:
            async_await_rewrite_expr(arena, &expr->as.assign.target);
            async_await_rewrite_expr(arena, &expr->as.assign.value);
            break;
        case EXPR_GROUPING:
            async_await_rewrite_expr(arena, &expr->as.grouping.expr);
            break;
        case EXPR_ARRAY:
            for (size_t i = 0; i < expr->as.array.count; i++) {
                async_await_rewrite_expr(arena, &expr->as.array.elements[i]);
            }
            break;
        case EXPR_CAST:
            async_await_rewrite_expr(arena, &expr->as.cast.operand);
            break;
        case EXPR_LAMBDA:
            if (expr->as.lambda.is_expression) {
                async_await_rewrite_expr(arena, &expr->as.lambda.body_expr);
            } else {
                async_await_rewrite_stmt(arena, expr->as.lambda.body_block);
            }
            break;
        case EXPR_MATCH:
            async_await_rewrite_expr(arena, &expr->as.match.subject);
            for (size_t i = 0; i < expr->as.match.arm_count; i++) {
                if (expr->as.match.arms[i].is_block) {
                    async_await_rewrite_stmt(arena, expr->as.match.arms[i].body);
                } else {
                    async_await_rewrite_expr(arena, &expr->as.match.arms[i].value);
                }
            }
            break;
        default:
            break;
    }
}

static void async_await_rewrite_stmt(Arena* arena, ASTStmt* stmt) {
    if (!arena || !stmt) {
        return;
    }
    switch (stmt->type) {
        case STMT_EXPRESSION:
            async_await_rewrite_expr(arena, &stmt->as.expression.expr);
            break;
        case STMT_BLOCK:
            for (size_t i = 0; i < stmt->as.block.count; i++) {
                async_await_rewrite_stmt(arena, stmt->as.block.statements[i]);
            }
            if (stmt->as.block.workflow_control == AST_WORKFLOW_CONTROL_CHOOSE) {
                for (size_t i = 0; i < stmt->as.block.workflow_choice_arm_count; ++i) {
                    ASTWorkflowChoiceArm& arm = stmt->as.block.workflow_choice_arms[i];
                    async_await_rewrite_expr(arena, &arm.condition);
                    async_await_rewrite_stmt(arena, arm.body);
                }
            }
            break;
        case STMT_IF:
            async_await_rewrite_expr(arena, &stmt->as.if_stmt.condition);
            async_await_rewrite_stmt(arena, stmt->as.if_stmt.then_branch);
            async_await_rewrite_stmt(arena, stmt->as.if_stmt.else_branch);
            break;
        case STMT_WHILE:
            async_await_rewrite_expr(arena, &stmt->as.while_stmt.condition);
            async_await_rewrite_stmt(arena, stmt->as.while_stmt.body);
            break;
        case STMT_FOR:
            async_await_rewrite_stmt(arena, stmt->as.for_stmt.init);
            async_await_rewrite_expr(arena, &stmt->as.for_stmt.condition);
            async_await_rewrite_expr(arena, &stmt->as.for_stmt.increment);
            async_await_rewrite_stmt(arena, stmt->as.for_stmt.body);
            break;
        case STMT_FOR_IN:
            async_await_rewrite_expr(arena, &stmt->as.for_in.iterable);
            async_await_rewrite_expr(arena, &stmt->as.for_in.range_end);
            async_await_rewrite_stmt(arena, stmt->as.for_in.body);
            break;
        case STMT_RETURN:
            if (stmt->as.return_stmt.value &&
                stmt->as.return_stmt.value->type == EXPR_UNARY &&
                stmt->as.return_stmt.value->as.unary.op == ASTTokenKind::KW_AWAIT &&
                stmt->as.return_stmt.value->as.unary.prefix) {
                ASTExpr* const operand = stmt->as.return_stmt.value->as.unary.operand;
                ASTExpr* const tail = async_await_make_tail_call(arena, operand, stmt->location);
                if (tail) {
                    stmt->as.return_stmt.value = tail;
                    break;
                }
            }
            async_await_rewrite_expr(arena, &stmt->as.return_stmt.value);
            break;
        case STMT_THROW:
            async_await_rewrite_expr(arena, &stmt->as.throw_stmt.value);
            break;
        case STMT_TRY: {
            async_await_rewrite_stmt(arena, stmt->as.try_catch.try_body);
            for (size_t i = 0; i < stmt->as.try_catch.catch_count; i++) {
                async_await_rewrite_stmt(arena, stmt->as.try_catch.catch_clauses[i].body);
            }
            async_await_rewrite_stmt(arena, stmt->as.try_catch.finally_body);
            break;
        }
        case STMT_DEFER:
            async_await_rewrite_stmt(arena, stmt->as.defer_stmt.stmt);
            break;
        case STMT_DECL:
            if (stmt->as.decl_stmt.decl && stmt->as.decl_stmt.decl->type == DECL_VARIABLE) {
                async_await_rewrite_expr(arena,
                                         &stmt->as.decl_stmt.decl->as.var.initializer);
            } else if (stmt->as.decl_stmt.decl &&
                       stmt->as.decl_stmt.decl->type == DECL_FUNCTION &&
                       stmt->as.decl_stmt.decl->as.func.body) {
                async_await_rewrite_stmt(arena, stmt->as.decl_stmt.decl->as.func.body);
            }
            break;
        default:
            break;
    }
}

static Symbol* semantic_async_effect_callee_symbol(SemanticAnalyzer* analyzer,
                                                   ASTExpr* callee) {
    if (!analyzer || !analyzer->symbol_table || !callee) {
        return nullptr;
    }
    while (callee->type == EXPR_GROUPING && callee->as.grouping.expr) {
        callee = callee->as.grouping.expr;
    }
    if (callee->type == EXPR_IDENTIFIER && callee->as.identifier.name &&
        callee->as.identifier.length > 0 && callee->as.identifier.length < 256) {
        char name[256];
        memcpy(name, callee->as.identifier.name, callee->as.identifier.length);
        name[callee->as.identifier.length] = '\0';
        return symbol_table_lookup(analyzer->symbol_table, name);
    }

    if (callee->type != EXPR_MEMBER || !callee->as.member.object ||
        callee->as.member.object->type != EXPR_IDENTIFIER ||
        !callee->as.member.object->as.identifier.name ||
        !callee->as.member.member || callee->as.member.member_length == 0) {
        return nullptr;
    }

    size_t const object_length = callee->as.member.object->as.identifier.length;
    size_t const member_length = callee->as.member.member_length;
    if (object_length == 0 || object_length + member_length + 2 >= 512) {
        return nullptr;
    }

    char qualified_name[512];
    int const written = snprintf(qualified_name, sizeof(qualified_name), "%.*s::%.*s",
                                 (int)object_length,
                                 callee->as.member.object->as.identifier.name,
                                 (int)member_length, callee->as.member.member);
    if (written <= 0 || (size_t)written >= sizeof(qualified_name)) {
        return nullptr;
    }
    return symbol_table_lookup(analyzer->symbol_table, qualified_name);
}

static void semantic_check_async_call_effect(SemanticAnalyzer* analyzer, ASTExpr* expr,
                                             bool in_async) {
    if (!analyzer || !expr || expr->type != EXPR_CALL || !in_async) {
        return;
    }

    Symbol* callee = semantic_async_effect_callee_symbol(analyzer, expr->as.call.callee);
    VJFunctionEffectMask effects = callee ? callee->function_effects
                                          : VJ_FUNCTION_EFFECT_UNKNOWN;
    const char* diagnostic_name = callee ? callee->name : "<blocking-call>";
    // Default/module imports are represented by a module symbol plus a member
    // expression, while named imports are represented by a qualified symbol.
    // The old checker only handled the latter, so `import process from
    // "std.process"; process.waitFor(...)` lost its blocking effect before
    // async lowering. Resolve the module owner directly at this boundary.
    ASTExpr* callee_expr = expr->as.call.callee;
    while (callee_expr && callee_expr->type == EXPR_GROUPING &&
           callee_expr->as.grouping.expr) {
        callee_expr = callee_expr->as.grouping.expr;
    }
    if (!callee && callee_expr && callee_expr->type == EXPR_MEMBER &&
        callee_expr->as.member.object &&
        callee_expr->as.member.object->type == EXPR_IDENTIFIER &&
        callee_expr->as.member.member) {
        const ASTIdentifier& object = callee_expr->as.member.object->as.identifier;
        Symbol* module_symbol = symbol_table_lookup(
            analyzer->symbol_table,
            std::string(object.name, object.length).c_str());
        if (module_symbol && module_symbol->kind == SYMBOL_MODULE && module_symbol->module) {
            VJModuleLoader* loader = static_cast<VJModuleLoader*>(analyzer->module_loader);
            const char* stdlib_root = loader && loader->config.std_lib_path
                ? loader->config.std_lib_path : analyzer->canonical_stdlib_path;
            if (stdlib_root) {
                effects = vj_std_process_function_effect_for_trusted_export(
                    stdlib_root, module_symbol->module->resolved_path,
                    std::string_view(callee_expr->as.member.member,
                                     callee_expr->as.member.member_length));
                if (!vj_function_effect_is_known(effects)) {
                    effects = vj_std_time_function_effect_for_trusted_export(
                        stdlib_root, module_symbol->module->resolved_path,
                        std::string_view(callee_expr->as.member.member,
                                         callee_expr->as.member.member_length));
                }
                diagnostic_name = callee_expr->as.member.member;
            }
        }
    }
    if (!vj_function_effect_has(effects,
                                           VJ_FUNCTION_EFFECT_BLOCKING)) {
        return;
    }

    semantic_add_error_symbol(
        analyzer, SEMANTIC_ERR_INVALID_OPERATION, SEMANTIC_SEVERITY_ERROR,
                    diagnostic_name, "Blocking function cannot be called from an async function; use an "
                      "awaitable API",
                      (uint32_t)expr->location.line, (uint32_t)expr->location.column);
}

static Symbol* semantic_function_symbol_for_decl(SemanticAnalyzer* analyzer,
                                                  ASTDecl* declaration) {
    if (!analyzer || !declaration || declaration->type != DECL_FUNCTION ||
        !declaration->as.func.name || declaration->as.func.name_length == 0 ||
        declaration->as.func.name_length >= 256) {
        return nullptr;
    }
    char name[256];
    memcpy(name, declaration->as.func.name, declaration->as.func.name_length);
    name[declaration->as.func.name_length] = '\0';
    Symbol* symbol = symbol_table_lookup(analyzer->symbol_table, name);
    for (Symbol* current = symbol; current != nullptr;
         current = const_cast<Symbol*>(symbol_table_overload_next(current))) {
        if (current->kind == SYMBOL_FUNCTION && current->declaration == declaration) {
            return current;
        }
    }
    return nullptr;
}

static void semantic_collect_function_effects_expr(SemanticAnalyzer* analyzer, ASTExpr* expr,
                                                    Symbol* owner,
                                                    VJFunctionEffectMask* effects,
                                                    bool* unknown);

static void semantic_collect_function_effects_stmt(SemanticAnalyzer* analyzer, ASTStmt* stmt,
                                                    Symbol* owner,
                                                    VJFunctionEffectMask* effects,
                                                    bool* unknown) {
    if (!analyzer || !stmt || !effects || !unknown || *unknown) return;
    switch (stmt->type) {
        case STMT_EXPRESSION:
            semantic_collect_function_effects_expr(analyzer, stmt->as.expression.expr, owner,
                                                   effects, unknown);
            break;
        case STMT_BLOCK:
            for (size_t i = 0; i < stmt->as.block.count && !*unknown; ++i) {
                semantic_collect_function_effects_stmt(analyzer, stmt->as.block.statements[i],
                                                       owner, effects, unknown);
            }
            break;
        case STMT_IF:
            semantic_collect_function_effects_expr(analyzer, stmt->as.if_stmt.condition, owner,
                                                   effects, unknown);
            semantic_collect_function_effects_stmt(analyzer, stmt->as.if_stmt.then_branch, owner,
                                                   effects, unknown);
            semantic_collect_function_effects_stmt(analyzer, stmt->as.if_stmt.else_branch, owner,
                                                   effects, unknown);
            break;
        case STMT_WHILE:
            semantic_collect_function_effects_expr(analyzer, stmt->as.while_stmt.condition, owner,
                                                   effects, unknown);
            semantic_collect_function_effects_stmt(analyzer, stmt->as.while_stmt.body, owner,
                                                   effects, unknown);
            break;
        case STMT_FOR:
            semantic_collect_function_effects_stmt(analyzer, stmt->as.for_stmt.init, owner,
                                                   effects, unknown);
            semantic_collect_function_effects_expr(analyzer, stmt->as.for_stmt.condition, owner,
                                                   effects, unknown);
            semantic_collect_function_effects_expr(analyzer, stmt->as.for_stmt.increment, owner,
                                                   effects, unknown);
            semantic_collect_function_effects_stmt(analyzer, stmt->as.for_stmt.body, owner,
                                                   effects, unknown);
            break;
        case STMT_FOR_IN:
            semantic_collect_function_effects_expr(analyzer, stmt->as.for_in.iterable, owner,
                                                   effects, unknown);
            semantic_collect_function_effects_expr(analyzer, stmt->as.for_in.range_end, owner,
                                                   effects, unknown);
            semantic_collect_function_effects_stmt(analyzer, stmt->as.for_in.body, owner,
                                                   effects, unknown);
            break;
        case STMT_RETURN:
            semantic_collect_function_effects_expr(analyzer, stmt->as.return_stmt.value, owner,
                                                   effects, unknown);
            break;
        case STMT_THROW:
            semantic_collect_function_effects_expr(analyzer, stmt->as.throw_stmt.value, owner,
                                                   effects, unknown);
            break;
        case STMT_TRY:
            semantic_collect_function_effects_stmt(analyzer, stmt->as.try_catch.try_body, owner,
                                                   effects, unknown);
            for (size_t i = 0; i < stmt->as.try_catch.catch_count && !*unknown; ++i) {
                semantic_collect_function_effects_stmt(
                    analyzer, stmt->as.try_catch.catch_clauses[i].body, owner, effects, unknown);
            }
            semantic_collect_function_effects_stmt(analyzer, stmt->as.try_catch.finally_body, owner,
                                                   effects, unknown);
            break;
        case STMT_DEFER:
            semantic_collect_function_effects_stmt(analyzer, stmt->as.defer_stmt.stmt, owner,
                                                   effects, unknown);
            break;
        case STMT_DECL:
            if (stmt->as.decl_stmt.decl && stmt->as.decl_stmt.decl->type == DECL_VARIABLE) {
                semantic_collect_function_effects_expr(
                    analyzer, stmt->as.decl_stmt.decl->as.var.initializer, owner, effects, unknown);
            }
            break;
        default:
            break;
    }
}

static void semantic_collect_function_effects_expr(SemanticAnalyzer* analyzer, ASTExpr* expr,
                                                    Symbol* owner,
                                                    VJFunctionEffectMask* effects,
                                                    bool* unknown) {
    if (!analyzer || !expr || !effects || !unknown || *unknown) return;
    switch (expr->type) {
        case EXPR_CALL: {
            Symbol* callee = semantic_async_effect_callee_symbol(analyzer, expr->as.call.callee);
            if (!callee) {
                *unknown = true;
                return;
            }
            if (callee != owner) {
                if (!vj_function_effect_is_known(callee->function_effects)) {
                    *unknown = true;
                    return;
                }
                *effects |= callee->function_effects;
            }
            semantic_collect_function_effects_expr(analyzer, expr->as.call.callee, owner, effects,
                                                   unknown);
            for (size_t i = 0; i < expr->as.call.arg_count && !*unknown; ++i) {
                semantic_collect_function_effects_expr(analyzer, expr->as.call.arguments[i], owner,
                                                       effects, unknown);
            }
            semantic_collect_function_effects_expr(analyzer, expr->as.call.workflow_with_expr,
                                                   owner, effects, unknown);
            break;
        }
        case EXPR_ASSIGNMENT:
            *effects |= VJ_FUNCTION_EFFECT_MUTATING;
            semantic_collect_function_effects_expr(analyzer, expr->as.assign.target, owner, effects,
                                                   unknown);
            semantic_collect_function_effects_expr(analyzer, expr->as.assign.value, owner, effects,
                                                   unknown);
            break;
        case EXPR_UNARY:
            if (!expr->as.unary.prefix &&
                (expr->as.unary.op == ASTTokenKind::INCREMENT ||
                 expr->as.unary.op == ASTTokenKind::DECREMENT)) {
                *effects |= VJ_FUNCTION_EFFECT_MUTATING;
            }
            semantic_collect_function_effects_expr(analyzer, expr->as.unary.operand, owner, effects,
                                                   unknown);
            break;
        case EXPR_BINARY:
            semantic_collect_function_effects_expr(analyzer, expr->as.binary.left, owner, effects,
                                                   unknown);
            semantic_collect_function_effects_expr(analyzer, expr->as.binary.right, owner, effects,
                                                   unknown);
            break;
        case EXPR_TERNARY:
            semantic_collect_function_effects_expr(analyzer, expr->as.ternary.condition, owner,
                                                   effects, unknown);
            semantic_collect_function_effects_expr(analyzer, expr->as.ternary.then_expr, owner,
                                                   effects, unknown);
            semantic_collect_function_effects_expr(analyzer, expr->as.ternary.else_expr, owner,
                                                   effects, unknown);
            break;
        case EXPR_GROUPING:
            semantic_collect_function_effects_expr(analyzer, expr->as.grouping.expr, owner, effects,
                                                   unknown);
            break;
        case EXPR_INDEX:
            semantic_collect_function_effects_expr(analyzer, expr->as.index.array, owner, effects,
                                                   unknown);
            semantic_collect_function_effects_expr(analyzer, expr->as.index.index, owner, effects,
                                                   unknown);
            break;
        case EXPR_MEMBER:
            semantic_collect_function_effects_expr(analyzer, expr->as.member.object, owner, effects,
                                                   unknown);
            break;
        case EXPR_SCOPE_ACCESS:
            semantic_collect_function_effects_expr(analyzer, expr->as.scope.object, owner, effects,
                                                   unknown);
            break;
        case EXPR_ARRAY:
            for (size_t i = 0; i < expr->as.array.count && !*unknown; ++i) {
                semantic_collect_function_effects_expr(analyzer, expr->as.array.elements[i], owner,
                                                       effects, unknown);
            }
            break;
        case EXPR_STRUCT:
            for (size_t i = 0; i < expr->as.struct_lit.field_count && !*unknown; ++i) {
                semantic_collect_function_effects_expr(
                    analyzer, expr->as.struct_lit.fields[i].value, owner, effects, unknown);
            }
            break;
        case EXPR_OBJECT:
            for (size_t i = 0; i < expr->as.object_lit.field_count && !*unknown; ++i) {
                semantic_collect_function_effects_expr(
                    analyzer, expr->as.object_lit.fields[i].value, owner, effects, unknown);
            }
            break;
        case EXPR_MATCH:
            semantic_collect_function_effects_expr(analyzer, expr->as.match.subject, owner, effects,
                                                   unknown);
            for (size_t i = 0; i < expr->as.match.arm_count && !*unknown; ++i) {
                ASTMatchArm const& arm = expr->as.match.arms[i];
                if (arm.is_block) {
                    semantic_collect_function_effects_stmt(analyzer, arm.body, owner, effects,
                                                           unknown);
                } else {
                    semantic_collect_function_effects_expr(analyzer, arm.value, owner, effects,
                                                           unknown);
                }
            }
            break;
        case EXPR_CAST:
            semantic_collect_function_effects_expr(analyzer, expr->as.cast.operand, owner, effects,
                                                   unknown);
            break;
        case EXPR_COMPTIME:
            semantic_collect_function_effects_expr(analyzer, expr->as.comptime.expr, owner, effects,
                                                   unknown);
            break;
        default:
            break;
    }
}

static void semantic_propagate_function_effects(SemanticAnalyzer* analyzer, ASTProgram* program) {
    if (!analyzer || !program) return;
    for (size_t i = 0; i < program->decl_count; ++i) {
        ASTDecl* declaration = semantic_unwrap_export_decl(program->declarations[i]);
        if (!declaration || declaration->type != DECL_FUNCTION) continue;
        Symbol* symbol = semantic_function_symbol_for_decl(analyzer, declaration);
        if (!symbol) continue;
        bool const is_async_function = declaration->as.func.is_async ||
                                       (declaration->as.func.was_async &&
                                        !declaration->as.func.is_async_wrapper);
        symbol->function_effects = is_async_function ? VJ_FUNCTION_EFFECT_ASYNC
                                                      : VJ_FUNCTION_EFFECT_PURE;
    }

    for (size_t round = 0; round <= program->decl_count; ++round) {
        bool changed = false;
        for (size_t i = 0; i < program->decl_count; ++i) {
            ASTDecl* declaration = semantic_unwrap_export_decl(program->declarations[i]);
            if (!declaration || declaration->type != DECL_FUNCTION) continue;
            Symbol* symbol = semantic_function_symbol_for_decl(analyzer, declaration);
            if (!symbol) continue;
            bool const is_async_function = declaration->as.func.is_async ||
                                           (declaration->as.func.was_async &&
                                            !declaration->as.func.is_async_wrapper);
            VJFunctionEffectMask inferred = is_async_function ? VJ_FUNCTION_EFFECT_ASYNC
                                                               : VJ_FUNCTION_EFFECT_PURE;
            bool unknown = false;
            // The lowered public wrapper only schedules the suspendable body
            // and returns its Promise. Its scheduling bridge must not make the
            // wrapper itself an async effect; only the private body owns the
            // await continuation.
            // A trusted source-lazy entry deliberately has not type-checked
            // non-entry bodies yet. Walking those bodies here would defeat
            // the deferred boundary and make DeclCollection proportional to
            // the entire application instead of the startup entry. Their
            // authenticated interface metadata is already available to
            // callers; the complete effect walk happens when that body is
            // promoted for execution.
            if (!semantic_should_defer_function_body(analyzer, declaration)) {
                if (!declaration->as.func.is_async_wrapper) {
                semantic_collect_function_effects_stmt(analyzer, declaration->as.func.body,
                                                       symbol, &inferred, &unknown);
                }
            }
            if (unknown) inferred = VJ_FUNCTION_EFFECT_UNKNOWN;
            if (symbol->function_effects != inferred) {
                symbol->function_effects = inferred;
                changed = true;
            }
        }
        if (!changed) break;
    }
}

struct SemanticListenerBlockingCall {
    Symbol* callee;
    ASTExpr* expression;
};

static bool semantic_trusted_express_route_module(SemanticAnalyzer* analyzer,
                                                   const char* module_path) {
    if (!analyzer || !analyzer->module_loader || !module_path) return false;
    VJModuleResolverConfig const* config =
        &static_cast<VJModuleLoader*>(analyzer->module_loader)->config;
    if (!config->std_lib_path) return false;
    const char* trusted_stdlib = analyzer->canonical_stdlib_path;
    if (!trusted_stdlib || strcmp(trusted_stdlib, config->std_lib_path) != 0) {
        trusted_stdlib = semantic_canonical_stdlib_path(
            analyzer->arena, config->std_lib_path);
    }
    if (!trusted_stdlib) trusted_stdlib = config->std_lib_path;

    std::string root(trusted_stdlib);
    while (!root.empty() && root.back() == '/') root.pop_back();
    if (root.ends_with("/std")) root.resize(root.size() - 4);
    for (const char* suffix : {"/express/appRoutes.vj", "/express/mod.vj"}) {
        std::string expected = root + suffix;
        if (expected == module_path) return true;
    }
    return false;
}

static const char* semantic_symbol_leaf_name(const Symbol* symbol) {
    if (!symbol || !symbol->name) return nullptr;
    const char* leaf = strrchr(symbol->name, ':');
    if (leaf && leaf > symbol->name && leaf[-1] == ':') return leaf + 1;
    return symbol->name;
}

static bool semantic_listener_route_handler_position(const Symbol* symbol,
                                                      size_t* position) {
    if (!symbol || symbol->kind != SYMBOL_FUNCTION || !position) return false;
    const char* name = semantic_symbol_leaf_name(symbol);
    if (!name) return false;

    constexpr const char* app_route_prefixes[] = {
        "getRoute", "postRoute", "putRoute", "deleteRoute", "patchRoute",
        "headRoute", "optionsRoute", "allRoutes"};
    for (const char* prefix : app_route_prefixes) {
        size_t const prefix_length = strlen(prefix);
        if (strncmp(name, prefix, prefix_length) == 0 &&
            (name[prefix_length] == '\0' ||
             strncmp(name + prefix_length, "With", 4) == 0)) {
            *position = 2;
            return true;
        }
    }

    constexpr const char* route_builder_prefixes[] = {
        "routeGet", "routePost", "routePut", "routeDelete", "routePatch",
        "routeHead", "routeOptions", "routeAll", "routerRouteGet",
        "routerRoutePost", "routerRoutePut", "routerRouteDelete", "routerRoutePatch"};
    for (const char* prefix : route_builder_prefixes) {
        size_t const prefix_length = strlen(prefix);
        if (strncmp(name, prefix, prefix_length) == 0 &&
            (name[prefix_length] == '\0' ||
             strncmp(name + prefix_length, "With", 4) == 0)) {
            *position = 1;
            return true;
        }
    }

    if (strcmp(name, "getNativeRoute") == 0 || strcmp(name, "postNativeRoute") == 0) {
        *position = 2;
        return true;
    }
    return false;
}

static void semantic_listener_find_blocking_expr(
    SemanticAnalyzer* analyzer, ASTExpr* expr, SemanticListenerBlockingCall* found);

static void semantic_listener_find_blocking_stmt(
    SemanticAnalyzer* analyzer, ASTStmt* stmt, SemanticListenerBlockingCall* found) {
    if (!analyzer || !stmt || !found || found->callee) return;
    switch (stmt->type) {
        case STMT_EXPRESSION:
            semantic_listener_find_blocking_expr(analyzer, stmt->as.expression.expr, found);
            break;
        case STMT_BLOCK:
            for (size_t i = 0; i < stmt->as.block.count && !found->callee; ++i) {
                semantic_listener_find_blocking_stmt(analyzer, stmt->as.block.statements[i], found);
            }
            break;
        case STMT_IF:
            semantic_listener_find_blocking_expr(analyzer, stmt->as.if_stmt.condition, found);
            semantic_listener_find_blocking_stmt(analyzer, stmt->as.if_stmt.then_branch, found);
            semantic_listener_find_blocking_stmt(analyzer, stmt->as.if_stmt.else_branch, found);
            break;
        case STMT_WHILE:
            semantic_listener_find_blocking_expr(analyzer, stmt->as.while_stmt.condition, found);
            semantic_listener_find_blocking_stmt(analyzer, stmt->as.while_stmt.body, found);
            break;
        case STMT_FOR:
            semantic_listener_find_blocking_stmt(analyzer, stmt->as.for_stmt.init, found);
            semantic_listener_find_blocking_expr(analyzer, stmt->as.for_stmt.condition, found);
            semantic_listener_find_blocking_expr(analyzer, stmt->as.for_stmt.increment, found);
            semantic_listener_find_blocking_stmt(analyzer, stmt->as.for_stmt.body, found);
            break;
        case STMT_FOR_IN:
            semantic_listener_find_blocking_expr(analyzer, stmt->as.for_in.iterable, found);
            semantic_listener_find_blocking_expr(analyzer, stmt->as.for_in.range_end, found);
            semantic_listener_find_blocking_stmt(analyzer, stmt->as.for_in.body, found);
            break;
        case STMT_RETURN:
            semantic_listener_find_blocking_expr(analyzer, stmt->as.return_stmt.value, found);
            break;
        case STMT_THROW:
            semantic_listener_find_blocking_expr(analyzer, stmt->as.throw_stmt.value, found);
            break;
        case STMT_TRY:
            semantic_listener_find_blocking_stmt(analyzer, stmt->as.try_catch.try_body, found);
            for (size_t i = 0; i < stmt->as.try_catch.catch_count && !found->callee; ++i) {
                semantic_listener_find_blocking_stmt(
                    analyzer, stmt->as.try_catch.catch_clauses[i].body, found);
            }
            semantic_listener_find_blocking_stmt(analyzer, stmt->as.try_catch.finally_body, found);
            break;
        case STMT_DEFER:
            semantic_listener_find_blocking_stmt(analyzer, stmt->as.defer_stmt.stmt, found);
            break;
        case STMT_DECL:
            if (stmt->as.decl_stmt.decl &&
                stmt->as.decl_stmt.decl->type == DECL_VARIABLE) {
                semantic_listener_find_blocking_expr(
                    analyzer, stmt->as.decl_stmt.decl->as.var.initializer, found);
            }
            // A nested function is not executed merely because its enclosing
            // listener runs; inspect it only when it is the registered handler.
            break;
        default:
            break;
    }
}

static void semantic_listener_find_blocking_expr(
    SemanticAnalyzer* analyzer, ASTExpr* expr, SemanticListenerBlockingCall* found) {
    if (!analyzer || !expr || !found || found->callee) return;
    switch (expr->type) {
        case EXPR_CALL: {
            Symbol* callee = semantic_async_effect_callee_symbol(analyzer, expr->as.call.callee);
            if (callee && vj_function_effect_has(callee->function_effects,
                                                  VJ_FUNCTION_EFFECT_BLOCKING)) {
                found->callee = callee;
                found->expression = expr;
                return;
            }
            semantic_listener_find_blocking_expr(analyzer, expr->as.call.callee, found);
            for (size_t i = 0; i < expr->as.call.arg_count && !found->callee; ++i) {
                semantic_listener_find_blocking_expr(analyzer, expr->as.call.arguments[i], found);
            }
            break;
        }
        case EXPR_BINARY:
            semantic_listener_find_blocking_expr(analyzer, expr->as.binary.left, found);
            semantic_listener_find_blocking_expr(analyzer, expr->as.binary.right, found);
            break;
        case EXPR_UNARY:
            semantic_listener_find_blocking_expr(analyzer, expr->as.unary.operand, found);
            break;
        case EXPR_TERNARY:
            semantic_listener_find_blocking_expr(analyzer, expr->as.ternary.condition, found);
            semantic_listener_find_blocking_expr(analyzer, expr->as.ternary.then_expr, found);
            semantic_listener_find_blocking_expr(analyzer, expr->as.ternary.else_expr, found);
            break;
        case EXPR_GROUPING:
            semantic_listener_find_blocking_expr(analyzer, expr->as.grouping.expr, found);
            break;
        case EXPR_INDEX:
            semantic_listener_find_blocking_expr(analyzer, expr->as.index.array, found);
            semantic_listener_find_blocking_expr(analyzer, expr->as.index.index, found);
            break;
        case EXPR_MEMBER:
            semantic_listener_find_blocking_expr(analyzer, expr->as.member.object, found);
            break;
        case EXPR_SCOPE_ACCESS:
            semantic_listener_find_blocking_expr(analyzer, expr->as.scope.object, found);
            break;
        case EXPR_ASSIGNMENT:
            semantic_listener_find_blocking_expr(analyzer, expr->as.assign.target, found);
            semantic_listener_find_blocking_expr(analyzer, expr->as.assign.value, found);
            break;
        case EXPR_CAST:
            semantic_listener_find_blocking_expr(analyzer, expr->as.cast.operand, found);
            break;
        case EXPR_ARRAY:
            for (size_t i = 0; i < expr->as.array.count && !found->callee; ++i) {
                semantic_listener_find_blocking_expr(analyzer, expr->as.array.elements[i], found);
            }
            break;
        case EXPR_STRUCT:
            for (size_t i = 0; i < expr->as.struct_lit.field_count && !found->callee; ++i) {
                semantic_listener_find_blocking_expr(
                    analyzer, expr->as.struct_lit.fields[i].value, found);
            }
            break;
        case EXPR_OBJECT:
            for (size_t i = 0; i < expr->as.object_lit.field_count && !found->callee; ++i) {
                semantic_listener_find_blocking_expr(
                    analyzer, expr->as.object_lit.fields[i].value, found);
            }
            break;
        case EXPR_MATCH:
            semantic_listener_find_blocking_expr(analyzer, expr->as.match.subject, found);
            for (size_t i = 0; i < expr->as.match.arm_count && !found->callee; ++i) {
                ASTMatchArm const& arm = expr->as.match.arms[i];
                if (arm.is_block) {
                    semantic_listener_find_blocking_stmt(analyzer, arm.body, found);
                } else {
                    semantic_listener_find_blocking_expr(analyzer, arm.value, found);
                }
            }
            break;
        default:
            break;
    }
}

static ASTFuncDecl* semantic_listener_function_decl(SemanticAnalyzer* analyzer,
                                                     ASTExpr* handler) {
    if (!analyzer || !handler) return nullptr;
    while (handler->type == EXPR_GROUPING && handler->as.grouping.expr) {
        handler = handler->as.grouping.expr;
    }
    if (handler->type != EXPR_IDENTIFIER || !handler->as.identifier.name ||
        handler->as.identifier.length >= 256) return nullptr;
    char name[256];
    memcpy(name, handler->as.identifier.name, handler->as.identifier.length);
    name[handler->as.identifier.length] = '\0';
    Symbol* symbol = symbol_table_lookup(analyzer->symbol_table, name);
    if (!symbol || symbol->kind != SYMBOL_FUNCTION || !symbol->declaration) return nullptr;
    ASTDecl* declaration = semantic_unwrap_export_decl(symbol->declaration);
    return declaration && declaration->type == DECL_FUNCTION ? &declaration->as.func : nullptr;
}

static void semantic_listener_check_expr(SemanticAnalyzer* analyzer, ASTExpr* expr);
static void semantic_listener_check_stmt(SemanticAnalyzer* analyzer, ASTStmt* stmt);

static void semantic_listener_check_expr(SemanticAnalyzer* analyzer, ASTExpr* expr) {
    if (!analyzer || !expr) return;
    if (expr->type == EXPR_CALL) {
        Symbol* route = semantic_async_effect_callee_symbol(analyzer, expr->as.call.callee);
        size_t handler_position = 0;
        if (route && semantic_trusted_express_route_module(analyzer, route->module_path) &&
            semantic_listener_route_handler_position(route, &handler_position) &&
            handler_position < expr->as.call.arg_count) {
            ASTExpr* handler_expr = expr->as.call.arguments[handler_position];
            SemanticListenerBlockingCall found{nullptr, nullptr};
            ASTFuncDecl* handler_decl = semantic_listener_function_decl(analyzer, handler_expr);
            if (handler_decl) {
                semantic_listener_find_blocking_stmt(analyzer, handler_decl->body, &found);
            } else if (handler_expr->type == EXPR_LAMBDA) {
                if (handler_expr->as.lambda.is_expression) {
                    semantic_listener_find_blocking_expr(analyzer,
                                                         handler_expr->as.lambda.body_expr, &found);
                } else {
                    semantic_listener_find_blocking_stmt(analyzer,
                                                         handler_expr->as.lambda.body_block, &found);
                }
            }
            if (found.callee) {
                semantic_add_error_symbol(
                    analyzer, SEMANTIC_ERR_INVALID_OPERATION, SEMANTIC_SEVERITY_ERROR,
                    found.callee->name,
                    "Blocking function cannot be called from a synchronous listener handler; "
                    "use an async route or an owner-scheduled API",
                    (uint32_t)found.expression->location.line,
                    (uint32_t)found.expression->location.column);
            }
        }
        semantic_listener_check_expr(analyzer, expr->as.call.callee);
        for (size_t i = 0; i < expr->as.call.arg_count; ++i) {
            semantic_listener_check_expr(analyzer, expr->as.call.arguments[i]);
        }
        return;
    }

    switch (expr->type) {
        case EXPR_BINARY:
            semantic_listener_check_expr(analyzer, expr->as.binary.left);
            semantic_listener_check_expr(analyzer, expr->as.binary.right);
            break;
        case EXPR_UNARY:
            semantic_listener_check_expr(analyzer, expr->as.unary.operand);
            break;
        case EXPR_TERNARY:
            semantic_listener_check_expr(analyzer, expr->as.ternary.condition);
            semantic_listener_check_expr(analyzer, expr->as.ternary.then_expr);
            semantic_listener_check_expr(analyzer, expr->as.ternary.else_expr);
            break;
        case EXPR_GROUPING:
            semantic_listener_check_expr(analyzer, expr->as.grouping.expr);
            break;
        case EXPR_INDEX:
            semantic_listener_check_expr(analyzer, expr->as.index.array);
            semantic_listener_check_expr(analyzer, expr->as.index.index);
            break;
        case EXPR_MEMBER:
            semantic_listener_check_expr(analyzer, expr->as.member.object);
            break;
        case EXPR_SCOPE_ACCESS:
            semantic_listener_check_expr(analyzer, expr->as.scope.object);
            break;
        case EXPR_ASSIGNMENT:
            semantic_listener_check_expr(analyzer, expr->as.assign.target);
            semantic_listener_check_expr(analyzer, expr->as.assign.value);
            break;
        case EXPR_CAST:
            semantic_listener_check_expr(analyzer, expr->as.cast.operand);
            break;
        case EXPR_ARRAY:
            for (size_t i = 0; i < expr->as.array.count; ++i) {
                semantic_listener_check_expr(analyzer, expr->as.array.elements[i]);
            }
            break;
        case EXPR_STRUCT:
            for (size_t i = 0; i < expr->as.struct_lit.field_count; ++i) {
                semantic_listener_check_expr(analyzer, expr->as.struct_lit.fields[i].value);
            }
            break;
        case EXPR_OBJECT:
            for (size_t i = 0; i < expr->as.object_lit.field_count; ++i) {
                semantic_listener_check_expr(analyzer, expr->as.object_lit.fields[i].value);
            }
            break;
        case EXPR_MATCH:
            semantic_listener_check_expr(analyzer, expr->as.match.subject);
            for (size_t i = 0; i < expr->as.match.arm_count; ++i) {
                ASTMatchArm const& arm = expr->as.match.arms[i];
                if (arm.is_block) {
                    semantic_listener_check_stmt(analyzer, arm.body);
                } else {
                    semantic_listener_check_expr(analyzer, arm.value);
                }
            }
            break;
        default:
            break;
    }
}

static void semantic_listener_check_stmt(SemanticAnalyzer* analyzer, ASTStmt* stmt) {
    if (!analyzer || !stmt) return;
    switch (stmt->type) {
        case STMT_EXPRESSION:
            semantic_listener_check_expr(analyzer, stmt->as.expression.expr);
            break;
        case STMT_BLOCK:
            for (size_t i = 0; i < stmt->as.block.count; ++i) {
                semantic_listener_check_stmt(analyzer, stmt->as.block.statements[i]);
            }
            break;
        case STMT_IF:
            semantic_listener_check_expr(analyzer, stmt->as.if_stmt.condition);
            semantic_listener_check_stmt(analyzer, stmt->as.if_stmt.then_branch);
            semantic_listener_check_stmt(analyzer, stmt->as.if_stmt.else_branch);
            break;
        case STMT_WHILE:
            semantic_listener_check_expr(analyzer, stmt->as.while_stmt.condition);
            semantic_listener_check_stmt(analyzer, stmt->as.while_stmt.body);
            break;
        case STMT_FOR:
            semantic_listener_check_stmt(analyzer, stmt->as.for_stmt.init);
            semantic_listener_check_expr(analyzer, stmt->as.for_stmt.condition);
            semantic_listener_check_expr(analyzer, stmt->as.for_stmt.increment);
            semantic_listener_check_stmt(analyzer, stmt->as.for_stmt.body);
            break;
        case STMT_FOR_IN:
            semantic_listener_check_expr(analyzer, stmt->as.for_in.iterable);
            semantic_listener_check_expr(analyzer, stmt->as.for_in.range_end);
            semantic_listener_check_stmt(analyzer, stmt->as.for_in.body);
            break;
        case STMT_RETURN:
            semantic_listener_check_expr(analyzer, stmt->as.return_stmt.value);
            break;
        case STMT_THROW:
            semantic_listener_check_expr(analyzer, stmt->as.throw_stmt.value);
            break;
        case STMT_TRY:
            semantic_listener_check_stmt(analyzer, stmt->as.try_catch.try_body);
            for (size_t i = 0; i < stmt->as.try_catch.catch_count; ++i) {
                semantic_listener_check_stmt(analyzer, stmt->as.try_catch.catch_clauses[i].body);
            }
            semantic_listener_check_stmt(analyzer, stmt->as.try_catch.finally_body);
            break;
        case STMT_DEFER:
            semantic_listener_check_stmt(analyzer, stmt->as.defer_stmt.stmt);
            break;
        case STMT_DECL:
            if (stmt->as.decl_stmt.decl &&
                stmt->as.decl_stmt.decl->type == DECL_VARIABLE) {
                semantic_listener_check_expr(
                    analyzer, stmt->as.decl_stmt.decl->as.var.initializer);
            }
            break;
        default:
            break;
    }
}

static bool semantic_program_imports_listener_route_owner(const ASTProgram* program) {
    if (!program || !program->imports) return false;
    for (size_t index = 0; index < program->import_count; ++index) {
        const VJImportDecl* import = program->imports[index];
        const char* path = import ? import->module_path : nullptr;
        if (!path) continue;
        // These are the only public modules whose trusted exports can create
        // listener route registrations. Checking the source import surface is
        // intentional: the semantic pack may contain every installed module,
        // but unrelated entries must not activate this whole-AST validation.
        if (strstr(path, "std.httpRouter") || strstr(path, "std.http")) {
            return true;
        }
    }
    return false;
}

static void semantic_check_listener_effects(SemanticAnalyzer* analyzer, ASTProgram* program) {
    if (!analyzer || !program) return;
    // Listener-effect validation only has meaning when the authenticated
    // Express route owner is part of this module graph.  Running the complete
    // AST walk for every ordinary imported script made `std.math`/`std.string`
    // startup pay for a web-server policy it could never trigger.
    if (!semantic_program_imports_listener_route_owner(program)) return;
    for (size_t i = 0; i < program->decl_count; ++i) {
        ASTDecl* declaration = semantic_unwrap_export_decl(program->declarations[i]);
        if (declaration && declaration->type == DECL_FUNCTION) {
            semantic_listener_check_stmt(analyzer, declaration->as.func.body);
        }
    }
}

static void async_await_check_expr(SemanticAnalyzer* analyzer, ASTExpr* expr, bool in_async) {
    if (!analyzer || !expr) {
        return;
    }
    switch (expr->type) {
        case EXPR_UNARY:
            if (expr->as.unary.op == ASTTokenKind::KW_AWAIT && expr->as.unary.prefix && !in_async) {
                semantic_add_error(analyzer, SEMANTIC_ERR_INVALID_OPERATION,
                                   SEMANTIC_SEVERITY_ERROR,
                                   "'await' is only legal inside an async function",
                                   (uint32_t)expr->location.line,
                                   (uint32_t)expr->location.column);
            }
            async_await_check_expr(analyzer, expr->as.unary.operand, in_async);
            break;
        case EXPR_BINARY:
            async_await_check_expr(analyzer, expr->as.binary.left, in_async);
            async_await_check_expr(analyzer, expr->as.binary.right, in_async);
            break;
        case EXPR_TERNARY:
            async_await_check_expr(analyzer, expr->as.ternary.condition, in_async);
            async_await_check_expr(analyzer, expr->as.ternary.then_expr, in_async);
            async_await_check_expr(analyzer, expr->as.ternary.else_expr, in_async);
            break;
        case EXPR_CALL:
            semantic_check_async_call_effect(analyzer, expr, in_async);
            async_await_check_expr(analyzer, expr->as.call.callee, in_async);
            for (size_t i = 0; i < expr->as.call.arg_count; i++) {
                async_await_check_expr(analyzer, expr->as.call.arguments[i], in_async);
            }
            break;
        case EXPR_INDEX:
            async_await_check_expr(analyzer, expr->as.index.array, in_async);
            async_await_check_expr(analyzer, expr->as.index.index, in_async);
            break;
        case EXPR_MEMBER:
            async_await_check_expr(analyzer, expr->as.member.object, in_async);
            break;
        case EXPR_SCOPE_ACCESS:
            async_await_check_expr(analyzer, expr->as.scope.object, in_async);
            break;
        case EXPR_ASSIGNMENT:
            async_await_check_expr(analyzer, expr->as.assign.target, in_async);
            async_await_check_expr(analyzer, expr->as.assign.value, in_async);
            break;
        case EXPR_GROUPING:
            async_await_check_expr(analyzer, expr->as.grouping.expr, in_async);
            break;
        case EXPR_ARRAY:
            for (size_t i = 0; i < expr->as.array.count; i++) {
                async_await_check_expr(analyzer, expr->as.array.elements[i], in_async);
            }
            break;
        case EXPR_CAST:
            async_await_check_expr(analyzer, expr->as.cast.operand, in_async);
            break;
        case EXPR_LAMBDA:
            // Await is checked against the lambda's own async effect, not the
            // enclosing function's effect.
            if (expr->as.lambda.is_expression) {
                async_await_check_expr(analyzer, expr->as.lambda.body_expr,
                                       expr->as.lambda.is_async);
            } else {
                async_await_check_stmt(analyzer, expr->as.lambda.body_block,
                                       expr->as.lambda.is_async);
            }
            break;
        case EXPR_MATCH:
            async_await_check_expr(analyzer, expr->as.match.subject, in_async);
            for (size_t i = 0; i < expr->as.match.arm_count; i++) {
                if (expr->as.match.arms[i].is_block) {
                    async_await_check_stmt(analyzer, expr->as.match.arms[i].body, in_async);
                } else {
                    async_await_check_expr(analyzer, expr->as.match.arms[i].value, in_async);
                }
            }
            break;
        default:
            break;
    }
}

static void async_await_check_stmt(SemanticAnalyzer* analyzer, ASTStmt* stmt, bool in_async) {
    if (!analyzer || !stmt) {
        return;
    }
    switch (stmt->type) {
        case STMT_EXPRESSION:
            async_await_check_expr(analyzer, stmt->as.expression.expr, in_async);
            break;
        case STMT_BLOCK:
            for (size_t i = 0; i < stmt->as.block.count; i++) {
                async_await_check_stmt(analyzer, stmt->as.block.statements[i], in_async);
            }
            if (stmt->as.block.workflow_control == AST_WORKFLOW_CONTROL_CHOOSE) {
                for (size_t i = 0; i < stmt->as.block.workflow_choice_arm_count; ++i) {
                    const ASTWorkflowChoiceArm& arm = stmt->as.block.workflow_choice_arms[i];
                    async_await_check_expr(analyzer, arm.condition, in_async);
                    async_await_check_stmt(analyzer, arm.body, in_async);
                }
            }
            break;
        case STMT_IF:
            async_await_check_expr(analyzer, stmt->as.if_stmt.condition, in_async);
            async_await_check_stmt(analyzer, stmt->as.if_stmt.then_branch, in_async);
            async_await_check_stmt(analyzer, stmt->as.if_stmt.else_branch, in_async);
            break;
        case STMT_WHILE:
            async_await_check_expr(analyzer, stmt->as.while_stmt.condition, in_async);
            async_await_check_stmt(analyzer, stmt->as.while_stmt.body, in_async);
            break;
        case STMT_FOR:
            async_await_check_stmt(analyzer, stmt->as.for_stmt.init, in_async);
            async_await_check_expr(analyzer, stmt->as.for_stmt.condition, in_async);
            async_await_check_expr(analyzer, stmt->as.for_stmt.increment, in_async);
            async_await_check_stmt(analyzer, stmt->as.for_stmt.body, in_async);
            break;
        case STMT_FOR_IN:
            async_await_check_expr(analyzer, stmt->as.for_in.iterable, in_async);
            async_await_check_expr(analyzer, stmt->as.for_in.range_end, in_async);
            async_await_check_stmt(analyzer, stmt->as.for_in.body, in_async);
            break;
        case STMT_RETURN:
            async_await_check_expr(analyzer, stmt->as.return_stmt.value, in_async);
            break;
        case STMT_THROW:
            async_await_check_expr(analyzer, stmt->as.throw_stmt.value, in_async);
            break;
        case STMT_TRY:
            async_await_check_stmt(analyzer, stmt->as.try_catch.try_body, in_async);
            for (size_t i = 0; i < stmt->as.try_catch.catch_count; i++) {
                async_await_check_stmt(analyzer, stmt->as.try_catch.catch_clauses[i].body,
                                       in_async);
            }
            async_await_check_stmt(analyzer, stmt->as.try_catch.finally_body, in_async);
            break;
        case STMT_DEFER:
            async_await_check_stmt(analyzer, stmt->as.defer_stmt.stmt, in_async);
            break;
        case STMT_DECL:
            if (stmt->as.decl_stmt.decl && stmt->as.decl_stmt.decl->type == DECL_VARIABLE) {
                async_await_check_expr(analyzer, stmt->as.decl_stmt.decl->as.var.initializer,
                                       in_async);
            } else if (stmt->as.decl_stmt.decl &&
                       stmt->as.decl_stmt.decl->type == DECL_FUNCTION) {
                bool const nested_async = stmt->as.decl_stmt.decl->as.func.is_async;
                async_await_check_stmt(analyzer, stmt->as.decl_stmt.decl->as.func.body,
                                       nested_async);
            }
            break;
        default:
            break;
    }
}

static bool async_await_import_binds_alias(const VJImportDecl* import_decl, const char* alias,
                                           size_t alias_len) {
    if (!import_decl || !alias) {
        return false;
    }
    if (import_decl->namespace_alias && import_decl->namespace_alias_length == alias_len &&
        memcmp(import_decl->namespace_alias, alias, alias_len) == 0) {
        return true;
    }
    if (import_decl->kind == IMPORT_MODULE_ALIAS && import_decl->specifier_count > 0 &&
        import_decl->specifiers && import_decl->specifiers[0].alias &&
        import_decl->specifiers[0].alias_length == alias_len &&
        memcmp(import_decl->specifiers[0].alias, alias, alias_len) == 0) {
        return true;
    }
    return false;
}

static bool async_await_program_imports_alias(const ASTProgram* program, const char* alias,
                                             size_t alias_len) {
    if (!program) {
        return false;
    }
    for (size_t i = 0; i < program->import_count; i++) {
        if (async_await_import_binds_alias(program->imports[i], alias, alias_len)) {
            return true;
        }
    }
    for (size_t i = 0; i < program->decl_count; i++) {
        ASTDecl const* decl = program->declarations[i];
        if (decl && decl->type == DECL_IMPORT &&
            async_await_import_binds_alias(decl->as.import, alias, alias_len)) {
            return true;
        }
    }
    return false;
}

static bool async_await_ensure_module_import(SemanticAnalyzer* analyzer, ASTProgram* program,
                                            const char* module_path, const char* alias,
                                            size_t alias_len) {
    if (async_await_program_imports_alias(program, alias, alias_len)) {
        return true;
    }
    Location const loc = {};
    VJImportDecl* import_decl =
        static_cast<VJImportDecl*>(arena_alloc(analyzer->arena, sizeof(VJImportDecl)));
    if (!import_decl) {
        return false;
    }
    memset(import_decl, 0, sizeof(VJImportDecl));
    import_decl->kind = IMPORT_MODULE_ALIAS;
    import_decl->module_path = module_path;
    import_decl->module_path_length = strlen(module_path);
    import_decl->specifier_count = 1;
    import_decl->specifiers = static_cast<VJImportSpecifier*>(
        arena_alloc(analyzer->arena, sizeof(VJImportSpecifier)));
    if (!import_decl->specifiers) {
        return false;
    }
    memset(import_decl->specifiers, 0, sizeof(VJImportSpecifier));
    import_decl->specifiers[0].name = "*";
    import_decl->specifiers[0].name_length = 1;
    import_decl->specifiers[0].alias = alias;
    import_decl->specifiers[0].alias_length = alias_len;
    import_decl->location = loc;
    ast_program_add_import(program, import_decl, analyzer->arena);

    ASTDecl* decl = static_cast<ASTDecl*>(arena_alloc(analyzer->arena, sizeof(ASTDecl)));
    if (!decl) {
        return false;
    }
    memset(decl, 0, sizeof(ASTDecl));
    decl->type = DECL_IMPORT;
    decl->as.import = import_decl;
    ast_program_add_decl(program, decl, analyzer->arena);
    return true;
}


static bool async_await_ensure_promise_import(SemanticAnalyzer* analyzer, ASTProgram* program) {
    // Inject `import promise from "std/promise"` so async wrappers return Promise.
    return async_await_ensure_module_import(analyzer, program, "std/promise", "promise", 7);
}

static bool async_await_desugar_func_decl(SemanticAnalyzer* analyzer, ASTProgram* program, // NOLINT(readability-function-size): async/await desugaring updates one declaration graph in source order.
                                          ASTDecl* decl) {
    if (!analyzer || !program || !decl || decl->type != DECL_FUNCTION ||
        !decl->as.func.is_async) {
        return true;
    }

    Arena* arena = analyzer->arena;
    ASTFuncDecl* func = &decl->as.func;
    // Promise lowering changes the public wrapper's ABI to a runtime Promise,
    // but the language-level result type must remain available to await.
    func->async_result_type_expr = func->return_type_expr;
    func->was_async = true;
    // The source declaration is lowered into a non-suspending Promise
    // wrapper plus a private continuation body. Keep the source provenance in
    // was_async, but do not let the wrapper retain the suspendable bit.
    func->is_async = false;
    func->is_async_wrapper = true;
    Location const loc = decl->location;

    // Rewrite await in the original body before splitting.
    async_await_rewrite_stmt(arena, func->body);

    // A wrapper whose complete body is one tail call has no resumable state
    // of its own. Keep the public async Promise contract, but invoke and
    // assimilate the child directly instead of allocating a task, parked
    // frame, and second Promise for this wrapper. This is the VM equivalent
    // of V8's async-function tail settlement boundary; non-tail bodies retain
    // the full continuation body below.
    ASTExpr* pure_tail_operand = nullptr;
    if (func->name_length != 4 || memcmp(func->name, "main", 4) != 0) {
        ASTStmt* body = func->body;
        if (body && body->type == STMT_BLOCK && body->as.block.count == 1) {
            ASTStmt* only = body->as.block.statements[0];
            if (only && only->type == STMT_RETURN && only->as.return_stmt.value &&
                only->as.return_stmt.value->type == EXPR_CALL) {
                pure_tail_operand = only->as.return_stmt.value;
            }
        }
    }
    if (pure_tail_operand) {
        ASTExpr* promise_call = async_await_make_from_async_tail_call(
            arena, pure_tail_operand, loc);
        ASTStmt* return_stmt = promise_call
            ? ast_return_stmt(arena, promise_call, loc) : nullptr;
        ASTStmt** wrapper_stmts = return_stmt
            ? static_cast<ASTStmt**>(arena_alloc(arena, sizeof(ASTStmt*))) : nullptr;
        if (!promise_call || !return_stmt || !wrapper_stmts) {
            semantic_add_error(analyzer, SEMANTIC_ERR_INTERNAL, SEMANTIC_SEVERITY_ERROR,
                               "failed to lower async tail call", (uint32_t)loc.line,
                               (uint32_t)loc.column);
            return false;
        }
        wrapper_stmts[0] = return_stmt;
        func->body = ast_block_stmt(arena, wrapper_stmts, 1, loc);
        if (!func->body) return false;
        func->is_async = false;
        func->return_type = "any";
        func->return_type_length = 3;
        func->return_type_expr = ast_type_named(arena, "any", 3, loc);
        return true;
    }

    char const* body_name = async_await_mangle_body_name(arena, func->name, func->name_length);
    if (!body_name) {
        semantic_add_error(analyzer, SEMANTIC_ERR_INTERNAL, SEMANTIC_SEVERITY_ERROR,
                           "failed to mangle async body name", (uint32_t)loc.line,
                           (uint32_t)loc.column);
        return false;
    }
    size_t const body_name_len = strlen(body_name);

    ASTDecl* body_decl = ast_func_decl_generic(
        arena, body_name, body_name_len, func->type_params, func->type_param_count, func->params,
        func->param_count, func->body, func->return_type_expr, func->is_variadic, loc);
    if (!body_decl) {
        semantic_add_error(analyzer, SEMANTIC_ERR_INTERNAL, SEMANTIC_SEVERITY_ERROR,
                           "failed to allocate async body declaration", (uint32_t)loc.line,
                           (uint32_t)loc.column);
        return false;
    }
    body_decl->as.func.return_type = func->return_type;
    body_decl->as.func.return_type_length = func->return_type_length;
    body_decl->as.func.async_result_type_expr = func->async_result_type_expr;
    body_decl->as.func.original_keyword = func->original_keyword;
    body_decl->as.func.original_keyword_length = func->original_keyword_length;
    body_decl->as.func.is_async = false;
    body_decl->as.func.is_async_wrapper = false;
    // The lowered body is invoked by the Promise bridge as a task callback,
    // so it is not an async source declaration. It is nevertheless
    // suspendable and must retain that fact through IR/bytecode metadata;
    // synchronous tiers cannot own its park/resume continuation.
    body_decl->as.func.was_async = true;
    body_decl->as.func.is_exported = false;
    body_decl->visibility.level = VISIBILITY_PRIVATE;

    ASTExpr* spawn_callable = nullptr;
    if (func->param_count == 0) {
        spawn_callable = ast_identifier(arena, body_name, body_name_len, loc);
    } else {
        ASTExpr** call_args =
            static_cast<ASTExpr**>(arena_alloc(arena, func->param_count * sizeof(ASTExpr*)));
        if (!call_args) {
            return false;
        }
        for (size_t i = 0; i < func->param_count; i++) {
            call_args[i] = ast_identifier(arena, func->params[i].name,
                                          func->params[i].name_length, loc);
            if (!call_args[i]) {
                return false;
            }
        }
        ASTExpr* body_ref = ast_identifier(arena, body_name, body_name_len, loc);
        ASTExpr* body_call = ast_call_expr(arena, body_ref, call_args, func->param_count, loc);
        spawn_callable = ast_lambda_expr(arena, nullptr, 0, body_call, nullptr, loc);
    }
    if (!spawn_callable) {
        return false;
    }

    // P4: calling `async f()` returns a Promise, not a task.spawn handle.
    ASTExpr* promise_call =
        async_await_make_from_async_body_call(arena, spawn_callable, loc);
    if (!promise_call) {
        return false;
    }

    // Node-like entry: `async main` keeps the process alive until the Promise
    // settles (awaitables + libuv).
    const bool is_async_main =
        func->name_length == 4 && memcmp(func->name, "main", 4) == 0;

    ASTStmt* wrapper_body = nullptr;
    if (is_async_main) {
        ASTDecl* promise_decl =
            ast_var_decl(arena, "__asyncMainPromise", strlen("__asyncMainPromise"), promise_call,
                         false, loc);
        ASTStmt* promise_stmt = ast_decl_stmt(arena, promise_decl, loc);

        ASTExpr* promise_id =
            ast_identifier(arena, "__asyncMainPromise", strlen("__asyncMainPromise"), loc);
        ASTExpr** wait_args =
            static_cast<ASTExpr**>(arena_alloc(arena, sizeof(ASTExpr*)));
        if (!wait_args || !promise_id) {
            return false;
        }
        wait_args[0] = promise_id;
        ASTExpr* wait_call =
            async_await_promise_member_call(arena, "waitSettled", 11, wait_args, 1, loc);
        ASTDecl* result_decl =
            ast_var_decl(arena, "__asyncMainResult", strlen("__asyncMainResult"), wait_call, false,
                         loc);
        ASTStmt* result_stmt = ast_decl_stmt(arena, result_decl, loc);

        ASTExpr* result_id =
            ast_identifier(arena, "__asyncMainResult", strlen("__asyncMainResult"), loc);
        ASTTypeExpr* int_type = ast_type_named(arena, "int", 3, loc);
        ASTExpr* result_cast = ast_cast_expr(arena, result_id, int_type, loc);
        ASTStmt* return_stmt = ast_return_stmt(arena, result_cast, loc);

        ASTStmt** stmts = static_cast<ASTStmt**>(arena_alloc(arena, 3 * sizeof(ASTStmt*)));
        if (!promise_stmt || !result_stmt || !return_stmt || !stmts) {
            return false;
        }
        stmts[0] = promise_stmt;
        stmts[1] = result_stmt;
        stmts[2] = return_stmt;
        wrapper_body = ast_block_stmt(arena, stmts, 3, loc);

        func->body = wrapper_body;
        func->is_async = false;
        // Keep a concrete entry return type for the process exit path.
        if (!func->return_type || func->return_type_length == 0) {
            func->return_type = "int";
            func->return_type_length = 3;
            func->return_type_expr = ast_type_named(arena, "int", 3, loc);
        }
    } else {
        ASTStmt* return_stmt = ast_return_stmt(arena, promise_call, loc);
        ASTStmt** wrapper_stmts = static_cast<ASTStmt**>(arena_alloc(arena, sizeof(ASTStmt*)));
        if (!return_stmt || !wrapper_stmts) {
            return false;
        }
        wrapper_stmts[0] = return_stmt;
        wrapper_body = ast_block_stmt(arena, wrapper_stmts, 1, loc);

        // Public wrapper returns a Promise (Node).
        func->body = wrapper_body;
        func->is_async = false;
        func->return_type = "any";
        func->return_type_length = 3;
        func->return_type_expr = ast_type_named(arena, "any", 3, loc);
    }

    if (!wrapper_body) {
        return false;
    }

    // Append body at end — do not insert mid-list (that shifts later async decls).
    ast_program_add_decl(program, body_decl, arena);
    return true;
}

static bool async_await_program_uses_async(const ASTProgram* program) {
    if (!program) {
        return false;
    }

    for (size_t i = 0; i < program->decl_count; i++) {
        ASTDecl const* decl = program->declarations[i];
        if (!decl) {
            continue;
        }
        if (decl->type == DECL_FUNCTION && decl->as.func.is_async) {
            return true;
        }
        if (decl->type == DECL_EXPORT) {
            VJExportDecl const* export_decl = decl->as.export_decl;
            if (export_decl && export_decl->kind == EXPORT_DECLARATION &&
                export_decl->as.decl.declaration &&
                export_decl->as.decl.declaration->type == DECL_FUNCTION &&
                export_decl->as.decl.declaration->as.func.is_async) {
                return true;
            }
        }
    }
    return false;
}

static bool async_await_prepare_imports(SemanticAnalyzer* analyzer, ASTProgram* program) {
    if (!analyzer || !program) {
        return false;
    }

    if (!async_await_program_uses_async(program)) {
        return true;
    }

#ifdef VJ_CPP_PRODUCT_EXECUTION
    // C++ source tasks retain their checked AST; no library Promise is injected.
    return true;
#endif

    // Promise must be present before declaration collection so its injected
    // import participates in the same module-symbol pipeline as user imports.
    if (!async_await_ensure_promise_import(analyzer, program)) {
        semantic_add_error(analyzer, SEMANTIC_ERR_INTERNAL, SEMANTIC_SEVERITY_ERROR,
                           "failed to inject std.promise import for async/await lowering", 0, 0);
        return false;
    }
    return true;
}

static bool async_await_check_program(SemanticAnalyzer* analyzer, ASTProgram* program) {
    if (!analyzer || !program) {
        return false;
    }

    for (size_t i = 0; i < program->decl_count; i++) {
        ASTDecl const* decl = program->declarations[i];
        if (!decl) {
            continue;
        }
        if (decl->type == DECL_FUNCTION) {
            if (semantic_should_defer_function_body(analyzer, const_cast<ASTDecl*>(decl))) {
                continue;
            }
            const bool function_is_async = decl->as.func.is_async ||
                (decl->as.func.was_async && !decl->as.func.is_async_wrapper);
            async_await_check_stmt(analyzer, decl->as.func.body, function_is_async);
        } else if (decl->type == DECL_EXPORT) {
            VJExportDecl const* export_decl = decl->as.export_decl;
            if (export_decl && export_decl->kind == EXPORT_DECLARATION &&
                export_decl->as.decl.declaration &&
                export_decl->as.decl.declaration->type == DECL_FUNCTION) {
                ASTDecl* inner = export_decl->as.decl.declaration;
                if (semantic_should_defer_function_body(analyzer, inner)) {
                    continue;
                }
                const bool function_is_async = inner->as.func.is_async ||
                    (inner->as.func.was_async && !inner->as.func.is_async_wrapper);
                async_await_check_stmt(analyzer, inner->as.func.body, function_is_async);
            }
        }
    }
    return analyzer->error_count == 0;
}

static bool async_await_desugar_program(SemanticAnalyzer* analyzer, ASTProgram* program) {
#ifdef VJ_CPP_PRODUCT_EXECUTION
    return analyzer && program;
#endif

    if (!analyzer || !program || !async_await_program_uses_async(program)) {
        return analyzer != nullptr && program != nullptr;
    }

    // Snapshot async function pointers first so appended body decls cannot skip work.
    size_t const async_capacity = program->decl_count;
    ASTDecl** async_funcs =
        static_cast<ASTDecl**>(arena_alloc(analyzer->arena, async_capacity * sizeof(ASTDecl*)));
    if (!async_funcs) {
        return false;
    }
    size_t async_count = 0;
    for (size_t i = 0; i < program->decl_count; i++) {
        ASTDecl* decl = program->declarations[i];
        if (!decl) {
            continue;
        }
        if (decl->type == DECL_FUNCTION && decl->as.func.is_async) {
            if (semantic_should_defer_function_body(analyzer, decl)) {
                continue;
            }
            async_funcs[async_count++] = decl;
        } else if (decl->type == DECL_EXPORT) {
            VJExportDecl const* export_decl = decl->as.export_decl;
            if (export_decl && export_decl->kind == EXPORT_DECLARATION &&
                export_decl->as.decl.declaration &&
                export_decl->as.decl.declaration->type == DECL_FUNCTION &&
                export_decl->as.decl.declaration->as.func.is_async) {
                ASTDecl* inner = export_decl->as.decl.declaration;
                if (semantic_should_defer_function_body(analyzer, inner)) {
                    continue;
                }
                async_funcs[async_count++] = inner;
            }
        }
    }
    for (size_t i = 0; i < async_count; i++) {
        if (!async_await_desugar_func_decl(analyzer, program, async_funcs[i])) {
            return false;
        }
    }
    return analyzer->error_count == 0;
}

// ============================================================================
// Analysis Execution
// ============================================================================

bool semantic_prepare_source_context(SemanticAnalyzer* analyzer) {
    if (!analyzer) return false;
    VJModuleLoader* module_loader = static_cast<VJModuleLoader*>(analyzer->module_loader);
    if (module_loader && analyzer->source_path &&
        module_loader->config.project_root == nullptr) {
        module_loader->config.project_root =
            semantic_find_project_root(analyzer->arena, analyzer->source_path);
        if (!module_loader->config.project_root) {
            const char* stdlib_path = semantic_resolve_default_stdlib_path(
                analyzer->arena, analyzer->config.std_lib_path);
            module_loader->config.project_root =
                semantic_project_root_from_stdlib(analyzer->arena, stdlib_path);
        }
    }
    return !module_loader || !analyzer->source_path || module_loader->config.project_root != nullptr;
}

bool semantic_analyze(SemanticAnalyzer* analyzer, ASTProgram* program) {
    if (!analyzer || !program) {
        return false;
    }

    const bool phase_profile = analyzer->config.enable_profiling &&
        vj_platform_getenv("VJ_SEMANTIC_PROFILE_PHASES") &&
        strcmp(vj_platform_getenv("VJ_SEMANTIC_PROFILE_PHASES"), "0") != 0;
    const char* phase_source = analyzer->source_path ? analyzer->source_path : "<unknown>";
    uint64_t phase_started = phase_profile ? nanotime() : 0;
    semantic_prepare_source_context(analyzer);
    if (phase_profile) {
        fprintf(stderr, "[semantic-phase] source=%s phase=prepare-source-context ms=%.3f\n",
                phase_source, (double)(nanotime() - phase_started) / 1000000.0);
        phase_started = nanotime();
    }

    if (analyzer->checked_export_surface) {
        module_free(analyzer->checked_export_surface);
        analyzer->checked_export_surface = nullptr;
    }
    analyzer->checked_export_program = nullptr;
    analyzer->analysis_complete = false;
    analyzer->workflow_validation_scanned = false;
    analyzer->workflow_validation_required = false;
    analyzer->current_program = program;
    analyzer->checked_module_program = nullptr;
    analyzer->checked_module_edges.clear();
    analyzer->checked_call_facts.clear();
    analyzer->checked_call_fact_keys.clear();
    analyzer->checked_body_summaries.clear();
    analyzer->checked_global_summaries.clear();
    if (phase_profile) {
        fprintf(stderr, "[semantic-phase] source=%s phase=reset-state ms=%.3f\n",
                phase_source, (double)(nanotime() - phase_started) / 1000000.0);
        phase_started = nanotime();
    }
    uint64_t const start_time = analyzer->config.enable_profiling ? nanotime() : 0;
    const char* detail_profile_module =
        vj_platform_getenv("VJ_SEMANTIC_PROFILE_DETAIL_MODULE");
    const bool detail_profile_module_matches = !detail_profile_module ||
        !analyzer->source_path ||
        strstr(analyzer->source_path, detail_profile_module) != nullptr;
    const bool detail_profile = analyzer->config.enable_profiling &&
        vj_platform_getenv("VJ_SEMANTIC_PROFILE_DETAIL") &&
        strcmp(vj_platform_getenv("VJ_SEMANTIC_PROFILE_DETAIL"), "0") != 0 &&
        detail_profile_module_matches;
    MacroEnv* macro_env = macro_env_create(analyzer->arena);
    if (!macro_env) {
        semantic_add_error(analyzer, SEMANTIC_ERR_INVALID_OPERATION,
                           SEMANTIC_SEVERITY_ERROR,
                           "failed to allocate language macro environment", 0, 0);
        return false;
    }
    macro_collect_definitions(macro_env, program);
    MacroExpandContext macro_ctx = macro_expand_context_init(macro_env, analyzer->arena);
    if (!macro_expand_program_with_context(&macro_ctx, program)) {
        semantic_add_error(analyzer, SEMANTIC_ERR_INVALID_OPERATION,
                           SEMANTIC_SEVERITY_ERROR,
                           macro_ctx.error_msg ? macro_ctx.error_msg
                                               : "language macro expansion failed",
                           macro_ctx.error_location.line,
                           macro_ctx.error_location.column);
        return false;
    }
    if (phase_profile) {
        fprintf(stderr, "[semantic-phase] source=%s phase=macro-expansion ms=%.3f\n",
                phase_source, (double)(nanotime() - phase_started) / 1000000.0);
        phase_started = nanotime();
    }
    if (!async_await_prepare_imports(analyzer, program)) {
        return false;
    }
    if (phase_profile) {
        fprintf(stderr, "[semantic-phase] source=%s phase=async-import-preparation ms=%.3f\n",
                phase_source, (double)(nanotime() - phase_started) / 1000000.0);
        phase_started = nanotime();
    }

    // Run all enabled passes in dependency order
    for (int i = 0; i < SEMANTIC_PASS_COUNT; i++) {
        SemanticPassType const pass = (SemanticPassType)i;

        // Skip disabled passes
        if (!semantic_is_pass_enabled(analyzer, pass)) {
            analyzer->pass_results[i].status = PASS_STATUS_SKIPPED;
            continue;
        }

        // Check if previous pass had critical errors
        if (i > 0 && analyzer->config.stop_on_first_error) {
            PassResult const* prev_result = &analyzer->pass_results[i - 1];
            if (prev_result->status == PASS_STATUS_FAILED && prev_result->error_count > 0) {
                // Previous pass failed with errors - skip remaining passes
                analyzer->pass_results[i].status = PASS_STATUS_SKIPPED;
                break;
            }
        }

        // Run the pass
        bool const pass_success = semantic_run_pass(analyzer, program, pass);

        if (pass == SEMANTIC_PASS_DECL_COLLECTION && pass_success) {
            size_t const errors_before_async_check = analyzer->error_count;
            analyzer->current_pass = SEMANTIC_PASS_DECL_COLLECTION;
            uint64_t const async_check_start = detail_profile ? nanotime() : 0;
            if (!async_await_check_program(analyzer, program)) {
                PassResult* decl_result = &analyzer->pass_results[SEMANTIC_PASS_DECL_COLLECTION];
                decl_result->error_count += analyzer->error_count - errors_before_async_check;
                decl_result->status = PASS_STATUS_FAILED;
                return false;
            }
            if (detail_profile) {
                fprintf(stderr, "[semantic-detail] async-check %.3fms\n",
                        (double)(nanotime() - async_check_start) / 1000000.0);
            }

            size_t const declarations_before_desugar = program->decl_count;
            uint64_t const desugar_start = detail_profile ? nanotime() : 0;
            if (!async_await_desugar_program(analyzer, program)) {
                return false;
            }
            if (detail_profile) {
                fprintf(stderr, "[semantic-detail] async-desugar %.3fms\n",
                        (double)(nanotime() - desugar_start) / 1000000.0);
            }
            for (size_t i = declarations_before_desugar; i < program->decl_count; ++i) {
                semantic_collect_decl(analyzer, program->declarations[i]);
            }
            if (analyzer->defer_import_binding && !semantic_bind_pending_imports(analyzer)) {
                PassResult* decl_result = &analyzer->pass_results[SEMANTIC_PASS_DECL_COLLECTION];
                decl_result->status = PASS_STATUS_FAILED;
                decl_result->error_count += analyzer->error_count;
                return false;
            }
            bool package_owner_admitted = true;
            const bool is_package_entry = analyzer->package_session &&
                analyzer->package_session->is_entry_path(analyzer->source_path);
            if (is_package_entry) {
                package_owner_admitted = semantic_admit_package_indexed_package(analyzer);
            }
            if (!package_owner_admitted) {
                PassResult* decl_result = &analyzer->pass_results[SEMANTIC_PASS_DECL_COLLECTION];
                decl_result->status = PASS_STATUS_FAILED;
                decl_result->error_count += analyzer->error_count;
                analyzer->pending_import_bindings.clear();
                return false;
            }
            // Dependency analyzers retain their pending imports until the
            // package entry analyzer publishes all defining owners together.
            if (!analyzer->package_session || is_package_entry) {
                analyzer->pending_import_bindings.clear();
            }
        }

        if ((pass == SEMANTIC_PASS_DECL_COLLECTION || pass == SEMANTIC_PASS_TYPE_RESOLUTION) &&
            pass_success) {
            uint64_t const effects_start = detail_profile ? nanotime() : 0;
            semantic_propagate_function_effects(analyzer, program);
            if (detail_profile) {
                fprintf(stderr, "[semantic-detail] effect-propagation %.3fms\n",
                        (double)(nanotime() - effects_start) / 1000000.0);
            }
        }

        // Check if we should stop
        if (!pass_success && analyzer->config.stop_on_first_error) {
            // Skip remaining passes
            for (int j = i + 1; j < SEMANTIC_PASS_COUNT; j++) {
                analyzer->pass_results[j].status = PASS_STATUS_SKIPPED;
            }
            break;
        }
    }

    if (phase_profile) {
        fprintf(stderr, "[semantic-phase] source=%s phase=semantic-passes ms=%.3f\n",
                phase_source, (double)(nanotime() - phase_started) / 1000000.0);
        phase_started = nanotime();
    }

    if (!analyzer->has_errors) {
        const char* export_error = nullptr;
        if (!module_check_source_exports(analyzer, program, &export_error)) {
            semantic_add_error(analyzer, SEMANTIC_ERR_INVALID_OPERATION,
                SEMANTIC_SEVERITY_ERROR,
                export_error ? export_error : "Source export contract validation failed", 0, 0);
        }
    }
    if (phase_profile) {
        fprintf(stderr, "[semantic-phase] source=%s phase=export-surface ms=%.3f\n",
                phase_source, (double)(nanotime() - phase_started) / 1000000.0);
    }
    for (auto& [_, summary] : analyzer->checked_body_summaries)
        summary.release_fact_publication_index();
    for (auto& [_, summary] : analyzer->checked_global_summaries)
        summary.release_fact_publication_index();
    analyzer->analysis_complete = true;

    if (analyzer->config.enable_profiling) {
        analyzer->stats.total_duration_ns = nanotime() - start_time;
    }

    return !analyzer->has_errors;
}

bool semantic_materialize_function_body(SemanticAnalyzer* analyzer,
                                         ASTProgram* program,
                                         ASTDecl* function_decl) {
    if (!analyzer || !program || !function_decl) {
        return false;
    }
    // Package-owned analyzers are immutable body-complete owners.  They must
    // never enter the declaration-first/materialize-later loop, even while a
    // caller is preparing admission.  Deferred body materialization belongs
    // exclusively to the standalone source lane.
    if (analyzer->package_session) {
        return false;
    }
    ASTDecl* target = semantic_unwrap_export_decl(function_decl);
    if (!target || target->type != DECL_FUNCTION || !target->as.func.body) {
        return false;
    }
    if (target->as.func.semantic_body_checked) {
        return true;
    }

    // Keep the declaration/type graph owned by the original analyzer. The
    // pass filters below make every other deferred body remain untouched while
    // the selected function receives the normal type-resolution and
    // validation treatment.
    analyzer->errors = nullptr;
    analyzer->errors_tail = nullptr;
    analyzer->error_count = 0;
    analyzer->warning_count = 0;
    analyzer->has_errors = false;
    analyzer->current_program = program;
    analyzer->body_materialization_target = target;
    analyzer->body_materialization_targets.clear();

    const bool type_ok = semantic_pass_type_resolution(analyzer, program);
    const bool validation_ok = type_ok && semantic_pass_validation(analyzer, program);
    analyzer->body_materialization_target = nullptr;

    if (!type_ok || !validation_ok || analyzer->has_errors) {
        return false;
    }
    target->as.func.semantic_body_checked = true;
    return true;
}

bool semantic_materialize_function_bodies(SemanticAnalyzer* analyzer,
                                           ASTProgram* program,
                                           ASTDecl* const* function_decls,
                                           size_t function_decl_count) {
    if (!analyzer || !program || !function_decls || function_decl_count == 0) {
        return false;
    }
    // See the single-body entry point above: package admission publishes a
    // complete owner once, so no later promotion may mutate its analyzer.
    if (analyzer->package_session) {
        return false;
    }

    analyzer->errors = nullptr;
    analyzer->errors_tail = nullptr;
    analyzer->error_count = 0;
    analyzer->warning_count = 0;
    analyzer->has_errors = false;
    analyzer->current_program = program;
    analyzer->body_materialization_target = nullptr;
    analyzer->body_materialization_targets.clear();
    analyzer->body_materialization_targets.reserve(function_decl_count);
    for (size_t index = 0; index < function_decl_count; ++index) {
        ASTDecl* target = semantic_unwrap_export_decl(function_decls[index]);
        if (!target || target->type != DECL_FUNCTION || !target->as.func.body ||
            target->as.func.semantic_body_checked) {
            continue;
        }
        if (std::find(analyzer->body_materialization_targets.begin(),
                      analyzer->body_materialization_targets.end(), target) ==
            analyzer->body_materialization_targets.end()) {
            analyzer->body_materialization_targets.push_back(target);
        }
    }
    if (analyzer->body_materialization_targets.empty()) return true;

    const bool type_ok = semantic_pass_type_resolution(analyzer, program);
    const bool validation_ok = type_ok && semantic_pass_validation(analyzer, program);
    const bool success = type_ok && validation_ok && !analyzer->has_errors;
    if (success) {
        for (ASTDecl* target : analyzer->body_materialization_targets) {
            if (target && target->type == DECL_FUNCTION) {
                target->as.func.semantic_body_checked = true;
            }
        }
    }
    analyzer->body_materialization_targets.clear();
    return success;
}

bool semantic_run_pass(SemanticAnalyzer* analyzer, ASTProgram* program, SemanticPassType pass) {
    if (!analyzer || !program) {
        return false;
    }

    PassResult* result = &analyzer->pass_results[pass];
    result->status = PASS_STATUS_IN_PROGRESS;
    analyzer->current_pass = pass;

    // Track errors at start of pass
    size_t const errors_before = analyzer->error_count;

    uint64_t const start_time = analyzer->config.enable_profiling ? nanotime() : 0;
    bool success = false;

    switch (pass) {
        case SEMANTIC_PASS_DECL_COLLECTION:
            success = semantic_pass_decl_collection(analyzer, program);
            break;

        case SEMANTIC_PASS_TYPE_RESOLUTION:
            // Skip if declaration collection failed
            if (analyzer->pass_results[SEMANTIC_PASS_DECL_COLLECTION].status ==
                PASS_STATUS_FAILED) {
                result->status = PASS_STATUS_SKIPPED;
                return false;
            }
            success = semantic_pass_type_resolution(analyzer, program);
            break;

        case SEMANTIC_PASS_VALIDATION:
            // Skip if type resolution failed or wasn't completed
            if (analyzer->pass_results[SEMANTIC_PASS_TYPE_RESOLUTION].status !=
                PASS_STATUS_COMPLETED) {
                result->status = PASS_STATUS_SKIPPED;
                return false;
            }
            // Validation can proceed even with warnings, but skip on errors
            if (analyzer->pass_results[SEMANTIC_PASS_TYPE_RESOLUTION].error_count > 0) {
                result->status = PASS_STATUS_SKIPPED;
                return false;
            }
            success = semantic_pass_validation(analyzer, program);
            break;

        default:
            result->status = PASS_STATUS_FAILED;
            return false;
    }

    if (analyzer->config.enable_profiling) {
        result->duration_ns = nanotime() - start_time;
        analyzer->stats.pass_stats[pass].duration_ns = result->duration_ns;
    }

    // Update pass result with error counts from this pass
    size_t const errors_this_pass = analyzer->error_count - errors_before;
    result->error_count = errors_this_pass;

    // Pass succeeds if function returned true and no new errors were added
    result->status =
        (success && errors_this_pass == 0) ? PASS_STATUS_COMPLETED : PASS_STATUS_FAILED;

    return success && errors_this_pass == 0;
}

// ============================================================================
// Pass 1: Declaration Collection
// ============================================================================

bool semantic_pass_decl_collection(SemanticAnalyzer* analyzer, ASTProgram* program) {
    if (!analyzer || !program) {
        return false;
    }

    analyzer->checked_module_program = program;
    analyzer->checked_module_edges.clear();

    // Early exit if no declarations
    if (program->decl_count == 0) {
        return true;
    }

    // Enter global scope if not already in a scope
    if (!semantic_current_scope(analyzer)) {
        semantic_enter_scope(analyzer, SCOPE_GLOBAL, "global");
    }

    // Track errors at start
    size_t const initial_errors = analyzer->error_count;
    const bool detail_profile = analyzer->config.enable_profiling &&
        vj_platform_getenv("VJ_SEMANTIC_PROFILE_DETAIL") &&
        strcmp(vj_platform_getenv("VJ_SEMANTIC_PROFILE_DETAIL"), "0") != 0;
    const bool detail_profile_all = detail_profile &&
        vj_platform_getenv("VJ_SEMANTIC_PROFILE_DETAIL_ALL") &&
        strcmp(vj_platform_getenv("VJ_SEMANTIC_PROFILE_DETAIL_ALL"), "0") != 0;
    const char* detail_profile_module =
        vj_platform_getenv("VJ_SEMANTIC_PROFILE_DETAIL_MODULE");
    const bool detail_profile_module_matches = !detail_profile_module ||
        !analyzer->source_path ||
        strstr(analyzer->source_path, detail_profile_module) != nullptr;

    // Collect all top-level declarations
    for (size_t i = 0; i < program->decl_count; i++) {
        ASTDecl* decl = program->declarations[i];
        if (decl) {
            uint64_t const declaration_start =
                detail_profile && detail_profile_module_matches ? nanotime() : 0;
            semantic_collect_decl(analyzer, decl);
            if (detail_profile && detail_profile_module_matches) {
                const double declaration_ms =
                    (double)(nanotime() - declaration_start) / 1000000.0;
                if (detail_profile_all || declaration_ms >= 5.0) {
                    fprintf(stderr, "[semantic-detail] source=%s decl[%zu] kind=%d",
                            analyzer->source_path ? analyzer->source_path : "<unknown>", i,
                            (int)decl->type);
                    if (decl->type == DECL_IMPORT && decl->as.import &&
                        decl->as.import->module_path) {
                        fprintf(stderr, " import=%.*s",
                                (int)decl->as.import->module_path_length,
                                decl->as.import->module_path);
                    }
                    fprintf(stderr, " %.3fms\n", declaration_ms);
                }
            }
            analyzer->stats.pass_stats[SEMANTIC_PASS_DECL_COLLECTION].declarations_processed++;

            // Early exit on critical errors if configured
            if (analyzer->config.stop_on_first_error && analyzer->error_count > initial_errors) {
                return false;
            }
        }
    }

    // Don't exit global scope here - keep it for subsequent passes

    // Success if no critical errors
    return analyzer->pass_results[SEMANTIC_PASS_DECL_COLLECTION].error_count == 0;
}

static bool semantic_validate_operator_signature(SemanticAnalyzer* analyzer,
                                                 const ASTFuncDecl* func,
                                                 const char* owner_name,
                                                 Type* return_type,
                                                 Location location) {
    if (!func || !func->is_operator) return true;

    vj::lexer::OperatorOverloadArity const arity =
        vj::lexer::token_operator_overload_arity_impl(func->operator_token);
    bool const arity_ok = (arity == vj::lexer::OperatorOverloadArity::Unary &&
                           func->param_count == 1) ||
                          (arity == vj::lexer::OperatorOverloadArity::Binary &&
                           func->param_count == 2) ||
                          (arity == vj::lexer::OperatorOverloadArity::UnaryOrBinary &&
                           (func->param_count == 1 || func->param_count == 2));
    const char* operator_name =
        vj::lexer::token_type_name_impl(func->operator_token).data();
    if (!arity_ok) {
        const char* arity_message = "Operator '-' overload requires self and at most one operand";
        if (arity == vj::lexer::OperatorOverloadArity::Unary) {
            arity_message = "Unary operator overload requires exactly self";
        } else if (arity == vj::lexer::OperatorOverloadArity::Binary) {
            arity_message = "Binary operator overload requires self and one operand";
        }
        semantic_add_error_symbol(
            analyzer, SEMANTIC_ERR_TYPE_MISMATCH, SEMANTIC_SEVERITY_ERROR,
            owner_name ? owner_name : operator_name,
            arity_message,
            (uint32_t)location.line, (uint32_t)location.column);
        return false;
    }
    if (!func->return_type_expr || !return_type) {
        semantic_add_error_symbol(
            analyzer, SEMANTIC_ERR_TYPE_MISMATCH, SEMANTIC_SEVERITY_ERROR,
            owner_name ? owner_name : operator_name,
            "Operator overload requires an explicit return type",
            (uint32_t)location.line, (uint32_t)location.column);
        return false;
    }
    auto const return_view = vj::TypeView(type_resolve(return_type));
    if (return_view.kind() == vj::TypeKindEnum::Error ||
        return_view.kind() == vj::TypeKindEnum::Unknown) {
        semantic_add_error_symbol(
            analyzer, SEMANTIC_ERR_TYPE_MISMATCH, SEMANTIC_SEVERITY_ERROR,
            owner_name ? owner_name : operator_name,
            "Operator overload requires an explicit return type",
            (uint32_t)location.line, (uint32_t)location.column);
        return false;
    }
    for (size_t i = 0; i < func->param_count; ++i) {
        if (func->params[i].default_expr || func->params[i].is_variadic) {
            semantic_add_error_symbol(
                analyzer, SEMANTIC_ERR_TYPE_MISMATCH, SEMANTIC_SEVERITY_ERROR,
                owner_name ? owner_name : operator_name,
                "Operator overload parameters cannot be defaulted or variadic",
                (uint32_t)location.line, (uint32_t)location.column);
            return false;
        }
    }
    if (vj::lexer::token_operator_overload_requires_bool_result_impl(func->operator_token) &&
        vj::TypeView(type_resolve(return_type)).kind() != vj::TypeKindEnum::Bool) {
        semantic_add_error_symbol(
            analyzer, SEMANTIC_ERR_TYPE_MISMATCH, SEMANTIC_SEVERITY_ERROR,
            owner_name ? owner_name : operator_name,
            "Comparison and logical-not operator overloads must return bool",
            (uint32_t)location.line, (uint32_t)location.column);
        return false;
    }
    return true;
}

static void semantic_collect_decl_impl(SemanticAnalyzer*, ASTDecl*);
static void semantic_collect_decl(SemanticAnalyzer* analyzer, ASTDecl* decl) {
    if (!analyzer || !decl) return;
    if (const auto* previous = analyzer->declarations.find(decl)) {
        if (previous->lexical_scope != analyzer->symbol_table->current_scope)
            semantic_add_error(analyzer, SEMANTIC_ERR_INTERNAL, SEMANTIC_SEVERITY_ERROR,
                "Declaration collection changed its lexical owner", decl->location.line, decl->location.column);
        return;
    }
    const auto retain_parameters=[&](const ASTDecl* declaration) {
        const ASTTypeParam* parameters=nullptr;size_t count=0;
        switch (declaration->type) {
            case DECL_FUNCTION:parameters=declaration->as.func.type_params;count=declaration->as.func.type_param_count;break;
            case DECL_STRUCT:parameters=declaration->as.struct_decl.type_params;count=declaration->as.struct_decl.type_param_count;break;
            case DECL_ENUM:parameters=declaration->as.enum_decl.type_params;count=declaration->as.enum_decl.type_param_count;break;
            case DECL_IMPL:parameters=declaration->as.impl.type_params;count=declaration->as.impl.type_param_count;break;
            case DECL_INTERFACE:parameters=declaration->as.interface_decl.type_params;count=declaration->as.interface_decl.type_param_count;break;
            case DECL_TYPE_ALIAS:parameters=declaration->as.type_alias.type_params;count=declaration->as.type_alias.type_param_count;break;
            default:break;
        }
        if (count>(1u<<20) || (count && !parameters)) {
            semantic_add_error(analyzer,SEMANTIC_ERR_INTERNAL,SEMANTIC_SEVERITY_ERROR,
                "Declaration parameter table is invalid",declaration->location.line,declaration->location.column);
            return false;
        }
        for (size_t index=0;index<count;++index)
            if (!semantic_declaration_parameter_variable(analyzer,&parameters[index])) return false;
        return true;
    };
    if (!retain_parameters(decl)) return;
    semantic_collect_decl_impl(analyzer, decl);
    const char* declared_name = nullptr; size_t declared_length = 0;
    switch (decl->type) {
        case DECL_TYPE_ALIAS: declared_name = decl->as.type_alias.name; declared_length = decl->as.type_alias.name_length; break;
        case DECL_INTERFACE: declared_name = decl->as.interface_decl.name; declared_length = decl->as.interface_decl.name_length; break;
        case DECL_VARIABLE: declared_name = decl->as.var.name; declared_length = decl->as.var.name_length; break;
        default: break;
    }
    if (declared_name) {
        const std::string name(declared_name, declared_length);
        if (auto* symbol = symbol_table_lookup_local(analyzer->symbol_table, name.c_str()))
            symbol->visibility = decl->visibility.level;
    }
    if (decl->type != DECL_FUNCTION &&
        !analyzer->declarations.collect(decl, analyzer->symbol_table->current_scope, nullptr))
        semantic_add_error(analyzer, SEMANTIC_ERR_INTERNAL, SEMANTIC_SEVERITY_ERROR,
            "Cannot retain declaration lexical owner", decl->location.line, decl->location.column);
    const auto retain = [&](ASTDecl* function, const std::string& name) {
        if (!retain_parameters(function)) return;
        auto* symbol = symbol_table_lookup_local(analyzer->symbol_table, name.c_str());
        while (symbol && symbol->declaration != function) symbol = symbol->overload_next;
        if (symbol) symbol->visibility = function->visibility.level;
        if (!analyzer->declarations.collect_function(function, analyzer->symbol_table->current_scope, symbol))
            semantic_add_error_symbol(analyzer, SEMANTIC_ERR_INTERNAL, SEMANTIC_SEVERITY_ERROR,
                name.c_str(),
                "Function declaration lacks its canonical lexical owner", function->location.line, function->location.column);
    };
    if (decl->type == DECL_FUNCTION)
        retain(decl, std::string(decl->as.func.name, decl->as.func.name_length));
    const auto retain_methods = [&](ASTDecl* const* methods, size_t count, const std::string& owner) {
        for (size_t index = 0; index < count; ++index) {
            auto* method = methods[index];
            if (method && method->type == DECL_FUNCTION) {
                retain(method, owner + "::" + std::string(method->as.func.name, method->as.func.name_length));
                if (auto* record = analyzer->declarations.find(method)) record->enclosing_declaration = decl;
            }
        }
    };
    if (decl->type == DECL_STRUCT)
        retain_methods(decl->as.struct_decl.methods, decl->as.struct_decl.method_count,
            std::string(decl->as.struct_decl.name, decl->as.struct_decl.name_length));
    if (decl->type == DECL_IMPL)
        retain_methods(decl->as.impl.methods, decl->as.impl.method_count,
            std::string(decl->as.impl.type_name, decl->as.impl.type_name_length));
}

static void semantic_collect_decl_impl(SemanticAnalyzer* analyzer, ASTDecl* decl) { // NOLINT(readability-function-size): declaration collection maintains one shared symbol environment pass.
    if (!analyzer || !decl) {
        return;
    }

#ifdef VJ_CPP_PRODUCT_EXECUTION
    const char* type_name = nullptr;
    size_t type_name_length = 0;
    switch (decl->type) {
        case DECL_STRUCT: type_name = decl->as.struct_decl.name; type_name_length = decl->as.struct_decl.name_length; break;
        case DECL_ENUM: type_name = decl->as.enum_decl.name; type_name_length = decl->as.enum_decl.name_length; break;
        case DECL_INTERFACE: type_name = decl->as.interface_decl.name; type_name_length = decl->as.interface_decl.name_length; break;
        case DECL_TYPE_ALIAS: type_name = decl->as.type_alias.name; type_name_length = decl->as.type_alias.name_length; break;
        default: break;
    }
    if (type_name && type_name_length == 4 && std::memcmp(type_name, "Task", 4) == 0) {
        semantic_add_error(analyzer, SEMANTIC_ERR_TYPE_MISMATCH, SEMANTIC_SEVERITY_ERROR,
                           "Task is a reserved compiler-owned type constructor",
                           decl->location.line, decl->location.column);
        return;
    }
    if (type_name && type_name_length == 5 && std::memcmp(type_name, "Bytes", 5) == 0) {
        semantic_add_error(analyzer, SEMANTIC_ERR_TYPE_MISMATCH, SEMANTIC_SEVERITY_ERROR,
                           "Bytes is a reserved compiler-owned binary type",
                           decl->location.line, decl->location.column);
        return;
    }
#endif

    switch (decl->type) {
        case DECL_FUNCTION: {
            ASTFuncDecl const* func = &decl->as.func;
            if (func && func->name) {
                if (func->is_operator) {
                    semantic_add_error_symbol(
                        analyzer, SEMANTIC_ERR_INVALID_OPERATION,
                        SEMANTIC_SEVERITY_ERROR, func->name,
                        "Operator overloads must be declared inside a struct or impl",
                        (uint32_t)decl->location.line,
                        (uint32_t)decl->location.column);
                    return;
                }
                // Debug: Check if name is valid
                if (func->name_length == 0) {
                    return;  // Skip empty names
                }

                // Create a null-terminated name for symbol table lookup
                char name_buffer[256];
                size_t const copy_len = func->name_length < sizeof(name_buffer) - 1
                                            ? func->name_length
                                            : sizeof(name_buffer) - 1;
                memcpy(name_buffer, func->name, copy_len);
                name_buffer[copy_len] = '\0';

                // Create SourceLocation from decl location
                SourceLocation const loc = source_location_create(
                    nullptr, (uint32_t)decl->location.line, (uint32_t)decl->location.column,
                    (uint32_t)decl->location.offset);

                // Create function type (will be resolved in Pass 2)
                Type* func_type = type_function(analyzer->type_ctx,
                                                nullptr,  // param_types (resolve later)
                                                0,        // param_count (resolve later)
                                                nullptr,  // return_type (resolve later)
                                                false);   // is_variadic (resolve later)

                // Check for duplicate
                Symbol* existing = symbol_table_lookup_local(analyzer->symbol_table, name_buffer);
                if (existing) {
                    if (existing->flags & SYMBOL_FLAG_BUILTIN) {
                        // Module/global functions are allowed to shadow builtins.
                        // Reuse the existing symbol entry so later passes see one
                        // canonical function symbol instead of a builtin/user split.
                        symbol_rebind_builtin(existing, SYMBOL_FUNCTION, SYMBOL_FLAG_NONE, loc);
                        existing->declaration = decl;
                        symbol_set_type(existing, func_type);
                        break;
                    }
                    if (existing->kind == SYMBOL_FUNCTION) {
                        Symbol* overload = symbol_table_define_overload(
                            analyzer->symbol_table, name_buffer, SYMBOL_FLAG_NONE, loc);
                        if (overload) {
                            overload->declaration = decl;
                            symbol_set_type(overload, func_type);
                            break;
                        }
                    }
                    semantic_add_error_symbol(
                        analyzer, SEMANTIC_ERR_DUPLICATE_DECLARATION, SEMANTIC_SEVERITY_ERROR,
                        name_buffer, "Function already declared", (uint32_t)decl->location.line,
                        (uint32_t)decl->location.column);
                    return;
                }

                // Define the symbol
                Symbol* sym = symbol_table_define(analyzer->symbol_table, name_buffer,
                                                  SYMBOL_FUNCTION, SYMBOL_FLAG_NONE, loc);

                if (!sym) {
                    // Failed to define symbol - this shouldn't happen
                    semantic_add_error_symbol(
                        analyzer, SEMANTIC_ERR_INTERNAL, SEMANTIC_SEVERITY_ERROR, name_buffer,
                        "Failed to define symbol in symbol table", (uint32_t)decl->location.line,
                        (uint32_t)decl->location.column);
                    return;
                }

                sym->declaration = decl;
                symbol_set_type(sym, func_type);
            }
            break;
        }

        case DECL_VARIABLE: {
            ASTVarDecl const* var = &decl->as.var;
            if (var && var->name && var->name_length > 0) {
                // Create a null-terminated name for symbol table
                char name_buffer[256];
                size_t const copy_len = var->name_length < sizeof(name_buffer) - 1
                                            ? var->name_length
                                            : sizeof(name_buffer) - 1;
                memcpy(name_buffer, var->name, copy_len);
                name_buffer[copy_len] = '\0';

                // Variable shadowing is allowed in VJ (like Rust)
                // A new let declaration shadows any previous variable with the same name

                // Create SourceLocation from decl location
                SourceLocation const loc = source_location_create(
                    nullptr, (uint32_t)decl->location.line, (uint32_t)decl->location.column,
                    (uint32_t)decl->location.offset);

                // Variable flags
                uint32_t flags = SYMBOL_FLAG_NONE;
                if (var->binding_kind == ASTBindingKind::AST_BINDING_MUT) {
                    flags |= SYMBOL_FLAG_MUTABLE;
                }

                // Define the symbol
                Symbol* sym = symbol_table_define(analyzer->symbol_table, name_buffer,
                                                  SYMBOL_VARIABLE, flags, loc);

                if (sym) {
                    sym->declaration = decl;
                    if (var->initializer || var->is_workflow_input) {
                        symbol_mark_initialized(sym);
                    }
                }
            }
            break;
        }

        case DECL_STRUCT: {
            ASTStructDecl const* struct_decl = &decl->as.struct_decl;
            if (struct_decl && struct_decl->name && struct_decl->name_length > 0) {
                // Create a null-terminated name for symbol table
                char name_buffer[256];
                size_t const copy_len = struct_decl->name_length < sizeof(name_buffer) - 1
                                            ? struct_decl->name_length
                                            : sizeof(name_buffer) - 1;
                memcpy(name_buffer, struct_decl->name, copy_len);
                name_buffer[copy_len] = '\0';

                // Check for duplicate struct
                Symbol const* existing = symbol_table_lookup(analyzer->symbol_table, name_buffer);
                if (existing) {
                    semantic_add_error_symbol(
                        analyzer, SEMANTIC_ERR_DUPLICATE_DECLARATION, SEMANTIC_SEVERITY_ERROR,
                        name_buffer, "Struct already declared", (uint32_t)decl->location.line,
                        (uint32_t)decl->location.column);
                    return;
                }

                // Create SourceLocation from decl location
                SourceLocation const loc = source_location_create(
                    nullptr, (uint32_t)decl->location.line, (uint32_t)decl->location.column,
                    (uint32_t)decl->location.offset);

                // Check if this is a generic struct
                TypeParam* type_params = nullptr;
                size_t type_param_count = 0;

                if (struct_decl->type_params && struct_decl->type_param_count > 0) {
                    type_param_count = struct_decl->type_param_count;
                    type_params = static_cast<TypeParam*>(
                        arena_alloc(analyzer->arena, sizeof(TypeParam) * type_param_count));
                    if (type_params) {
                        for (size_t i = 0; i < type_param_count; i++) {
                            ASTTypeParam const* ast_param = &struct_decl->type_params[i];
                            type_params[i].name = ast_param->name;
                            type_params[i].name_length = ast_param->name_length;
                            // Constraints will be resolved in Pass 2
                            type_params[i].constraint = nullptr;
                            type_params[i].default_type = nullptr;
                        }
                    } else {
                        type_param_count = 0;
                    }
                }

                // Create struct type (generic if it has type parameters)
                Type* struct_type;
                if (type_param_count > 0) {
                    struct_type = type_struct_generic(analyzer->type_ctx, struct_decl->name,
                                                      struct_decl->name_length,
                                                      nullptr,  // fields (resolve later)
                                                      0,        // field_count (resolve later)
                                                      type_params, type_param_count);
                } else {
                    struct_type =
                        type_struct(analyzer->type_ctx, struct_decl->name, struct_decl->name_length,
                                    nullptr,  // fields (resolve later)
                                    0);       // field_count (resolve later)
                }

                if (struct_type && ((analyzer->source_path && *analyzer->source_path &&
                        !type_struct_set_defining_module(
                            analyzer->type_ctx, struct_type, analyzer->source_path)) ||
                    !type_struct_set_declaration_offset(struct_type, decl->location.offset) ||
                    !type_struct_set_definition_declaration(struct_type, decl))) {
                    struct_type = type_error(analyzer->type_ctx);
                }

                // Define the symbol
                Symbol* sym = symbol_table_define(analyzer->symbol_table, name_buffer,
                                                  SYMBOL_STRUCT, SYMBOL_FLAG_NONE, loc);

                if (!sym) {
                    semantic_add_error_symbol(
                        analyzer, SEMANTIC_ERR_INTERNAL, SEMANTIC_SEVERITY_ERROR, name_buffer,
                        "Failed to define struct symbol", (uint32_t)decl->location.line,
                        (uint32_t)decl->location.column);
                    return;
                }

                symbol_set_type(sym, struct_type);
                sym->declaration = decl;
                sym->visibility = decl->visibility.level;

                // Register inline methods as StructName::method_name symbols
                for (size_t i = 0; i < struct_decl->method_count; i++) {
                    ASTDecl const* method = struct_decl->methods[i];
                    if (method && method->type == DECL_FUNCTION) {
                        const char* method_name = method->as.func.name;
                        size_t const method_name_len = method->as.func.name_length;

                        char qualified_name[512];
                        int const written =
                            snprintf(qualified_name, sizeof(qualified_name), "%s::%.*s",
                                     name_buffer, (int)method_name_len, method_name);

                        if (written > 0 && (size_t)written < sizeof(qualified_name)) {
                            if (symbol_table_lookup(analyzer->symbol_table, qualified_name)) {
                                semantic_add_error_symbol(
                                    analyzer, SEMANTIC_ERR_DUPLICATE_DECLARATION,
                                    SEMANTIC_SEVERITY_ERROR, qualified_name,
                                    method->as.func.is_operator
                                        ? "Duplicate operator declaration for this type; operator overloading by arity or parameter type is not supported"
                                        : "Struct method already declared",
                                    (uint32_t)method->location.line,
                                    (uint32_t)method->location.column);
                                continue;
                            }
                            auto* method_symbol = symbol_table_define(
                                analyzer->symbol_table, qualified_name, SYMBOL_FUNCTION,
                                SYMBOL_FLAG_NONE, loc);
                            if (method_symbol) method_symbol->declaration = const_cast<ASTDecl*>(method);
                        }
                    }
                }
            }
            break;
        }

        case DECL_ENUM: {
            ASTEnumDecl* enum_decl = &decl->as.enum_decl;
            if (enum_decl && enum_decl->name && enum_decl->name_length > 0) {
                // Create a null-terminated name for symbol table
                char name_buffer[256];
                size_t const copy_len = enum_decl->name_length < sizeof(name_buffer) - 1
                                            ? enum_decl->name_length
                                            : sizeof(name_buffer) - 1;
                memcpy(name_buffer, enum_decl->name, copy_len);
                name_buffer[copy_len] = '\0';

                // Check for duplicate enum
                Symbol const* existing = symbol_table_lookup(analyzer->symbol_table, name_buffer);
                if (existing) {
                    semantic_add_error_symbol(
                        analyzer, SEMANTIC_ERR_DUPLICATE_DECLARATION, SEMANTIC_SEVERITY_ERROR,
                        name_buffer, "Enum already declared", (uint32_t)decl->location.line,
                        (uint32_t)decl->location.column);
                    return;
                }

                // Create SourceLocation from decl location
                SourceLocation const loc = source_location_create(
                    nullptr, (uint32_t)decl->location.line, (uint32_t)decl->location.column,
                    (uint32_t)decl->location.offset);

                // Enums currently share the struct-shaped type representation. Preserve the
                // enum's generic parameters in that representation so applied enum types can
                // substitute variant payload types instead of leaving them as unresolved T.
                TypeParam* enum_type_params = nullptr;
                size_t const enum_type_param_count = enum_decl->type_param_count;
                if (enum_type_param_count > 0 && enum_decl->type_params) {
                    enum_type_params = static_cast<TypeParam*>(
                        arena_alloc(analyzer->arena, enum_type_param_count * sizeof(TypeParam)));
                    if (!enum_type_params) {
                        return;
                    }
                    memset(enum_type_params, 0,
                           enum_type_param_count * sizeof(TypeParam));
                    for (size_t i = 0; i < enum_type_param_count; ++i) {
                        enum_type_params[i].name = enum_decl->type_params[i].name;
                        enum_type_params[i].name_length = enum_decl->type_params[i].name_length;
                    }
                }

                Type* enum_type = enum_type_param_count > 0
                                      ? type_struct_generic(analyzer->type_ctx,
                                                             enum_decl->name,
                                                             enum_decl->name_length, nullptr, 0,
                                                             enum_type_params,
                                                             enum_type_param_count)
                                      : type_struct(analyzer->type_ctx, enum_decl->name,
                                                    enum_decl->name_length, nullptr, 0);

                if (enum_type) {
                    enum_type->as.structure.enum_declaration = enum_decl;
                    if ((analyzer->source_path && *analyzer->source_path &&
                            !type_struct_set_defining_module(analyzer->type_ctx, enum_type,
                                analyzer->source_path)) ||
                        !type_struct_set_declaration_offset(enum_type, decl->location.offset) ||
                        !type_struct_set_definition_declaration(enum_type, decl)) {
                        semantic_add_error_symbol(analyzer, SEMANTIC_ERR_INTERNAL,
                            SEMANTIC_SEVERITY_ERROR, name_buffer,
                            "Cannot retain checked enum declaration identity",
                            static_cast<uint32_t>(decl->location.line),
                            static_cast<uint32_t>(decl->location.column));
                        return;
                    }
                }

                // Define the symbol
                Symbol* sym = symbol_table_define(analyzer->symbol_table, name_buffer, SYMBOL_ENUM,
                                                  SYMBOL_FLAG_NONE, loc);

                if (!sym) {
                    semantic_add_error_symbol(
                        analyzer, SEMANTIC_ERR_INTERNAL, SEMANTIC_SEVERITY_ERROR, name_buffer,
                        "Failed to define enum symbol", (uint32_t)decl->location.line,
                        (uint32_t)decl->location.column);
                    return;
                }

                symbol_set_type(sym, enum_type);

                // Store the declaration through the typed enum-symbol path.
                vj::semantic::symbol_set_enum_decl(sym, enum_decl);
                sym->declaration = decl;
                sym->visibility = decl->visibility.level;

                // Register each variant as a constructor function
                for (size_t i = 0; i < enum_decl->variant_count; i++) {
                    ASTEnumVariant* variant = &enum_decl->variants[i];
                    if (variant && variant->name && variant->name_length > 0) {
                        // Create qualified variant name: EnumName::VariantName
                        char variant_buffer[512];
                        int const written =
                            snprintf(variant_buffer, sizeof(variant_buffer), "%s::%.*s",
                                     name_buffer, (int)variant->name_length, variant->name);
                        if (written > 0 && (size_t)written < sizeof(variant_buffer)) {
                            // Use enum's location for variant symbols
                            SourceLocation const variant_loc = loc;

                            Symbol* variant_sym = symbol_table_define(
                                analyzer->symbol_table, variant_buffer, SYMBOL_ENUM_MEMBER,
                                SYMBOL_FLAG_NONE, variant_loc);
                            if (variant_sym) {
                                Type* variant_type = enum_type;
                                if (variant->has_data) {
                                    size_t const param_count = variant->is_struct_variant
                                                                   ? variant->field_count
                                                                   : variant->tuple_type_count;
                                    std::vector<Type*> param_types(param_count);
                                    for (size_t param = 0; param < param_count; ++param) {
#ifdef VJ_CPP_PRODUCT_EXECUTION
                                        // All nominal declarations must exist before payload signatures resolve.
                                        param_types[param] = type_unknown(analyzer->type_ctx);
#else
                                        ASTTypeExpr* type_expr = variant->is_struct_variant
                                            ? variant->fields[param].type_expr : variant->tuple_types[param];
                                        param_types[param] = semantic_resolve_enum_payload_type(
                                            analyzer, enum_decl, type_expr);
#endif
                                    }
                                    variant_type = enum_type_param_count > 0
                                                       ? type_function_generic(
                                                             analyzer->type_ctx, enum_type_params,
                                                             enum_type_param_count,
                                                             param_types.data(),
                                                             param_count, enum_type, false)
                                                       : type_function(analyzer->type_ctx,
                                                                       param_types.data(),
                                                                       param_count,
                                                                       enum_type, false);
                                }
                                symbol_set_type(variant_sym, variant_type);
                                variant_sym->visibility = decl->visibility.level;
                                variant_sym->enum_decl = enum_decl;
                                variant_sym->enum_variant = variant;
                                variant_sym->enum_discriminant = i;
                            }
                        }
                    }
                }
            }
            break;
        }

        case DECL_IMPL: {
            // Register impl block methods in the symbol table
            ASTImplDecl const* impl_decl = &decl->as.impl;
            if (impl_decl && impl_decl->type_name && impl_decl->type_name_length > 0) {
                // Get the struct/type name
                char type_buffer[256];
                size_t const type_len = impl_decl->type_name_length < sizeof(type_buffer) - 1
                                            ? impl_decl->type_name_length
                                            : sizeof(type_buffer) - 1;
                memcpy(type_buffer, impl_decl->type_name, type_len);
                type_buffer[type_len] = '\0';

                // If this impl block implements an interface, register it
                if (impl_decl->interface_name && impl_decl->interface_name_length > 0) {
                    char iface_buffer[256];
                    size_t const iface_len =
                        impl_decl->interface_name_length < sizeof(iface_buffer) - 1
                            ? impl_decl->interface_name_length
                            : sizeof(iface_buffer) - 1;
                    memcpy(iface_buffer, impl_decl->interface_name, iface_len);
                    iface_buffer[iface_len] = '\0';

                    // Look up the struct type
                    Symbol const* struct_sym =
                        symbol_table_lookup(analyzer->symbol_table, type_buffer);
                    if (struct_sym && struct_sym->type &&
                        vj::TypeView(struct_sym->type).as_struct()) {
                        // Look up the interface type
                        Symbol const* iface_sym =
                            symbol_table_lookup(analyzer->symbol_table, iface_buffer);
                        if (iface_sym && iface_sym->type &&
                            vj::TypeView(iface_sym->type).as_interface()) {
                            // Registration happens only after full AST signature validation.
                        }
                    }
                }

                // Register each method with qualified name: TypeName::method_name
                for (size_t i = 0; i < impl_decl->method_count; i++) {
                    ASTDecl* method = impl_decl->methods[i];
                    if (method && method->type == DECL_FUNCTION) {
                        const char* method_name = method->as.func.name;
                        size_t const method_name_len = method->as.func.name_length;

                        // Create qualified method name
                        char qualified_name[512];
                        int const written =
                            snprintf(qualified_name, sizeof(qualified_name), "%s::%.*s",
                                     type_buffer, (int)method_name_len, method_name);

                        if (written > 0 && (size_t)written < sizeof(qualified_name)) {
                            SourceLocation const loc = source_location_create(
                                nullptr, (uint32_t)decl->location.line,
                                (uint32_t)decl->location.column, (uint32_t)decl->location.offset);

                            Symbol* existing = symbol_table_lookup_local(
                                analyzer->symbol_table, qualified_name);
                            Symbol* method_symbol = existing
                                ? (existing->kind == SYMBOL_FUNCTION
                                       ? symbol_table_define_overload(
                                             analyzer->symbol_table, qualified_name,
                                             SYMBOL_FLAG_NONE, loc)
                                       : nullptr)
                                : symbol_table_define(analyzer->symbol_table, qualified_name,
                                                      SYMBOL_FUNCTION, SYMBOL_FLAG_NONE, loc);
                            if (method_symbol) {
                                method_symbol->declaration = method;
                            } else {
                                semantic_add_error_symbol(
                                    analyzer, SEMANTIC_ERR_DUPLICATE_DECLARATION,
                                    SEMANTIC_SEVERITY_ERROR, qualified_name,
                                    "Impl method name conflicts with an existing member",
                                    (uint32_t)method->location.line,
                                    (uint32_t)method->location.column);
                            }
                        }
                    }
                }
            }
            break;
        }

        case DECL_IMPORT: {
            // Handle import declarations - load the module and add exported symbols to scope
            VJImportDecl const* import = decl->as.import;
            if (!import || !analyzer->module_loader) {
                break;
            }

            // The root package freezes its own declaration interfaces before
            // binding imports. This removes recursive dependency compilation
            // from the declaration-collection pass and leaves one explicit
            // boundary for the package declaration owner to replace. The
            // dependency module path keeps the existing immediate behavior
            // because it is still owned by the legacy module loader.
            if (analyzer->defer_import_binding) {
                if (std::find(analyzer->pending_import_bindings.begin(),
                              analyzer->pending_import_bindings.end(), decl) ==
                    analyzer->pending_import_bindings.end()) {
                    analyzer->pending_import_bindings.push_back(decl);
                }
                break;
            }

            if (analyzer->package_session && semantic_try_bind_package_import(analyzer, decl)) {
                break;
            }

            // Create temporary module path string
            char module_path[512];
            size_t const path_len = import->module_path_length < sizeof(module_path) - 1
                                        ? import->module_path_length
                                        : sizeof(module_path) - 1;
            memcpy(module_path, import->module_path, path_len);
            module_path[path_len] = '\0';

            // Extract the last segment of the module path for namespace name
            // e.g., "std.math" -> "math", "std.io" -> "io"
            char default_ns_name[256] = {0};
            {
                const char* last_dot = strrchr(module_path, '.');
                if (last_dot) {
                    strncpy(default_ns_name, last_dot + 1, sizeof(default_ns_name) - 1);
                } else {
                    strncpy(default_ns_name, module_path, sizeof(default_ns_name) - 1);
                }
            }

            // Check if this is a known stdlib module whose functions are builtins
            bool const is_stdlib_builtin =
                (strcmp(module_path, "std.io") == 0 || strcmp(module_path, "std.math") == 0 ||
                 strcmp(module_path, "std.string") == 0 || strcmp(module_path, "std.array") == 0 ||
                 strcmp(module_path, "std.fs") == 0 || strcmp(module_path, "std.env") == 0 ||
                 strcmp(module_path, "std.path") == 0 || strcmp(module_path, "std.process") == 0 ||
                 strcmp(module_path, "std.args") == 0 || strcmp(module_path, "std.socket") == 0 ||
                 strcmp(module_path, "std.time") == 0 || strcmp(module_path, "std.json") == 0 ||
                 strcmp(module_path, "std.net") == 0 ||
                 strcmp(module_path, "std.collections") == 0 ||
                 strcmp(module_path, "std.task") == 0);

            // Try to load the module
            VJModule* module = analyzer->package_session
                ? analyzer->package_session->lookup_module(module_path, analyzer->source_path)
                : nullptr;
            // Phase 2 currently indexes syntax before semantic export tables
            // exist. Until the declaration index owns those signatures, a
            // parsed owner must still take the canonical semantic promotion
            // path. The package lookup prevents a second path-resolution
            // decision and will become the direct binding source after the
            // signature index migration.
            if (!module) {
                module = module_loader_load((VJModuleLoader*)analyzer->module_loader,
                                            module_path, analyzer->source_path);
            }
            if (!module || !module->ast) {
                // VLDD-003: if the dependency failed semantic analysis, reprint its
                // owning path/span diagnostics instead of blaming the import line.
                VJModule const* failed_module = nullptr;
                if (analyzer->module_loader) {
                    char canonical_path[1024];
                    if (module_loader_resolve_canonical_path(
                            (VJModuleLoader*)analyzer->module_loader, module_path,
                            analyzer->source_path, canonical_path, sizeof(canonical_path))) {
                        failed_module = module_loader_get_cached(
                            (VJModuleLoader*)analyzer->module_loader, canonical_path);
                    }
                }
                if (failed_module && failed_module->status == MODULE_STATUS_ERROR &&
                    failed_module->semantic_diagnostics) {
                    for (VJModuleDiagnostic const* diag = failed_module->semantic_diagnostics; diag;
                         diag = diag->next) {
                        semantic_add_error_at(
                            analyzer, SEMANTIC_ERR_TYPE_MISMATCH, SEMANTIC_SEVERITY_ERROR,
                            diag->file_path ? diag->file_path : failed_module->resolved_path,
                            module_path, diag->message ? diag->message : "Semantic error",
                            diag->line, diag->column);
                    }
                    break;
                }

                // For stdlib builtin modules, create a namespace symbol even if
                // the .vj file cannot be loaded (functions are registered as builtins)
                if (is_stdlib_builtin && default_ns_name[0] != '\0') {
                    // Determine the namespace name: use alias if provided, else last segment
                    const char* ns_name = default_ns_name;
                    char alias_buf[256];
                    if (import->namespace_alias && import->namespace_alias_length > 0) {
                        size_t const copy_len =
                            import->namespace_alias_length < sizeof(alias_buf) - 1
                                ? import->namespace_alias_length
                                : sizeof(alias_buf) - 1;
                        memcpy(alias_buf, import->namespace_alias, copy_len);
                        alias_buf[copy_len] = '\0';
                        ns_name = alias_buf;
                    } else if (import->kind == IMPORT_MODULE_ALIAS && import->specifier_count > 0 &&
                               import->specifiers[0].alias &&
                               import->specifiers[0].alias_length > 0) {
                        size_t const copy_len =
                            import->specifiers[0].alias_length < sizeof(alias_buf) - 1
                                ? import->specifiers[0].alias_length
                                : sizeof(alias_buf) - 1;
                        memcpy(alias_buf, import->specifiers[0].alias, copy_len);
                        alias_buf[copy_len] = '\0';
                        ns_name = alias_buf;
                    }

                    Symbol const* existing = symbol_table_lookup(analyzer->symbol_table, ns_name);
                    if (!existing) {
                        SourceLocation const loc = source_location_create(
                            nullptr, (uint32_t)decl->location.line, (uint32_t)decl->location.column,
                            (uint32_t)decl->location.offset);
                        Symbol* ns_sym =
                            symbol_table_define(analyzer->symbol_table, ns_name, SYMBOL_MODULE,
                                                SYMBOL_FLAG_IMPORTED | SYMBOL_FLAG_BUILTIN, loc);
                        if (ns_sym) {
                            // The type checker and codegen use module_path/default_ns_name
                            // to resolve member access via the _module_func pattern.
                            ns_sym->module_path = static_cast<char*>(
                                arena_alloc(analyzer->arena, strlen(module_path) + 1));
                            if (ns_sym->module_path) {
                                memcpy((char*)ns_sym->module_path, module_path,
                                       strlen(module_path) + 1);
                            }
                            symbol_mark_initialized(ns_sym);
                        }
                    }
                    break;
                }

                const char* load_error = "Failed to load module";
                if (analyzer->module_loader) {
                    const char* loader_error =
                        module_loader_get_error((VJModuleLoader*)analyzer->module_loader);
                    if (loader_error && strlen(loader_error) > 0) {
                        load_error = loader_error;
                    }
                }
                semantic_add_error_symbol(analyzer, SEMANTIC_ERR_UNDEFINED_SYMBOL,
                                          SEMANTIC_SEVERITY_ERROR, module_path, load_error,
                                          (uint32_t)decl->location.line,
                                          (uint32_t)decl->location.column);
                break;
            }

            // Preserve the canonical edge selected by this import's semantic
            // admission. Executable lowering must not resolve its syntax again.
            analyzer->checked_module_edges.push_back({decl,
                module->resolved_path ? module_loader_get_definition_owner(
                    analyzer->module_loader, module->resolved_path) : nullptr});

            // Imported modules are compiled with their own semantic symbol tables during IR
            // lowering. Do not leak every private declaration into the importer's global symbol
            // table here, or same-name helper types from different modules can shadow each other
            // and corrupt explicit imports.

            switch (import->kind) {
                case IMPORT_NAMED: {
                    // Import specific named symbols: import { foo, bar as alias } from "module"
                    for (size_t i = 0; i < import->specifier_count; i++) {
                        VJImportSpecifier const* spec = &import->specifiers[i];

                        // Use alias if provided, otherwise use the name
                        const char* local_name = spec->alias ? spec->alias : spec->name;
                        size_t const local_name_len =
                            spec->alias ? spec->alias_length : spec->name_length;

                        char name_buffer[256];
                        size_t const copy_len = local_name_len < sizeof(name_buffer) - 1
                                                    ? local_name_len
                                                    : sizeof(name_buffer) - 1;
                        memcpy(name_buffer, local_name, copy_len);
                        name_buffer[copy_len] = '\0';

                        // A valid explicit import replaces a local prelude
                        // binding only after its export has been resolved.
                        const Symbol* existing =
                            symbol_table_lookup_local(analyzer->symbol_table, name_buffer);
                        if (existing && !(existing->flags & SYMBOL_FLAG_BUILTIN)) {
                            semantic_add_error_symbol(analyzer, SEMANTIC_ERR_DUPLICATE_DECLARATION,
                                                      SEMANTIC_SEVERITY_ERROR, name_buffer,
                                                      "Imported symbol already declared",
                                                      (uint32_t)decl->location.line,
                                                      (uint32_t)decl->location.column);
                            continue;
                        }

                        // The module export table is already indexed by public name. A linear
                        // scan here made every named import O(export_count), and this path is
                        // reached repeatedly while importing the Express surface.
                        const bool profile_import_binding =
                            vj_platform_getenv("VJ_IMPORT_TYPE_PROFILE_MODULE") &&
                            analyzer->source_path &&
                            strstr(analyzer->source_path,
                                   vj_platform_getenv("VJ_IMPORT_TYPE_PROFILE_MODULE"));
                        const auto symbol_lookup_started = profile_import_binding
                            ? std::chrono::steady_clock::now()
                            : std::chrono::steady_clock::time_point{};
                        // The finalized module table remains the authoritative
                        // owner while package declaration identities are being
                        // migrated. Do not synthesize a symbol here: a copied
                        // VJModuleSymbol cannot carry checked ownership or
                        // generic substitutions.
                        VJModuleSymbol const* sym_info = module_get_symbol(
                            module, spec->name, spec->name_length);
                        const auto symbol_lookup_finished = profile_import_binding
                            ? std::chrono::steady_clock::now()
                            : std::chrono::steady_clock::time_point{};
                        bool found = false;
                        if (sym_info) {
                                // Add imported function to symbol table
                                SourceLocation const loc =
                                    source_location_create(nullptr, (uint32_t)decl->location.line,
                                                           (uint32_t)decl->location.column,
                                                           (uint32_t)decl->location.offset);

                                SymbolKind const kind = semantic_imported_symbol_kind(sym_info);

                                Symbol* sym =
                                    semantic_publish_named_import(analyzer, name_buffer, kind,
                                                        SYMBOL_FLAG_IMPORTED, loc);

                                if (sym) {
                                    const auto owner_started = profile_import_binding
                                        ? std::chrono::steady_clock::now()
                                        : std::chrono::steady_clock::time_point{};
                                    VJModule* owner = semantic_imported_symbol_owner(
                                        analyzer, module, sym_info);
                                    const auto owner_finished = profile_import_binding
                                        ? std::chrono::steady_clock::now()
                                        : std::chrono::steady_clock::time_point{};
                                    if (sym_info->is_module) {
                                        sym->module = sym_info->module;
                                    } else {
                                    sym->declaration = sym_info->declaration;
                                    }
                                    semantic_set_imported_enum_declaration(sym, sym_info);
                                    semantic_set_imported_symbol_linkage(sym, sym_info, owner);
                                    const auto effect_started = profile_import_binding
                                        ? std::chrono::steady_clock::now()
                                        : std::chrono::steady_clock::time_point{};
                                    semantic_set_imported_function_effect(
                                        analyzer, sym, sym_info->name, sym_info->name_length);
                                    if (profile_import_binding) {
                                        const auto effect_finished =
                                            std::chrono::steady_clock::now();
                                        const auto elapsed_ms = [](auto begin, auto end) {
                                            return std::chrono::duration<double, std::milli>(
                                                end - begin).count();
                                        };
                                        std::fprintf(stderr,
                                            "[VJ_IMPORT_BIND_PROFILE] importer=%s import=%s "
                                            "symbol=%.*s lookup_ms=%.3f owner_ms=%.3f "
                                            "effect_ms=%.3f\n",
                                            analyzer->source_path, module_path,
                                            static_cast<int>(spec->name_length), spec->name,
                                            elapsed_ms(symbol_lookup_started,
                                                       symbol_lookup_finished),
                                            elapsed_ms(owner_started, owner_finished),
                                            elapsed_ms(effect_started, effect_finished));
                                    }

                                    // Set function type for imported functions
                                    ASTFuncDecl* imported_func_decl =
                                        semantic_decl_as_function(sym_info->declaration);
                                    if (sym_info->is_function && imported_func_decl) {
                                        // An authenticated interface owner already carries the
                                        // canonical function graph, including host and nominal
                                        // return identities. Rebuilding it from the synthesized
                                        // declaration during source promotion can allocate a
                                        // second graph and make checked calls disagree with the
                                        // packed signature. Reuse the owner type when complete;
                                        // source-only modules retain the declaration fallback.
                                        Type* func_type = semantic_imported_owner_type(owner, sym_info);
                                        if (!func_type ||
                                            vj::TypeView(type_resolve(func_type)).kind() !=
                                                vj::TypeKindEnum::Function ||
                                            !semantic_has_concrete_function_signature(func_type)) {
                                            func_type = semantic_build_imported_function_type(
                                                analyzer, owner, imported_func_decl);
                                        }
                                        symbol_set_type(sym, func_type);
                                    } else if (sym_info->is_variable && sym_info->declaration &&
                                               sym_info->declaration->type == DECL_VARIABLE) {
                                        // Set type for imported variables/constants
                                        ASTVarDecl const* var_decl = &sym_info->declaration->as.var;
                                        // Infer from the declaration's public type or initializer.
                                        // An untyped imported value must not silently become float:
                                        // that corrupts downstream type information and editor hints.
                                        Type* inferred_type = nullptr;

                                        // Check if we have a type_name
                                        if (var_decl->type_name && var_decl->type_name_length > 0) {
                                            // Parse the type name
                                            if (strncmp(var_decl->type_name, "float",
                                                        var_decl->type_name_length) == 0) {
                                                inferred_type = type_float(analyzer->type_ctx);
                                            } else if (strncmp(var_decl->type_name, "i32",
                                                               var_decl->type_name_length) == 0 ||
                                                       strncmp(var_decl->type_name, "int",
                                                               var_decl->type_name_length) == 0) {
                                                inferred_type = type_int(analyzer->type_ctx);
                                            } else if (strncmp(var_decl->type_name, "string",
                                                               var_decl->type_name_length) == 0) {
                                                inferred_type = type_string(analyzer->type_ctx);
                                            }
                                        }

                                        if (!inferred_type && var_decl->initializer) {
                                            switch (var_decl->initializer->type) {
                                                case EXPR_INTEGER:
                                                    inferred_type = type_int(analyzer->type_ctx);
                                                    break;
                                                case EXPR_FLOAT:
                                                    inferred_type = type_float(analyzer->type_ctx);
                                                    break;
                                                case EXPR_STRING:
                                                    inferred_type = type_string(analyzer->type_ctx);
                                                    break;
                                                case EXPR_BOOL:
                                                    inferred_type = type_bool(analyzer->type_ctx);
                                                    break;
                                                case EXPR_NULL:
                                                    inferred_type = type_null(analyzer->type_ctx);
                                                    break;
                                                default:
                                                    break;
                                            }
                                        }

                                        // Leave genuinely unresolved imported values unresolved.
                                        if (!inferred_type) {
                                            break;
                                        }

                                        symbol_set_type(sym, inferred_type);
                                    } else if (sym_info->is_type && sym_info->declaration) {
                                        // Handle imported struct/enum/interface/type alias
                                        ASTDecl* type_decl =
                                            semantic_unwrap_export_decl(sym_info->declaration);
                                        if (type_decl->type == DECL_STRUCT) {
                                            // Prefer the defining module's already-built struct
                                            // Type*. Rebuilding field types that reference imported
                                            // aliases (e.g. jsonValue.JsonValueOrNull) allocates a
                                            // second Request/HttpError identity and breaks
                                            // cross-module function-type equality.
                                            ASTStructDecl* struct_decl = &type_decl->as.struct_decl;
                                            Type* type = semantic_imported_owner_type(owner, sym_info);
                                            Type* resolved_owner = type_resolve(type);
                                            auto const* owner_struct =
                                                resolved_owner
                                                    ? vj::TypeView(resolved_owner).as_struct()
                                                    : nullptr;
                                            bool const owner_ready =
                                                (owner_struct != nullptr) &&
                                                type_struct_field_count(resolved_owner) > 0 &&
                                                !semantic_struct_needs_rebuild(resolved_owner);
                                            if (!owner_ready) {
                                                HashTable* visited = hashtable_create(16);
                                                if (owner && owner->resolved_path && visited) {
                                                    hashtable_set(visited, owner->resolved_path,
                                                                  (void*)1);
                                                }

                                                type = create_struct_type_from_module(
                                                    analyzer, owner, type_decl, visited);
                                                if (visited) {
                                                    hashtable_destroy(visited);
                                                }
                                            }
                                            if (type) {
                                                symbol_set_type(sym, type);
                                            }

                                            semantic_import_impl_methods_for_struct(
                                                analyzer, owner, struct_decl, name_buffer, loc);
                                        } else if (type_decl->type == DECL_ENUM) {
                                            Type* enum_type = semantic_imported_owner_type(
                                                owner, sym_info);
                                            symbol_set_type(sym, enum_type
                                                                     ? enum_type
                                                                     : type_int(analyzer->type_ctx));
                                        } else if (type_decl->type == DECL_TYPE_ALIAS) {
                                            Type* alias_type =
                                                semantic_imported_owner_type(owner, sym_info);
                                            if (!alias_type ||
                                                vj::TypeView(alias_type).kind() ==
                                                    vj::TypeKindEnum::Error ||
                                                vj::TypeView(alias_type).kind() ==
                                                    vj::TypeKindEnum::Any ||
                                                vj::TypeView(alias_type).kind() ==
                                                    vj::TypeKindEnum::Unknown) {
                                                ASTTypeAliasDecl* alias_decl =
                                                    &type_decl->as.type_alias;
                                                alias_type = semantic_build_imported_type_alias_type(
                                                    analyzer, owner, alias_decl);
                                            }
                                            symbol_set_type(sym, alias_type);
                                        } else if (type_decl->type == DECL_INTERFACE) {
                                            Type* interface_type =
                                                semantic_imported_owner_type(owner, sym_info);
                                            if (interface_type) {
                                                symbol_set_type(sym, interface_type);
                                            }
                                        }
                                    }

                                    semantic_import_enum_variants(
                                        analyzer, owner, sym_info, name_buffer, loc);

                                    symbol_mark_initialized(sym);
                                    found = true;
                                }
                            }

                        if (!found) {
                            char error_msg[512];
                            snprintf(error_msg, sizeof(error_msg),
                                     "Module '%s' does not export '%.*s'", module_path,
                                     (int)spec->name_length, spec->name);
                            semantic_add_error_symbol(analyzer, SEMANTIC_ERR_UNDEFINED_SYMBOL,
                                                      SEMANTIC_SEVERITY_ERROR, name_buffer,
                                                      error_msg, (uint32_t)decl->location.line,
                                                      (uint32_t)decl->location.column);
                        }
                    }
                    break;
                }

                case IMPORT_NAMESPACE: {
                    // Import entire module as namespace: import * as math from "math"
                    if (import->namespace_alias && import->namespace_alias_length > 0) {
                        // Named namespace import
                        char name_buffer[256];
                        size_t const copy_len =
                            import->namespace_alias_length < sizeof(name_buffer) - 1
                                ? import->namespace_alias_length
                                : sizeof(name_buffer) - 1;
                        memcpy(name_buffer, import->namespace_alias, copy_len);
                        name_buffer[copy_len] = '\0';

                        // Define the namespace as a module symbol
                        SourceLocation const loc = source_location_create(
                            nullptr, (uint32_t)decl->location.line, (uint32_t)decl->location.column,
                            (uint32_t)decl->location.offset);

                        // Check for existing symbol (may conflict with builtins like "str")
                        Symbol* existing = symbol_table_lookup(analyzer->symbol_table, name_buffer);
                        Symbol* sym = nullptr;

                        if (existing && (existing->flags & SYMBOL_FLAG_BUILTIN)) {
                            // Override builtin: alias import takes precedence
                            symbol_rebind_builtin(existing, SYMBOL_MODULE, SYMBOL_FLAG_IMPORTED, loc);
                            sym = existing;
                        } else if (existing) {
                            semantic_add_error_symbol(
                                analyzer, SEMANTIC_ERR_DUPLICATE_DECLARATION,
                                SEMANTIC_SEVERITY_ERROR, name_buffer,
                                "Namespace import alias conflicts with existing declaration",
                                (uint32_t)decl->location.line,
                                (uint32_t)decl->location.column);
                        } else {
                            sym = symbol_table_define(analyzer->symbol_table, name_buffer,
                                                      SYMBOL_MODULE, SYMBOL_FLAG_IMPORTED, loc);
                        }

                        if (!sym) {
                            break;
                        }
                        if (sym) {
                            // Store the module in the symbol for later resolution
                            sym->module = module;
                            // Store module_path so type checker/codegen can
                            // recover the original module name for _module_func lookup
                            sym->module_path = module->resolved_path;
                            if (module->resolved_path && analyzer->module_loader) {
                                VJModule* owner = module_loader_get_definition_owner(
                                    static_cast<VJModuleLoader*>(analyzer->module_loader),
                                    module->resolved_path);
                                if (owner && module_is_ready_for_semantic_reuse(owner)) {
                                    sym->definition_owner = owner;
                                    sym->module = owner;
                                    sym->module_path = owner->resolved_path;
                                }
                            }
                            symbol_mark_initialized(sym);
                        }

                        // Package-owned aliases resolve qualified members through the
                        // authenticated module owner on demand. Materializing every
                        // alias::member symbol here makes each import pay for the full
                        // export surface even though the module already owns an index.
                        if (analyzer->config.defer_function_bodies || analyzer->package_session) {
                            break;
                        }
                        for (size_t j = 0; j < module->symbol_count; j++) {
                            VJModuleSymbol const* sym_info = &module->symbols[j];
                            ASTFuncDecl* imported_func_decl =
                                semantic_decl_as_function(sym_info->declaration);
                            if (!sym_info->is_function && !sym_info->is_variable &&
                                !sym_info->is_type && !sym_info->is_module) {
                                continue;
                            }

                            char qualified_name[512];
                            int const written =
                                snprintf(qualified_name, sizeof(qualified_name), "%s::%.*s",
                                         name_buffer, (int)sym_info->name_length, sym_info->name);
                            if (written <= 0 || (size_t)written >= sizeof(qualified_name)) {
                                continue;
                            }
                            if (symbol_table_lookup(analyzer->symbol_table, qualified_name)) {
                                continue;
                            }

                            Symbol* member_sym = symbol_table_define(
                                analyzer->symbol_table, qualified_name,
                                semantic_imported_symbol_kind(sym_info),
                                SYMBOL_FLAG_IMPORTED, loc);
                            if (!member_sym) {
                                continue;
                            }

                            VJModule* owner = semantic_imported_symbol_owner(
                                analyzer, module, sym_info);
                            if (sym_info->is_module) {
                                member_sym->module = sym_info->module;
                            } else {
                                member_sym->declaration = sym_info->declaration;
                            }
                            semantic_set_imported_enum_declaration(member_sym, sym_info);
                            semantic_set_imported_symbol_linkage(member_sym, sym_info, owner);
                            semantic_set_imported_function_effect(
                                analyzer, member_sym, sym_info->name, sym_info->name_length);

                            if (sym_info->is_function && imported_func_decl) {
                                Type* func_type =
                                    semantic_build_imported_function_type(analyzer, owner,
                                                                          imported_func_decl);
                                symbol_set_type(member_sym, func_type);
                            } else if (sym_info->is_variable && sym_info->declaration &&
                                       sym_info->declaration->type == DECL_VARIABLE) {
                                ASTVarDecl const* var_decl = &sym_info->declaration->as.var;
                                Type* inferred_type = nullptr;
                                if (var_decl->type_name && var_decl->type_name_length > 0) {
                                    if (strncmp(var_decl->type_name, "float",
                                                var_decl->type_name_length) == 0) {
                                        inferred_type = type_float(analyzer->type_ctx);
                                    } else if (strncmp(var_decl->type_name, "i32",
                                                       var_decl->type_name_length) == 0 ||
                                               strncmp(var_decl->type_name, "int",
                                                       var_decl->type_name_length) == 0) {
                                        inferred_type = type_int(analyzer->type_ctx);
                                    } else if (strncmp(var_decl->type_name, "string",
                                                       var_decl->type_name_length) == 0) {
                                        inferred_type = type_string(analyzer->type_ctx);
                                    }
                                }
                                if (!inferred_type) {
                                    inferred_type = type_float(analyzer->type_ctx);
                                }
                                symbol_set_type(member_sym, inferred_type);
                            }
                            if (Type* imported_type =
                                    semantic_imported_owner_type(owner, sym_info)) {
                                symbol_set_type(member_sym, imported_type);
                            }
                            if (sym_info->is_type && sym_info->declaration) {
                                ASTDecl* imported_decl =
                                    semantic_unwrap_export_decl(sym_info->declaration);
                                ASTStructDecl* imported_struct =
                                    semantic_imported_struct_decl_for_type(
                                        semantic_imported_type_owner(analyzer, owner, imported_decl),
                                        imported_decl);
                                VJModule* method_owner =
                                    semantic_imported_type_owner(analyzer, owner, imported_decl);
                                if (imported_struct) {
                                    semantic_import_impl_methods_for_struct(
                                        analyzer, method_owner, imported_struct, sym_info->name, loc);
                                    if (imported_struct->name_length != sym_info->name_length ||
                                        memcmp(imported_struct->name, sym_info->name,
                                               imported_struct->name_length) != 0) {
                                        semantic_import_impl_methods_for_struct(
                                            analyzer, method_owner, imported_struct,
                                            imported_struct->name, loc);
                                    }
                                }
                            }
                            semantic_import_enum_variants(
                                analyzer, owner, sym_info, qualified_name, loc);
                            symbol_mark_initialized(member_sym);
                        }
                    } else {
                        semantic_add_error_symbol(
                            analyzer, SEMANTIC_ERR_INTERNAL, SEMANTIC_SEVERITY_ERROR, module_path,
                            "Namespace import requires an explicit alias",
                            (uint32_t)decl->location.line, (uint32_t)decl->location.column);
                    }
                    break;
                }

                case IMPORT_MODULE_ALIAS: {
                    // VJ module-alias import:
                    // import fs from "std/fs"  =>  fs.exists(...)
                    if (import->specifier_count > 0) {
                        VJImportSpecifier const* spec = &import->specifiers[0];

                        char name_buffer[256];
                        const char* local_name = spec->alias ? spec->alias : spec->name;
                        size_t const local_name_len =
                            spec->alias ? spec->alias_length : spec->name_length;
                        size_t const copy_len = local_name_len < sizeof(name_buffer) - 1
                                                    ? local_name_len
                                                    : sizeof(name_buffer) - 1;
                        memcpy(name_buffer, local_name, copy_len);
                        name_buffer[copy_len] = '\0';

                        SourceLocation const loc = source_location_create(
                            nullptr, (uint32_t)decl->location.line, (uint32_t)decl->location.column,
                            (uint32_t)decl->location.offset);

                        Symbol* existing = symbol_table_lookup(analyzer->symbol_table, name_buffer);
                        Symbol* ns_sym = nullptr;

                        if (existing && (existing->flags & SYMBOL_FLAG_BUILTIN)) {
                            symbol_rebind_builtin(existing, SYMBOL_MODULE, SYMBOL_FLAG_IMPORTED, loc);
                            ns_sym = existing;
                        } else if (existing) {
                            semantic_add_error_symbol(
                                analyzer, SEMANTIC_ERR_DUPLICATE_DECLARATION,
                                SEMANTIC_SEVERITY_ERROR, name_buffer,
                                "Module import alias conflicts with existing declaration",
                                (uint32_t)decl->location.line,
                                (uint32_t)decl->location.column);
                        } else {
                            ns_sym = symbol_table_define(analyzer->symbol_table, name_buffer,
                                                         SYMBOL_MODULE, SYMBOL_FLAG_IMPORTED, loc);
                        }
                        if (!ns_sym) {
                            break;
                        }
                        if (ns_sym) {
                            ns_sym->kind = SYMBOL_MODULE;
                            ns_sym->module = module;
                            if (module->resolved_path) {
                                ns_sym->module_path = module->resolved_path;
                            } else if (module_path[0] != '\0') {
                                ns_sym->module_path = static_cast<char*>(
                                    arena_alloc(analyzer->arena, strlen(module_path) + 1));
                                if (ns_sym->module_path) {
                                    memcpy((char*)ns_sym->module_path, module_path,
                                           strlen(module_path) + 1);
                                }
                            }
                            if (ns_sym->module_path && analyzer->module_loader) {
                                VJModule* owner = module_loader_get_definition_owner(
                                    static_cast<VJModuleLoader*>(analyzer->module_loader),
                                    ns_sym->module_path);
                                if (owner && module_is_ready_for_semantic_reuse(owner)) {
                                    ns_sym->definition_owner = owner;
                                    ns_sym->module = owner;
                                    ns_sym->module_path = owner->resolved_path;
                                }
                            }
                            symbol_mark_initialized(ns_sym);
                        }

                        // The namespace symbol carries the authenticated module identity;
                        // deferred type checking and IR lookup resolve its members lazily.
                        // Keep the eager expansion only for the normal full semantic lane.
                        if (analyzer->config.defer_function_bodies) {
                            break;
                        }
                        for (size_t j = 0; j < module->symbol_count; j++) {
                            VJModuleSymbol const* sym_info = &module->symbols[j];
                            ASTFuncDecl* imported_func_decl =
                                semantic_decl_as_function(sym_info->declaration);
                            if (!sym_info->is_function && !sym_info->is_variable &&
                                !sym_info->is_type && !sym_info->is_module) {
                                continue;
                            }

                            char qualified_name[512];
                            int const written =
                                snprintf(qualified_name, sizeof(qualified_name), "%s::%.*s",
                                         name_buffer, (int)sym_info->name_length, sym_info->name);
                            if (written <= 0 || (size_t)written >= sizeof(qualified_name)) {
                                continue;
                            }
                            if (symbol_table_lookup(analyzer->symbol_table, qualified_name)) {
                                continue;
                            }

                            Symbol* member_sym = symbol_table_define(
                                analyzer->symbol_table, qualified_name,
                                semantic_imported_symbol_kind(sym_info),
                                SYMBOL_FLAG_IMPORTED, loc);
                            if (!member_sym) {
                                continue;
                            }

                            VJModule* owner = semantic_imported_symbol_owner(
                                analyzer, module, sym_info);
                            if (sym_info->is_module) {
                                member_sym->module = sym_info->module;
                            } else {
                                member_sym->declaration = sym_info->declaration;
                            }
                            semantic_set_imported_enum_declaration(member_sym, sym_info);
                            semantic_set_imported_symbol_linkage(member_sym, sym_info, owner);
                            semantic_set_imported_function_effect(
                                analyzer, member_sym, sym_info->name, sym_info->name_length);

                            if (sym_info->is_function && imported_func_decl) {
                                Type* func_type = semantic_build_imported_function_type(
                                    analyzer, owner, imported_func_decl);
                                symbol_set_type(member_sym, func_type);
                            }
                            if (Type* imported_type =
                                    semantic_imported_owner_type(owner, sym_info)) {
                                symbol_set_type(member_sym, imported_type);
                            }
                            if (sym_info->is_type && sym_info->declaration) {
                                ASTDecl* imported_decl =
                                    semantic_unwrap_export_decl(sym_info->declaration);
                                ASTStructDecl* imported_struct =
                                    semantic_imported_struct_decl_for_type(
                                        semantic_imported_type_owner(analyzer, owner, imported_decl),
                                        imported_decl);
                                VJModule* method_owner =
                                    semantic_imported_type_owner(analyzer, owner, imported_decl);
                                if (imported_struct) {
                                    semantic_import_impl_methods_for_struct(
                                        analyzer, method_owner, imported_struct, sym_info->name, loc);
                                    if (imported_struct->name_length != sym_info->name_length ||
                                        memcmp(imported_struct->name, sym_info->name,
                                               imported_struct->name_length) != 0) {
                                        semantic_import_impl_methods_for_struct(
                                            analyzer, method_owner, imported_struct,
                                            imported_struct->name, loc);
                                    }
                                }
                            }
                            semantic_import_enum_variants(
                                analyzer, owner, sym_info, qualified_name, loc);
                            symbol_mark_initialized(member_sym);
                        }
                    }
                    break;
                }

                case IMPORT_SIDE_EFFECT:
                    // Side-effect import: import "stdlib"
                    // Just ensure the module is loaded and executed
                    break;
            }
            break;
        }

        case DECL_MODULE: {
            auto& module = decl->as.module;
            const std::string name(module.name, module.name_length);
            const auto location = source_location_create(nullptr, decl->location.line,
                decl->location.column, decl->location.offset);
            auto* symbol = symbol_table_lookup_local(analyzer->symbol_table, name.c_str());
            if (symbol && symbol->declaration != decl) {
                semantic_add_error(analyzer, SEMANTIC_ERR_DUPLICATE_DECLARATION,
                    SEMANTIC_SEVERITY_ERROR, "Conflicting module declaration",
                    decl->location.line, decl->location.column);
                return;
            }
            if (!symbol) symbol = symbol_table_define(analyzer->symbol_table, name.c_str(),
                SYMBOL_MODULE, SYMBOL_FLAG_NONE, location);
            if (!symbol) {
                semantic_add_error(analyzer, SEMANTIC_ERR_INTERNAL, SEMANTIC_SEVERITY_ERROR,
                    "Cannot allocate module symbol", decl->location.line, decl->location.column);
                return;
            }
            symbol->declaration = decl;
            symbol->visibility = decl->visibility.level;
            symbol->module_decl = &module;
            auto* previous = analyzer->symbol_table->current_scope;
            if (!symbol->namespace_scope)
                symbol->namespace_scope = symbol_table_enter_scope(analyzer->symbol_table, SCOPE_BLOCK, name.c_str());
            if (!symbol->namespace_scope) {
                semantic_add_error(analyzer, SEMANTIC_ERR_INTERNAL, SEMANTIC_SEVERITY_ERROR,
                    "Cannot allocate module scope", decl->location.line, decl->location.column);
                return;
            }
            analyzer->symbol_table->current_scope = symbol->namespace_scope;
            for (size_t index = 0; index < module.decl_count; ++index)
                semantic_collect_decl(analyzer, module.declarations[index]);
            analyzer->symbol_table->current_scope = previous;
            break;
        }

        case DECL_INTERFACE: {
            // Register interface declaration
            ASTInterfaceDecl* interface_decl = &decl->as.interface_decl;
            if (interface_decl && interface_decl->name && interface_decl->name_length > 0) {
                // Create null-terminated name
                char name_buffer[256];
                size_t const copy_len = interface_decl->name_length < sizeof(name_buffer) - 1
                                            ? interface_decl->name_length
                                            : sizeof(name_buffer) - 1;
                memcpy(name_buffer, interface_decl->name, copy_len);
                name_buffer[copy_len] = '\0';

                // Check for duplicate interface
                Symbol const* existing = symbol_table_lookup(analyzer->symbol_table, name_buffer);
                if (existing) {
                    semantic_add_error_symbol(
                        analyzer, SEMANTIC_ERR_DUPLICATE_DECLARATION, SEMANTIC_SEVERITY_ERROR,
                        name_buffer, "Interface already declared", (uint32_t)decl->location.line,
                        (uint32_t)decl->location.column);
                    return;
                }

                // Create SourceLocation
                SourceLocation const loc = source_location_create(
                    nullptr, (uint32_t)decl->location.line, (uint32_t)decl->location.column,
                    (uint32_t)decl->location.offset);

                // Define interface symbol using SYMBOL_INTERFACE
                Symbol* sym = symbol_table_define(analyzer->symbol_table, name_buffer,
                                                  SYMBOL_INTERFACE, SYMBOL_FLAG_NONE, loc);

                if (!sym) {
                    semantic_add_error_symbol(
                        analyzer, SEMANTIC_ERR_INTERNAL, SEMANTIC_SEVERITY_ERROR, name_buffer,
                        "Failed to define interface symbol", (uint32_t)decl->location.line,
                        (uint32_t)decl->location.column);
                    return;
                }

                // Store pointer to the interface declaration in symbol's data field
                // This allows lookup during impl block validation
                sym->interface_decl = interface_decl;

                TypeParam* type_params = nullptr;
                if (interface_decl->type_param_count > 0 && interface_decl->type_params) {
                    type_params = static_cast<TypeParam*>(arena_alloc(
                        analyzer->arena, interface_decl->type_param_count * sizeof(TypeParam)));
                    if (!type_params) {
                        return;
                    }
                    memset(type_params, 0,
                           interface_decl->type_param_count * sizeof(TypeParam));
                    for (size_t i = 0; i < interface_decl->type_param_count; ++i) {
                        type_params[i].name = interface_decl->type_params[i].name;
                        type_params[i].name_length = interface_decl->type_params[i].name_length;
                    }
                }

                // Create a basic interface type with generic parameter ownership.
                Type* interface_type = type_interface_generic(
                    analyzer->type_ctx, interface_decl->name, interface_decl->name_length,
                    nullptr, 0, nullptr, 0, nullptr, 0, type_params,
                    interface_decl->type_param_count, interface_decl);
                if (interface_type &&
                    ((analyzer->source_path && !type_interface_set_defining_module(
                          analyzer->type_ctx, interface_type, analyzer->source_path)) ||
                     !type_interface_set_declaration_offset(
                         interface_type, decl->location.offset))) {
                    interface_type = type_error(analyzer->type_ctx);
                }
                symbol_set_type(sym, interface_type);
            }
            break;
        }

        case DECL_TYPE_ALIAS: {
            // Register type alias declaration
            ASTTypeAliasDecl const* alias_decl = &decl->as.type_alias;
            if (alias_decl && alias_decl->name && alias_decl->name_length > 0) {
                // Create null-terminated name
                char name_buffer[256];
                size_t const copy_len = alias_decl->name_length < sizeof(name_buffer) - 1
                                            ? alias_decl->name_length
                                            : sizeof(name_buffer) - 1;
                memcpy(name_buffer, alias_decl->name, copy_len);
                name_buffer[copy_len] = '\0';

                // Check for duplicate type alias
                Symbol const* existing = symbol_table_lookup(analyzer->symbol_table, name_buffer);
                if (existing) {
                    semantic_add_error_symbol(
                        analyzer, SEMANTIC_ERR_DUPLICATE_DECLARATION, SEMANTIC_SEVERITY_ERROR,
                        name_buffer, "Type alias already declared", (uint32_t)decl->location.line,
                        (uint32_t)decl->location.column);
                    return;
                }

                // Create SourceLocation
                SourceLocation const loc = source_location_create(
                    nullptr, (uint32_t)decl->location.line, (uint32_t)decl->location.column,
                    (uint32_t)decl->location.offset);

                // Define type alias symbol
                Symbol* sym = symbol_table_define(analyzer->symbol_table, name_buffer,
                                                  SYMBOL_TYPE_ALIAS, SYMBOL_FLAG_NONE, loc);

                if (!sym) {
                    semantic_add_error_symbol(
                        analyzer, SEMANTIC_ERR_INTERNAL, SEMANTIC_SEVERITY_ERROR, name_buffer,
                        "Failed to define type alias symbol", (uint32_t)decl->location.line,
                        (uint32_t)decl->location.column);
                    return;
                }

                // Store the full AST declaration so downstream stages can
                // uniformly recover alias metadata just like other symbols.
                sym->declaration = decl;

                // Convert ASTTypeParam to TypeParam if this is a generic type alias
                TypeParam* type_params = nullptr;
                size_t type_param_count = 0;
                if (alias_decl->type_params && alias_decl->type_param_count > 0) {
                    type_param_count = alias_decl->type_param_count;
                    type_params = static_cast<TypeParam*>(
                        arena_alloc(analyzer->arena, sizeof(TypeParam) * type_param_count));
                    if (type_params) {
                        for (size_t i = 0; i < type_param_count; i++) {
                            type_params[i].name = alias_decl->type_params[i].name;
                            type_params[i].name_length = alias_decl->type_params[i].name_length;
                            // Constraints and defaults will be resolved in Pass 2
                            type_params[i].constraint = nullptr;
                            type_params[i].default_type = nullptr;
                        }
                    } else {
                        type_param_count = 0;  // Allocation failed
                    }
                }

                // Register a forward alias declaration. Pass 2 resolves its
                // body, generic constraints/defaults, and is_resolved state
                // after every type name has entered the global symbol table.
                Type* alias_type =
                    type_alias(analyzer->type_ctx, alias_decl->name, alias_decl->name_length,
                               nullptr,  // Body is resolved during Pass 2.
                               type_params, type_param_count);
                symbol_set_type(sym, alias_type);
            }
            break;
        }

        case DECL_EXPORT: {
            // Unwrap export declarations and process the inner declaration
            VJExportDecl const* export_decl = decl->as.export_decl;
            if (export_decl && export_decl->kind == EXPORT_DECLARATION &&
                export_decl->as.decl.declaration) {
                ASTDecl* inner_decl = export_decl->as.decl.declaration;
                if (inner_decl->type == DECL_FUNCTION) {
                    inner_decl->as.func.is_exported = true;
                }
                // Recursively process the inner declaration
                // This ensures that `export struct Foo` results in Foo being registered
                semantic_collect_decl(analyzer, inner_decl);
            } else {
                size_t path_length = 0;
                const char* path = semantic_static_module_specifier(*decl, path_length);
                if (!path) break; // Local named exports introduce no module edge.
                if (!path_length || !analyzer->module_loader || !analyzer->source_path) {
                    semantic_add_error(analyzer, SEMANTIC_ERR_INVALID_OPERATION,
                        SEMANTIC_SEVERITY_ERROR, "Invalid static re-export module context",
                        static_cast<uint32_t>(decl->location.line),
                        static_cast<uint32_t>(decl->location.column));
                    break;
                }
                const std::string spelling(path, path_length);
                auto* loader = analyzer->module_loader;
                auto* dependency = module_loader_load(loader, spelling.c_str(), analyzer->source_path);
                const auto* owner = dependency && dependency->resolved_path
                    ? module_loader_get_definition_owner(loader, dependency->resolved_path) : nullptr;
                if (!owner || !module_is_ready_for_semantic_reuse(owner)) {
                    const char* message = module_loader_get_error(loader);
                    semantic_add_error(analyzer, SEMANTIC_ERR_UNDEFINED_SYMBOL,
                        SEMANTIC_SEVERITY_ERROR,
                        message && message[0] ? message : "Static re-export has no checked module owner",
                        static_cast<uint32_t>(decl->location.line),
                        static_cast<uint32_t>(decl->location.column));
                    break;
                }
                analyzer->checked_module_edges.push_back({decl, owner});
            }
            break;
        }

        default:
            // Skip other declaration types for now
            break;
    }
}

// ============================================================================
static bool semantic_bind_pending_imports(SemanticAnalyzer* analyzer) {
    if (!analyzer || analyzer->pending_import_bindings.empty()) return true;
    const bool previous_defer = analyzer->defer_import_binding;
    analyzer->defer_import_binding = false;
    const std::size_t errors_before = analyzer->error_count;
    for (ASTDecl* declaration : analyzer->pending_import_bindings) {
        if (declaration) semantic_collect_decl_impl(analyzer, declaration);
    }
    analyzer->defer_import_binding = previous_defer;
    return analyzer->error_count == errors_before;
}

bool semantic_collect_import_declarations_impl(SemanticAnalyzer* analyzer, ASTProgram* program) {
    if (!analyzer || !program) {
        return false;
    }
    if (!semantic_current_scope(analyzer)) {
        semantic_enter_scope(analyzer, SCOPE_GLOBAL, "global");
    }
    const size_t errors_before = analyzer->error_count;
    for (size_t i = 0; i < program->decl_count; ++i) {
        ASTDecl* declaration = program->declarations[i];
        if (declaration && declaration->type == DECL_IMPORT) {
            semantic_collect_decl(analyzer, declaration);
        }
    }
    return analyzer->error_count == errors_before;
}

bool semantic_prepare_deferred_source_program_impl(SemanticAnalyzer* analyzer,
                                                   ASTProgram* program) {
    if (!analyzer || !program) {
        return false;
    }
    // Deferred source preparation is a standalone-lane operation. Package
    // import graphs must be semantically complete before their owner is
    // published and therefore cannot be desugared through this late path.
    if (analyzer->package_session) {
        return false;
    }
    if (!async_await_prepare_imports(analyzer, program)) {
        return false;
    }
    return async_await_desugar_program(analyzer, program);
}

// Pass 2: Type Resolution
// ============================================================================

#ifdef VJ_CPP_PRODUCT_EXECUTION
static bool semantic_publish_enum_constructors(SemanticAnalyzer* analyzer, ASTDecl* declaration) {
    auto* decl=semantic_unwrap_export_decl(declaration);
    if (decl && decl->type == DECL_MODULE) {
        const std::string name(decl->as.module.name, decl->as.module.name_length);
        auto* symbol = symbol_table_lookup_local(analyzer->symbol_table, name.c_str());
        if (!symbol || !symbol->namespace_scope) return false;
        auto* previous = analyzer->symbol_table->current_scope;
        analyzer->symbol_table->current_scope = symbol->namespace_scope;
        bool success = true;
        for (size_t index = 0; index < decl->as.module.decl_count; ++index)
            success = semantic_publish_enum_constructors(analyzer, decl->as.module.declarations[index]) && success;
        analyzer->symbol_table->current_scope = previous;
        return success;
    }
    if (!decl || decl->type!=DECL_ENUM) return true;
    const auto& enumeration=decl->as.enum_decl;
    std::string owner_name(enumeration.name,enumeration.name_length);
    const auto fail=[&](const char* message) {
        semantic_add_error_symbol(analyzer,SEMANTIC_ERR_TYPE_MISMATCH,SEMANTIC_SEVERITY_ERROR,
            owner_name.c_str(),message,static_cast<uint32_t>(decl->location.line),static_cast<uint32_t>(decl->location.column));
        return false;
    };
    auto* owner=symbol_table_lookup(analyzer->symbol_table,owner_name.c_str());
    if (!owner || !owner->type || owner->type->kind!=TYPE_STRUCT) return fail("Checked enum owner is missing");
    auto& owner_type=owner->type->as.structure;
    owner_type.checked_enum_constructors = nullptr;
    owner_type.checked_enum_constructor_count = 0;
    std::vector<Type*> checked_constructors(enumeration.variant_count);
    for(size_t i=0;i<enumeration.variant_count;++i) {
        const auto& variant=enumeration.variants[i];
        const std::string name=owner_name+"::"+std::string(variant.name,variant.name_length);
        auto* constructor=symbol_table_lookup(analyzer->symbol_table,name.c_str());
        if(!constructor || constructor->kind!=SYMBOL_ENUM_MEMBER) return fail("Checked enum constructor is missing");
        if(!variant.has_data) {
            symbol_set_type(constructor,owner->type);
            checked_constructors[i] = owner->type;
            continue;
        }
        const size_t count=variant.is_struct_variant ? variant.field_count : variant.tuple_type_count;
        std::vector<Type*> parameters(count);
        for(size_t j=0;j<count;++j) {
            parameters[j]=semantic_resolve_enum_payload_type(analyzer,&enumeration,
                variant.is_struct_variant ? variant.fields[j].type_expr : variant.tuple_types[j]);
            if(!parameters[j] || parameters[j]->kind==TYPE_ERROR) return fail("Cannot resolve checked enum payload type");
        }
        auto* signature=owner_type.type_param_count
            ? type_function_generic(analyzer->type_ctx,owner_type.type_params,owner_type.type_param_count,
                parameters.data(),count,owner->type,false)
            : type_function(analyzer->type_ctx,parameters.data(),count,owner->type,false);
        if(!signature) return fail("Cannot allocate checked enum constructor signature");
        if (owner_type.type_param_count) {
            std::vector<Type*> variables(owner_type.type_param_count);
            for (size_t parameter = 0; parameter < variables.size(); ++parameter)
                variables[parameter] = analyzer->declarations.parameter_variable(
                    &enumeration.type_params[parameter]);
            if (!vj::semantic::bind_function_parameter_variables(*analyzer->type_ctx,
                    *signature, variables))
                return fail("Cannot bind checked enum constructor parameter ownership");
        }
        symbol_set_type(constructor,signature);
        checked_constructors[i] = signature;
    }
    auto** published = static_cast<Type**>(arena_alloc(analyzer->arena,
        checked_constructors.size() * sizeof(Type*)));
    if (!published && !checked_constructors.empty()) return fail("Cannot retain checked enum signatures");
    if (!checked_constructors.empty())
        memcpy(published, checked_constructors.data(), checked_constructors.size() * sizeof(Type*));
    owner_type.checked_enum_constructors = published;
    owner_type.checked_enum_constructor_count = checked_constructors.size();
    return true;
}
#endif

bool semantic_pass_type_resolution(SemanticAnalyzer* analyzer, ASTProgram* program) { // NOLINT(readability-function-size): type-resolution pass preserves declaration ordering and shared diagnostics.
    if (!analyzer || !program) {
        return false;
    }

    // Debug: print program info

    // Global scope should already be active from Pass 1
    if (!semantic_current_scope(analyzer)) {
        semantic_enter_scope(analyzer, SCOPE_GLOBAL, "global");
    }

    const char* type_detail_module = vj_platform_getenv("VJ_SEMANTIC_PROFILE_DETAIL_MODULE");
    const bool type_detail_matches = !type_detail_module || !analyzer->source_path ||
        strstr(analyzer->source_path, type_detail_module) != nullptr;
    const bool type_detail = analyzer->config.enable_profiling && type_detail_matches &&
        vj_platform_getenv("VJ_SEMANTIC_PROFILE_DETAIL") &&
        strcmp(vj_platform_getenv("VJ_SEMANTIC_PROFILE_DETAIL"), "0") != 0;
    const bool type_detail_all = type_detail &&
        vj_platform_getenv("VJ_SEMANTIC_PROFILE_DETAIL_ALL") &&
        strcmp(vj_platform_getenv("VJ_SEMANTIC_PROFILE_DETAIL_ALL"), "0") != 0;

    // PASS 2a: First, resolve all declaration signatures (especially function types)
    // This allows forward references to work correctly
    for (size_t i = 0; i < program->decl_count; i++) {
        ASTDecl* decl = program->declarations[i];
        // All declaration signatures and imported type identities were
        // resolved during the initial program pass. A deferred body
        // materialization must not replay that whole-program walk for every
        // function reached during startup; doing so turned lazy compilation
        // into O(functions * declarations). Only the selected body is allowed
        // to enter this pass on the promotion path.
        if (decl && ((analyzer->body_materialization_targets.empty() &&
                      !analyzer->body_materialization_target) ||
                     semantic_is_body_materialization_target(analyzer, decl))) {
            const uint64_t declaration_start = type_detail ? nanotime() : 0;
            semantic_resolve_decl(analyzer, decl,
#ifdef VJ_CPP_PRODUCT_EXECUTION
                                  true
#else
                                  false
#endif
            );
            if (type_detail) {
                const double declaration_ms =
                    static_cast<double>(nanotime() - declaration_start) / 1000000.0;
                if (type_detail_all || declaration_ms >= 1.0) {
                    fprintf(stderr, "[semantic-detail] type-resolution source=%s decl[%zu] kind=%d %.3fms\n",
                            analyzer->source_path ? analyzer->source_path : "<unknown>", i,
                            static_cast<int>(decl->type), declaration_ms);
                }
            }
            analyzer->stats.pass_stats[SEMANTIC_PASS_TYPE_RESOLUTION].declarations_processed++;
        }
    }

#ifdef VJ_CPP_PRODUCT_EXECUTION
    if (analyzer->body_materialization_targets.empty() && !analyzer->body_materialization_target)
        for(size_t i=0;i<program->decl_count;++i)
            if(!semantic_publish_enum_constructors(analyzer,program->declarations[i])) return false;
    const bool host_profile = std::getenv("VJ_SOURCE_INTERFACE_PROFILE") != nullptr;
    const auto host_started = host_profile ? std::chrono::steady_clock::now()
                                          : std::chrono::steady_clock::time_point{};
    const bool hosts_published = semantic_publish_compiler_hosts(analyzer);
    if (host_profile) {
        // This child is inside type resolution; do not add it to the parent.
        const double elapsed = std::chrono::duration<double, std::milli>(
            std::chrono::steady_clock::now() - host_started).count();
        std::fprintf(stderr,
            "[VJ_SOURCE_INTERFACE_HOST_PROFILE] module=%s ms=%.6f success=%d\n",
            analyzer->source_path ? analyzer->source_path : "<unknown>",
            elapsed, hosts_published ? 1 : 0);
    }
    if (!hosts_published) return false;
#endif

    // Interface conformance is part of type information. Validate and publish
    // explicit impl relationships before any body can instantiate a constrained
    // generic that depends on them.
    for (size_t i = 0; i < program->decl_count; i++) {
        ASTDecl* decl = semantic_unwrap_export_decl(program->declarations[i]);
        if (analyzer->body_materialization_targets.empty() &&
            !analyzer->body_materialization_target && decl && decl->type == DECL_IMPL) {
            validate_impl_decl(analyzer, &decl->as.impl, decl->location);
        }
    }

#ifdef VJ_CPP_PRODUCT_EXECUTION
    // Global initializer inference can analyze lambdas and call hosts. Keep it
    // after capability publication, while retaining inferred globals before
    // named function-body inference begins.
    if (analyzer->body_materialization_targets.empty() &&
        !analyzer->body_materialization_target) {
        for (size_t i = 0; i < program->decl_count; ++i) {
            ASTDecl* declaration = semantic_unwrap_export_decl(program->declarations[i]);
            if (declaration && declaration->type == DECL_VARIABLE)
                semantic_resolve_decl(analyzer, declaration);
        }
    }
#endif

    if (!analyzer->config.defer_function_bodies) {
        semantic_infer_named_function_param_types(analyzer, program);
    }

#ifndef VJ_CPP_PRODUCT_EXECUTION
    // The legacy frontend pre-resolves bodies before its validation owner.
    // PASS 2b: Now resolve function bodies and variable initializers
    // At this point all function signatures are known, enabling proper type inference
    for (size_t i = 0; i < program->decl_count; i++) {
        ASTDecl* decl = program->declarations[i];
        if (decl) {
            // Unwrap export declarations to process the inner function/variable
            ASTDecl* inner_decl = decl;
            if (decl->type == DECL_EXPORT && decl->as.export_decl &&
                decl->as.export_decl->kind == EXPORT_DECLARATION &&
                decl->as.export_decl->as.decl.declaration) {
                inner_decl = decl->as.export_decl->as.decl.declaration;
            }
            if (inner_decl->type == DECL_FUNCTION) {
                ASTFuncDecl const* func = &inner_decl->as.func;
                if (func->body) {
                    if (semantic_should_defer_function_body(analyzer, inner_decl)) {
                        analyzer->current_function_decl = nullptr;
                        continue;
                    }
                    // Store the enclosing function info so lambda analysis can access it
                    analyzer->current_function_decl = inner_decl;

                    // Find or create the function scope
                    char func_name_buf[256];
                    size_t const name_len = func->name_length < sizeof(func_name_buf) - 1
                                                ? func->name_length
                                                : sizeof(func_name_buf) - 1;
                    memcpy(func_name_buf, func->name, name_len);
                    func_name_buf[name_len] = '\0';

                    // Try to find existing function scope as child of global scope.
                    // If duplicate names exist, prefer the oldest matching function scope.
                    Scope* global_scope = symbol_table_global_scope(analyzer->symbol_table);
                    Scope* func_scope = nullptr;
                    for (Scope* child = global_scope ? global_scope->children : nullptr; child;
                         child = child->next_sibling) {
                        if (child->type == SCOPE_FUNCTION && child->name &&
                            strcmp(child->name, func_name_buf) == 0) {
                            func_scope = child;
                            break;
                        }
                    }
                    Scope* saved_scope = analyzer->symbol_table->current_scope;
                    bool entered_new_func_scope = false;

                    if (func_scope) {
                        // Use existing function scope
                        analyzer->symbol_table->current_scope = func_scope;
                    } else {
                        // Create function scope as child of global (needed for lambda capture analysis)
                        // This ensures lambdas inside this function can find parameters
                        analyzer->symbol_table->current_scope = global_scope;
                        func_scope = symbol_table_enter_scope(analyzer->symbol_table,
                                                              SCOPE_FUNCTION, func_name_buf);
                        entered_new_func_scope = (func_scope != nullptr);

                    }

                    if (func_scope) {
                        Symbol const* func_sym =
                            symbol_table_lookup(analyzer->symbol_table, func_name_buf);
                        Type const* func_type =
                            func_sym && func_sym->type ? type_resolve(func_sym->type) : nullptr;
                        auto const* function_view =
                            func_type ? vj::TypeView(func_type).as_function() : nullptr;
                        for (size_t j = 0; j < func->param_count; j++) {
                            ASTParam const* param = &func->params[j];
                            char param_name[256];
                            size_t const pname_len = param->name_length < sizeof(param_name) - 1
                                                         ? param->name_length
                                                         : sizeof(param_name) - 1;
                            memcpy(param_name, param->name, pname_len);
                            param_name[pname_len] = '\0';

                            SourceLocation const loc = {
                                .filename = nullptr,
                                .line = (uint32_t)inner_decl->location.line,
                                .column = (uint32_t)inner_decl->location.column,
                                .offset = 0};
                            Symbol* param_sym = symbol_table_lookup_local(analyzer->symbol_table,
                                                                          param_name);
                            if (!param_sym) {
                                param_sym = symbol_table_define(analyzer->symbol_table, param_name,
                                                                SYMBOL_PARAMETER,
                                                                SYMBOL_FLAG_NONE, loc);
                            }
                            if (param_sym) {
                                Type* param_type = type_unknown(analyzer->type_ctx);
                                if (param->type_expr) {
                                    param_type =
                                        semantic_resolve_type_expr(analyzer, param->type_expr);
                                } else if (param->type_name && param->type_name_length > 0) {
                                    param_type = semantic_resolve_type(
                                        analyzer, param->type_name, param->type_name_length);
                                } else if (function_view && j < function_view->param_count &&
                                           function_view->param_types &&
                                           function_view->param_types[j]) {
                                    param_type = function_view->param_types[j];
                                }
                                symbol_set_type(param_sym, param_type);
                            }
                        }
                    }

                    semantic_resolve_stmt_types(analyzer, func->body);

                    // Restore original scope (symmetrically for both cases)
                    if (entered_new_func_scope) {
                        symbol_table_exit_scope(analyzer->symbol_table);
                    }
                    analyzer->symbol_table->current_scope = saved_scope;

                    analyzer->current_function_decl = nullptr;
                }
            } else if (inner_decl->type == DECL_VARIABLE) {
                ASTVarDecl const* var = &inner_decl->as.var;
                if (var->initializer) {
                    semantic_resolve_expr_types(analyzer, var->initializer);
                }
            } else if (inner_decl->type == DECL_DESTRUCTURE) {
                ASTDestructDecl const* destruct = &inner_decl->as.destruct;
                if (destruct->initializer) {
                    semantic_resolve_expr_types(analyzer, destruct->initializer);
                }
            }
        }
    }

#endif
    // C++ bodies belong to TypeChecker in validation. Declaration signatures,
    // global inference and named-parameter constraints are complete above;
    // another body walk would create competing local and lambda ownership.

    // Don't exit global scope here - keep it for subsequent passes

    return analyzer->pass_results[SEMANTIC_PASS_TYPE_RESOLUTION].error_count == 0;
}

// ============================================================================
// Constraint Inference — A3
// ============================================================================

/**
 * @brief Inferred constraint flag set for a single type parameter.
 */
struct InferredConstraints {
    bool needs_comparable;  // <, >, <=, >=
    bool needs_equatable;   // ==, !=
    bool needs_hashable;    // used as map key / hash() call
};

/**
 * Check if an identifier name matches one of the function's type parameter names.
 * Returns the index into type_params, or -1 if not found.
 */
static int find_type_param_index(const ASTFuncDecl* func, const char* name, size_t name_len) {
    if (!func || !func->type_params || !name) {
        return -1;
    }
    for (size_t i = 0; i < func->type_param_count; i++) {
        if (func->type_params[i].name_length == name_len &&
            memcmp(func->type_params[i].name, name, name_len) == 0) {
            return (int)i;
        }
    }
    return -1;
}

/* Forward declarations for the recursive walker */
static void infer_constraints_expr(const ASTFuncDecl* func, ASTExpr* expr,
                                   InferredConstraints* constraints);
static void infer_constraints_stmt(const ASTFuncDecl* func, ASTStmt* stmt,
                                   InferredConstraints* constraints);

/**
 * Walk an expression looking for binary operations on type parameter identifiers.
 */
static void infer_constraints_expr(const ASTFuncDecl* func, ASTExpr* expr, // NOLINT(readability-function-size): constraint extraction is one recursive expression pass.
                                   InferredConstraints* constraints) {
    if (!expr) {
        return;
    }

    switch (expr->type) {
        case EXPR_BINARY: {
            ASTBinaryExpr const* bin = &expr->as.binary;
            /* Check left and right for type-param identifiers */
            int left_idx = -1;
            int right_idx = -1;
            if (bin->left && bin->left->type == EXPR_IDENTIFIER) {
                left_idx = find_type_param_index(func, bin->left->as.identifier.name,
                                                 bin->left->as.identifier.length);
            }
            if (bin->right && bin->right->type == EXPR_IDENTIFIER) {
                right_idx = find_type_param_index(func, bin->right->as.identifier.name,
                                                  bin->right->as.identifier.length);
            }

            /* Determine which constraints the operator implies */
            int const idx = (left_idx >= 0) ? left_idx : right_idx;
            if (idx >= 0) {
                switch (bin->op) {
                    case ASTTokenKind::LESS:
                    case ASTTokenKind::GREATER:
                    case ASTTokenKind::LESS_EQUAL:
                    case ASTTokenKind::GREATER_EQUAL:
                        constraints[idx].needs_comparable = true;
                        break;
                    case ASTTokenKind::EQUAL:
                    case ASTTokenKind::NOT_EQUAL:
                        constraints[idx].needs_equatable = true;
                        break;
                    default:
                        break;
                }
            }
            /* Also check the other side, in case both operands are different type params */
            if (left_idx >= 0 && right_idx >= 0 && left_idx != right_idx) {
                int const idx2 = right_idx;
                switch (bin->op) {
                    case ASTTokenKind::LESS:
                    case ASTTokenKind::GREATER:
                    case ASTTokenKind::LESS_EQUAL:
                    case ASTTokenKind::GREATER_EQUAL:
                        constraints[idx2].needs_comparable = true;
                        break;
                    case ASTTokenKind::EQUAL:
                    case ASTTokenKind::NOT_EQUAL:
                        constraints[idx2].needs_equatable = true;
                        break;
                    default:
                        break;
                }
            }

            /* Recurse into sub-expressions */
            infer_constraints_expr(func, bin->left, constraints);
            infer_constraints_expr(func, bin->right, constraints);
            break;
        }

        case EXPR_CALL: {
            ASTCallExpr const* call = &expr->as.call;
            /* Check for hash() calls on type params */
            if (call->callee && call->callee->type == EXPR_MEMBER) {
                ASTMemberExpr const* member = &call->callee->as.member;
                if (member->object && member->object->type == EXPR_IDENTIFIER) {
                    int const idx = find_type_param_index(func, member->object->as.identifier.name,
                                                          member->object->as.identifier.length);
                    if (idx >= 0 && member->member_length == 4 &&
                        memcmp(member->member, "hash", 4) == 0) {
                        constraints[idx].needs_hashable = true;
                    }
                }
            }
            infer_constraints_expr(func, call->callee, constraints);
            for (size_t i = 0; i < call->arg_count; i++) {
                infer_constraints_expr(func, call->arguments[i], constraints);
            }
            break;
        }

        case EXPR_UNARY:
            infer_constraints_expr(func, expr->as.unary.operand, constraints);
            break;

        case EXPR_TERNARY:
            infer_constraints_expr(func, expr->as.ternary.condition, constraints);
            infer_constraints_expr(func, expr->as.ternary.then_expr, constraints);
            infer_constraints_expr(func, expr->as.ternary.else_expr, constraints);
            break;

        case EXPR_INDEX:
            infer_constraints_expr(func, expr->as.index.array, constraints);
            infer_constraints_expr(func, expr->as.index.index, constraints);
            break;

        case EXPR_MEMBER:
            infer_constraints_expr(func, expr->as.member.object, constraints);
            break;

        case EXPR_ASSIGNMENT:
            infer_constraints_expr(func, expr->as.assign.target, constraints);
            infer_constraints_expr(func, expr->as.assign.value, constraints);
            break;

        case EXPR_GROUPING:
            infer_constraints_expr(func, expr->as.grouping.expr, constraints);
            break;

        case EXPR_ARRAY: {
            ASTArrayLit const* arr = &expr->as.array;
            for (size_t i = 0; i < arr->count; i++) {
                infer_constraints_expr(func, arr->elements[i], constraints);
            }
            break;
        }

        case EXPR_MATCH: {
            ASTMatchExpr const* m = &expr->as.match;
            infer_constraints_expr(func, m->subject, constraints);
            for (size_t i = 0; i < m->arm_count; i++) {
                infer_constraints_expr(func, m->arms[i].value, constraints);
            }
            break;
        }

        case EXPR_CAST:
            infer_constraints_expr(func, expr->as.cast.operand, constraints);
            break;

        case EXPR_LAMBDA: {
            ASTLambdaExpr const* lam = &expr->as.lambda;
            if (lam->body_block) {
                infer_constraints_stmt(func, lam->body_block, constraints);
            }
            if (lam->body_expr) {
                infer_constraints_expr(func, lam->body_expr, constraints);
            }
            break;
        }

        default:
            /* Leaf expressions (literals, identifiers) — nothing to recurse */
            break;
    }
}

/**
 * Walk a statement looking for expressions that imply constraints.
 */
static void infer_constraints_stmt(const ASTFuncDecl* func, ASTStmt* stmt,
                                   InferredConstraints* constraints) {
    if (!stmt) {
        return;
    }

    switch (stmt->type) {
        case STMT_EXPRESSION:
            infer_constraints_expr(func, stmt->as.expression.expr, constraints);
            break;

        case STMT_BLOCK:
            for (size_t i = 0; i < stmt->as.block.count; i++) {
                infer_constraints_stmt(func, stmt->as.block.statements[i], constraints);
            }
            break;

        case STMT_IF:
            infer_constraints_expr(func, stmt->as.if_stmt.condition, constraints);
            infer_constraints_stmt(func, stmt->as.if_stmt.then_branch, constraints);
            infer_constraints_stmt(func, stmt->as.if_stmt.else_branch, constraints);
            break;

        case STMT_WHILE:
            infer_constraints_expr(func, stmt->as.while_stmt.condition, constraints);
            infer_constraints_stmt(func, stmt->as.while_stmt.body, constraints);
            break;

        case STMT_FOR:
            infer_constraints_stmt(func, stmt->as.for_stmt.init, constraints);
            infer_constraints_expr(func, stmt->as.for_stmt.condition, constraints);
            infer_constraints_expr(func, stmt->as.for_stmt.increment, constraints);
            infer_constraints_stmt(func, stmt->as.for_stmt.body, constraints);
            break;

        case STMT_FOR_IN:
            infer_constraints_expr(func, stmt->as.for_in.iterable, constraints);
            infer_constraints_stmt(func, stmt->as.for_in.body, constraints);
            break;

        case STMT_RETURN:
            infer_constraints_expr(func, stmt->as.return_stmt.value, constraints);
            break;

        case STMT_DECL:
            /* Variable declarations might contain initializer expressions */
            if (stmt->as.decl_stmt.decl && stmt->as.decl_stmt.decl->type == DECL_VARIABLE) {
                infer_constraints_expr(func, stmt->as.decl_stmt.decl->as.var.initializer,
                                       constraints);
            }
            break;

        case STMT_TRY:
            infer_constraints_stmt(func, stmt->as.try_catch.try_body, constraints);
            for (size_t ci = 0; ci < stmt->as.try_catch.catch_count; ci++) {
                infer_constraints_stmt(func, stmt->as.try_catch.catch_clauses[ci].body,
                                       constraints);
            }
            infer_constraints_stmt(func, stmt->as.try_catch.finally_body, constraints);
            break;

        default:
            break;
    }
}

/**
 * Run constraint inference on a generic function.
 * Walks the function body to discover which built-in constraints each type
 * parameter requires, and sets the inferred constraints on the func_type.
 */
static void infer_type_param_constraints(SemanticAnalyzer* analyzer, ASTFuncDecl* func,
                                         Type* func_type) {
    if (!analyzer || !func || !func_type) {
        return;
    }
    if (!func->type_params || func->type_param_count == 0) {
        return;
    }
    if (!func->body) {
        return;
    }
    auto const* function_view = vj::TypeView(func_type).as_function();
    if (!function_view || !function_view->type_params) {
        return;
    }

    size_t const tp_count = func->type_param_count;

    /* Stack-allocate inference results (max 16 type params, heap-alloc if more) */
    InferredConstraints stack_buf[16];
    InferredConstraints* inferred =
        (tp_count <= 16)
            ? stack_buf
            : static_cast<InferredConstraints*>(vj_heap_calloc(tp_count, sizeof(InferredConstraints)));
    if (!inferred) {
        return;
    }
    memset(inferred, 0, tp_count * sizeof(InferredConstraints));

    /* Walk the function body */
    infer_constraints_stmt(func, func->body, inferred);

    /* Apply inferred constraints to type params that don't already have explicit ones */
    auto* function_data = const_cast<TypeFunction*>(function_view);
    for (size_t i = 0; i < tp_count && i < function_data->type_param_count; i++) {
        TypeParam* tp = &function_data->type_params[i];
        if (tp->constraint) {
            continue; /* Explicit constraint takes precedence */
        }

        /* Build a constraint type. If multiple constraints are inferred,
           combine them into a union constraint (intersection semantics). */
        Type* parts[3];
        size_t part_count = 0;

        if (inferred[i].needs_comparable) {
            Type* c = vj::semantic::type_interface(analyzer->type_ctx, "Comparable", 10, nullptr, 0, nullptr, 0,
                                     nullptr, 0, nullptr);
            if (c) {
                parts[part_count++] = c;
            }
        }
        if (inferred[i].needs_equatable) {
            Type* c = vj::semantic::type_interface(analyzer->type_ctx, "Equatable", 9, nullptr, 0, nullptr, 0,
                                     nullptr, 0, nullptr);
            if (c) {
                parts[part_count++] = c;
            }
        }
        if (inferred[i].needs_hashable) {
            Type* c = vj::semantic::type_interface(analyzer->type_ctx, "Hashable", 8, nullptr, 0, nullptr, 0,
                                     nullptr, 0, nullptr);
            if (c) {
                parts[part_count++] = c;
            }
        }

        if (part_count == 1) {
            tp->constraint = parts[0];
        } else if (part_count > 1) {
            /* Multiple constraints → union (intersection semantics) */
            tp->constraint = type_union(analyzer->type_ctx, parts, part_count, nullptr, 0);
        }
    }

    if (inferred != stack_buf) {
        vj_heap_free(inferred);
    }
}

static void semantic_resolve_decl_body(SemanticAnalyzer*, ASTDecl*, bool);
static void semantic_resolve_decl(SemanticAnalyzer* analyzer, ASTDecl* decl, bool signatures_only) {
    if (!analyzer || !decl) return;
    const auto errors_before = analyzer->error_count;
    semantic_resolve_decl_body(analyzer, decl, signatures_only);
    if (auto* record = analyzer->declarations.find(decl))
        record->signature_resolved = analyzer->error_count == errors_before;
    const auto publish = [&](ASTDecl* function) {
        auto* record = analyzer->declarations.find(function);
        if (record) record->signature_resolved = record->symbol && record->symbol->type &&
            record->symbol->type->kind == TYPE_FUNCTION;
    };
    if (decl->type == DECL_FUNCTION) publish(decl);
    if (decl->type == DECL_STRUCT)
        for (size_t index = 0; index < decl->as.struct_decl.method_count; ++index)
            publish(decl->as.struct_decl.methods[index]);
    if (decl->type == DECL_IMPL)
        for (size_t index = 0; index < decl->as.impl.method_count; ++index)
            publish(decl->as.impl.methods[index]);
}

static void semantic_resolve_decl_body(SemanticAnalyzer* analyzer, ASTDecl* decl, bool signatures_only) { // NOLINT(readability-function-size): declaration resolution keeps symbol, type, and diagnostic state coupled.
    if (!analyzer || !decl) {
        return;
    }

    switch (decl->type) {
        case DECL_MODULE: {
            const auto& module = decl->as.module;
            const std::string name(module.name, module.name_length);
            auto* symbol = symbol_table_lookup_local(analyzer->symbol_table, name.c_str());
            if (!symbol || symbol->declaration != decl || !symbol->namespace_scope) {
                semantic_add_error(analyzer, SEMANTIC_ERR_INTERNAL, SEMANTIC_SEVERITY_ERROR,
                    "Module resolution lacks its collected scope", decl->location.line, decl->location.column);
                return;
            }
            auto* previous = analyzer->symbol_table->current_scope;
            analyzer->symbol_table->current_scope = symbol->namespace_scope;
            for (size_t index = 0; index < module.decl_count; ++index)
                semantic_resolve_decl(analyzer, module.declarations[index], signatures_only);
            analyzer->symbol_table->current_scope = previous;
            break;
        }
        case DECL_VARIABLE: {
            ASTVarDecl const* var = &decl->as.var;
            if (var && var->name && var->name_length > 0) {
                // Create a null-terminated name for symbol table
                char name_buffer[256];
                size_t const copy_len = var->name_length < sizeof(name_buffer) - 1
                                            ? var->name_length
                                            : sizeof(name_buffer) - 1;
                memcpy(name_buffer, var->name, copy_len);
                name_buffer[copy_len] = '\0';

                Symbol* sym = symbol_table_lookup(analyzer->symbol_table, name_buffer);

                // Check for structured type expression first (e.g., Box<int>)
                if (sym && var->type_expr) {
                    Type* var_type = semantic_resolve_type_expr(analyzer, var->type_expr);
                    if (!var_type ||
                        vj::TypeView(var_type).kind() == vj::TypeKindEnum::Error) {
                        semantic_add_error(analyzer, SEMANTIC_ERR_UNDEFINED_TYPE,
                                           SEMANTIC_SEVERITY_ERROR, "Cannot resolve variable type",
                                           (uint32_t)decl->location.line,
                                           (uint32_t)decl->location.column);
                        return;
                    }

                    symbol_set_type(sym, var_type);
                    // If initializer is a lambda, analyze it with the expected type
                    if (!signatures_only && var->initializer && var->initializer->type == EXPR_LAMBDA) {
                        semantic_analyze_lambda(analyzer, var->initializer, var_type);
                    }
                } else if (sym && var->type_name && var->type_name_length > 0) {
                    // Resolve simple type annotation (e.g., int, string)
                    char type_buffer[256];
                    size_t const type_len = var->type_name_length < sizeof(type_buffer) - 1
                                                ? var->type_name_length
                                                : sizeof(type_buffer) - 1;
                    memcpy(type_buffer, var->type_name, type_len);
                    type_buffer[type_len] = '\0';

                    Type* var_type =
                        semantic_resolve_type(analyzer, type_buffer, var->type_name_length);
                    if (!var_type ||
                        vj::TypeView(var_type).kind() == vj::TypeKindEnum::Error) {
                        semantic_add_error_symbol(
                            analyzer, SEMANTIC_ERR_UNDEFINED_TYPE, SEMANTIC_SEVERITY_ERROR,
                            type_buffer, "Undefined variable type", (uint32_t)decl->location.line,
                            (uint32_t)decl->location.column);
                        return;
                    }

                    symbol_set_type(sym, var_type);
                    // If initializer is a lambda, analyze it with the expected type
                    // for context-based parameter type inference
                    if (!signatures_only && var->initializer && var->initializer->type == EXPR_LAMBDA) {
                        semantic_analyze_lambda(analyzer, var->initializer, var_type);
                    }
                } else if (!signatures_only && sym && var->initializer) {
                    // Infer type from initializer expression
                    if (var->initializer->type == EXPR_LAMBDA) {
                        // Use semantic_analyze_lambda for richer analysis
                        // (registers params in scope, infers return type from body)
                        Type* lambda_type =
                            semantic_analyze_lambda(analyzer, var->initializer, nullptr);
                        if (lambda_type &&
                            vj::TypeView(lambda_type).kind() != vj::TypeKindEnum::Error) {
                            symbol_set_type(sym, lambda_type);
                        }
                    } else {
                        TypeChecker type_checker;
                        if (type_checker_init(&type_checker, analyzer->type_ctx,
                                              analyzer->symbol_table, analyzer->arena)) {
                            type_checker_set_module_loader(&type_checker, analyzer->module_loader);
                            type_checker_set_package_session(&type_checker, analyzer->package_session);
                            type_checker_set_checked_call_facts(&type_checker, &analyzer->checked_call_facts, &analyzer->checked_call_fact_keys);
    type_checker_set_checked_body_summaries(&type_checker, &analyzer->checked_body_summaries, &analyzer->checked_global_summaries);
                            type_checker_set_source_path(&type_checker, analyzer->source_path);
                            Type* inferred_type = type_check_expr(&type_checker, var->initializer);
                            if (inferred_type &&
                                vj::TypeView(inferred_type).kind() != vj::TypeKindEnum::Error) {
                                symbol_set_type(sym, inferred_type);
                            }
                            type_checker_destroy(&type_checker);
                        }
                    }
                }
            }
            break;
        }

        case DECL_FUNCTION: {
            ASTFuncDecl* func = &decl->as.func;
            if (func && func->name && func->name_length > 0) {
                // Create a null-terminated name for symbol table
                char name_buffer[256];
                size_t const copy_len = func->name_length < sizeof(name_buffer) - 1
                                            ? func->name_length
                                            : sizeof(name_buffer) - 1;
                memcpy(name_buffer, func->name, copy_len);
                name_buffer[copy_len] = '\0';

                Symbol* sym = symbol_table_lookup(analyzer->symbol_table, name_buffer);
                if (sym) {
                    while (sym && sym->declaration != decl) {
                        sym = const_cast<Symbol*>(symbol_table_overload_next(sym));
                    }
                    if (!sym) {
                        semantic_add_error_symbol(
                            analyzer, SEMANTIC_ERR_INTERNAL, SEMANTIC_SEVERITY_ERROR, name_buffer,
                            "Function declaration is missing from its overload set",
                            (uint32_t)decl->location.line, (uint32_t)decl->location.column);
                        return;
                    }
                    struct SignatureParameterScope {
                        SemanticAnalyzer* analyzer;
                        bool active = false;
                        ~SignatureParameterScope() { if (active) semantic_exit_scope(analyzer); }
                    } parameter_scope{analyzer};
                    if (func->type_param_count) {
                        parameter_scope.active = semantic_enter_scope(analyzer, SCOPE_BLOCK, name_buffer) != nullptr;
                        if (!parameter_scope.active) {
                            semantic_add_error(analyzer, SEMANTIC_ERR_INTERNAL, SEMANTIC_SEVERITY_ERROR,
                                "Cannot establish function parameter scope", (uint32_t)decl->location.line,
                                (uint32_t)decl->location.column);
                            return;
                        }
                    }
                    // Register generic type parameters in scope before resolving types
                    // This allows T, U, etc. to be recognized as valid types
                    if (func->type_params && func->type_param_count > 0) {
                        for (size_t i = 0; i < func->type_param_count; i++) {
                            ASTTypeParam const* tp = &func->type_params[i];
                            if (tp->name && tp->name_length > 0) {
                                char tp_buffer[256];
                                size_t const tp_len = tp->name_length < sizeof(tp_buffer) - 1
                                                          ? tp->name_length
                                                          : sizeof(tp_buffer) - 1;
                                memcpy(tp_buffer, tp->name, tp_len);
                                tp_buffer[tp_len] = '\0';

                                // Register as a type parameter symbol
                                SourceLocation const loc = {nullptr, (uint32_t)decl->location.line,
                                                            (uint32_t)decl->location.column, 0};
                                Symbol* tp_sym = symbol_table_define(
                                    analyzer->symbol_table, tp_buffer, SYMBOL_TYPE_PARAM, 0, loc);
                                if (tp_sym) {
                                    // Create a type variable for the generic parameter
                                    Type* tp_type = semantic_declaration_parameter_variable(analyzer,tp);
                                    if (!tp_type) return;
                                    symbol_set_type(tp_sym, tp_type);
                                }

                                // Note: Constraint resolution for function type parameters is deferred
                                // to avoid circular dependencies during initial type registration.
                                // Constraints are validated during generic instantiation via type_satisfies_constraint()
                            }
                        }
                    }

                    SemanticParameterAssumptions assumptions(analyzer);
                    if (!assumptions.add(func->type_params,func->type_param_count)) return;

                    // Resolve return type
                    // First try return_type_expr (handles complex types like func(i32) -> i32)
                    Type* return_type = type_unknown(analyzer->type_ctx);

                    if (func->return_type_expr) {
                        return_type = semantic_resolve_type_expr(analyzer, func->return_type_expr);
                        if (!return_type ||
                            vj::TypeView(return_type).kind() == vj::TypeKindEnum::Error) {
                            semantic_add_error(analyzer, SEMANTIC_ERR_UNDEFINED_TYPE,
                                               SEMANTIC_SEVERITY_ERROR, "Undefined return type",
                                               (uint32_t)decl->location.line,
                                               (uint32_t)decl->location.column);
                            return;
                        }
                    }
                    // Fall back to return_type string (simple types only)
                    else if (func->return_type && func->return_type_length > 0) {
                        char type_buffer[256];
                        size_t const type_len = func->return_type_length < sizeof(type_buffer) - 1
                                                    ? func->return_type_length
                                                    : sizeof(type_buffer) - 1;
                        memcpy(type_buffer, func->return_type, type_len);
                        type_buffer[type_len] = '\0';

                        return_type =
                            semantic_resolve_type(analyzer, type_buffer, func->return_type_length);
                        if (!return_type ||
                            vj::TypeView(return_type).kind() == vj::TypeKindEnum::Error) {
                            semantic_add_error_symbol(
                                analyzer, SEMANTIC_ERR_UNDEFINED_TYPE, SEMANTIC_SEVERITY_ERROR,
                                type_buffer, "Undefined return type", (uint32_t)decl->location.line,
                                (uint32_t)decl->location.column);
                            return;
                        }
                    }

                    // Resolve parameter types
                    std::vector<Type*> param_types(func->param_count);

                    for (size_t i = 0; i < func->param_count; i++) {
                        ASTParam const* param = &func->params[i];
                        Type* param_type = type_any(analyzer->type_ctx);  // Default to any

                        // First try type_expr (handles complex types like func(i32) -> i32)
                        if (param->type_expr) {
                            size_t const errors_before_type_resolution = analyzer->error_count;
                            param_type = semantic_resolve_type_expr(analyzer, param->type_expr);
                            if (!param_type ||
                                vj::TypeView(param_type).kind() == vj::TypeKindEnum::Error) {
                                if (analyzer->error_count == errors_before_type_resolution) {
                                    char message[320];
                                    if (param->type_expr->kind == AST_TYPE_NAMED &&
                                        param->type_expr->as.named.name &&
                                        param->type_expr->as.named.length > 0) {
                                        snprintf(message, sizeof(message),
                                                 "Undefined parameter type '%.*s'",
                                                 static_cast<int>(param->type_expr->as.named.length),
                                                 param->type_expr->as.named.name);
                                    } else {
                                        snprintf(message, sizeof(message),
                                                 "Undefined parameter type");
                                    }
                                    semantic_add_error(analyzer, SEMANTIC_ERR_UNDEFINED_TYPE,
                                                       SEMANTIC_SEVERITY_ERROR,
                                                       message,
                                                       (uint32_t)decl->location.line,
                                                       (uint32_t)decl->location.column);
                                }
                                param_type = type_error(analyzer->type_ctx);
                            }
                        }
                        // Fall back to type_name (simple types only)
                        else if (param->type_name && param->type_name_length > 0) {
                            char type_buffer[256];
                            size_t const type_len =
                                param->type_name_length < sizeof(type_buffer) - 1
                                    ? param->type_name_length
                                    : sizeof(type_buffer) - 1;
                            memcpy(type_buffer, param->type_name, type_len);
                            type_buffer[type_len] = '\0';

                            param_type = semantic_resolve_type(analyzer, type_buffer,
                                                               param->type_name_length);
                            if (!param_type ||
                                vj::TypeView(param_type).kind() == vj::TypeKindEnum::Error) {
                                semantic_add_error_symbol(analyzer, SEMANTIC_ERR_UNDEFINED_TYPE,
                                                          SEMANTIC_SEVERITY_ERROR, type_buffer,
                                                          "Undefined parameter type",
                                                          (uint32_t)decl->location.line,
                                                          (uint32_t)decl->location.column);
                                param_type = type_error(analyzer->type_ctx);
                            }
                        }

                        param_types[i] = param_type;
                    }

#ifdef VJ_CPP_PRODUCT_EXECUTION
                    if (func->is_async) return_type = vj::semantic::type_task(analyzer->type_ctx, return_type);
#endif
                    // Create function type with proper arguments
                    Type* func_type =
                        type_function(analyzer->type_ctx, param_types.data(), param_types.size(),
                                      return_type, func->is_variadic);
                    semantic_apply_param_arity(func_type, func->params, func->param_count);

                    // Copy generic type parameters to the function type
                    if (func->type_params && func->type_param_count > 0) {
                        size_t const tp_count = func->type_param_count;
                        TypeParam* tps = static_cast<TypeParam*>(
                            arena_alloc(analyzer->arena, tp_count * sizeof(TypeParam)));
                        if (tps) {
                            for (size_t i = 0; i < tp_count; i++) {
                                ASTTypeParam const* ast_tp = &func->type_params[i];
                                if (!ast_tp->name) {
                                    return;
                                }
                                char* stable_name = static_cast<char*>(
                                    arena_alloc(analyzer->type_ctx->arena,
                                                ast_tp->name_length + 1));
                                if (!stable_name) {
                                    return;
                                }
                                memcpy(stable_name, ast_tp->name, ast_tp->name_length);
                                stable_name[ast_tp->name_length] = '\0';
                                tps[i].name = stable_name;
                                tps[i].name_length = ast_tp->name_length;
                                tps[i].default_type = nullptr;
                                tps[i].constraint = nullptr;

                                // Resolve explicit constraint if present
                                if (ast_tp->constraint) {
                                    Type* ct =
                                        semantic_resolve_type_expr(analyzer, ast_tp->constraint);
                                    if (ct &&
                                        vj::TypeView(ct).kind() != vj::TypeKindEnum::Error) {
                                        tps[i].constraint = ct;
                                    }
                                }
                                // Resolve default type if present
                                if (ast_tp->default_type) {
                                    Type* dt =
                                        semantic_resolve_type_expr(analyzer, ast_tp->default_type);
                                    if (dt &&
                                        vj::TypeView(dt).kind() != vj::TypeKindEnum::Error) {
                                        tps[i].default_type = dt;
                                    }
                                }
                            }
                            auto* function_data = const_cast<TypeFunction*>(
                                vj::TypeView(func_type).as_function());
                            if (!function_data) {
                                return;
                            }
                            function_data->type_params = tps;
                            function_data->type_param_count = tp_count;
                            func_type->flags |= TYPE_FLAG_GENERIC;
                            std::vector<Type*> variables;
                            variables.reserve(tp_count);
                            for (size_t i = 0; i < tp_count; ++i)
                                variables.push_back(analyzer->declarations.parameter_variable(&func->type_params[i]));
                            if (!vj::semantic::bind_function_parameter_variables(*analyzer->type_ctx,
                                    *func_type, variables)) {
                                semantic_add_error(analyzer, SEMANTIC_ERR_INTERNAL, SEMANTIC_SEVERITY_ERROR,
                                    "Cannot publish generic signature parameter identities",
                                    (uint32_t)decl->location.line, (uint32_t)decl->location.column);
                                return;
                            }
                        }

                        // Infer constraints from function body for params without explicit constraints
                        infer_type_param_constraints(analyzer, func, func_type);
                        auto const* function_view = vj::TypeView(func_type).as_function();
                        if (function_view) {
                            semantic_validate_type_param_defaults(
                                analyzer, function_view->type_params,
                                function_view->type_param_count, decl->location);
                        }
                    }

                    symbol_set_type(sym, func_type);
                    if (auto* record = analyzer->declarations.find(decl))
                        record->signature_resolved = true;
                }
            }
            break;
        }

        case DECL_DESTRUCTURE: {
            // Destructuring patterns - resolve type if provided
            // For now, we'll rely on type inference during validation
            break;
        }

        case DECL_STRUCT: {
            // Resolve struct field types
            ASTStructDecl const* struct_decl = &decl->as.struct_decl;
            if (struct_decl && struct_decl->name && struct_decl->name_length > 0) {
                // Create a null-terminated name for symbol table
                char name_buffer[256];
                size_t const copy_len = struct_decl->name_length < sizeof(name_buffer) - 1
                                            ? struct_decl->name_length
                                            : sizeof(name_buffer) - 1;
                memcpy(name_buffer, struct_decl->name, copy_len);
                name_buffer[copy_len] = '\0';

                // Special debug for App struct
                if (strcmp(name_buffer, "App") == 0) {
                }

                Symbol const* sym = symbol_table_lookup(analyzer->symbol_table, name_buffer);
                if (!sym) {
                    break;
                }
                Type* const method_set_owner_type = type_resolve(sym->type);
                bool entered_type_param_scope = false;
                if (struct_decl->type_params && struct_decl->type_param_count > 0) {
                    semantic_enter_scope(analyzer, SCOPE_BLOCK, name_buffer);
                    entered_type_param_scope = true;
                    for (size_t i = 0; i < struct_decl->type_param_count; ++i) {
                        ASTTypeParam const* param = &struct_decl->type_params[i];
                        char param_name[128];
                        size_t const param_length = param->name_length < sizeof(param_name) - 1
                                                        ? param->name_length
                                                        : sizeof(param_name) - 1;
                        memcpy(param_name, param->name, param_length);
                        param_name[param_length] = '\0';
                        SourceLocation const param_location = source_location_create(
                            nullptr, (uint32_t)decl->location.line, (uint32_t)decl->location.column,
                            (uint32_t)decl->location.offset);
                        Symbol* param_symbol = symbol_table_define(
                            analyzer->symbol_table, param_name, SYMBOL_TYPE_PARAM,
                            SYMBOL_FLAG_NONE, param_location);
                        if (param_symbol) {
                            symbol_set_type(param_symbol,
                                            semantic_declaration_parameter_variable(analyzer,param));
                        }
                    }
                }

                SemanticParameterAssumptions assumptions(analyzer);
                if (sym && sym->type) {
                    auto* struct_data = vj::TypeView(sym->type).mutable_struct();
                    // Resolve type parameter constraints for generic structs
                    if (struct_decl->type_params && struct_decl->type_param_count > 0 &&
                        struct_data && struct_data->type_params) {
                        for (size_t i = 0; i < struct_decl->type_param_count; i++) {
                            ASTTypeParam const* ast_param = &struct_decl->type_params[i];
                            TypeParam* type_param = &struct_data->type_params[i];

                            // Resolve constraint if present
                            if (ast_param->constraint) {
                                Type* constraint_type =
                                    semantic_resolve_type_expr(analyzer, ast_param->constraint);
                                if (constraint_type &&
                                    vj::TypeView(constraint_type).kind() !=
                                        vj::TypeKindEnum::Error) {
                                    type_param->constraint = constraint_type;
                                }
                            }

                            // Resolve default type if present
                            if (ast_param->default_type) {
                                Type* default_type =
                                    semantic_resolve_type_expr(analyzer, ast_param->default_type);
                                if (default_type &&
                                    vj::TypeView(default_type).kind() !=
                                        vj::TypeKindEnum::Error) {
                                    type_param->default_type = default_type;
                                }
                            }
                        }
                        semantic_validate_type_param_defaults(
                            analyzer, struct_data->type_params, struct_decl->type_param_count,
                            decl->location);
                    }

                    if (!assumptions.add(struct_decl->type_params,struct_decl->type_param_count)) {
                        if (entered_type_param_scope) semantic_exit_scope(analyzer);
                        return;
                    }

                    // Resolve field types
                    TypeField* fields = nullptr;
                    size_t const field_count = struct_decl->field_count;

                    if (field_count > 0) {
                        fields = static_cast<TypeField*>(
                            arena_alloc(analyzer->arena, field_count * sizeof(TypeField)));
                        if (!fields) {
                            return;
                        }

                        for (size_t i = 0; i < field_count; i++) {
                            ASTStructFieldDecl const* ast_field = &struct_decl->fields[i];
                            // Copy field name
                            fields[i].name = ast_field->name;
                            fields[i].name_length = ast_field->name_length;
                            fields[i].is_optional = false;
                            fields[i].is_readonly = ast_field->is_readonly;
                            vj::semantic::type_field_set_default(fields[i], ast_field->default_value);

                            // Resolve field type
                            Type* field_type = type_any(analyzer->type_ctx);
                            if (ast_field->type_expr) {
                                // Handle AST_TYPE_NAMED types
                                if (ast_field->type_expr->kind == AST_TYPE_NAMED ||
                                    ast_field->type_expr->kind == AST_TYPE_PRIMITIVE) {
                                    char type_buffer[256];
                                    size_t const type_len = ast_field->type_expr->as.named.length;
                                    if (type_len < sizeof(type_buffer) - 1) {
                                        memcpy(type_buffer, ast_field->type_expr->as.named.name,
                                               type_len);
                                        type_buffer[type_len] = '\0';

                                        // Check if the type is a generic type parameter
                                        bool is_type_param = false;
                                        if (struct_decl->type_params &&
                                            struct_decl->type_param_count > 0) {
                                            for (size_t tp = 0; tp < struct_decl->type_param_count;
                                                 tp++) {
                                                if (type_len ==
                                                        struct_decl->type_params[tp].name_length &&
                                                    memcmp(type_buffer,
                                                           struct_decl->type_params[tp].name,
                                                           type_len) == 0) {
                                                    field_type = semantic_declaration_parameter_variable(
                                                        analyzer,&struct_decl->type_params[tp]);
                                                    is_type_param = true;
                                                    break;
                                                }
                                            }
                                        }

                                        // If not a type parameter, resolve normally
                                        if (!is_type_param) {
                                            field_type = semantic_resolve_type(
                                                analyzer, type_buffer, type_len);
                                            if (!field_type ||
                                                vj::TypeView(field_type).kind() ==
                                                    vj::TypeKindEnum::Error) {
                                                char error_message[320];
                                                snprintf(error_message, sizeof(error_message),
                                                         "Undefined field type: %s",
                                                         type_buffer);
                                                semantic_add_error_symbol(
                                                    analyzer, SEMANTIC_ERR_UNDEFINED_TYPE,
                                                    SEMANTIC_SEVERITY_ERROR, type_buffer,
                                                    error_message,
                                                    (uint32_t)decl->location.line,
                                                    (uint32_t)decl->location.column);
                                                field_type = type_error(analyzer->type_ctx);
                                            }
                                        }
                                    }
                                } else {
                                    // Handle other type kinds: function types, arrays, unions, etc.
                                    field_type =
                                        semantic_resolve_type_expr(analyzer, ast_field->type_expr);
                                    if (!field_type ||
                                        vj::TypeView(field_type).kind() ==
                                            vj::TypeKindEnum::Error) {
                                        field_type = type_any(analyzer->type_ctx);
                                    }
                                }
                            }

                            fields[i].type = field_type;
                        }
                    }

                    // Update the existing struct type with resolved fields
                    // Don't create a new type - preserve type parameters and flags
                    if (struct_data) {
                        struct_data->fields = fields;
                        struct_data->field_count = field_count;
                    } else {
                    }
                }

                // Resolve inline method types (StructName::method_name)
                for (size_t i = 0; i < struct_decl->method_count; i++) {
                    ASTDecl const* method = struct_decl->methods[i];
                    if (method && method->type == DECL_FUNCTION) {
                        ASTFuncDecl const* func = &method->as.func;

                        ASTTypeExpr const* receiver_type =
                            func->param_count > 0 ? func->params[0].type_expr : nullptr;
                        while (receiver_type && receiver_type->kind == AST_TYPE_APPLIED) {
                            receiver_type = receiver_type->as.applied.base;
                        }
                        bool const receiver_name_matches =
                            (receiver_type != nullptr) &&
                            (receiver_type->kind == AST_TYPE_NAMED ||
                             receiver_type->kind == AST_TYPE_PRIMITIVE) &&
                            receiver_type->as.named.length == struct_decl->name_length &&
                            strncmp(receiver_type->as.named.name, struct_decl->name,
                                    struct_decl->name_length) == 0;
                        if (func->param_count == 0 ||
                            func->params[0].name_length != 4 ||
                            strncmp(func->params[0].name, "self", 4) != 0 ||
                            !receiver_name_matches) {
                            semantic_add_error_symbol(
                                analyzer, SEMANTIC_ERR_TYPE_MISMATCH, SEMANTIC_SEVERITY_ERROR,
                                name_buffer,
                                "Struct method must begin with 'self: OwnerType'",
                                (uint32_t)method->location.line,
                                (uint32_t)method->location.column);
                            continue;
                        }

                        char qualified_name[512];
                        int const written =
                            snprintf(qualified_name, sizeof(qualified_name), "%s::%.*s",
                                     name_buffer, (int)func->name_length, func->name);

                        if (written > 0 && (size_t)written < sizeof(qualified_name)) {
                            Symbol* method_sym =
                                symbol_table_lookup(analyzer->symbol_table, qualified_name);
                            while (method_sym && method_sym->declaration != method) {
                                method_sym = method_sym->overload_next;
                            }
                            if (method_sym) {
                                // Resolve return type
                                Type* return_type = type_unknown(analyzer->type_ctx);
                                if (func->return_type_expr) {
                                    return_type = semantic_resolve_type_expr(
                                        analyzer, func->return_type_expr);
                                    if (!return_type ||
                                        vj::TypeView(return_type).kind() ==
                                            vj::TypeKindEnum::Error) {
                                        return_type = type_any(analyzer->type_ctx);
                                    }
                                } else if (func->return_type && func->return_type_length > 0) {
                                    return_type = semantic_resolve_type(analyzer, func->return_type,
                                                                        func->return_type_length);
                                    if (!return_type ||
                                        vj::TypeView(return_type).kind() ==
                                            vj::TypeKindEnum::Error) {
                                        return_type = type_any(analyzer->type_ctx);
                                    }
                                }

                                if (!semantic_validate_operator_signature(
                                        analyzer, func, name_buffer, return_type,
                                        method->location)) {
                                    continue;
                                }

                                // Resolve parameter types
                                std::vector<Type*> param_types(func->param_count);

                                for (size_t j = 0; j < func->param_count; j++) {
                                    ASTParam const* param = &func->params[j];
                                    Type* param_type = type_any(analyzer->type_ctx);

                                    if (param->type_expr) {
                                        param_type = semantic_resolve_type_expr(
                                            analyzer, param->type_expr);
                                        if (!param_type ||
                                            vj::TypeView(param_type).kind() ==
                                                vj::TypeKindEnum::Error) {
                                            param_type = type_any(analyzer->type_ctx);
                                        }
                                    } else if (param->type_name && param->type_name_length > 0) {
                                        param_type = semantic_resolve_type(
                                            analyzer, param->type_name, param->type_name_length);
                                        if (!param_type ||
                                            vj::TypeView(param_type).kind() ==
                                                vj::TypeKindEnum::Error) {
                                            param_type = type_any(analyzer->type_ctx);
                                        }
                                    }

                                    param_types[j] = param_type;
                                }

#ifdef VJ_CPP_PRODUCT_EXECUTION
                                if (func->is_async) return_type = vj::semantic::type_task(analyzer->type_ctx, return_type);
#endif
                                // Create function type
                                Type* func_type =
                                    type_function(analyzer->type_ctx, param_types.data(),
                                                  param_types.size(),
                                                  return_type, func->is_variadic);
                                semantic_apply_param_arity(func_type, func->params,
                                                           func->param_count);
                                symbol_set_type(method_sym, func_type);
                                if (!type_struct_add_method(
                                        analyzer->type_ctx, method_set_owner_type,
                                        func->name, func->name_length, func_type)) {
                                    semantic_add_error_symbol(
                                        analyzer, SEMANTIC_ERR_TYPE_MISMATCH,
                                        SEMANTIC_SEVERITY_ERROR, name_buffer,
                                        "Cannot publish struct method signature",
                                        static_cast<uint32_t>(method->location.line),
                                        static_cast<uint32_t>(method->location.column));
                                }
                            }
                        }
                    }
                }
                if (entered_type_param_scope) {
                    semantic_exit_scope(analyzer);
                }
            }
            break;
        }

        case DECL_IMPL: {
            ASTImplDecl const* impl = &decl->as.impl;
            if (!impl->type_name || impl->type_name_length == 0) break;
            char owner_name[256];
            size_t const owner_length = impl->type_name_length < sizeof(owner_name) - 1
                                            ? impl->type_name_length
                                            : sizeof(owner_name) - 1;
            memcpy(owner_name, impl->type_name, owner_length);
            owner_name[owner_length] = '\0';
            Symbol const* owner_symbol = symbol_table_lookup(analyzer->symbol_table, owner_name);
            Type* owner_type = owner_symbol ? owner_symbol->type : nullptr;
            Type* const method_set_owner_type = owner_type ? type_resolve(owner_type) : nullptr;

            bool entered_impl_scope = false;
            if (impl->type_params && impl->type_param_count > 0) {
                semantic_enter_scope(analyzer, SCOPE_BLOCK, owner_name);
                entered_impl_scope = true;
                for (size_t i = 0; i < impl->type_param_count; i++) {
                    ASTTypeParam const* type_param = &impl->type_params[i];
                    if (!type_param->name || type_param->name_length == 0) continue;

                    char type_param_name[256];
                    size_t const type_param_length =
                        type_param->name_length < sizeof(type_param_name) - 1
                            ? type_param->name_length
                            : sizeof(type_param_name) - 1;
                    memcpy(type_param_name, type_param->name, type_param_length);
                    type_param_name[type_param_length] = '\0';

                    SourceLocation const type_param_location = source_location_create(
                        nullptr, (uint32_t)decl->location.line, (uint32_t)decl->location.column,
                        (uint32_t)decl->location.offset);
                    Symbol* type_param_symbol = symbol_table_define(
                        analyzer->symbol_table, type_param_name, SYMBOL_TYPE_PARAM,
                        SYMBOL_FLAG_NONE, type_param_location);
                    if (type_param_symbol) {
                        Type* type_variable = semantic_declaration_parameter_variable(analyzer,type_param);
                        if (type_variable) symbol_set_type(type_param_symbol, type_variable);
                    }
                }
            }

            SemanticParameterAssumptions impl_assumptions(analyzer);
            if (!impl_assumptions.add(impl->type_params,impl->type_param_count)) {
                if (entered_impl_scope) semantic_exit_scope(analyzer);
                return;
            }

            // Resolve the actual target syntax in the canonical impl scope.
            // Parameter order and subset selection belong to this application.
            if (impl->target_type) {
                owner_type = semantic_resolve_type_expr(analyzer, impl->target_type);
            }
            if (!owner_type || type_is_error(owner_type)) {
                semantic_add_error_symbol(analyzer, SEMANTIC_ERR_TYPE_MISMATCH,
                    SEMANTIC_SEVERITY_ERROR, owner_name, "Impl target type is invalid",
                    static_cast<uint32_t>(decl->location.line),
                    static_cast<uint32_t>(decl->location.column));
                if (entered_impl_scope) semantic_exit_scope(analyzer);
                break;
            }
            if (impl->interface_type) {
                semantic_resolve_type_expr(analyzer, impl->interface_type);
            }

            for (size_t i = 0; i < impl->method_count; i++) {
                ASTDecl const* method_decl = impl->methods[i];
                if (!method_decl || method_decl->type != DECL_FUNCTION) continue;
                ASTFuncDecl const* method = &method_decl->as.func;
                bool entered_method_scope = false;
                if (method->type_params && method->type_param_count > 0) {
                    semantic_enter_scope(analyzer, SCOPE_BLOCK, method->name);
                    entered_method_scope = true;
                    for (size_t type_index = 0; type_index < method->type_param_count;
                         type_index++) {
                        ASTTypeParam const* type_param = &method->type_params[type_index];
                        if (!type_param->name || type_param->name_length == 0) continue;

                        char type_param_name[256];
                        size_t const type_param_length =
                            type_param->name_length < sizeof(type_param_name) - 1
                                ? type_param->name_length
                                : sizeof(type_param_name) - 1;
                        memcpy(type_param_name, type_param->name, type_param_length);
                        type_param_name[type_param_length] = '\0';
                        SourceLocation const type_param_location =
                            source_location_create(nullptr, (uint32_t)method_decl->location.line,
                                                   (uint32_t)method_decl->location.column,
                                                   (uint32_t)method_decl->location.offset);
                        Symbol* type_param_symbol = symbol_table_define(
                            analyzer->symbol_table, type_param_name, SYMBOL_TYPE_PARAM,
                            SYMBOL_FLAG_NONE, type_param_location);
                        if (type_param_symbol) {
                            Type* type_variable = semantic_declaration_parameter_variable(analyzer,type_param);
                            if (type_variable) symbol_set_type(type_param_symbol, type_variable);
                        }
                    }
                }
                SemanticParameterAssumptions method_assumptions(analyzer);
                if (!method_assumptions.add(method->type_params,method->type_param_count)) {
                    if (entered_method_scope) semantic_exit_scope(analyzer);
                    return;
                }
                bool const explicit_self = method->param_count > 0 && (method->params != nullptr) &&
                                           (method->params[0].name != nullptr) &&
                                           method->params[0].name_length == 4 &&
                                           memcmp(method->params[0].name, "self", 4) == 0;
                if (method->param_count > 0 && !method->params) {
                    if (entered_method_scope) semantic_exit_scope(analyzer);
                    continue;
                }
                size_t const receiver_offset = explicit_self ? 0 : 1;
                size_t const param_count = method->param_count + receiver_offset;
                size_t const storage_count = param_count > 0 ? param_count : 1;
                std::vector<Type*> param_types(storage_count);
                if (receiver_offset) param_types[0] = owner_type ? owner_type : type_any(analyzer->type_ctx);
                for (size_t p = 0; p < method->param_count; p++) {
                    Type* param_type = method->params[p].type_expr
                        ? semantic_resolve_type_expr(analyzer, method->params[p].type_expr)
                        : nullptr;
                    param_types[p + receiver_offset] =
                        param_type &&
                            vj::TypeView(param_type).kind() != vj::TypeKindEnum::Error
                            ? param_type
                            : type_any(analyzer->type_ctx);
                }
                Type* return_type = method->return_type_expr
                    ? semantic_resolve_type_expr(analyzer, method->return_type_expr)
                    : type_void(analyzer->type_ctx);
                if (!return_type ||
                    vj::TypeView(return_type).kind() == vj::TypeKindEnum::Error) {
                    return_type = type_any(analyzer->type_ctx);
                }
                if (!semantic_validate_operator_signature(
                        analyzer, method, owner_name, return_type,
                        method_decl->location)) {
                    if (entered_method_scope) semantic_exit_scope(analyzer);
                    continue;
                }
                Type* method_type = type_function(analyzer->type_ctx, param_types.data(), param_count,
                                                  return_type, method->is_variadic);
                if (method->type_params && method->type_param_count > 0) {
                    size_t const type_param_count = method->type_param_count;
                    TypeParam* type_params = static_cast<TypeParam*>(
                        arena_alloc(analyzer->arena, type_param_count * sizeof(TypeParam)));
                    if (type_params) {
                        memset(type_params, 0, type_param_count * sizeof(TypeParam));
                        for (size_t type_index = 0; type_index < type_param_count; type_index++) {
                            ASTTypeParam const* ast_param = &method->type_params[type_index];
                            char* stable_name = static_cast<char*>(
                                arena_alloc(analyzer->type_ctx->arena,
                                            ast_param->name_length + 1));
                            if (!stable_name) continue;
                            memcpy(stable_name, ast_param->name, ast_param->name_length);
                            stable_name[ast_param->name_length] = '\0';
                            type_params[type_index].name = stable_name;
                            type_params[type_index].name_length = ast_param->name_length;
                            if (ast_param->constraint) {
                                type_params[type_index].constraint =
                                    semantic_resolve_type_expr(analyzer, ast_param->constraint);
                            }
                            if (ast_param->default_type) {
                                type_params[type_index].default_type =
                                    semantic_resolve_type_expr(analyzer, ast_param->default_type);
                            }
                        }
                        auto* method_data = const_cast<TypeFunction*>(
                            vj::TypeView(method_type).as_function());
                        if (!method_data) {
                            if (entered_method_scope) semantic_exit_scope(analyzer);
                            continue;
                        }
                        method_data->type_params = type_params;
                        method_data->type_param_count = type_param_count;
                        method_type->flags |= TYPE_FLAG_GENERIC;
                        std::vector<Type*> variables;
                        variables.reserve(type_param_count);
                        for (size_t index = 0; index < type_param_count; ++index)
                            variables.push_back(analyzer->declarations.parameter_variable(&method->type_params[index]));
                        if (!vj::semantic::bind_function_parameter_variables(*analyzer->type_ctx,
                                *method_type, variables)) {
                            semantic_add_error(analyzer, SEMANTIC_ERR_INTERNAL, SEMANTIC_SEVERITY_ERROR,
                                "Cannot publish generic method parameter identities",
                                (uint32_t)method_decl->location.line, (uint32_t)method_decl->location.column);
                            if (entered_method_scope) semantic_exit_scope(analyzer);
                            return;
                        }
                        semantic_validate_type_param_defaults(
                            analyzer, type_params, type_param_count, method_decl->location);
                    }
                }
                size_t source_min_arity = 0;
                while (source_min_arity < method->param_count &&
                       !method->params[source_min_arity].default_expr &&
                       !method->params[source_min_arity].is_variadic) {
                    source_min_arity++;
                }
                type_function_set_min_arity(method_type,
                                            source_min_arity + receiver_offset);
                char qualified_name[512];
                int const written = snprintf(qualified_name, sizeof(qualified_name), "%s::%.*s",
                                             owner_name, (int)method->name_length, method->name);
                if (written > 0 && (size_t)written < sizeof(qualified_name)) {
                    Symbol* method_symbol =
                        symbol_table_lookup(analyzer->symbol_table, qualified_name);
                    while (method_symbol && method_symbol->declaration != method_decl) {
                        method_symbol = method_symbol->overload_next;
                    }
                    if (method_symbol) symbol_set_type(method_symbol, method_type);
                    if (!method_set_owner_type ||
                        !type_struct_add_method(analyzer->type_ctx, method_set_owner_type,
                                                method->name, method->name_length,
                                                method_type)) {
                        semantic_add_error_symbol(
                            analyzer, SEMANTIC_ERR_TYPE_MISMATCH,
                            SEMANTIC_SEVERITY_ERROR, owner_name,
                            "Cannot publish impl method signature",
                            static_cast<uint32_t>(method_decl->location.line),
                            static_cast<uint32_t>(method_decl->location.column));
                    }
                }
                if (entered_method_scope) semantic_exit_scope(analyzer);
            }
            if (entered_impl_scope) {
                semantic_exit_scope(analyzer);
            }
            break;
        }

        case DECL_MACRO: {
            // Macro declarations don't need type resolution
            break;
        }

        case DECL_INTERFACE: {
            // Resolve interface method and field types
            ASTInterfaceDecl const* interface_decl = &decl->as.interface_decl;
            if (interface_decl && interface_decl->name && interface_decl->name_length > 0) {
                // Create null-terminated name for scope
                char name_buffer[256];
                size_t const copy_len = interface_decl->name_length < sizeof(name_buffer) - 1
                                            ? interface_decl->name_length
                                            : sizeof(name_buffer) - 1;
                memcpy(name_buffer, interface_decl->name, copy_len);
                name_buffer[copy_len] = '\0';

                // For generic interfaces, enter a scope and define type parameters
                bool entered_scope = false;
                if (interface_decl->type_params && interface_decl->type_param_count > 0) {
                    semantic_enter_scope(analyzer, SCOPE_BLOCK, name_buffer);
                    entered_scope = true;

                    // Define type parameter symbols (e.g., T, U, K, V)
                    for (size_t i = 0; i < interface_decl->type_param_count; i++) {
                        ASTTypeParam const* tp = &interface_decl->type_params[i];
                        if (tp->name && tp->name_length > 0) {
                            char param_name[64];
                            size_t const param_len = tp->name_length < sizeof(param_name) - 1
                                                         ? tp->name_length
                                                         : sizeof(param_name) - 1;
                            memcpy(param_name, tp->name, param_len);
                            param_name[param_len] = '\0';

                            SourceLocation const tp_loc = source_location_create(
                                nullptr, (uint32_t)decl->location.line,
                                (uint32_t)decl->location.column, (uint32_t)decl->location.offset);
                            Symbol* tp_sym =
                                symbol_table_define(analyzer->symbol_table, param_name,
                                                    SYMBOL_TYPE_PARAM, SYMBOL_FLAG_NONE, tp_loc);
                            if (tp_sym) {
                                Type* type_var = semantic_declaration_parameter_variable(analyzer,tp);
                                if (type_var) {
                                    tp_sym->type = type_var;
                                }
                            }
                        }
                    }
                }

                // Verify base interfaces exist
                for (size_t i = 0; i < interface_decl->base_count; i++) {
                    ASTTypeExpr const* base = interface_decl->base_interfaces[i];
                    if (base && base->kind == AST_TYPE_NAMED) {
                        char type_buffer[256];
                        size_t const type_len = base->as.named.length < sizeof(type_buffer) - 1
                                                    ? base->as.named.length
                                                    : sizeof(type_buffer) - 1;
                        memcpy(type_buffer, base->as.named.name, type_len);
                        type_buffer[type_len] = '\0';

                        Symbol const* base_sym =
                            symbol_table_lookup(analyzer->symbol_table, type_buffer);
                        if (!base_sym) {
                            semantic_add_error_symbol(
                                analyzer, SEMANTIC_ERR_UNDEFINED_TYPE, SEMANTIC_SEVERITY_ERROR,
                                type_buffer, "Base interface not found",
                                (uint32_t)decl->location.line, (uint32_t)decl->location.column);
                        }
                    }
                }

                // Resolve method parameter and return types
                for (size_t i = 0; i < interface_decl->method_count; i++) {
                    ASTInterfaceMethod const* method = &interface_decl->methods[i];

                    // Resolve parameter types
                    for (size_t j = 0; j < method->param_count; j++) {
                        ASTParam const* param = &method->params[j];
                        if (param->type_expr) {
                            // Resolve type expression (basic support for named types)
                            if (param->type_expr->kind == AST_TYPE_NAMED) {
                                char type_buffer[256];
                                size_t const type_len =
                                    param->type_expr->as.named.length < sizeof(type_buffer) - 1
                                        ? param->type_expr->as.named.length
                                        : sizeof(type_buffer) - 1;
                                memcpy(type_buffer, param->type_expr->as.named.name, type_len);
                                type_buffer[type_len] = '\0';

                                Type const* param_type =
                                    semantic_resolve_type(analyzer, type_buffer, type_len);
                                if (!param_type ||
                                    vj::TypeView(param_type).kind() == vj::TypeKindEnum::Error) {
                                    semantic_add_error_symbol(
                                        analyzer, SEMANTIC_ERR_UNDEFINED_TYPE,
                                        SEMANTIC_SEVERITY_ERROR, type_buffer,
                                        "Undefined parameter type in interface method",
                                        (uint32_t)decl->location.line,
                                        (uint32_t)decl->location.column);
                                }
                            }
                        }
                    }

                    // Resolve return type
                    if (method->return_type) {
                        if (method->return_type->kind == AST_TYPE_NAMED) {
                            char type_buffer[256];
                            size_t const type_len =
                                method->return_type->as.named.length < sizeof(type_buffer) - 1
                                    ? method->return_type->as.named.length
                                    : sizeof(type_buffer) - 1;
                            memcpy(type_buffer, method->return_type->as.named.name, type_len);
                            type_buffer[type_len] = '\0';

                            Type const* return_type =
                                semantic_resolve_type(analyzer, type_buffer, type_len);
                            if (!return_type ||
                                vj::TypeView(return_type).kind() == vj::TypeKindEnum::Error) {
                                semantic_add_error_symbol(
                                    analyzer, SEMANTIC_ERR_UNDEFINED_TYPE, SEMANTIC_SEVERITY_ERROR,
                                    type_buffer, "Undefined return type in interface method",
                                    (uint32_t)decl->location.line, (uint32_t)decl->location.column);
                            }
                        }
                    }
                }

                // Resolve field types
                for (size_t i = 0; i < interface_decl->field_count; i++) {
                    ASTInterfaceField const* field = &interface_decl->fields[i];
                    if (field->type) {
                        if (field->type->kind == AST_TYPE_NAMED) {
                            char type_buffer[256];
                            size_t const type_len =
                                field->type->as.named.length < sizeof(type_buffer) - 1
                                    ? field->type->as.named.length
                                    : sizeof(type_buffer) - 1;
                            memcpy(type_buffer, field->type->as.named.name, type_len);
                            type_buffer[type_len] = '\0';

                            Type const* field_type =
                                semantic_resolve_type(analyzer, type_buffer, type_len);
                            if (!field_type ||
                                vj::TypeView(field_type).kind() == vj::TypeKindEnum::Error) {
                                char error_message[320];
                                snprintf(error_message, sizeof(error_message),
                                         "Undefined field type in interface: %s", type_buffer);
                                semantic_add_error_symbol(
                                    analyzer, SEMANTIC_ERR_UNDEFINED_TYPE, SEMANTIC_SEVERITY_ERROR,
                                    type_buffer, error_message,
                                    (uint32_t)decl->location.line, (uint32_t)decl->location.column);
                            }
                        }
                    }
                }

                // Publish resolved generic constraints/defaults before later declarations can
                // instantiate this interface during the same signature-resolution pass.
                Symbol const* interface_symbol =
                    symbol_table_lookup(analyzer->symbol_table, name_buffer);
                Type* interface_type = interface_symbol ? interface_symbol->type : nullptr;
                TypeInterface* interface_info =
                    interface_type ? vj::TypeView(interface_type).mutable_interface() : nullptr;
                if (interface_info) {

                    // Preserve the declaration-order inheritance graph in the semantic type.
                    // The metadata emitter can only expose parent edges that survive this
                    // compiler-owned construction step.
                    semantic_attach_interface_bases(analyzer, interface_decl, interface_type);

                    if (interface_decl->method_count > 0 && interface_decl->methods) {
                        TypeInterfaceMethod* methods = static_cast<TypeInterfaceMethod*>(
                            arena_alloc(analyzer->arena,
                                        interface_decl->method_count * sizeof(TypeInterfaceMethod)));
                        if (methods) {
                            memset(methods, 0,
                                   interface_decl->method_count * sizeof(TypeInterfaceMethod));
                            for (size_t i = 0; i < interface_decl->method_count; ++i) {
                                ASTInterfaceMethod const* ast_method = &interface_decl->methods[i];
                                TypeInterfaceMethod* method = &methods[i];
                                method->name = ast_method->name;
                                method->name_length = ast_method->name_length;
                                method->is_static = ast_method->is_static;
                                method->param_count = ast_method->param_count;
                                method->is_variadic = ast_method->param_count > 0 &&
                                    ast_method->params[ast_method->param_count - 1].is_variadic;
                                if (ast_method->param_count > 0 && ast_method->params) {
                                    method->param_types = static_cast<Type**>(arena_alloc(
                                        analyzer->arena,
                                        ast_method->param_count * sizeof(Type*)));
                                    if (!method->param_types) {
                                        continue;
                                    }
                                    for (size_t j = 0; j < ast_method->param_count; ++j) {
                                        ASTParam const* param = &ast_method->params[j];
                                        Type* param_type = param->type_expr
                                            ? semantic_resolve_type_expr(analyzer, param->type_expr)
                                            : nullptr;
                                        method->param_types[j] =
                                            param_type &&
                                                    vj::TypeView(param_type).kind() !=
                                                        vj::TypeKindEnum::Error
                                                ? param_type
                                                : type_any(analyzer->type_ctx);
                                    }
                                }
                                method->return_type = ast_method->return_type
                                    ? semantic_resolve_type_expr(analyzer, ast_method->return_type)
                                    : type_void(analyzer->type_ctx);
                                if (!method->return_type ||
                                    vj::TypeView(method->return_type).kind() ==
                                        vj::TypeKindEnum::Error) {
                                    method->return_type = type_any(analyzer->type_ctx);
                                }
                            }
                            interface_info->methods = methods;
                            interface_info->method_count = interface_decl->method_count;
                        }
                    }

                    if (interface_decl->field_count > 0 && interface_decl->fields) {
                        TypeInterfaceField* fields = static_cast<TypeInterfaceField*>(
                            arena_alloc(analyzer->arena,
                                        interface_decl->field_count * sizeof(TypeInterfaceField)));
                        if (fields) {
                            memset(fields, 0,
                                   interface_decl->field_count * sizeof(TypeInterfaceField));
                            for (size_t i = 0; i < interface_decl->field_count; ++i) {
                                ASTInterfaceField const* ast_field = &interface_decl->fields[i];
                                fields[i].name = ast_field->name;
                                fields[i].name_length = ast_field->name_length;
                                fields[i].is_readonly = ast_field->is_readonly;
                                fields[i].type = ast_field->type
                                    ? semantic_resolve_type_expr(analyzer, ast_field->type)
                                    : type_any(analyzer->type_ctx);
                                if (!fields[i].type ||
                                    vj::TypeView(fields[i].type).kind() ==
                                        vj::TypeKindEnum::Error) {
                                    fields[i].type = type_any(analyzer->type_ctx);
                                }
                            }
                            interface_info->fields = fields;
                            interface_info->field_count = interface_decl->field_count;
                        }
                    }

                    if (interface_info && interface_decl->type_params &&
                        interface_info->type_params) {
                    for (size_t i = 0; i < interface_decl->type_param_count; ++i) {
                        ASTTypeParam const* ast_param = &interface_decl->type_params[i];
                        TypeParam* type_param = &interface_info->type_params[i];
                        if (ast_param->constraint) {
                            Type* constraint =
                                semantic_resolve_type_expr(analyzer, ast_param->constraint);
                            if (constraint &&
                                vj::TypeView(constraint).kind() != vj::TypeKindEnum::Error) {
                                type_param->constraint = constraint;
                            }
                        }
                        if (ast_param->default_type) {
                            Type* default_type =
                                semantic_resolve_type_expr(analyzer, ast_param->default_type);
                            if (default_type &&
                                vj::TypeView(default_type).kind() != vj::TypeKindEnum::Error) {
                                type_param->default_type = default_type;
                            }
                        }
                    }
                    semantic_validate_type_param_defaults(
                        analyzer, interface_info->type_params, interface_info->type_param_count,
                        decl->location);
                }
                }

                // Exit scope if we entered one for type parameters
                if (entered_scope) {
                    semantic_exit_scope(analyzer);
                }
            }
            break;
        }

        case DECL_TYPE_ALIAS: {
            // Resolve the aliased type
            ASTTypeAliasDecl const* alias_decl = &decl->as.type_alias;
            if (alias_decl && alias_decl->name && alias_decl->name_length > 0) {
                // Look up the symbol we created in Pass 1
                char name_buffer[256];
                size_t const copy_len = alias_decl->name_length < sizeof(name_buffer) - 1
                                            ? alias_decl->name_length
                                            : sizeof(name_buffer) - 1;
                memcpy(name_buffer, alias_decl->name, copy_len);
                name_buffer[copy_len] = '\0';

                Symbol const* sym = symbol_table_lookup(analyzer->symbol_table, name_buffer);
                if (!sym) {
                    // Should have been created in Pass 1
                    break;
                }

                // For generic type aliases, enter a scope and define type parameters
                bool entered_scope = false;
                if (alias_decl->type_params && alias_decl->type_param_count > 0) {
                    semantic_enter_scope(analyzer, SCOPE_BLOCK, name_buffer);
                    entered_scope = true;

                    // Define type parameter symbols
                    for (size_t i = 0; i < alias_decl->type_param_count; i++) {
                        ASTTypeParam const* tp = &alias_decl->type_params[i];
                        if (tp->name && tp->name_length > 0) {
                            char param_name[64];
                            size_t const param_len = tp->name_length < sizeof(param_name) - 1
                                                         ? tp->name_length
                                                         : sizeof(param_name) - 1;
                            memcpy(param_name, tp->name, param_len);
                            param_name[param_len] = '\0';

                            SourceLocation const tp_loc = source_location_create(
                                nullptr, (uint32_t)decl->location.line,
                                (uint32_t)decl->location.column, (uint32_t)decl->location.offset);
                            Symbol* tp_sym =
                                symbol_table_define(analyzer->symbol_table, param_name,
                                                    SYMBOL_TYPE_PARAM, SYMBOL_FLAG_NONE, tp_loc);
                            if (tp_sym) {
                                Type* type_var = semantic_declaration_parameter_variable(analyzer,tp);
                                if (type_var) {
                                    tp_sym->type = type_var;
                                }
                            }
                        }
                    }
                }

                // Resolve the aliased type from the type expression
                Type* alias_type = sym->type;
                auto* alias_data = alias_type
                                       ? const_cast<TypeAlias*>(
                                             vj::TypeView(alias_type).as_alias())
                                       : nullptr;
                if (alias_data && alias_data->type_params && alias_decl->type_params) {
                    for (size_t i = 0; i < alias_decl->type_param_count; i++) {
                        TypeParam* type_param = &alias_data->type_params[i];
                        ASTTypeParam const* ast_param = &alias_decl->type_params[i];
                        if (ast_param->constraint) {
                            Type* constraint = semantic_resolve_type_expr(
                                analyzer, ast_param->constraint);
                            if (constraint &&
                                vj::TypeView(constraint).kind() != vj::TypeKindEnum::Error) {
                                type_param->constraint = constraint;
                            }
                        }
                        if (ast_param->default_type) {
                            Type* default_type = semantic_resolve_type_expr(
                                analyzer, ast_param->default_type);
                            if (default_type &&
                                vj::TypeView(default_type).kind() != vj::TypeKindEnum::Error) {
                                type_param->default_type = default_type;
                            }
                        }
                    }
                    semantic_validate_type_param_defaults(
                        analyzer, alias_data->type_params, alias_data->type_param_count,
                        decl->location);
                }

                if (alias_decl->aliased_type) {
                    Type* resolved_type =
                        semantic_resolve_type_expr(analyzer, alias_decl->aliased_type);
                    if (resolved_type &&
                        vj::TypeView(resolved_type).kind() != vj::TypeKindEnum::Error) {
                        // Update the type alias with the resolved aliased type
                        if (alias_data) {
                            alias_data->aliased_type = resolved_type;
                            alias_data->is_resolved = true;
                        }
                    } else {
                        // Get a string representation of the type for error
                        char type_buffer[256];
                        type_buffer[0] = '\0';
                        if (alias_decl->aliased_type->kind == AST_TYPE_NAMED) {
                            size_t const type_len =
                                alias_decl->aliased_type->as.named.length < sizeof(type_buffer) - 1
                                    ? alias_decl->aliased_type->as.named.length
                                    : sizeof(type_buffer) - 1;
                            memcpy(type_buffer, alias_decl->aliased_type->as.named.name, type_len);
                            type_buffer[type_len] = '\0';
                        }
                        semantic_add_error_symbol(
                            analyzer, SEMANTIC_ERR_UNDEFINED_TYPE, SEMANTIC_SEVERITY_ERROR,
                            type_buffer[0] ? type_buffer : "<unknown>",
                            "Cannot resolve aliased type", (uint32_t)decl->location.line,
                            (uint32_t)decl->location.column);
                    }
                }

                // Exit the type parameter scope if we entered one
                if (entered_scope) {
                    semantic_exit_scope(analyzer);
                }
            }
            break;
        }

        case DECL_EXPORT: {
            // Unwrap export declarations and process the inner declaration
            VJExportDecl const* export_decl = decl->as.export_decl;
            if (export_decl && export_decl->kind == EXPORT_DECLARATION &&
                export_decl->as.decl.declaration) {
                // Recursively resolve the inner declaration
                semantic_resolve_decl(analyzer, export_decl->as.decl.declaration, signatures_only);
            }
            break;
        }

        default:
            // Skip other declaration types
            break;
    }
}

// ============================================================================
// Pattern Coverage Tracking (for unreachable pattern detection)
// ============================================================================

static void semantic_define_pattern_binding_recursive(SemanticAnalyzer* analyzer,
                                                      const ASTPattern* pattern,
                                                      Type* binding_type) {
    if (!analyzer || !pattern || !analyzer->symbol_table) {
        return;
    }

    switch (pattern->kind) {
        case PATTERN_IDENTIFIER: {
            const char* name = pattern->as.identifier.name;
            const size_t source_len = pattern->as.identifier.name_length;
            if (!name || source_len == 0) {
                return;
            }
            char buffer[256];
            const size_t len = source_len < sizeof(buffer) - 1
                                   ? source_len
                                   : sizeof(buffer) - 1;
            memcpy(buffer, name, len);
            buffer[len] = '\0';
            SourceLocation const loc = source_location_create(
                nullptr, (uint32_t)pattern->location.line, (uint32_t)pattern->location.column, 0);
            uint32_t flags = SYMBOL_FLAG_INITIALIZED;
            if (pattern->as.identifier.is_mutable) {
                flags |= SYMBOL_FLAG_MUTABLE;
            }
            Symbol* symbol = symbol_table_define(analyzer->symbol_table, buffer,
                                                  SYMBOL_VARIABLE, flags, loc);
            if (symbol) {
                symbol_set_type(symbol, binding_type ? binding_type
                                                       : type_unknown(analyzer->type_ctx));
            }
            return;
        }

        case PATTERN_ARRAY:
        case PATTERN_TUPLE: {
            Type* element_type = type_unknown(analyzer->type_ctx);
            Type const* resolved = type_resolve(binding_type);
            if (resolved && type_is_array(resolved)) {
                element_type = type_array_element(resolved);
            }
            for (size_t i = 0; i < pattern->as.array.element_count; i++) {
                semantic_define_pattern_binding_recursive(
                    analyzer, pattern->as.array.elements[i], element_type);
            }
            if (pattern->as.array.rest) {
                semantic_define_pattern_binding_recursive(
                    analyzer, pattern->as.array.rest, binding_type);
            }
            return;
        }

        case PATTERN_STRUCT: {
            Type const* resolved = type_resolve(binding_type);
            for (size_t i = 0; i < pattern->as.struct_pattern.field_count; i++) {
                const ASTPatternField* field = &pattern->as.struct_pattern.fields[i];
                Type* field_type = type_unknown(analyzer->type_ctx);
                if (resolved && type_is_struct(resolved)) {
                    const TypeField* type_field = type_struct_find_field(
                        resolved, field->name, field->name_length);
                    if (type_field) {
                        field_type = type_field->type;
                    }
                }
                ASTPattern shorthand = {};
                const ASTPattern* child = field->pattern;
                if (!child) {
                    shorthand.kind = PATTERN_IDENTIFIER;
                    shorthand.location = pattern->location;
                    shorthand.as.identifier.name = field->name;
                    shorthand.as.identifier.name_length = field->name_length;
                    child = &shorthand;
                }
                semantic_define_pattern_binding_recursive(analyzer, child, field_type);
            }
            if (pattern->as.struct_pattern.rest) {
                semantic_define_pattern_binding_recursive(
                    analyzer, pattern->as.struct_pattern.rest, binding_type);
            }
            return;
        }

        case PATTERN_VARIANT:
            semantic_define_pattern_binding_recursive(analyzer, pattern->as.variant.inner,
                                                      type_unknown(analyzer->type_ctx));
            return;
        case PATTERN_GUARD:
            semantic_define_pattern_binding_recursive(analyzer, pattern->as.guard.pattern,
                                                      binding_type);
            return;
        case PATTERN_OR:
            // An OR pattern introduces one logical binding scope.  Defining
            // every alternative in the same symbol table creates duplicate
            // symbols for valid patterns such as `left | left`.
            if (pattern->as.or_pattern.pattern_count > 0) {
                semantic_define_pattern_binding_recursive(
                    analyzer, pattern->as.or_pattern.patterns[0], binding_type);
            }
            return;
        case PATTERN_WILDCARD:
        case PATTERN_LITERAL:
        case PATTERN_RANGE:
            return;
    }
}

static void semantic_define_pattern_bindings(SemanticAnalyzer* analyzer,
                                             const ASTPattern* pattern, Type* binding_type) {
    semantic_define_pattern_binding_recursive(analyzer, pattern, binding_type);
}

static Type* semantic_for_in_binding_type(SemanticAnalyzer* analyzer,
                                          const ASTForInStmt* for_in) {
    if (!analyzer || !analyzer->type_ctx || !for_in) {
        return nullptr;
    }
    if (for_in->range_end) {
        return type_int(analyzer->type_ctx);
    }
    if (!for_in->iterable || for_in->iterable->type != EXPR_IDENTIFIER) {
        return type_any(analyzer->type_ctx);
    }

    const char* identifier_name = for_in->iterable->as.identifier.name;
    const size_t identifier_length = for_in->iterable->as.identifier.length;
    if (!identifier_name || identifier_length == 0 || identifier_length >= 256) {
        return type_any(analyzer->type_ctx);
    }
    char name[256];
    memcpy(name, identifier_name, identifier_length);
    name[identifier_length] = '\0';
    Symbol const* symbol = symbol_table_lookup(analyzer->symbol_table, name);
    Type const* iterable_type = symbol ? type_resolve(symbol->type) : nullptr;
    if (iterable_type && vj::TypeView(iterable_type).as_array()) {
        return type_array_element(iterable_type);
    }
    return type_any(analyzer->type_ctx);
}

// ============================================================================
// Expression Type Resolution Helpers
// ============================================================================

static void semantic_resolve_expr_types(SemanticAnalyzer* analyzer, ASTExpr* expr) { // NOLINT(readability-function-size): expression type resolution is one recursive AST-kind pass.
    if (!analyzer || !expr) {
        return;
    }

    switch (expr->type) {
        case EXPR_CALL: {
            // Resolve types in function call arguments
            ASTCallExpr const* call = &expr->as.call;
            if (call->callee) {
                semantic_resolve_expr_types(analyzer, call->callee);
            }

            // Try to determine the callee's function type for context-based lambda analysis
            Type const* callee_type = nullptr;
            if (call->callee && call->callee->type == EXPR_IDENTIFIER) {
                const char* callee_name = call->callee->as.identifier.name;
                size_t const callee_len = call->callee->as.identifier.length;

                // Create null-terminated name for lookup
                char name_buffer[512];
                if (callee_len > 0 && callee_len < sizeof(name_buffer) - 1) {
                    memcpy(name_buffer, callee_name, callee_len);
                    name_buffer[callee_len] = '\0';

                    Symbol const* sym = symbol_table_lookup(analyzer->symbol_table, name_buffer);
                    if (sym && sym->type && !type_is_error(sym->type)) {
                        Type const* resolved = type_resolve(sym->type);
                        // Accept any symbol with TYPE_FUNCTION as callable
                        // (SYMBOL_FUNCTION or SYMBOL_VARIABLE with function type)
                        if (resolved && vj::TypeView(resolved).as_function()) {
                            callee_type = resolved;
                        }
                    }
                }
            }
            // Handle direct lambda invocation: ((x) => expr)(args)
            else if (call->callee && call->callee->type == EXPR_LAMBDA) {
                ASTLambdaExpr const* lambda = &call->callee->as.lambda;
                if (lambda->inferred_type &&
                    vj::TypeView(lambda->inferred_type).as_function()) {
                    callee_type = lambda->inferred_type;
                }
            }
            // Handle grouped lambda invocation: ((x) => expr)(args)
            else if (call->callee && call->callee->type == EXPR_GROUPING) {
                ASTExpr const* inner = call->callee->as.grouping.expr;
                if (inner && inner->type == EXPR_LAMBDA) {
                    ASTLambdaExpr const* lambda = &inner->as.lambda;
                    if (lambda->inferred_type &&
                        vj::TypeView(lambda->inferred_type).as_function()) {
                        callee_type = lambda->inferred_type;
                    }
                }
            }

            // Analyze arguments, passing expected types for lambdas
            for (size_t i = 0; i < call->arg_count; i++) {
                if (call->arguments[i]) {
                    // If this is a lambda and we have param type info, analyze with context
                    auto const* function_type = callee_type
                                                    ? vj::TypeView(callee_type).as_function()
                                                    : nullptr;
                    if (call->arguments[i]->type == EXPR_LAMBDA && callee_type &&
                        function_type->param_types && i < function_type->param_count) {
                        Type* param_type = function_type->param_types[i];
                        // param_type should be the expected function type for the lambda
                        // e.g., if apply takes func(i32) -> i32, then param_type is already that type
                        if (param_type && !type_is_error(param_type) &&
                            vj::TypeView(param_type).as_function()) {
                            // Pass the function type directly as expected type
                            semantic_analyze_lambda(analyzer, call->arguments[i], param_type);
                        } else {
                            semantic_resolve_expr_types(analyzer, call->arguments[i]);
                        }
                    } else {
                        semantic_resolve_expr_types(analyzer, call->arguments[i]);
                    }
                }
            }
            break;
        }

        case EXPR_BINARY: {
            // Resolve types in binary operations
            ASTBinaryExpr const* binary = &expr->as.binary;
            if (binary->left) {
                semantic_resolve_expr_types(analyzer, binary->left);
            }
            if (binary->right) {
                semantic_resolve_expr_types(analyzer, binary->right);
            }
            break;
        }

        case EXPR_UNARY: {
            // Resolve types in unary operations
            ASTUnaryExpr const* unary = &expr->as.unary;
            if (unary->operand) {
                semantic_resolve_expr_types(analyzer, unary->operand);
            }
            break;
        }

        case EXPR_TERNARY: {
            // Resolve types in ternary operations
            ASTTernaryExpr const* ternary = &expr->as.ternary;
            if (ternary->condition) {
                semantic_resolve_expr_types(analyzer, ternary->condition);
            }
            if (ternary->then_expr) {
                semantic_resolve_expr_types(analyzer, ternary->then_expr);
            }
            if (ternary->else_expr) {
                semantic_resolve_expr_types(analyzer, ternary->else_expr);
            }
            break;
        }

        case EXPR_ARRAY: {
            // Resolve types in array literal elements
            ASTArrayLit const* array = &expr->as.array;
            for (size_t i = 0; i < array->count; i++) {
                if (array->elements[i]) {
                    semantic_resolve_expr_types(analyzer, array->elements[i]);
                }
            }
            break;
        }

        case EXPR_INDEX: {
            // Resolve types in array/string indexing
            ASTIndexExpr const* index = &expr->as.index;
            if (index->array) {
                semantic_resolve_expr_types(analyzer, index->array);
            }
            if (index->index) {
                semantic_resolve_expr_types(analyzer, index->index);
            }
            break;
        }

        case EXPR_MEMBER: {
            // Resolve types in member access
            ASTMemberExpr const* member = &expr->as.member;
            if (member->object) {
                semantic_resolve_expr_types(analyzer, member->object);
            }
            break;
        }

        case EXPR_SCOPE_ACCESS: {
            // Resolve types in scope access (::)
            ASTScopeExpr const* scope = &expr->as.scope;
            if (scope->object) {
                semantic_resolve_expr_types(analyzer, scope->object);
            }
            break;
        }

        case EXPR_ASSIGNMENT: {
            // Resolve types in assignment
            ASTAssignExpr const* assign = &expr->as.assign;
            if (assign->target) {
                semantic_resolve_expr_types(analyzer, assign->target);
            }
            if (assign->value) {
                semantic_resolve_expr_types(analyzer, assign->value);
            }
            break;
        }

        case EXPR_GROUPING: {
            // Resolve types in grouped expression
            ASTGroupingExpr const* grouping = &expr->as.grouping;
            if (grouping->expr) {
                semantic_resolve_expr_types(analyzer, grouping->expr);
            }
            break;
        }

        case EXPR_LAMBDA: {
            // Check if this lambda was already analyzed with context (e.g., from variable declaration)
            // If so, skip re-analysis to preserve inferred parameter types
            ASTLambdaExpr const* lambda = &expr->as.lambda;
            if (lambda->inferred_type && !type_is_error(lambda->inferred_type)) {
                // Already analyzed with context - don't overwrite
                break;
            }
            // Use the full lambda analysis which properly enters scope,
            // defines parameters, and analyzes the body
            semantic_analyze_lambda(analyzer, expr, nullptr);
            break;
        }

        case EXPR_STRUCT: {
            // Resolve types in struct literal fields
            ASTStructLit const* struct_lit = &expr->as.struct_lit;
            for (size_t i = 0; i < struct_lit->field_count; i++) {
                if (struct_lit->fields[i].value) {
                    semantic_resolve_expr_types(analyzer, struct_lit->fields[i].value);
                }
            }
            break;
        }

        case EXPR_INTERPOLATED: {
            // Resolve types in interpolated string expressions
            ASTInterpolatedStr const* interp = &expr->as.interpolated;
            for (size_t i = 0; i < interp->part_count; i++) {
                if (!interp->parts[i].is_literal && interp->parts[i].as.expr) {
                    semantic_resolve_expr_types(analyzer, interp->parts[i].as.expr);
                }
            }
            break;
        }

        case EXPR_MATCH: {
            // Resolve types in match expression
            ASTMatchExpr const* match = &expr->as.match;
            if (match->subject) {
                semantic_resolve_expr_types(analyzer, match->subject);
            }

            // Unreachable pattern detection + exhaustiveness checking
            PatternCoverageSet coverage{};

            for (size_t i = 0; i < match->arm_count; i++) {
                ASTPattern const* pattern = match->arms[i].pattern;
                if (!pattern) {
                    continue;
                }

                if (!pattern_bindings_are_consistent(pattern)) {
                    semantic_add_error(
                        analyzer, SEMANTIC_ERR_INVALID_OPERATION, SEMANTIC_SEVERITY_ERROR,
                        "Every OR-pattern alternative must bind the same names with the same mutability",
                        pattern->location.line, pattern->location.column);
                }
                const ASTPattern* duplicate_pattern = nullptr;
                bool has_duplicate_bindings = false;
                if (pattern->kind == PATTERN_OR) {
                    for (size_t alternative = 0;
                         alternative < pattern->as.or_pattern.pattern_count; ++alternative) {
                        if (ast_pattern_has_duplicate_bindings(
                                pattern->as.or_pattern.patterns[alternative],
                                &duplicate_pattern)) {
                            has_duplicate_bindings = true;
                            break;
                        }
                    }
                } else {
                    has_duplicate_bindings =
                        ast_pattern_has_duplicate_bindings(pattern, &duplicate_pattern);
                }
                if (has_duplicate_bindings) {
                    semantic_add_error(
                        analyzer, SEMANTIC_ERR_INVALID_OPERATION, SEMANTIC_SEVERITY_ERROR,
                        "Duplicate binding name in match pattern",
                        duplicate_pattern ? duplicate_pattern->location.line
                                          : pattern->location.line,
                        duplicate_pattern ? duplicate_pattern->location.column
                                          : pattern->location.column);
                }

                // Check unreachable BEFORE adding to coverage
                PatternCoverage const cov = check_pattern_covered(&coverage, pattern);
                if (cov == PatternCoverage::Full) {
                    char msg[256];
                    snprintf(msg, sizeof(msg), "Unreachable pattern in match arm %zu", i + 1);
                    semantic_add_error(analyzer, SEMANTIC_ERR_INVALID_OPERATION,
                                       SEMANTIC_SEVERITY_WARNING, msg, pattern->location.line,
                                       pattern->location.column);
                }

                // Add this pattern to coverage
                coverage_add(&coverage, pattern);
            }

            // Exhaustiveness check with specific enum variant detection
            if (!coverage.has_catch_all && match->arm_count > 0) {
                // Try to resolve the match subject to an enum type
                ASTEnumDecl const* enum_decl = nullptr;
                char enum_name_buf[256];
                enum_name_buf[0] = '\0';

                if (match->subject && match->subject->type == EXPR_IDENTIFIER) {
                    // Look up the identifier in the symbol table
                    const char* id_name = match->subject->as.identifier.name;
                    size_t const id_len = match->subject->as.identifier.length;
                    if (id_name && id_len > 0) {
                        char id_buf[256];
                        size_t const copy =
                            id_len < sizeof(id_buf) - 1 ? id_len : sizeof(id_buf) - 1;
                        memcpy(id_buf, id_name, copy);
                        id_buf[copy] = '\0';

                        Symbol const* var_sym = symbol_table_lookup(analyzer->symbol_table, id_buf);
                        auto const* var_struct =
                            var_sym && var_sym->type
                                ? vj::TypeView(type_resolve(var_sym->type)).as_struct()
                                : nullptr;
                        if (var_struct) {
                            // Check if this struct type is actually an enum
                            const char* type_name = var_struct->name;
                            size_t const type_name_len = var_struct->name_length;
                            if (type_name && type_name_len > 0) {
                                size_t const tl = type_name_len < sizeof(enum_name_buf) - 1
                                                      ? type_name_len
                                                      : sizeof(enum_name_buf) - 1;
                                memcpy(enum_name_buf, type_name, tl);
                                enum_name_buf[tl] = '\0';

                                Symbol const* enum_sym =
                                    symbol_table_lookup(analyzer->symbol_table, enum_name_buf);
                                if (enum_sym && enum_sym->kind == SYMBOL_ENUM) {
                                    enum_decl = vj::semantic::symbol_enum_decl(enum_sym);
                                }
                            }
                        }
                    }
                }

                if (!enum_decl && match->subject && match->subject->type == EXPR_CALL &&
                    match->subject->as.call.callee &&
                    match->subject->as.call.callee->type == EXPR_IDENTIFIER) {
                    const char* callee_name =
                        match->subject->as.call.callee->as.identifier.name;
                    size_t const callee_len = match->subject->as.call.callee->as.identifier.length;
                    if (callee_name && callee_len > 0 && callee_len < sizeof(enum_name_buf)) {
                        char callee_buf[256];
                        memcpy(callee_buf, callee_name, callee_len);
                        callee_buf[callee_len] = '\0';
                        Symbol const* callee =
                            symbol_table_lookup(analyzer->symbol_table, callee_buf);
                        Type const* callee_type = callee ? type_resolve(callee->type) : nullptr;
                        auto const* function_type = callee_type
                                                        ? vj::TypeView(callee_type).as_function()
                                                        : nullptr;
                        Type const* return_type =
                            function_type ? type_resolve(function_type->return_type) : nullptr;
                        auto const* return_struct =
                            return_type ? vj::TypeView(return_type).as_struct() : nullptr;
                        if (return_struct) {
                            const char* type_name = return_struct->name;
                            size_t const type_name_len = return_struct->name_length;
                            if (type_name && type_name_len > 0) {
                                size_t const tl = type_name_len < sizeof(enum_name_buf) - 1
                                                      ? type_name_len
                                                      : sizeof(enum_name_buf) - 1;
                                memcpy(enum_name_buf, type_name, tl);
                                enum_name_buf[tl] = '\0';
                                Symbol const* enum_sym =
                                    symbol_table_lookup(analyzer->symbol_table, enum_name_buf);
                                if (enum_sym && enum_sym->kind == SYMBOL_ENUM) {
                                    enum_decl = vj::semantic::symbol_enum_decl(enum_sym);
                                }
                            }
                        }
                    }
                }

                if (enum_decl && enum_decl->variant_count > 0) {
                    // Compare covered variants against all declared variants
                    // Build list of missing variant names
                    char missing_buf[1024];
                    size_t missing_pos = 0;
                    size_t missing_count = 0;

                    for (size_t v = 0; v < enum_decl->variant_count; v++) {
                        ASTEnumVariant const* variant = &enum_decl->variants[v];
                        if (!variant->name || variant->name_length == 0) {
                            continue;
                        }

                        // Build qualified name: EnumName::VariantName
                        char qualified[512];
                        int const qlen =
                            snprintf(qualified, sizeof(qualified), "%s::%.*s", enum_name_buf,
                                     (int)variant->name_length, variant->name);
                        if (qlen <= 0) {
                            continue;
                        }

                        // Check if this variant is covered
                        bool found = false;
                    for (size_t c = 0; c < coverage.covered_variants.size(); c++) {
                            if (coverage.covered_variants[c].full &&
                                coverage.covered_variants[c].len == (size_t)qlen &&
                                memcmp(coverage.covered_variants[c].name, qualified,
                                       (size_t)qlen) == 0) {
                                found = true;
                                break;
                            }
                        }

                        if (!found) {
                            missing_count++;
                            // Append to missing_buf: "EnumName::VariantName"
                            if (missing_pos > 0 && missing_pos < sizeof(missing_buf) - 2) {
                                missing_buf[missing_pos++] = ',';
                                missing_buf[missing_pos++] = ' ';
                            }
                            int const written =
                                snprintf(missing_buf + missing_pos,
                                         sizeof(missing_buf) - missing_pos, "%s::%.*s",
                                         enum_name_buf, (int)variant->name_length, variant->name);
                            if (written > 0) {
                                missing_pos += (size_t)written;
                            }
                        }
                    }

                    if (missing_count > 0) {
                        missing_buf[missing_pos < sizeof(missing_buf) ? missing_pos
                                                                      : sizeof(missing_buf) - 1] =
                            '\0';
                        char msg[1280];
                        snprintf(msg, sizeof(msg), "Non-exhaustive match: missing arm(s) for: %s",
                                 missing_buf);

                        // A resolved closed enum has a finite, known state
                        // space. A payload-literal arm covers only part of
                        // its variant, so the missing arm is a hard semantic
                        // error rather than a best-effort warning.
                        uint32_t const line = match->subject ? match->subject->location.line : 0;
                        uint32_t const col = match->subject ? match->subject->location.column : 0;
                        semantic_add_error(analyzer, SEMANTIC_ERR_INVALID_OPERATION,
                                           SEMANTIC_SEVERITY_ERROR, msg, line, col);
                    }
                } else if (!coverage.covered_variants.empty()) {
                    // Enum type not resolved; fall back to generic warning
                    char msg[256];
                    snprintf(msg, sizeof(msg),
                             "Match expression may not be exhaustive. "
                             "Covers %zu variant(s) but missing a catch-all '_' pattern.",
                             coverage.covered_variants.size());
                    uint32_t const line = match->subject ? match->subject->location.line : 0;
                    uint32_t const col = match->subject ? match->subject->location.column : 0;
                    semantic_add_error(analyzer, SEMANTIC_ERR_INVALID_OPERATION,
                                       SEMANTIC_SEVERITY_WARNING, msg, line, col);
                } else {
                    // No variant patterns at all — generic warning
                    uint32_t const line = match->subject ? match->subject->location.line : 0;
                    uint32_t const col = match->subject ? match->subject->location.column : 0;
                    semantic_add_error(analyzer, SEMANTIC_ERR_INVALID_OPERATION,
                                       SEMANTIC_SEVERITY_WARNING,
                                       "Match expression may not be exhaustive. "
                                       "Consider adding a wildcard '_' pattern.",
                                       line, col);
                }
            }


            // Resolve each arm's value expression
            for (size_t i = 0; i < match->arm_count; i++) {
                if (match->arms[i].value) {
                    semantic_resolve_expr_types(analyzer, match->arms[i].value);
                }
                // Note: Pattern bindings handled separately during type checking
            }
            break;
        }

        case EXPR_CAST:
            if (expr->as.cast.operand) {
                semantic_resolve_expr_types(analyzer, expr->as.cast.operand);
            }
            break;

        case EXPR_COMPTIME: {
            if (expr->as.comptime.is_block || !expr->as.comptime.expr) {
                semantic_add_error(
                    analyzer, SEMANTIC_ERR_INVALID_OPERATION, SEMANTIC_SEVERITY_ERROR,
                    "comptime statement blocks are not supported; use a pure comptime expression",
                    expr->location.line, expr->location.column);
                break;
            }
            ComptimeContext context = comptime_context_init(analyzer->arena);
            comptime_context_set_program(&context, analyzer->current_program);
            comptime_context_set_module_loader(&context, analyzer->module_loader);
            ComptimeValue const value = comptime_eval_expr(&context, expr->as.comptime.expr);
            if (value.kind == COMPTIME_ERROR) {
                char message[512];
                snprintf(message, sizeof(message), "comptime evaluation failed: %s",
                         value.as.error.message ? value.as.error.message : "unknown error");
                semantic_add_error(analyzer, SEMANTIC_ERR_INVALID_OPERATION,
                                   SEMANTIC_SEVERITY_ERROR, message, expr->location.line,
                                   expr->location.column);
            }
            break;
        }

        // Literals and identifiers don't need type resolution
        case EXPR_INTEGER:
        case EXPR_FLOAT:
        case EXPR_STRING:
        case EXPR_BOOL:
        case EXPR_NULL:
        case EXPR_IDENTIFIER:
        case EXPR_MACRO_CALL:
        default:
            break;
    }
}

// ============================================================================
// Statement Type Resolution Helpers
// ============================================================================

static void semantic_resolve_stmt_types(SemanticAnalyzer* analyzer, ASTStmt* stmt) { // NOLINT(readability-function-size): statement type resolution preserves shared control-flow context.
    if (!analyzer || !stmt) {
        return;
    }

    switch (stmt->type) {
        case STMT_EXPRESSION: {
            // Resolve types in expression statement
            if (stmt->as.expression.expr) {
                semantic_resolve_expr_types(analyzer, stmt->as.expression.expr);
            }
            break;
        }

        case STMT_BLOCK: {
            // Resolve types in block statements
            ASTBlockStmt const* block = &stmt->as.block;
            for (size_t i = 0; i < block->count; i++) {
                if (block->statements[i]) {
                    semantic_resolve_stmt_types(analyzer, block->statements[i]);
                }
            }
            if (block->workflow_control == AST_WORKFLOW_CONTROL_CHOOSE) {
                for (size_t i = 0; i < block->workflow_choice_arm_count; ++i) {
                    const ASTWorkflowChoiceArm& arm = block->workflow_choice_arms[i];
                    semantic_resolve_expr_types(analyzer, arm.condition);
                    semantic_resolve_stmt_types(analyzer, arm.body);
                }
            }
            break;
        }

        case STMT_IF: {
            // Resolve types in if statement
            ASTIfStmt const* if_stmt = &stmt->as.if_stmt;
            if (if_stmt->condition) {
                semantic_resolve_expr_types(analyzer, if_stmt->condition);
            }
            if (if_stmt->then_branch) {
                semantic_resolve_stmt_types(analyzer, if_stmt->then_branch);
            }
            if (if_stmt->else_branch) {
                semantic_resolve_stmt_types(analyzer, if_stmt->else_branch);
            }
            break;
        }

        case STMT_WHILE: {
            // Resolve types in while loop
            ASTWhileStmt const* while_stmt = &stmt->as.while_stmt;
            if (while_stmt->condition) {
                semantic_resolve_expr_types(analyzer, while_stmt->condition);
            }
            if (while_stmt->body) {
                semantic_resolve_stmt_types(analyzer, while_stmt->body);
            }
            break;
        }

        case STMT_FOR: {
            // Resolve types in for loop
            // Note: Resolver already created the scope for this, so we don't create a new one
            ASTForStmt const* for_stmt = &stmt->as.for_stmt;
            if (for_stmt->init) {
                semantic_resolve_stmt_types(analyzer, for_stmt->init);
            }
            if (for_stmt->condition) {
                semantic_resolve_expr_types(analyzer, for_stmt->condition);
            }
            if (for_stmt->increment) {
                semantic_resolve_expr_types(analyzer, for_stmt->increment);
            }
            if (for_stmt->body) {
                semantic_resolve_stmt_types(analyzer, for_stmt->body);
            }
            break;
        }

        case STMT_FOR_IN: {
            // Resolve types in for-in loop
            ASTForInStmt const* for_in = &stmt->as.for_in;

            const ASTPattern* invalid_pattern = nullptr;
            if (!ast_pattern_allowed_in_context(for_in->pattern, ASTPatternContext::PATTERN_CONTEXT_ITERATION,
                                                &invalid_pattern)) {
                semantic_add_error(
                    analyzer, SEMANTIC_ERR_INVALID_OPERATION, SEMANTIC_SEVERITY_ERROR,
                    "Refutable patterns are not valid for-in bindings",
                    invalid_pattern ? invalid_pattern->location.line : stmt->location.line,
                    invalid_pattern ? invalid_pattern->location.column : stmt->location.column);
            }
            const ASTPattern* duplicate_pattern = nullptr;
            if (ast_pattern_has_duplicate_bindings(for_in->pattern, &duplicate_pattern)) {
                semantic_add_error(
                    analyzer, SEMANTIC_ERR_INVALID_OPERATION, SEMANTIC_SEVERITY_ERROR,
                    "Duplicate binding name in for-in pattern",
                    duplicate_pattern ? duplicate_pattern->location.line : stmt->location.line,
                    duplicate_pattern ? duplicate_pattern->location.column
                                      : stmt->location.column);
            }

            // Resolve iterable/range expressions
            if (for_in->iterable) {
                semantic_resolve_expr_types(analyzer, for_in->iterable);
            }
            if (for_in->range_end) {
                semantic_resolve_expr_types(analyzer, for_in->range_end);
            }

            // Enter a new scope for the loop body (loop variable lives here)
            semantic_enter_scope(analyzer, SCOPE_LOOP, "for_in");

            Type* binding_type = semantic_for_in_binding_type(analyzer, for_in);
            semantic_define_pattern_bindings(analyzer, for_in->pattern, binding_type);

            // Resolve body
            if (for_in->body) {
                semantic_resolve_stmt_types(analyzer, for_in->body);
            }

            // Exit the loop scope
            semantic_exit_scope(analyzer);
            break;
        }

        case STMT_RETURN: {
            // Resolve types in return statement
            ASTReturnStmt const* return_stmt = &stmt->as.return_stmt;
            if (return_stmt->value) {
                Type* expected_return_type = nullptr;
                if (return_stmt->value->type == EXPR_LAMBDA &&
                    analyzer->current_function_decl &&
                    analyzer->current_function_decl->type == DECL_FUNCTION) {
                    ASTFuncDecl const* current_func = &analyzer->current_function_decl->as.func;
                    char function_name[256];
                    size_t const name_length = current_func->name_length < sizeof(function_name) - 1
                                                   ? current_func->name_length
                                                   : sizeof(function_name) - 1;
                    memcpy(function_name, current_func->name, name_length);
                    function_name[name_length] = '\0';
                    Symbol const* function_symbol =
                        symbol_table_lookup(analyzer->symbol_table, function_name);
                    Type const* function_type =
                        function_symbol ? type_resolve(function_symbol->type) : nullptr;
                    auto const* function_view =
                        function_type ? vj::TypeView(function_type).as_function() : nullptr;
                    if (function_view) {
                        expected_return_type = function_view->return_type;
                    }
                }
                if (expected_return_type &&
                    vj::TypeView(expected_return_type).as_function()) {
                    semantic_analyze_lambda(analyzer, return_stmt->value,
                                            expected_return_type);
                } else {
                    semantic_resolve_expr_types(analyzer, return_stmt->value);
                }
            }
            break;
        }

        case STMT_THROW: {
            // Resolve types in throw statement
            ASTThrowStmt const* throw_stmt = &stmt->as.throw_stmt;
            if (throw_stmt->value) {
                semantic_resolve_expr_types(analyzer, throw_stmt->value);
            }
            break;
        }

        case STMT_TRY: {
            // Resolve types in try-catch-finally statement
            ASTTryCatchStmt const* try_catch = &stmt->as.try_catch;

            // Resolve try body
            if (try_catch->try_body) {
                semantic_resolve_stmt_types(analyzer, try_catch->try_body);
            }

            // Resolve each catch clause
            for (size_t i = 0; i < try_catch->catch_count; i++) {
                ASTCatchClause const* catch_clause = &try_catch->catch_clauses[i];

                // Enter new scope for catch block (exception variable lives here)
                semantic_enter_scope(analyzer, SCOPE_BLOCK, "catch");

                // Define exception variable in catch scope
                if (catch_clause->var_name && catch_clause->var_name_length > 0) {
                    char name_buf[256];
                    size_t const len =
                        catch_clause->var_name_length < 255 ? catch_clause->var_name_length : 255;
                    memcpy(name_buf, catch_clause->var_name, len);
                    name_buf[len] = '\0';

                    SourceLocation const loc = source_location_create(nullptr, 0, 0, 0);
                    Symbol* sym = symbol_table_define(analyzer->symbol_table, name_buf,
                                                      SYMBOL_VARIABLE, 0, loc);
                    if (sym) {
                        // Resolve exception type if type_name is provided
                        Type* exception_type = type_any(analyzer->type_ctx);  // default to any
                        if (catch_clause->type_name && catch_clause->type_name_length > 0) {
                            Type* resolved = semantic_resolve_type(
                                analyzer, catch_clause->type_name, catch_clause->type_name_length);
                            if (resolved && !type_is_error(resolved)) {
                                exception_type = resolved;
                            }
                        }
                        symbol_set_type(sym, exception_type);
                        symbol_mark_initialized(sym);
                    }
                }

                // Resolve catch body
                if (catch_clause->body) {
                    semantic_resolve_stmt_types(analyzer, catch_clause->body);
                }

                // Exit catch scope
                semantic_exit_scope(analyzer);
            }

            // Resolve finally body (no new scope needed)
            if (try_catch->finally_body) {
                semantic_resolve_stmt_types(analyzer, try_catch->finally_body);
            }

            break;
        }

        case STMT_COMPTIME: {
            // Resolve types in comptime block
            if (stmt->as.comptime.body) {
                semantic_resolve_stmt_types(analyzer, stmt->as.comptime.body);
            }
            break;
        }

        case STMT_DECL: {
            // Handle declaration statement - register the variable and resolve types
            ASTDecl* decl = stmt->as.decl_stmt.decl;
            if (decl) {
                // First collect the declaration (adds to symbol table)
                semantic_collect_decl(analyzer, decl);
                // Then resolve types
                semantic_resolve_decl(analyzer, decl);

                // Also resolve types in initializers (for lambda type inference in call args)
                if (decl->type == DECL_VARIABLE && decl->as.var.initializer) {
                    semantic_resolve_expr_types(analyzer, decl->as.var.initializer);
                } else if (decl->type == DECL_DESTRUCTURE && decl->as.destruct.initializer) {
                    semantic_resolve_expr_types(analyzer, decl->as.destruct.initializer);
                }
            }
            break;
        }

        case STMT_BREAK:
        case STMT_CONTINUE:
        case STMT_EMPTY:
        default:
            break;
    }
}

// ============================================================================
// Pass 3: Validation
// ============================================================================

bool semantic_pass_validation(SemanticAnalyzer* analyzer, ASTProgram* program) {
    if (!analyzer || !program) {
        return false;
    }

    // Early exit if no declarations to validate
    if (program->decl_count == 0) {
        return true;
    }

    // Global scope should already be active from previous passes
    if (!semantic_current_scope(analyzer)) {
        semantic_enter_scope(analyzer, SCOPE_GLOBAL, "global");
    }

    // Track initial error count
    size_t const initial_errors = analyzer->error_count;
    const char* detail_profile_module =
        vj_platform_getenv("VJ_SEMANTIC_PROFILE_DETAIL_MODULE");
    const bool detail_profile_module_matches = !detail_profile_module ||
        !analyzer->source_path ||
        strstr(analyzer->source_path, detail_profile_module) != nullptr;
    const bool detail_profile = analyzer->config.enable_profiling &&
        vj_platform_getenv("VJ_SEMANTIC_PROFILE_DETAIL") &&
        strcmp(vj_platform_getenv("VJ_SEMANTIC_PROFILE_DETAIL"), "0") != 0 &&
        detail_profile_module_matches;
    const bool detail_profile_all = detail_profile &&
        vj_platform_getenv("VJ_SEMANTIC_PROFILE_DETAIL_ALL") &&
        strcmp(vj_platform_getenv("VJ_SEMANTIC_PROFILE_DETAIL_ALL"), "0") != 0;

    struct ValidationCosts {
        SemanticAnalyzer* analyzer;
        bool enabled;
        uint64_t start;
        uint64_t listener = 0, setup = 0, rules = 0, types = 0;
        uint64_t diagnostics = 0, initialization = 0, cleanup = 0;
        size_t declarations = 0, initialization_bodies = 0;
        size_t expressions = 0, statements = 0;
        bool complete = false, success = false;

        uint64_t begin() const { return enabled ? nanotime() : 0; }
        void finish(uint64_t began, uint64_t& target) const {
            if (enabled) target += nanotime() - began;
        }
        ~ValidationCosts() {
            if (!enabled) return;
            const uint64_t total = nanotime() - start;
            fprintf(stderr,
                "[semantic-validation-cost] source=%s total_ns=%llu listener_ns=%llu "
                "setup_ns=%llu rules_ns=%llu types_ns=%llu diagnostics_ns=%llu "
                "initialization_ns=%llu cleanup_ns=%llu declarations=%zu "
                "initialization_bodies=%zu expressions=%zu statements=%zu complete=%d success=%d\n",
                analyzer->source_path ? analyzer->source_path : "<unknown>",
                (unsigned long long)total, (unsigned long long)listener,
                (unsigned long long)setup, (unsigned long long)rules,
                (unsigned long long)types, (unsigned long long)diagnostics,
                (unsigned long long)initialization, (unsigned long long)cleanup,
                declarations, initialization_bodies, expressions, statements,
                complete ? 1 : 0, success ? 1 : 0);
        }
    } costs{analyzer, detail_profile, detail_profile ? nanotime() : 0};

    if (!analyzer->workflow_validation_scanned) {
        analyzer->workflow_validation_required =
            semantic_program_requires_workflow_validation(program);
        analyzer->workflow_validation_scanned = true;
    }

    // Synchronous Express handlers execute on the listener owner. Reject only
    // calls whose resolved callee already carries the explicit BLOCKING
    // contract; unknown functions remain unknown rather than being inferred.
    // Listener-effect validation was already completed for the full program
    // before deferred bodies were enabled. Re-running it for every promoted
    // function repeats the complete AST walk and is unrelated to the selected
    // function's type contract.
    if (analyzer->body_materialization_targets.empty() &&
        !analyzer->body_materialization_target) {
        const uint64_t began = costs.begin();
        semantic_check_listener_effects(analyzer, program);
        costs.finish(began, costs.listener);
    }
    if (analyzer->config.stop_on_first_error && analyzer->error_count > initial_errors) {
        return false;
    }

    // Create and initialize type checker for this validation pass
    TypeChecker type_checker;
    const uint64_t setup_began = costs.begin();
    if (!type_checker_init(&type_checker, analyzer->type_ctx, analyzer->symbol_table,
                           analyzer->arena)) {
        costs.finish(setup_began, costs.setup);
        return false;
    }
    type_checker_set_module_loader(&type_checker, analyzer->module_loader);
    type_checker_set_package_session(&type_checker, analyzer->package_session);
    type_checker_set_checked_call_facts(&type_checker, &analyzer->checked_call_facts, &analyzer->checked_call_fact_keys);
    type_checker_set_checked_body_summaries(&type_checker, &analyzer->checked_body_summaries, &analyzer->checked_global_summaries);
    type_checker_set_source_path(&type_checker, analyzer->source_path);
    type_checker.current_program = program;
    type_checker.declarations = &analyzer->declarations;
    costs.finish(setup_began, costs.setup);

    // Validate all declarations using type checker
    for (size_t i = 0; i < program->decl_count; i++) {
        ASTDecl* decl = program->declarations[i];
        if (decl) {
            ASTDecl* validation_target = semantic_unwrap_export_decl(decl);
            if ((!analyzer->body_materialization_targets.empty() ||
                 analyzer->body_materialization_target) &&
                !semantic_is_body_materialization_target(analyzer, validation_target)) {
                continue;
            }
            const bool deferred_function_body =
                semantic_should_defer_function_body(analyzer, validation_target);

            // A deferred function is an interface-only declaration until its
            // first body materialization.  Do not run body-oriented semantic
            // validation before the lazy boundary: workflow-control checks
            // walk the complete AST body and would defeat deferred analysis
            // even though the type-checking branch below correctly skipped it.
            if (deferred_function_body) {
                analyzer->stats.pass_stats[SEMANTIC_PASS_VALIDATION].declarations_processed++;
                continue;
            }

            // First, run semantic-level validation (interface implementation checking, etc.)
            const uint64_t rules_began = costs.begin();
            semantic_validate_decl(analyzer, decl, analyzer->workflow_validation_required);
            costs.finish(rules_began, costs.rules);

            // Skip type checking for interface declarations as they only define contracts
            // Interface methods don't have bodies to type-check
            if (decl->type == DECL_INTERFACE) {
                if (auto* record = analyzer->declarations.find(decl)) record->body_checked = !analyzer->has_errors;
                analyzer->stats.pass_stats[SEMANTIC_PASS_VALIDATION].declarations_processed++;
                continue;
            }

            // Track error count before this declaration
            size_t const errors_before = type_checker.error_count;
            uint64_t const validation_decl_start = detail_profile ? nanotime() : 0;

            // Use type checker to validate declaration
            const uint64_t types_began = costs.begin();
            const bool declaration_checked = type_check_decl(&type_checker, decl);
            if (!declaration_checked && type_checker.error_count == errors_before)
                semantic_add_error(analyzer, SEMANTIC_ERR_INTERNAL, SEMANTIC_SEVERITY_ERROR,
                    "Declaration checking failed without a diagnostic", decl->location.line, decl->location.column);
            costs.finish(types_began, costs.types);
            ++costs.declarations;

            if (detail_profile) {
                const double validation_decl_ms =
                    (double)(nanotime() - validation_decl_start) / 1000000.0;
                if (detail_profile_all || validation_decl_ms >= 5.0) {
                    fprintf(stderr, "[semantic-detail] validation source=%s decl[%zu] kind=%d %.3fms\n",
                            analyzer->source_path ? analyzer->source_path : "<unknown>", i,
                            (int)decl->type, validation_decl_ms);
                }
            }

            const uint64_t diagnostics_began = costs.begin();
            // Copy only NEW errors from this declaration to semantic analyzer
            for (size_t j = errors_before; j < type_checker.error_count; j++) {
                TypeError const* type_err = &type_checker.errors[j];

                SemanticErrorCode sem_code = SEMANTIC_ERR_INVALID_OPERATION;
                switch (type_err->code) {
                    case TYPE_ERR_UNDEFINED_VARIABLE:
                    case TYPE_ERR_UNDEFINED_FUNCTION:
                        sem_code = SEMANTIC_ERR_UNDEFINED_SYMBOL;
                        break;
                    case TYPE_ERR_UNDEFINED_TYPE:
                        sem_code = SEMANTIC_ERR_UNDEFINED_TYPE;
                        break;
                    case TYPE_ERR_TYPE_MISMATCH:
                    case TYPE_ERR_ARGUMENT_TYPE:
                    case TYPE_ERR_RETURN_TYPE:
                        sem_code = SEMANTIC_ERR_TYPE_MISMATCH;
                        break;
                    default:
                        sem_code = SEMANTIC_ERR_INVALID_OPERATION;
                        break;
                }

                semantic_add_error_symbol(
                    analyzer, sem_code, semantic_severity_from_type_error(type_err->severity), "",
                    type_err->message ? type_err->message : "Type error", type_err->location.line,
                    type_err->location.column);
            }

            costs.finish(diagnostics_began, costs.diagnostics);
#ifdef VJ_CPP_PRODUCT_EXECUTION
            const uint64_t initialization_began = costs.begin();
            if (!analyzer->has_errors) {
                ASTVisitor initialization{}; ast_visitor_init(&initialization);
                const auto validate_initialization = [&](ASTStmt* body, ASTExpr* expr) {
                    ++costs.initialization_bodies;
                    vj::semantic::DefiniteInitialization checker;
                    if (checker.body(body, expr)) return true;
                    const auto* binding = checker.invalid_binding();
                    const auto location = checker.invalid_location();
                    semantic_add_error_symbol(analyzer, SEMANTIC_ERR_INVALID_OPERATION,
                        SEMANTIC_SEVERITY_ERROR, binding && binding->name ? binding->name : "",
                        "Local read is not definitely initialized on every incoming path",
                        location.line, location.column);
                    return false;
                };
                initialization.visit_decl = [&](ASTDecl* item, void*) {
                    if (item->type != DECL_FUNCTION) return ASTVisitorResult::AST_VISIT_CONTINUE;
                    return validate_initialization(item->as.func.body, nullptr)
                        ? ASTVisitorResult::AST_VISIT_CONTINUE : ASTVisitorResult::AST_VISIT_STOP;
                };
                initialization.visit_expr = [&](ASTExpr* item, void*) {
                    if (item->type != EXPR_LAMBDA) return ASTVisitorResult::AST_VISIT_CONTINUE;
                    return validate_initialization(item->as.lambda.body_block, item->as.lambda.body_expr)
                        ? ASTVisitorResult::AST_VISIT_CONTINUE : ASTVisitorResult::AST_VISIT_STOP;
                };
                ast_visitor_visit_decl(&initialization, decl, nullptr);
            }
            costs.finish(initialization_began, costs.initialization);
#endif
            analyzer->stats.pass_stats[SEMANTIC_PASS_VALIDATION].declarations_processed++;

            // Early exit on critical errors if configured
            if (analyzer->config.stop_on_first_error && analyzer->error_count > initial_errors) {
                costs.expressions = type_checker.expressions_checked;
                costs.statements = type_checker.statements_checked;
                const uint64_t cleanup_began = costs.begin();
                type_checker_destroy(&type_checker);
                costs.finish(cleanup_began, costs.cleanup);
                return false;
            }
        }
    }

    // Update statistics from type checker
    analyzer->stats.pass_stats[SEMANTIC_PASS_VALIDATION].expressions_checked =
        type_checker.expressions_checked;
    analyzer->stats.pass_stats[SEMANTIC_PASS_VALIDATION].statements_checked =
        type_checker.statements_checked;

    // Clean up type checker
    costs.expressions = type_checker.expressions_checked;
    costs.statements = type_checker.statements_checked;
    if (detail_profile) {
        const auto* stats = type_checker_get_stats(&type_checker);
        fprintf(stderr,
            "[semantic-type-checker-cost] source=%s checks=%zu fast_path=%zu cache_hits=%zu "
            "cache_misses=%zu cache_entries=%zu cache_capacity=%zu expressions=%zu statements=%zu\n",
            analyzer->source_path ? analyzer->source_path : "<unknown>",
            stats ? stats->total_checks : 0,
            stats ? stats->fast_path_hits : 0,
            stats ? stats->cache_hits : 0,
            stats ? stats->cache_misses : 0,
            type_checker.type_cache_size,
            type_checker.type_cache_capacity,
            type_checker.expressions_checked,
            type_checker.statements_checked);
    }
    const uint64_t cleanup_began = costs.begin();
    type_checker_destroy(&type_checker);
    costs.finish(cleanup_began, costs.cleanup);
    costs.complete = true;
    costs.success = analyzer->error_count == initial_errors;

    // Don't exit global scope here - caller will clean up

    // Success if no new errors were added
    return analyzer->error_count == initial_errors;
}

// ============================================================================
// Interface Validation Helpers
// ============================================================================

static Symbol* lookup_impl_interface_symbol(SemanticAnalyzer* analyzer, const char* name,
                                             size_t name_len) {
    if (!analyzer || !analyzer->symbol_table || !name || name_len == 0) {
        return nullptr;
    }

    char normalized[256];
    size_t normalized_len = 0;
    for (size_t i = 0; i < name_len && normalized_len + 1 < sizeof(normalized); ++i) {
        if (name[i] == '.' && normalized_len + 2 < sizeof(normalized)) {
            normalized[normalized_len++] = ':';
            normalized[normalized_len++] = ':';
        } else {
            normalized[normalized_len++] = name[i];
        }
    }
    normalized[normalized_len] = '\0';

    Symbol* symbol = symbol_table_lookup(analyzer->symbol_table, normalized);
    if (symbol) {
        return symbol;
    }

    char original[256];
    size_t const original_len = name_len < sizeof(original) - 1 ? name_len : sizeof(original) - 1;
    memcpy(original, name, original_len);
    original[original_len] = '\0';
    return symbol_table_lookup(analyzer->symbol_table, original);
}

/**
 * @brief Check for circular inheritance in interfaces
 *
 * Traverses the base interfaces of an interface declaration to detect cycles.
 * Uses a visited set to track interfaces in the current inheritance chain.
 *
 * @param analyzer Semantic analyzer
 * @param interface_name Interface being checked
 * @param visited Set of visited interface names (prevents cycles)
 * @param visit_count Current visit count
 * @param max_visits Maximum allowed visits (depth limit)
 * @return true if circular inheritance detected
 */
static bool check_circular_interface_inheritance(SemanticAnalyzer* analyzer,
                                                 const char* interface_name, char visited[][256],
                                                 size_t* visit_count, size_t max_visits) {
    if (!analyzer || !interface_name || !visited || !visit_count) {
        return false;
    }

    // Check if already visited (circular reference)
    for (size_t i = 0; i < *visit_count; i++) {
        if (strcmp(visited[i], interface_name) == 0) {
            return true;  // Circular inheritance detected
        }
    }

    // Check depth limit
    if (*visit_count >= max_visits) {
        return true;  // Exceeded max depth, likely circular
    }

    // Add to visited set
    strncpy(visited[*visit_count], interface_name, 255);
    visited[*visit_count][255] = '\0';
    (*visit_count)++;

    // Look up the interface in the symbol table
    Symbol const* sym = symbol_table_lookup(analyzer->symbol_table, interface_name);
    if (!sym || sym->kind != SYMBOL_TYPE) {
        return false;  // Can't find interface, don't report circular
    }

    // Get the interface declaration from the type
    Type const* iface_type = sym->type;
    TypeInterface const* iface =
        iface_type ? vj::TypeView(iface_type).as_interface() : nullptr;
    if (!iface) {
        return false;  // Not an interface type
    }

    // Recursively check base interfaces
    for (size_t i = 0; i < iface->base_count; i++) {
        Type const* base = iface->base_interfaces[i];
        auto const* base_iface = base ? vj::TypeView(base).as_interface() : nullptr;
        if (base_iface && base_iface->name) {
            if (check_circular_interface_inheritance(analyzer, base_iface->name,
                                                     visited, visit_count, max_visits)) {
                return true;
            }
        }
    }

    // Remove from visited set (backtrack)
    (*visit_count)--;

    return false;
}

/**
 * @brief Validate interface declaration
 *
 * @param analyzer Semantic analyzer
 * @param interface_decl Interface declaration to validate
 * @param location Source location for error reporting
 */
static void validate_interface_decl(SemanticAnalyzer* analyzer, ASTInterfaceDecl* interface_decl, // NOLINT(readability-function-size): interface validation checks one complete semantic contract.
                                    Location location) {
    if (!analyzer || !interface_decl) {
        return;
    }

    // Check for circular inheritance
    char visited[32][256];  // Support up to 32 levels of inheritance
    size_t visit_count = 0;

    // Create null-terminated name for lookup
    char name_buffer[256];
    size_t const copy_len = interface_decl->name_length < sizeof(name_buffer) - 1
                                ? interface_decl->name_length
                                : sizeof(name_buffer) - 1;
    memcpy(name_buffer, interface_decl->name, copy_len);
    name_buffer[copy_len] = '\0';

    if (check_circular_interface_inheritance(analyzer, name_buffer, visited, &visit_count, 32)) {
        semantic_add_error_symbol(analyzer, SEMANTIC_ERR_INVALID_DECLARATION,
                                  SEMANTIC_SEVERITY_ERROR, name_buffer,
                                  "Circular interface inheritance detected",
                                  (uint32_t)location.line, (uint32_t)location.column);
        return;
    }

    // Validate that base interfaces exist and are actually interfaces.
    for (size_t i = 0; i < interface_decl->base_count; i++) {
        ASTTypeExpr const* base = interface_decl->base_interfaces[i];
        while (base && base->kind == AST_TYPE_APPLIED) base = base->as.applied.base;
        if (base && (base->kind == AST_TYPE_NAMED ||
                     base->kind == AST_TYPE_GENERIC_PARAM)) {
            char type_buffer[256];
            size_t const type_len = base->as.named.length < sizeof(type_buffer) - 1
                                        ? base->as.named.length
                                        : sizeof(type_buffer) - 1;
            memcpy(type_buffer, base->as.named.name, type_len);
            type_buffer[type_len] = '\0';

            Symbol const* base_sym = symbol_table_lookup(analyzer->symbol_table, type_buffer);
            if (!base_sym) {
                semantic_add_error_symbol(
                    analyzer, SEMANTIC_ERR_UNDEFINED_TYPE, SEMANTIC_SEVERITY_ERROR, type_buffer,
                    "Base interface not found", (uint32_t)location.line, (uint32_t)location.column);
            } else if (base_sym->kind != SYMBOL_INTERFACE) {
                semantic_add_error_symbol(
                    analyzer, SEMANTIC_ERR_INVALID_DECLARATION, SEMANTIC_SEVERITY_ERROR,
                    type_buffer, "Base type is not an interface",
                    (uint32_t)location.line, (uint32_t)location.column);
            }
        } else {
            semantic_add_error_symbol(analyzer, SEMANTIC_ERR_INVALID_DECLARATION,
                                      SEMANTIC_SEVERITY_ERROR, name_buffer,
                                      "Base interface must have a named type",
                                      (uint32_t)location.line, (uint32_t)location.column);
        }
    }

    for (size_t i = 0; i < interface_decl->method_count; i++) {
        ASTInterfaceMethod const* method = &interface_decl->methods[i];
        for (size_t j = i + 1; j < interface_decl->method_count; j++) {
            ASTInterfaceMethod const* other = &interface_decl->methods[j];
            if (method->name_length == other->name_length &&
                memcmp(method->name, other->name, method->name_length) == 0) {
                semantic_add_error_symbol(analyzer, SEMANTIC_ERR_DUPLICATE_DECLARATION,
                                          SEMANTIC_SEVERITY_ERROR, method->name,
                                          "Interface method already declared",
                                          (uint32_t)location.line,
                                          (uint32_t)location.column);
            }
        }
    }
    for (size_t i = 0; i < interface_decl->field_count; i++) {
        ASTInterfaceField const* field = &interface_decl->fields[i];
        semantic_add_error_symbol(analyzer, SEMANTIC_ERR_INVALID_DECLARATION,
                                  SEMANTIC_SEVERITY_ERROR,
                                  field->name ? field->name : name_buffer,
                                  "Interface data fields are not supported; declare a method instead",
                                  (uint32_t)field->location.line,
                                  (uint32_t)field->location.column);
    }

    // Validate method signatures are complete (have names and types)
    for (size_t i = 0; i < interface_decl->method_count; i++) {
        ASTInterfaceMethod const* method = &interface_decl->methods[i];

        if (!method->name || method->name_length == 0) {
            semantic_add_error_symbol(analyzer, SEMANTIC_ERR_INVALID_DECLARATION,
                                      SEMANTIC_SEVERITY_ERROR, "", "Interface method missing name",
                                      (uint32_t)location.line, (uint32_t)location.column);
        }

        // Validate all parameters have types (required for interface signatures)
        for (size_t j = 0; j < method->param_count; j++) {
            ASTParam const* param = &method->params[j];
            if (!param->type_expr && (!param->type_name || param->type_name_length == 0)) {
                char method_name[256];
                size_t const name_len = method->name_length < sizeof(method_name) - 1
                                            ? method->name_length
                                            : sizeof(method_name) - 1;
                if (method->name && name_len > 0) {
                    memcpy(method_name, method->name, name_len);
                }
                method_name[name_len] = '\0';

                char msg[512];
                snprintf(msg, sizeof(msg),
                         "Parameter %zu in interface method '%s' must have an explicit type", j + 1,
                         method_name);

                semantic_add_error_symbol(analyzer, SEMANTIC_ERR_INVALID_DECLARATION,
                                          SEMANTIC_SEVERITY_ERROR, method_name, msg,
                                          (uint32_t)location.line, (uint32_t)location.column);
            }
        }
    }

}

// ============================================================================
// Interface Implementation Validation
// ============================================================================

/**
 * @brief Find interface declaration by name in the symbol table
 *
 * @param analyzer Semantic analyzer
 * @param name Interface name
 * @param name_len Length of interface name
 * @return ASTInterfaceDecl* or nullptr if not found
 */
static ASTInterfaceDecl* find_interface_decl(SemanticAnalyzer* analyzer, const char* name,
                                             size_t name_len) {
    if (!analyzer || !name || name_len == 0) {
        return nullptr;
    }

    // Look up the interface symbol
    char name_buffer[256];
    size_t const len = name_len < sizeof(name_buffer) - 1 ? name_len : sizeof(name_buffer) - 1;
    memcpy(name_buffer, name, len);
    name_buffer[len] = '\0';

    Symbol const* sym = lookup_impl_interface_symbol(analyzer, name, name_len);
    if (!sym || sym->kind != SYMBOL_INTERFACE) {
        return nullptr;
    }

    Type const* resolved_type = sym->type ? type_resolve(sym->type) : nullptr;
    auto const* interface_data =
        resolved_type ? vj::TypeView(resolved_type).as_interface() : nullptr;
    if (interface_data && interface_data->decl) {
        return static_cast<ASTInterfaceDecl*>(interface_data->decl);
    }

    // Local interface symbols store the ASTInterfaceDecl directly. Imported
    // symbols store the module declaration payload, which may be an export
    // wrapper. Do not interpret a local ASTInterfaceDecl as ASTDecl: the
    // layouts are different and reading `type` from it is undefined behavior.
    if ((sym->flags & SYMBOL_FLAG_IMPORTED) == 0) {
        return sym->interface_decl;
    }

    ASTDecl* declaration = semantic_unwrap_export_decl(sym->declaration);
    if (!declaration || declaration->type != DECL_INTERFACE) {
        return nullptr;
    }
    return &declaration->as.interface_decl;
}

/**
 * @brief Check if two method signatures are compatible
 *
 * Compares parameter counts, parameter types, and return types.
 *
 * @param impl_method Method from impl block
 * @param iface_method Method from interface
 * @return true if signatures match
 */
struct InterfaceTypeSubstitution {
    const ASTTypeParam* params;
    ASTTypeExpr* const* args;
    size_t count;
    const struct InterfaceTypeSubstitution* parent;
};

static bool ast_type_name_equals(const ASTTypeExpr* type, const char* name, size_t length) {
    if (!type || !name ||
        (type->kind != AST_TYPE_PRIMITIVE && type->kind != AST_TYPE_NAMED &&
         type->kind != AST_TYPE_GENERIC_PARAM)) {
        return false;
    }
    return type->as.named.length == length &&
           memcmp(type->as.named.name, name, length) == 0;
}

static bool ast_type_signature_equal(const ASTTypeExpr* expected,
                                     const ASTTypeExpr* actual,
                                     const InterfaceTypeSubstitution* substitution) {
    if (!expected || !actual) return expected == actual;
    if (expected->kind == AST_TYPE_PRIMITIVE || expected->kind == AST_TYPE_NAMED ||
        expected->kind == AST_TYPE_GENERIC_PARAM) {
        for (const InterfaceTypeSubstitution* current = substitution; current;
             current = current->parent) {
            for (size_t i = 0; i < current->count; i++) {
                if (ast_type_name_equals(expected, current->params[i].name,
                                         current->params[i].name_length)) {
                    return ast_type_signature_equal(current->args[i], actual,
                                                    current->parent);
                }
            }
        }
        if (actual->kind == AST_TYPE_PRIMITIVE || actual->kind == AST_TYPE_NAMED ||
            actual->kind == AST_TYPE_GENERIC_PARAM) {
            return ast_type_name_equals(actual, expected->as.named.name,
                                        expected->as.named.length);
        }
    }
    if (expected->kind != actual->kind) return false;

    switch (expected->kind) {
        case AST_TYPE_PRIMITIVE:
        case AST_TYPE_NAMED:
        case AST_TYPE_GENERIC_PARAM:
            return ast_type_name_equals(actual, expected->as.named.name,
                                        expected->as.named.length);
        case AST_TYPE_APPLIED:
            if (expected->as.applied.arg_count != actual->as.applied.arg_count ||
                !ast_type_signature_equal(expected->as.applied.base,
                                          actual->as.applied.base, substitution)) {
                return false;
            }
            for (size_t i = 0; i < expected->as.applied.arg_count; i++) {
                if (!ast_type_signature_equal(expected->as.applied.type_args[i],
                                              actual->as.applied.type_args[i], substitution)) {
                    return false;
                }
            }
            return true;
        case AST_TYPE_ARRAY:
            return expected->as.array.size == actual->as.array.size &&
                   ast_type_signature_equal(expected->as.array.element_type,
                                            actual->as.array.element_type, substitution);
        case AST_TYPE_FUNCTION:
            if (expected->as.function.param_count != actual->as.function.param_count ||
                expected->as.function.is_variadic != actual->as.function.is_variadic) {
                return false;
            }
            for (size_t i = 0; i < expected->as.function.param_count; i++) {
                if (!ast_type_signature_equal(expected->as.function.param_types[i],
                                              actual->as.function.param_types[i], substitution)) {
                    return false;
                }
            }
            return ast_type_signature_equal(expected->as.function.return_type,
                                            actual->as.function.return_type, substitution);
        case AST_TYPE_NULLABLE:
            return ast_type_signature_equal(expected->as.nullable.inner,
                                            actual->as.nullable.inner, substitution);
        case AST_TYPE_UNION:
            if (expected->as.union_type.member_count != actual->as.union_type.member_count) {
                return false;
            }
            for (size_t i = 0; i < expected->as.union_type.member_count; i++) {
                if (!ast_type_signature_equal(expected->as.union_type.members[i],
                                              actual->as.union_type.members[i], substitution)) {
                    return false;
                }
            }
            return true;
        case AST_TYPE_POINTER:
        case AST_TYPE_REFERENCE:
            return ast_type_signature_equal(expected->as.pointer.pointee,
                                            actual->as.pointer.pointee, substitution);
    }
    return false;
}

static ASTTypeExpr* ast_param_type_expr(const ASTParam* param) {
    return param ? param->type_expr : nullptr;
}

static bool check_method_signature_compatible(
    const ASTFuncDecl* impl_method, const ASTInterfaceMethod* iface_method,
    const InterfaceTypeSubstitution* substitution) {
    if (!impl_method || !iface_method) {
        return false;
    }

    const bool implementation_is_variadic = impl_method->is_variadic ||
        (impl_method->param_count > 0 && impl_method->params &&
         impl_method->params[impl_method->param_count - 1].is_variadic);
    const bool interface_is_variadic = iface_method->param_count > 0 && iface_method->params &&
        iface_method->params[iface_method->param_count - 1].is_variadic;
    if (implementation_is_variadic != interface_is_variadic) return false;

    // Check parameter count (impl method may have extra 'self' parameter)
    size_t impl_param_count = impl_method->param_count;
    size_t const iface_param_count = iface_method->param_count;

    // For instance methods, impl may have 'self' as first parameter
    // Check if first param is 'self' and adjust
    size_t impl_start = 0;
    if (impl_param_count > 0 && impl_method->params) {
        ASTParam const* first = &impl_method->params[0];
        if (first->name && first->name_length == 4 && memcmp(first->name, "self", 4) == 0) {
            impl_start = 1;
            impl_param_count--;
        }
    }

    // Parameter counts must match (after adjusting for self)
    if (impl_param_count != iface_param_count) {
        return false;
    }

    // Check parameter types match
    if (iface_param_count > 0 && (!impl_method->params || !iface_method->params)) {
        return false;
    }

    for (size_t i = 0; i < iface_param_count; i++) {
        ASTParam const* impl_param = &impl_method->params[impl_start + i];
        ASTParam const* iface_param = &iface_method->params[i];

        if (!ast_type_signature_equal(ast_param_type_expr(iface_param),
                                      ast_param_type_expr(impl_param), substitution)) {
            return false;
        }
    }

    // Check return types match
    // ASTFuncDecl has return_type (string) and return_type_expr (ASTTypeExpr*)
    // ASTInterfaceMethod has return_type (ASTTypeExpr*)

    return ast_type_signature_equal(iface_method->return_type, impl_method->return_type_expr,
                                    substitution);
}

/**
 * @brief Validate impl block implements all required interface methods
 *
 * @param analyzer Semantic analyzer
 * @param impl_decl Impl declaration
 * @param interface_decl Interface declaration being implemented
 * @param location Source location for error reporting
 */
static bool validate_impl_block_internal(SemanticAnalyzer* analyzer, ASTImplDecl* impl_decl, // NOLINT(readability-function-size): implementation validation keeps method/type constraints in one pass.
                                         ASTInterfaceDecl* interface_decl,
                                         ASTTypeExpr* contract_type,
                                         const InterfaceTypeSubstitution* parent_substitution,
                                         Location location, bool check_duplicates) {
    if (!analyzer || !impl_decl || !interface_decl) {
        return false;
    }
    size_t const initial_errors = analyzer->error_count;

    char type_buffer[256];
    size_t const type_len = impl_decl->type_name_length < sizeof(type_buffer) - 1
                                ? impl_decl->type_name_length
                                : sizeof(type_buffer) - 1;
    memcpy(type_buffer, impl_decl->type_name, type_len);
    type_buffer[type_len] = '\0';

    char iface_buffer[256];
    size_t const iface_len = impl_decl->interface_name_length < sizeof(iface_buffer) - 1
                                 ? impl_decl->interface_name_length
                                 : sizeof(iface_buffer) - 1;
    memcpy(iface_buffer, impl_decl->interface_name, iface_len);
    iface_buffer[iface_len] = '\0';

    ASTTypeExpr* const* interface_args = nullptr;
    size_t interface_arg_count = 0;
    if (contract_type && contract_type->kind == AST_TYPE_APPLIED) {
        interface_args = contract_type->as.applied.type_args;
        interface_arg_count = contract_type->as.applied.arg_count;
    }
    if (interface_arg_count != interface_decl->type_param_count) {
        char msg[512];
        snprintf(msg, sizeof(msg),
                 "Interface '%s' requires %zu type arguments but impl provides %zu",
                 iface_buffer, interface_decl->type_param_count, interface_arg_count);
        semantic_add_error_symbol(analyzer, SEMANTIC_ERR_TYPE_MISMATCH,
                                  SEMANTIC_SEVERITY_ERROR, iface_buffer, msg,
                                  (uint32_t)location.line, (uint32_t)location.column);
        return false;
    }
    InterfaceTypeSubstitution const substitution = {interface_decl->type_params, interface_args,
                                                    interface_arg_count, parent_substitution};

    for (size_t i = 0; check_duplicates && i < impl_decl->method_count; i++) {
        ASTDecl const* method = impl_decl->methods[i];
        if (!method || method->type != DECL_FUNCTION) continue;
        for (size_t j = i + 1; j < impl_decl->method_count; j++) {
            ASTDecl const* other = impl_decl->methods[j];
            if (!other || other->type != DECL_FUNCTION ||
                method->as.func.name_length != other->as.func.name_length ||
                memcmp(method->as.func.name, other->as.func.name,
                       method->as.func.name_length) != 0) {
                continue;
            }
            const ASTFuncDecl* first = &method->as.func;
            const ASTFuncDecl* second = &other->as.func;
            bool same_signature = first->param_count == second->param_count;
            for (size_t parameter = 0;
                 same_signature && parameter < first->param_count; ++parameter) {
                same_signature = first->params[parameter].is_variadic ==
                                     second->params[parameter].is_variadic &&
                    ast_type_signature_equal(ast_param_type_expr(&first->params[parameter]),
                                             ast_param_type_expr(&second->params[parameter]),
                                             &substitution);
            }
            if (first->is_operator || same_signature) {
                semantic_add_error_symbol(analyzer, SEMANTIC_ERR_DUPLICATE_DECLARATION,
                                          SEMANTIC_SEVERITY_ERROR, method->as.func.name,
                                          method->as.func.is_operator
                                              ? "Duplicate operator declaration for this type; operator overloading by arity or parameter type is not supported"
                                              : "Impl method already declared",
                                          (uint32_t)other->location.line,
                                          (uint32_t)other->location.column);
            }
        }
    }

    // Check each interface method is implemented
    for (size_t i = 0; i < interface_decl->method_count; i++) {
        ASTInterfaceMethod const* iface_method = &interface_decl->methods[i];
        bool found_name = false;
        ASTDecl const* named_impl_method = nullptr;
        ASTDecl const* matching_impl_method = nullptr;

        // Find corresponding method in impl block
        for (size_t j = 0; j < impl_decl->method_count; j++) {
            ASTDecl const* impl_method_decl = impl_decl->methods[j];
            if (!impl_method_decl || impl_method_decl->type != DECL_FUNCTION) {
                continue;
            }

            ASTFuncDecl const* impl_method = &impl_method_decl->as.func;

            // Compare method names
            if (impl_method->name_length == iface_method->name_length &&
                memcmp(impl_method->name, iface_method->name, impl_method->name_length) == 0) {
                found_name = true;
                if (!named_impl_method) named_impl_method = impl_method_decl;
                if (check_method_signature_compatible(impl_method, iface_method,
                                                      &substitution)) {
                    matching_impl_method = impl_method_decl;
                    break;
                }
            }
        }

        if (!matching_impl_method && found_name) {
            const ASTFuncDecl* impl_method = &named_impl_method->as.func;
            char method_name[256];
            size_t const mlen = iface_method->name_length < sizeof(method_name) - 1
                                    ? iface_method->name_length
                                    : sizeof(method_name) - 1;
            memcpy(method_name, iface_method->name, mlen);
            method_name[mlen] = '\0';
            char msg[512];
            const ASTTypeExpr* expected_return = iface_method->return_type;
            const ASTTypeExpr* actual_return = impl_method->return_type_expr;
            bool const expected_named = expected_return &&
                                       expected_return->kind <= AST_TYPE_GENERIC_PARAM;
            bool const actual_named = actual_return &&
                                     actual_return->kind <= AST_TYPE_GENERIC_PARAM;
            const char* expected_name = expected_named ? expected_return->as.named.name : "";
            size_t const expected_length = expected_named ? expected_return->as.named.length : 0;
            const char* actual_name = actual_named ? actual_return->as.named.name : "";
            size_t const actual_length = actual_named ? actual_return->as.named.length : 0;
            snprintf(msg, sizeof(msg),
                     "Method '%s' in impl block has incompatible signature "
                     "with interface '%s' (return expected=%.*s[%d] actual=%.*s[%d])",
                     method_name, iface_buffer, (int)expected_length, expected_name,
                     expected_return ? (int)expected_return->kind : -1,
                     (int)actual_length, actual_name,
                     actual_return ? (int)actual_return->kind : -1);
            semantic_add_error_symbol(analyzer, SEMANTIC_ERR_TYPE_MISMATCH,
                                      SEMANTIC_SEVERITY_ERROR, method_name, msg,
                                      (uint32_t)named_impl_method->location.line,
                                      (uint32_t)named_impl_method->location.column);
        } else if (!matching_impl_method) {
            char method_name[256];
            size_t const mlen = iface_method->name_length < sizeof(method_name) - 1
                                    ? iface_method->name_length
                                    : sizeof(method_name) - 1;
            memcpy(method_name, iface_method->name, mlen);
            method_name[mlen] = '\0';

            char msg[512];
            snprintf(msg, sizeof(msg),
                     "Type '%s' does not implement required method '%s' from interface '%s'",
                     type_buffer, method_name, iface_buffer);

            semantic_add_error_symbol(analyzer, SEMANTIC_ERR_INVALID_DECLARATION,
                                      SEMANTIC_SEVERITY_ERROR, type_buffer, msg,
                                      (uint32_t)location.line, (uint32_t)location.column);
        }
    }

    for (size_t i = 0; i < interface_decl->base_count; i++) {
        ASTTypeExpr* base_type = interface_decl->base_interfaces[i];
        ASTTypeExpr const* base_name_type = base_type;
        while (base_name_type && base_name_type->kind == AST_TYPE_APPLIED) {
            base_name_type = base_name_type->as.applied.base;
        }
        if (!base_name_type ||
            (base_name_type->kind != AST_TYPE_NAMED &&
             base_name_type->kind != AST_TYPE_GENERIC_PARAM)) {
            semantic_add_error_symbol(analyzer, SEMANTIC_ERR_INVALID_DECLARATION,
                                      SEMANTIC_SEVERITY_ERROR, iface_buffer,
                                      "Base interface must have a named type",
                                      (uint32_t)location.line, (uint32_t)location.column);
            continue;
        }
        ASTInterfaceDecl* base_decl = find_interface_decl(
            analyzer, base_name_type->as.named.name, base_name_type->as.named.length);
        if (!base_decl) {
            semantic_add_error_symbol(analyzer, SEMANTIC_ERR_UNDEFINED_TYPE,
                                      SEMANTIC_SEVERITY_ERROR,
                                      base_name_type->as.named.name,
                                      "Base interface not found during impl validation",
                                      (uint32_t)location.line, (uint32_t)location.column);
            continue;
        }
        validate_impl_block_internal(analyzer, impl_decl, base_decl, base_type,
                                     &substitution, location, false);
    }
    return analyzer->error_count == initial_errors;
}

static bool validate_impl_block(SemanticAnalyzer* analyzer, ASTImplDecl* impl_decl,
                                ASTInterfaceDecl* interface_decl, Location location) {
    return validate_impl_block_internal(analyzer, impl_decl, interface_decl,
                                        impl_decl ? impl_decl->interface_type : nullptr,
                                        nullptr, location, true);
}

/**
 * @brief Validate impl block declaration
 *
 * If the impl block implements an interface (impl Interface for Type),
 * verify all interface methods are implemented with correct signatures.
 *
 * @param analyzer Semantic analyzer
 * @param impl_decl Impl declaration to validate
 * @param location Source location for error reporting
 */
static void validate_impl_decl(SemanticAnalyzer* analyzer, ASTImplDecl* impl_decl,
                               Location location) {
    if (!analyzer || !impl_decl) {
        return;
    }

    // Check if this impl block implements an interface
    if (impl_decl->interface_name && impl_decl->interface_name_length > 0) {
        // Look up the interface
        ASTInterfaceDecl* interface_decl = find_interface_decl(analyzer, impl_decl->interface_name,
                                                               impl_decl->interface_name_length);

        if (!interface_decl) {
            // Interface not found - report error
            char iface_buffer[256];
            size_t const iface_len = impl_decl->interface_name_length < sizeof(iface_buffer) - 1
                                         ? impl_decl->interface_name_length
                                         : sizeof(iface_buffer) - 1;
            memcpy(iface_buffer, impl_decl->interface_name, iface_len);
            iface_buffer[iface_len] = '\0';

            semantic_add_error_symbol(analyzer, SEMANTIC_ERR_UNDEFINED_TYPE,
                                      SEMANTIC_SEVERITY_ERROR, iface_buffer, "Interface not found",
                                      (uint32_t)location.line, (uint32_t)location.column);
            return;
        }

        // Validate the complete contract before publishing implementation state.
        bool const valid_impl = validate_impl_block(analyzer, impl_decl, interface_decl, location);
        if (valid_impl) {
            char type_buffer[256];
            size_t const type_len = impl_decl->type_name_length < sizeof(type_buffer) - 1
                                        ? impl_decl->type_name_length
                                        : sizeof(type_buffer) - 1;
            memcpy(type_buffer, impl_decl->type_name, type_len);
            type_buffer[type_len] = '\0';
            char iface_buffer[256];
            size_t const iface_len = impl_decl->interface_name_length < sizeof(iface_buffer) - 1
                                         ? impl_decl->interface_name_length
                                         : sizeof(iface_buffer) - 1;
            memcpy(iface_buffer, impl_decl->interface_name, iface_len);
            iface_buffer[iface_len] = '\0';
            Symbol const* target_symbol = symbol_table_lookup(analyzer->symbol_table, type_buffer);
            Symbol const* interface_symbol = lookup_impl_interface_symbol(
                analyzer, impl_decl->interface_name, impl_decl->interface_name_length);
            if (target_symbol && target_symbol->type && interface_symbol &&
                interface_symbol->type) {
                if (!type_struct_add_interface(analyzer->type_ctx, target_symbol->type,
                                               interface_symbol->type)) {
                    semantic_add_error_symbol(analyzer, SEMANTIC_ERR_TYPE_MISMATCH,
                                              SEMANTIC_SEVERITY_ERROR, type_buffer,
                                              "Implementation relation requires the target type's owning context",
                                              (uint32_t)location.line, (uint32_t)location.column);
                }
            }
        }
    }

    // Validate that the target type exists
    if (impl_decl->type_name && impl_decl->type_name_length > 0) {
        char type_buffer[256];
        size_t const type_len = impl_decl->type_name_length < sizeof(type_buffer) - 1
                                    ? impl_decl->type_name_length
                                    : sizeof(type_buffer) - 1;
        memcpy(type_buffer, impl_decl->type_name, type_len);
        type_buffer[type_len] = '\0';

        Symbol const* type_sym = symbol_table_lookup(analyzer->symbol_table, type_buffer);
        if (!type_sym || (type_sym->kind != SYMBOL_STRUCT && type_sym->kind != SYMBOL_TYPE &&
                          type_sym->kind != SYMBOL_ENUM)) {
            semantic_add_error_symbol(analyzer, SEMANTIC_ERR_UNDEFINED_TYPE,
                                      SEMANTIC_SEVERITY_ERROR, type_buffer,
                                      "Type not found for impl block", (uint32_t)location.line,
                                      (uint32_t)location.column);
        }
    }
}

static bool workflow_static_callee_name(const ASTExpr* callee, std::string* out_name);

static bool workflow_choose_condition_is_decision(SemanticAnalyzer* analyzer,
                                                  const ASTExpr* condition) {
    if (analyzer == nullptr || condition == nullptr || condition->type != EXPR_CALL ||
        condition->as.call.callee == nullptr) {
        return false;
    }
    std::string qualified_name;
    if (!workflow_static_callee_name(condition->as.call.callee, &qualified_name) ||
        qualified_name.empty()) {
        return false;
    }
    Symbol const* symbol = symbol_table_lookup(analyzer->symbol_table, qualified_name.c_str());
    while (symbol != nullptr) {
        Type const* function_type = symbol->type ? type_resolve(symbol->type) : nullptr;
        if (symbol->kind == SYMBOL_FUNCTION && function_type != nullptr &&
            vj::TypeView(function_type).as_function() &&
            type_function_param_count(function_type) == condition->as.call.arg_count &&
            !type_function_is_variadic(function_type)) {
            Type const* return_type = type_resolve(type_function_return(function_type));
            ASTFuncDecl* declaration = symbol->declaration != nullptr
                ? symbol->declaration->type == DECL_FUNCTION
                    ? &symbol->declaration->as.func : nullptr
                : nullptr;
            if (return_type != nullptr &&
                vj::TypeView(return_type).kind() == vj::TypeKindEnum::Bool &&
                declaration != nullptr && !declaration->is_activity &&
                declaration->body != nullptr) {
                return true;
            }
        }
        symbol = symbol_table_overload_next(symbol);
    }
    return false;
}

static ASTFuncDecl* workflow_activity_decl_for_name(SemanticAnalyzer* analyzer,
                                                     const char* name, size_t length) {
    if (analyzer == nullptr || name == nullptr || length == 0) return nullptr;
    std::string qualified_name(name, length);
    Symbol* symbol = symbol_table_lookup(analyzer->symbol_table, qualified_name.c_str());
    while (symbol != nullptr) {
        if (symbol->declaration != nullptr && symbol->kind == SYMBOL_FUNCTION) {
            ASTDecl* declaration = symbol->declaration;
            if (declaration->type == DECL_FUNCTION && declaration->as.func.is_activity &&
                declaration->as.func.activity_effect != nullptr &&
                declaration->as.func.activity_effect_length > 0) {
                return &declaration->as.func;
            }
        }
        symbol = const_cast<Symbol*>(symbol_table_overload_next(symbol));
    }
    return nullptr;
}

static bool workflow_static_callee_name(const ASTExpr* callee, std::string* out_name) {
    if (callee == nullptr || out_name == nullptr) return false;
    if (callee->type == EXPR_IDENTIFIER) {
        if (callee->as.identifier.name == nullptr || callee->as.identifier.length == 0) {
            return false;
        }
        out_name->assign(callee->as.identifier.name, callee->as.identifier.length);
        return true;
    }
    if (callee->type == EXPR_MEMBER) {
        if (callee->as.member.member == nullptr || callee->as.member.member_length == 0 ||
            !workflow_static_callee_name(callee->as.member.object, out_name)) {
            return false;
        }
        out_name->push_back('.');
        out_name->append(callee->as.member.member, callee->as.member.member_length);
        return true;
    }
    if (callee->type == EXPR_SCOPE_ACCESS) {
        if (callee->as.scope.name == nullptr || callee->as.scope.name_length == 0 ||
            !workflow_static_callee_name(callee->as.scope.object, out_name)) {
            return false;
        }
        out_name->append("::");
        out_name->append(callee->as.scope.name, callee->as.scope.name_length);
        return true;
    }
    return false;
}

static ASTFuncDecl* workflow_activity_decl_for_callee(SemanticAnalyzer* analyzer,
                                                       const ASTExpr* callee) {
    if (analyzer == nullptr || callee == nullptr) return nullptr;

    std::string qualified_name;
    if (!workflow_static_callee_name(callee, &qualified_name)) return nullptr;
    return workflow_activity_decl_for_name(analyzer, qualified_name.c_str(), qualified_name.size());
}

static bool semantic_workflow_json_literal(const ASTExpr* expression);

static bool workflow_expression_is_activity(SemanticAnalyzer* analyzer, ASTExpr* expression) {
    if (analyzer == nullptr || expression == nullptr) return false;
    if (expression->type == EXPR_CALL && expression->as.call.workflow_with_expr != nullptr) {
        const ASTExpr* data = expression->as.call.workflow_with_expr;
        const bool literal = data->type == EXPR_INTEGER || data->type == EXPR_FLOAT ||
                             data->type == EXPR_BOOL || data->type == EXPR_STRING ||
                             data->type == EXPR_NULL || semantic_workflow_json_literal(data);
        if (!literal) return false;
    }
    ASTExpr* callee = expression->type == EXPR_CALL ? expression->as.call.callee : expression;
    ASTFuncDecl* declaration = workflow_activity_decl_for_callee(analyzer, callee);
    if (declaration == nullptr) return false;
    expression->is_workflow_activity = true;
    if (callee != nullptr) callee->is_workflow_activity = true;
    return true;
}

static bool workflow_map_body_is_activity_call(SemanticAnalyzer* analyzer,
                                                const ASTBlockStmt* block) {
    if (block == nullptr || (block->count != 1 && block->count != 2) || block->statements == nullptr ||
        block->statements[0] == nullptr || block->statements[0]->type != STMT_EXPRESSION) {
        return false;
    }
    if (block->count == 2 &&
        (block->statements[1] == nullptr || block->statements[1]->type != STMT_BLOCK ||
         block->statements[1]->as.block.workflow_control != AST_WORKFLOW_CONTROL_COMPENSATE ||
         block->statements[1]->as.block.count == 0)) {
        return false;
    }
    ASTExpr* expression = block->statements[0]->as.expression.expr;
    if (expression == nullptr || expression->type != EXPR_CALL ||
        expression->as.call.callee == nullptr) {
        return false;
    }
    return workflow_expression_is_activity(analyzer, expression);
}

static void semantic_validate_workflow_controls(SemanticAnalyzer* analyzer, ASTStmt* stmt,
                                                bool in_workflow_scope = false,
                                                bool allow_choose_mutation = false,
                                                bool allow_sequential_mutation = false) {
    if (!analyzer || !stmt) {
        return;
    }

    switch (stmt->type) {
        case STMT_BLOCK: {
            const ASTBlockStmt* block = &stmt->as.block;
            if (block->workflow_control == AST_WORKFLOW_CONTROL_CANCEL &&
                block->workflow_collection != nullptr) {
                const ASTExpr* target = block->workflow_collection;
                const bool named_scope = target->type == EXPR_IDENTIFIER &&
                    ((target->as.identifier.length == 12 &&
                      std::memcmp(target->as.identifier.name, "currentScope", 12) == 0) ||
                     (target->as.identifier.length == 11 &&
                      std::memcmp(target->as.identifier.name, "parentScope", 11) == 0));
                std::string activity_name;
                const bool valid_activity_target = !named_scope &&
                    target->type != EXPR_CALL &&
                    workflow_static_callee_name(target, &activity_name) &&
                    workflow_activity_decl_for_name(analyzer, activity_name.c_str(),
                                                    activity_name.size()) != nullptr;
                if (!named_scope && !valid_activity_target) {
                    semantic_add_error(analyzer, SEMANTIC_ERR_INVALID_OPERATION,
                                       SEMANTIC_SEVERITY_ERROR,
                                       "workflow cancel targets must be currentScope, parentScope, or a declared Activity reference",
                                       (uint32_t)stmt->location.line,
                                       (uint32_t)stmt->location.column);
                }
                break;
            }
            if ((block->workflow_control == AST_WORKFLOW_CONTROL_PARALLEL ||
                 block->workflow_control == AST_WORKFLOW_CONTROL_JOIN ||
                 block->workflow_control == AST_WORKFLOW_CONTROL_RACE) &&
                block->count < 2) {
                semantic_add_error(analyzer, SEMANTIC_ERR_INVALID_OPERATION,
                                   SEMANTIC_SEVERITY_ERROR,
                                   "workflow parallel, join all, join any, and race firstSuccess controls require at least two child scopes",
                                   (uint32_t)stmt->location.line,
                                   (uint32_t)stmt->location.column);
            }
            if (block->workflow_control == AST_WORKFLOW_CONTROL_JOIN &&
                block->workflow_join_mode != ASTWorkflowJoinMode::AST_WORKFLOW_JOIN_ALL &&
                block->workflow_join_mode != ASTWorkflowJoinMode::AST_WORKFLOW_JOIN_ANY) {
                semantic_add_error(analyzer, SEMANTIC_ERR_INVALID_OPERATION,
                                   SEMANTIC_SEVERITY_ERROR,
                                   "workflow join control requires 'all' or 'any'",
                                   (uint32_t)stmt->location.line,
                                   (uint32_t)stmt->location.column);
            }
            if (block->workflow_control == AST_WORKFLOW_CONTROL_RETRY &&
                (block->workflow_retry_max_attempts == 0 || block->count == 0)) {
                semantic_add_error(analyzer, SEMANTIC_ERR_INVALID_OPERATION,
                                   SEMANTIC_SEVERITY_ERROR,
                                   "workflow retry control requires a positive attempt count and a body",
                                   (uint32_t)stmt->location.line,
                                   (uint32_t)stmt->location.column);
            }
            if (block->workflow_control == AST_WORKFLOW_CONTROL_FOR_EACH &&
                (block->workflow_item_name == nullptr || block->workflow_item_name_length == 0 ||
                 block->workflow_collection == nullptr ||
                 block->workflow_collection->type != EXPR_IDENTIFIER ||
                 block->workflow_max_concurrency == 0 || block->count == 0)) {
                semantic_add_error(analyzer, SEMANTIC_ERR_INVALID_OPERATION,
                                   SEMANTIC_SEVERITY_ERROR,
                                   "workflow foreach and parallelFor require an item name, collection binding, positive concurrency, and body",
                                   (uint32_t)stmt->location.line,
                                   (uint32_t)stmt->location.column);
            }
            if (block->workflow_control == AST_WORKFLOW_CONTROL_MAP &&
                (block->workflow_item_name == nullptr || block->workflow_item_name_length == 0 ||
                 block->workflow_collection == nullptr ||
                 block->workflow_collection->type != EXPR_IDENTIFIER ||
                 block->workflow_result_name == nullptr || block->workflow_result_name_length == 0 ||
                 !workflow_map_body_is_activity_call(analyzer, block))) {
                semantic_add_error(analyzer, SEMANTIC_ERR_INVALID_OPERATION,
                                   SEMANTIC_SEVERITY_ERROR,
                                   "workflow map requires an item name, collection binding, result binding, one Activity call body, and at most one following compensate block",
                                   (uint32_t)stmt->location.line,
                                   (uint32_t)stmt->location.column);
            }
            if (block->workflow_control == AST_WORKFLOW_CONTROL_REDUCE &&
                (block->workflow_collection == nullptr ||
                 block->workflow_collection->type != EXPR_IDENTIFIER ||
                 block->workflow_reducer_name == nullptr || block->workflow_reducer_name_length == 0 ||
                 block->workflow_result_name == nullptr || block->workflow_result_name_length == 0 ||
                 block->count != 0 ||
                 workflow_activity_decl_for_name(analyzer, block->workflow_reducer_name,
                                                 block->workflow_reducer_name_length) == nullptr)) {
                semantic_add_error(analyzer, SEMANTIC_ERR_INVALID_OPERATION,
                                   SEMANTIC_SEVERITY_ERROR,
                                   "workflow reduce requires an aggregate binding, reducer binding, and result binding",
                                   (uint32_t)stmt->location.line,
                                   (uint32_t)stmt->location.column);
            }
            if (block->workflow_control == AST_WORKFLOW_CONTROL_CHOOSE) {
                bool saw_else = false;
                if (block->workflow_choice_arms == nullptr ||
                    block->workflow_choice_arm_count == 0) {
                    semantic_add_error(analyzer, SEMANTIC_ERR_INVALID_OPERATION,
                                       SEMANTIC_SEVERITY_ERROR,
                                       "workflow choose control requires at least one when arm",
                                       (uint32_t)stmt->location.line,
                                       (uint32_t)stmt->location.column);
                }
                for (size_t i = 0; i < block->workflow_choice_arm_count; ++i) {
                    const ASTWorkflowChoiceArm& arm = block->workflow_choice_arms[i];
                    if (arm.body == nullptr || arm.body->type != STMT_BLOCK ||
                        (arm.is_else ? (arm.condition != nullptr || saw_else ||
                                        i + 1 != block->workflow_choice_arm_count)
                                     : (arm.condition == nullptr || saw_else))) {
                        semantic_add_error(analyzer, SEMANTIC_ERR_INVALID_OPERATION,
                                           SEMANTIC_SEVERITY_ERROR,
                                           "workflow choose arms must be ordered when arms followed by an optional terminal else",
                                           (uint32_t)stmt->location.line,
                                           (uint32_t)stmt->location.column);
                    } else if (!arm.is_else && arm.condition->type == EXPR_CALL &&
                               !workflow_choose_condition_is_decision(analyzer, arm.condition)) {
                        semantic_add_error(analyzer, SEMANTIC_ERR_INVALID_OPERATION,
                                           SEMANTIC_SEVERITY_ERROR,
                                           "workflow choose call conditions require a declared zero-argument bool decision function",
                                           (uint32_t)arm.condition->location.line,
                                           (uint32_t)arm.condition->location.column);
                    }
                    saw_else = saw_else || arm.is_else;
                    semantic_validate_workflow_controls(analyzer, arm.body, true, true);
                }
            }
            const bool is_sequential_mutation_container =
                block->workflow_control == AST_WORKFLOW_CONTROL_RETRY ||
                block->workflow_control == AST_WORKFLOW_CONTROL_ONCE;
            const bool child_allow_choose_mutation =
                allow_choose_mutation &&
                block->workflow_control == AST_WORKFLOW_CONTROL_NONE;
            const bool child_allow_sequential_mutation =
                (allow_sequential_mutation &&
                 block->workflow_control == AST_WORKFLOW_CONTROL_NONE) ||
                is_sequential_mutation_container;
            for (size_t i = 0; i < block->count; ++i) {
                semantic_validate_workflow_controls(
                    analyzer, block->statements[i],
                    in_workflow_scope || block->workflow_control != AST_WORKFLOW_CONTROL_NONE,
                    child_allow_choose_mutation, child_allow_sequential_mutation);
            }
            break;
        }
        case STMT_EXPRESSION:
            {
            const bool is_activity = workflow_expression_is_activity(analyzer,
                                                                      stmt->as.expression.expr);
            const ASTExpr* expression = stmt->as.expression.expr;
            const bool is_choose_aggregate_assignment =
                allow_choose_mutation && expression != nullptr &&
                expression->type == EXPR_ASSIGNMENT &&
                expression->as.assign.target != nullptr &&
                (expression->as.assign.target->type == EXPR_MEMBER ||
                 expression->as.assign.target->type == EXPR_INDEX);
            const bool is_sequential_aggregate_assignment =
                allow_sequential_mutation && expression != nullptr &&
                expression->type == EXPR_ASSIGNMENT &&
                expression->as.assign.target != nullptr &&
                (expression->as.assign.target->type == EXPR_MEMBER ||
                 expression->as.assign.target->type == EXPR_INDEX);
            if (in_workflow_scope && !is_activity &&
                !is_choose_aggregate_assignment &&
                !is_sequential_aggregate_assignment) {
                semantic_add_error(analyzer, SEMANTIC_ERR_INVALID_OPERATION,
                                   SEMANTIC_SEVERITY_ERROR,
                                   "Workflow scopes may contain only declared Activity calls",
                                   (uint32_t)stmt->location.line,
                                   (uint32_t)stmt->location.column);
            }
            break;
            }
        case STMT_IF:
            semantic_validate_workflow_controls(analyzer, stmt->as.if_stmt.then_branch,
                                                in_workflow_scope);
            semantic_validate_workflow_controls(analyzer, stmt->as.if_stmt.else_branch,
                                                in_workflow_scope);
            break;
        case STMT_WHILE:
            semantic_validate_workflow_controls(analyzer, stmt->as.while_stmt.body,
                                                in_workflow_scope);
            break;
        case STMT_FOR:
            semantic_validate_workflow_controls(analyzer, stmt->as.for_stmt.init,
                                                in_workflow_scope);
            semantic_validate_workflow_controls(analyzer, stmt->as.for_stmt.body,
                                                in_workflow_scope);
            break;
        case STMT_FOR_IN:
            semantic_validate_workflow_controls(analyzer, stmt->as.for_in.body,
                                                in_workflow_scope);
            break;
        case STMT_DEFER:
            semantic_validate_workflow_controls(analyzer, stmt->as.defer_stmt.stmt,
                                                in_workflow_scope);
            break;
        case STMT_COMPTIME:
            semantic_validate_workflow_controls(analyzer, stmt->as.comptime.body,
                                                in_workflow_scope);
            break;
        case STMT_TRY:
            semantic_validate_workflow_controls(analyzer, stmt->as.try_catch.try_body,
                                                in_workflow_scope);
            for (size_t i = 0; i < stmt->as.try_catch.catch_count; ++i) {
                semantic_validate_workflow_controls(analyzer,
                                                    stmt->as.try_catch.catch_clauses[i].body,
                                                    in_workflow_scope);
            }
            semantic_validate_workflow_controls(analyzer, stmt->as.try_catch.finally_body,
                                                in_workflow_scope);
            break;
        case STMT_DECL:
            if (stmt->as.decl_stmt.decl && stmt->as.decl_stmt.decl->type == DECL_FUNCTION) {
                semantic_validate_workflow_controls(analyzer,
                                                    stmt->as.decl_stmt.decl->as.func.body);
            }
            break;
        default:
            break;
    }
}

static void semantic_validate_workflow_input_placement(SemanticAnalyzer* analyzer,
                                                        const ASTStmt* stmt,
                                                        bool direct_entry_body) {
    if (analyzer == nullptr || stmt == nullptr) return;
    if (stmt->type == STMT_BLOCK) {
        for (size_t index = 0; index < stmt->as.block.count; ++index) {
            const ASTStmt* child = stmt->as.block.statements[index];
            if (child == nullptr) continue;
            const bool is_input = child->type == STMT_DECL && child->as.decl_stmt.decl != nullptr &&
                child->as.decl_stmt.decl->type == DECL_VARIABLE &&
                child->as.decl_stmt.decl->as.var.is_workflow_input;
            if (is_input && !direct_entry_body) {
                semantic_add_error(analyzer, SEMANTIC_ERR_INVALID_OPERATION,
                                   SEMANTIC_SEVERITY_ERROR,
                                   "Workflow input declarations are allowed only in the workflow entry body",
                                   (uint32_t)child->location.line,
                                   (uint32_t)child->location.column);
            }
            if (child->type == STMT_BLOCK || child->type == STMT_IF ||
                child->type == STMT_WHILE || child->type == STMT_FOR ||
                child->type == STMT_FOR_IN || child->type == STMT_TRY) {
                semantic_validate_workflow_input_placement(analyzer, child, false);
            }
        }
    } else if (stmt->type == STMT_IF) {
        semantic_validate_workflow_input_placement(analyzer, stmt->as.if_stmt.then_branch, false);
        semantic_validate_workflow_input_placement(analyzer, stmt->as.if_stmt.else_branch, false);
    } else if (stmt->type == STMT_WHILE) {
        semantic_validate_workflow_input_placement(analyzer, stmt->as.while_stmt.body, false);
    } else if (stmt->type == STMT_FOR) {
        semantic_validate_workflow_input_placement(analyzer, stmt->as.for_stmt.init, false);
        semantic_validate_workflow_input_placement(analyzer, stmt->as.for_stmt.body, false);
    } else if (stmt->type == STMT_FOR_IN) {
        semantic_validate_workflow_input_placement(analyzer, stmt->as.for_in.body, false);
    } else if (stmt->type == STMT_TRY) {
        semantic_validate_workflow_input_placement(analyzer, stmt->as.try_catch.try_body, false);
        for (size_t index = 0; index < stmt->as.try_catch.catch_count; ++index) {
            semantic_validate_workflow_input_placement(analyzer,
                                                        stmt->as.try_catch.catch_clauses[index].body,
                                                        false);
        }
        semantic_validate_workflow_input_placement(analyzer, stmt->as.try_catch.finally_body, false);
    }
}

static bool semantic_workflow_json_literal(const ASTExpr* expression) {
    if (expression == nullptr) return false;
    switch (expression->type) {
        case EXPR_GROUPING:
            return semantic_workflow_json_literal(expression->as.grouping.expr);
        case EXPR_INTEGER:
        case EXPR_FLOAT:
        case EXPR_BOOL:
        case EXPR_STRING:
        case EXPR_NULL:
            return true;
        case EXPR_ARRAY:
        case EXPR_TUPLE:
            for (size_t index = 0; index < expression->as.array.count; ++index) {
                if ((expression->as.array.is_spread != nullptr &&
                     expression->as.array.is_spread[index]) ||
                    !semantic_workflow_json_literal(expression->as.array.elements[index])) {
                    return false;
                }
            }
            return true;
        case EXPR_OBJECT:
            for (size_t index = 0; index < expression->as.object_lit.field_count; ++index) {
                const ASTStructField& field = expression->as.object_lit.fields[index];
                if (field.is_spread || field.name == nullptr ||
                    !semantic_workflow_json_literal(field.value)) return false;
                for (size_t prior = 0; prior < index; ++prior) {
                    const ASTStructField& previous = expression->as.object_lit.fields[prior];
                    if (previous.name != nullptr && previous.name_length == field.name_length &&
                        std::memcmp(previous.name, field.name, field.name_length) == 0) return false;
                }
            }
            return true;
        case EXPR_STRUCT:
            if (expression->as.struct_lit.type_name == nullptr ||
                expression->as.struct_lit.type_name_length == 0) {
                return false;
            }
            for (size_t index = 0; index < expression->as.struct_lit.field_count; ++index) {
                const ASTStructField& field = expression->as.struct_lit.fields[index];
                if (field.is_spread || field.name == nullptr || field.name_length == 0 ||
                    field.value == nullptr || !semantic_workflow_json_literal(field.value)) {
                    return false;
                }
                for (size_t prior = 0; prior < index; ++prior) {
                    const ASTStructField& previous = expression->as.struct_lit.fields[prior];
                    if (previous.name != nullptr && previous.name_length == field.name_length &&
                        std::memcmp(previous.name, field.name, field.name_length) == 0) {
                        return false;
                    }
                }
            }
            return true;
        default:
            return false;
    }
}

static bool semantic_workflow_runtime_data_expression(SemanticAnalyzer* analyzer,
                                                       const ASTExpr* expression) {
    if (expression == nullptr) return false;
    switch (expression->type) {
        case EXPR_GROUPING:
            return semantic_workflow_runtime_data_expression(analyzer,
                                                              expression->as.grouping.expr);
        case EXPR_CAST:
            // Explicit workflow casts such as `projection as any` preserve
            // the owned runtime expression; validate the operand rather than
            // rejecting the cast wrapper before Workflow lowering.
            return semantic_workflow_runtime_data_expression(analyzer,
                                                              expression->as.cast.operand);
        case EXPR_CALL: {
            if (analyzer == nullptr || expression->as.call.callee == nullptr) {
                return false;
            }
            ASTFuncDecl* activity = workflow_activity_decl_for_callee(
                analyzer, expression->as.call.callee);
            if (activity != nullptr) {
                if (activity->return_type_expr != nullptr) {
                    const ASTTypeExpr* type = activity->return_type_expr;
                    return type->kind != AST_TYPE_PRIMITIVE ||
                           type->as.named.name == nullptr ||
                           type->as.named.length != 4 ||
                           std::memcmp(type->as.named.name, "void", 4) != 0;
                }
                return activity->return_type != nullptr &&
                       activity->return_type_length != 0 &&
                       !(activity->return_type_length == 4 &&
                         std::memcmp(activity->return_type, "void", 4) == 0);
            }
            const ASTExpr* callee = expression->as.call.callee;
            std::string name;
            if (!workflow_static_callee_name(callee, &name)) return false;
            if (callee->type != EXPR_IDENTIFIER) return true;
            const Symbol* symbol = symbol_table_lookup(analyzer->symbol_table, name.c_str());
            for (const Symbol* current = symbol; current != nullptr;
                 current = symbol_table_overload_next(current)) {
                if (current->kind != SYMBOL_FUNCTION || current->declaration == nullptr) continue;
                ASTDecl* declaration = current->declaration;
                if (declaration->type != DECL_FUNCTION || declaration->as.func.is_activity) continue;
                const ASTFuncDecl& function = declaration->as.func;
                if (function.return_type_expr != nullptr ||
                    (function.return_type != nullptr && function.return_type_length != 0)) {
                    return true;
                }
            }
            return false;
        }
        case EXPR_BINARY:
            return semantic_workflow_runtime_data_expression(analyzer, expression->as.binary.left) &&
                   semantic_workflow_runtime_data_expression(analyzer, expression->as.binary.right);
        case EXPR_UNARY:
            return semantic_workflow_runtime_data_expression(analyzer,
                                                              expression->as.unary.operand);
        case EXPR_TERNARY:
            return semantic_workflow_runtime_data_expression(analyzer,
                                                              expression->as.ternary.condition) &&
                   semantic_workflow_runtime_data_expression(analyzer,
                                                              expression->as.ternary.then_expr) &&
                   semantic_workflow_runtime_data_expression(analyzer,
                                                              expression->as.ternary.else_expr);
        case EXPR_INDEX:
            if (expression->as.index.array == nullptr || expression->as.index.index == nullptr ||
                !semantic_workflow_runtime_data_expression(analyzer,
                                                           expression->as.index.array)) {
                return false;
            }
            if (expression->as.index.index->type == EXPR_INTEGER) {
                return expression->as.index.index->as.integer_lit.value >= 0 &&
                       !expression->as.index.index->as.integer_lit.requires_unary_minus;
            }
            if (expression->as.index.index->type == EXPR_IDENTIFIER &&
                expression->as.index.index->as.identifier.name != nullptr &&
                expression->as.index.index->as.identifier.length != 0) return true;
            return false;
        case EXPR_INTEGER:
        case EXPR_FLOAT:
        case EXPR_BOOL:
        case EXPR_STRING:
        case EXPR_NULL:
        case EXPR_IDENTIFIER:
        case EXPR_MEMBER:
            return true;
        default:
            return false;
    }
}

static void semantic_validate_workflow_output_placement(SemanticAnalyzer* analyzer,
                                                         const ASTStmt* stmt,
                                                         bool direct_entry_body) {
    if (analyzer == nullptr || stmt == nullptr) return;
    if (stmt->type == STMT_BLOCK) {
        for (size_t index = 0; index < stmt->as.block.count; ++index) {
            const ASTStmt* child = stmt->as.block.statements[index];
            if (child == nullptr) continue;
            if (child->type == STMT_RETURN &&
                (child->as.return_stmt.is_workflow_output || child->as.return_stmt.is_workflow_publish ||
                 child->as.return_stmt.is_workflow_artifact) &&
                !direct_entry_body) {
                semantic_add_error(analyzer, SEMANTIC_ERR_INVALID_OPERATION,
                                   SEMANTIC_SEVERITY_ERROR,
                                   "Workflow data statements are allowed only in the workflow entry body",
                                   (uint32_t)child->location.line,
                                   (uint32_t)child->location.column);
            }
            if (child->type == STMT_RETURN &&
                (child->as.return_stmt.is_workflow_output || child->as.return_stmt.is_workflow_publish ||
                 child->as.return_stmt.is_workflow_artifact) &&
                child->as.return_stmt.value != nullptr) {
                const ASTExpr* value = child->as.return_stmt.value;
                const bool json_literal = semantic_workflow_json_literal(value);
                if (!json_literal && value->type != EXPR_IDENTIFIER &&
                    !semantic_workflow_runtime_data_expression(analyzer, value)) {
                    semantic_add_error(analyzer, SEMANTIC_ERR_INVALID_OPERATION,
                                       SEMANTIC_SEVERITY_ERROR,
                                       "Workflow data statement requires a scalar, static JSON literal, workflow input reference, or evaluator-compatible expression",
                                       (uint32_t)child->location.line,
                                       (uint32_t)child->location.column);
                }
            }
            if (child->type == STMT_BLOCK || child->type == STMT_IF ||
                child->type == STMT_WHILE || child->type == STMT_FOR ||
                child->type == STMT_FOR_IN || child->type == STMT_TRY) {
                semantic_validate_workflow_output_placement(analyzer, child, false);
            }
        }
    } else if (stmt->type == STMT_IF) {
        semantic_validate_workflow_output_placement(analyzer, stmt->as.if_stmt.then_branch, false);
        semantic_validate_workflow_output_placement(analyzer, stmt->as.if_stmt.else_branch, false);
    } else if (stmt->type == STMT_WHILE) {
        semantic_validate_workflow_output_placement(analyzer, stmt->as.while_stmt.body, false);
    } else if (stmt->type == STMT_FOR) {
        semantic_validate_workflow_output_placement(analyzer, stmt->as.for_stmt.init, false);
        semantic_validate_workflow_output_placement(analyzer, stmt->as.for_stmt.body, false);
    } else if (stmt->type == STMT_FOR_IN) {
        semantic_validate_workflow_output_placement(analyzer, stmt->as.for_in.body, false);
    } else if (stmt->type == STMT_TRY) {
        semantic_validate_workflow_output_placement(analyzer, stmt->as.try_catch.try_body, false);
        for (size_t index = 0; index < stmt->as.try_catch.catch_count; ++index) {
            semantic_validate_workflow_output_placement(analyzer,
                                                         stmt->as.try_catch.catch_clauses[index].body,
                                                         false);
        }
        semantic_validate_workflow_output_placement(analyzer, stmt->as.try_catch.finally_body, false);
    }
}

static void semantic_validate_decl(SemanticAnalyzer* analyzer, ASTDecl* decl,
                                   bool validate_workflow) {
    if (!analyzer || !decl) {
        return;
    }

    if (decl->type == DECL_EXPORT) {
        auto* contained = semantic_unwrap_export_decl(decl);
        if (contained && contained != decl)
            semantic_validate_decl(analyzer, contained, validate_workflow);
        return;
    }
    if (decl->type == DECL_MODULE) {
        const auto& module = decl->as.module;
        const std::string name(module.name, module.name_length);
        auto* symbol = symbol_table_lookup_local(analyzer->symbol_table, name.c_str());
        if (!symbol || symbol->declaration != decl || !symbol->namespace_scope) {
            semantic_add_error(analyzer, SEMANTIC_ERR_INTERNAL, SEMANTIC_SEVERITY_ERROR,
                "Module validation lacks its collected scope", decl->location.line, decl->location.column);
            return;
        }
        auto* previous = analyzer->symbol_table->current_scope;
        analyzer->symbol_table->current_scope = symbol->namespace_scope;
        for (size_t index = 0; index < module.decl_count; ++index)
            semantic_validate_decl(analyzer, module.declarations[index], validate_workflow);
        analyzer->symbol_table->current_scope = previous;
        return;
    }

    // Special validation for interface declarations
    if (decl->type == DECL_INTERFACE) {
        validate_interface_decl(analyzer, &decl->as.interface_decl, decl->location);
        return;  // Interface validation is complete, don't do further type checking
    }

    if (validate_workflow && decl->type == DECL_FUNCTION) {
        semantic_validate_workflow_controls(analyzer, decl->as.func.body);
        semantic_validate_workflow_input_placement(analyzer, decl->as.func.body, true);
        semantic_validate_workflow_output_placement(analyzer, decl->as.func.body, true);
    }

    // Note: Actual type checking is done by the caller in the main validation loop
    // This function only handles special semantic validation like interface implementation
}



// ============================================================================
// Lambda Analysis
// ============================================================================

void semantic_infer_lambda_param_types(SemanticAnalyzer* analyzer, ASTLambdaExpr* lambda,
                                       Type* expected_type) {
    if (!analyzer || !lambda) {
        return;
    }

    // If we have an expected function type, use its parameter types
    TypeFunction const* func_type =
        expected_type ? vj::TypeView(expected_type).as_function() : nullptr;
    if (func_type) {

        // Match parameter count
        size_t const min_count = lambda->param_count < func_type->param_count
                                     ? lambda->param_count
                                     : func_type->param_count;

        for (size_t i = 0; i < min_count; i++) {
            // Only infer if parameter doesn't have explicit type
            if (!lambda->params[i].type_name || lambda->params[i].type_name_length == 0) {
                // Store inferred type in symbol table
                if (analyzer->symbol_table && lambda->params[i].name) {
                    // Create null-terminated copy of parameter name
                    char param_buffer[256];
                    size_t const param_len =
                        lambda->params[i].name_length < sizeof(param_buffer) - 1
                            ? lambda->params[i].name_length
                            : sizeof(param_buffer) - 1;
                    memcpy(param_buffer, lambda->params[i].name, param_len);
                    param_buffer[param_len] = '\0';

                    Symbol* sym = symbol_table_lookup(analyzer->symbol_table, param_buffer);
                    if (sym) {
                        symbol_set_type(sym, func_type->param_types[i]);
                    }
                }
            }
        }
    }
}

Type* semantic_infer_lambda_return_type(SemanticAnalyzer* analyzer, ASTLambdaExpr* lambda,
                                        Scope* lambda_scope) {
    (void)lambda_scope;  // May be used for future enhancements

    if (!analyzer || !lambda) {
        return type_error(analyzer ? analyzer->type_ctx : nullptr);
    }

    // If we're inside a function, we need to make its parameters available
    // for lambda type inference (for closures)
    bool entered_func_scope = false;
    if (analyzer->current_function_decl && analyzer->current_function_decl->type == DECL_FUNCTION) {
        ASTFuncDecl const* func = &analyzer->current_function_decl->as.func;

        // Enter function scope before lambda scope
        char name_buffer[256];
        size_t const copy_len = func->name_length < sizeof(name_buffer) - 1
                                    ? func->name_length
                                    : sizeof(name_buffer) - 1;
        memcpy(name_buffer, func->name, copy_len);
        name_buffer[copy_len] = '\0';

        // This is a temporary scope just for type inference
        semantic_enter_scope(analyzer, SCOPE_BLOCK, name_buffer);
        entered_func_scope = true;

        // Define function parameters in this temporary scope
        // Look up function symbol to get parameter types
        Symbol const* func_sym = symbol_table_lookup(analyzer->symbol_table, name_buffer);
        for (size_t j = 0; j < func->param_count; j++) {
            ASTParam const* param = &func->params[j];
            if (param->name && param->name_length > 0) {
                char param_name[256];
                size_t const param_len = param->name_length < sizeof(param_name) - 1
                                             ? param->name_length
                                             : sizeof(param_name) - 1;
                memcpy(param_name, param->name, param_len);
                param_name[param_len] = '\0';

                SourceLocation const loc{};
                Symbol* param_sym = symbol_table_define(analyzer->symbol_table, param_name,
                                                        SYMBOL_PARAMETER, SYMBOL_FLAG_NONE, loc);
                auto const* function_view =
                    func_sym && func_sym->type
                        ? vj::TypeView(type_resolve(func_sym->type)).as_function()
                        : nullptr;
                if (param_sym && function_view && j < function_view->param_count &&
                    function_view->param_types) {
                    Type* param_type = function_view->param_types[j];
                    symbol_set_type(param_sym, param_type);
                }
            }
        }
    }

    Type* result = nullptr;

    if (lambda->is_expression && lambda->body_expr) {
        // Expression body: return type is the expression type
        // If the body is itself a lambda (nested lambda), use semantic_analyze_lambda
        // to ensure proper capture analysis
        if (lambda->body_expr->type == EXPR_LAMBDA) {
            result = semantic_analyze_lambda(analyzer, lambda->body_expr, nullptr);
        } else {
            TypeChecker type_checker;
            if (!type_checker_init(&type_checker, analyzer->type_ctx, analyzer->symbol_table,
                                   analyzer->arena)) {
                if (entered_func_scope) {
                    semantic_exit_scope(analyzer);
                }
                return type_error(analyzer->type_ctx);
            }
            type_checker_set_module_loader(&type_checker, analyzer->module_loader);
            type_checker_set_package_session(&type_checker, analyzer->package_session);
            type_checker_set_checked_call_facts(&type_checker, &analyzer->checked_call_facts, &analyzer->checked_call_fact_keys);
    type_checker_set_checked_body_summaries(&type_checker, &analyzer->checked_body_summaries, &analyzer->checked_global_summaries);
            type_checker.current_function_decl = analyzer->current_function_decl &&
                analyzer->current_function_decl->type == DECL_FUNCTION
                ? &analyzer->current_function_decl->as.func : nullptr;
            type_checker_set_source_path(&type_checker, analyzer->source_path);

            result = type_check_expr(&type_checker, lambda->body_expr);
            type_checker_destroy(&type_checker);
        }
    } else if (lambda->body_block) {
        // Block body: analyze return statements
        // For now, use the type checker's function analysis
        TypeChecker type_checker;
        if (!type_checker_init(&type_checker, analyzer->type_ctx, analyzer->symbol_table,
                               analyzer->arena)) {
            if (entered_func_scope) {
                semantic_exit_scope(analyzer);
            }
            return type_error(analyzer->type_ctx);
        }
        type_checker_set_module_loader(&type_checker, analyzer->module_loader);
        type_checker_set_package_session(&type_checker, analyzer->package_session);
        type_checker_set_checked_call_facts(&type_checker, &analyzer->checked_call_facts, &analyzer->checked_call_fact_keys);
    type_checker_set_checked_body_summaries(&type_checker, &analyzer->checked_body_summaries, &analyzer->checked_global_summaries);
        type_checker.current_function_decl = analyzer->current_function_decl &&
            analyzer->current_function_decl->type == DECL_FUNCTION
            ? &analyzer->current_function_decl->as.func : nullptr;
        type_checker_set_source_path(&type_checker, analyzer->source_path);

        // Enter function context
        type_checker_enter_function(&type_checker, type_unknown(analyzer->type_ctx), "<lambda>");
        type_check_stmt(&type_checker, lambda->body_block);

        result = type_void(analyzer->type_ctx);
        if (type_checker.current_function && type_checker.current_function->has_return) {
            result = type_checker.current_function->return_type;
        }

        type_checker_exit_function(&type_checker);
        type_checker_destroy(&type_checker);
    } else {
        result = type_void(analyzer->type_ctx);
    }

    // Exit the function scope we entered
    if (entered_func_scope) {
        semantic_exit_scope(analyzer);
    }

    return result;
}

Type* semantic_analyze_lambda(SemanticAnalyzer* analyzer, ASTExpr* expr, Type* expected_type) {
    if (!analyzer || !expr || expr->type != EXPR_LAMBDA) {
        return type_error(analyzer ? analyzer->type_ctx : nullptr);
    }

    ASTLambdaExpr* lambda = &expr->as.lambda;

    // Enter lambda scope
    Scope* lambda_scope = semantic_enter_scope(analyzer, SCOPE_LAMBDA, "<lambda>");
    if (!lambda_scope) {
        return type_error(analyzer->type_ctx);
    }

    // 1. Infer parameter types from expected type
    semantic_infer_lambda_param_types(analyzer, lambda, expected_type);

    // 2. Register parameters in scope
    std::vector<Type*> param_types(lambda->param_count);
    for (size_t i = 0; i < lambda->param_count; i++) {
        Type* param_type = type_unknown(analyzer->type_ctx);

        // Try explicit type annotation
        if (lambda->params[i].type_name && lambda->params[i].type_name_length > 0) {
            param_type = semantic_resolve_type(analyzer, lambda->params[i].type_name,
                                               lambda->params[i].type_name_length);
        }
        // Or inferred from expected type
        else if (expected_type) {
            auto const* function_view = vj::TypeView(expected_type).as_function();
            if (function_view && i < function_view->param_count && function_view->param_types) {
                param_type = function_view->param_types[i];
            }
        }

        param_types[i] = param_type;

        // Register in symbol table
        // Create null-terminated copy of parameter name
        char* param_name =
            static_cast<char*>(arena_alloc(analyzer->arena, lambda->params[i].name_length + 1));
        if (param_name) {
            memcpy(param_name, lambda->params[i].name, lambda->params[i].name_length);
            param_name[lambda->params[i].name_length] = '\0';

            SourceLocation const loc = {.filename = nullptr,
                                        .line = (uint32_t)expr->location.line,
                                        .column = (uint32_t)expr->location.column,
                                        .offset = 0};
            Symbol* sym = symbol_table_define(analyzer->symbol_table, param_name,
                                              SYMBOL_PARAMETER, SYMBOL_FLAG_NONE, loc);
            if (sym) {
                symbol_set_type(sym, param_type);
            }
        }
    }

    // Lexical lookup already traverses enclosing scopes. Captures describe
    // environment transport; they must not create replacement declarations.

    // 4. Infer return type
    Type* return_type = semantic_infer_lambda_return_type(analyzer, lambda, lambda_scope);
    auto const* expected_function =
        expected_type ? vj::TypeView(expected_type).as_function() : nullptr;
    if (expected_function && expected_function->return_type &&
        vj::TypeView(expected_function->return_type).kind() == vj::TypeKindEnum::Any) {
        return_type = expected_function->return_type;
    }

    // 5. Build function type
    Type* callable_return = lambda->is_async
        ? vj::semantic::type_task(analyzer->type_ctx, return_type) : return_type;
    if (!callable_return) {
        semantic_exit_scope(analyzer);
        return type_error(analyzer->type_ctx);
    }
    Type* func_type =
        type_function(analyzer->type_ctx, param_types.data(), lambda->param_count, callable_return,
                      lambda->param_count > 0 &&
                          lambda->params[lambda->param_count - 1].is_variadic);
    semantic_apply_param_arity(func_type, lambda->params, lambda->param_count);

    // Store inferred type
    lambda->inferred_type = func_type;

    // Exit scope
    semantic_exit_scope(analyzer);

    return func_type;
}

}  // namespace vj::semantic
#include "vj/ast.hpp"
