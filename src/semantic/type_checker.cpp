/**
 * @file type_checker.c
 * @brief Type Checker Implementation for vjlanguage
 * @author vjlanguage Team
 * @version 0.1.0
 * @date 2026
 *
 * This file implements the type checking system including:
 * - Expression type inference and validation
 * - Statement type checking (control flow, returns)
 * - Declaration type checking (variables, functions)
 * - Symbol table integration for name resolution
 * - Error reporting with detailed messages
 */

#include <limits>
#include <unordered_set>
#include <vector>

#include "vj/arena.hpp"
#include "vj/ast.hpp"
#include "vj/ast_clone.hpp"
#include "vj/ast_visitor.hpp"
using enum ASTDeclType;
#include "vj/ast.hpp"
using enum ASTExprType;
#include "vj/ast.hpp"
using enum ASTStmtType;
#include "vj/hashtable.hpp"
#include "vj/type_guard.hpp"
#include "vj/type_checker.hpp"
#include "vj/checked_function_parameters.hpp"
#include "vj/checked_parameter_environment.hpp"
#include "vj/type_substitution_graph.hpp"
#include "vj/compiler_host_contract.hpp"
#include "vj/semantic/call_candidate.hpp"
#include "vj/semantic/match_coverage.hpp"
#include "vj/type_compat.hpp"
using enum TypeKind;
using enum TypeFlags;
#include "vj/comptime_eval.hpp"
#include "vj/scope.hpp"
#include "vj/symbol_table.hpp"
#include "vj/token.hpp"
#include "vj/type.hpp"
#include "vj/source_task_contract.hpp"
#include "vj/checked_module_function.hpp"
#include "vj/type_view.hpp"
#include "../module/intrinsic_module_provider.hpp"

namespace vj::semantic {
bool type_struct_set_defining_module(TypeContext*, Type*, const char*);
bool type_struct_set_declaration_offset(Type*, size_t);
}

using enum ASTPatternKind;
using enum ASTTypeExprKind;
using enum ASTWorkflowControlKind;
#include "vj/module.hpp"
#include "vj/platform.hpp"
#include "vj/type_checker_impl.hpp"
#include "vj/semantic_analyzer.hpp"
#include "vj/package_compilation.hpp"

#include <stdio.h>
#include <string.h>
#include <stdarg.h>
#include <stdlib.h>
#include <functional>
#include <chrono>
#include <cstdint>
#include <new>
#include <algorithm>

#define type_checker_init type_checker_init_impl
#define type_checker_set_module_loader type_checker_set_module_loader_impl
#define type_checker_set_package_session type_checker_set_package_session_impl
#define type_checker_set_checked_call_facts type_checker_set_checked_call_facts_impl
#define type_checker_set_checked_body_summaries type_checker_set_checked_body_summaries_impl
#define type_checker_set_source_path type_checker_set_source_path_impl
#define type_checker_destroy type_checker_destroy_impl
#define type_checker_reset type_checker_reset_impl
#define type_check_program type_check_program_impl
#define type_check_decl type_check_decl_impl
#define type_check_var_decl type_check_var_decl_impl
#define type_check_func_decl type_check_func_decl_impl
#define type_check_destruct_decl type_check_destruct_decl_impl
#define type_check_stmt type_check_stmt_impl
#define type_check_expr_stmt type_check_expr_stmt_impl
#define type_check_block_stmt type_check_block_stmt_impl
#define type_check_if_stmt type_check_if_stmt_impl
#define type_check_while_stmt type_check_while_stmt_impl
#define type_check_for_stmt type_check_for_stmt_impl
#define type_check_for_in_stmt type_check_for_in_stmt_impl
#define type_check_return_stmt type_check_return_stmt_impl
#define type_check_break_stmt type_check_break_stmt_impl
#define type_check_continue_stmt type_check_continue_stmt_impl
#define type_check_expr type_check_expr_impl
#define type_check_literal type_check_literal_impl
#define type_check_integer type_check_integer_impl
#define type_check_float type_check_float_impl
#define type_check_string type_check_string_impl
#define type_check_bool type_check_bool_impl
#define type_check_null type_check_null_impl
#define type_check_array_literal type_check_array_literal_impl
#define type_check_identifier type_check_identifier_impl

#define type_check_call type_check_call_impl
#define type_check_member type_check_member_impl
#define type_check_index type_check_index_impl
#define type_check_assignment type_check_assignment_impl
#define type_check_lambda type_check_lambda_impl
#define type_check_struct_literal type_check_struct_literal_impl
#define type_check_binary type_check_binary_impl
#define type_check_unary type_check_unary_impl
#define type_check_ternary type_check_ternary_impl
#define type_checker_add_error type_checker_add_error_impl
#define type_checker_add_error_fmt type_checker_add_error_fmt_impl
#define type_checker_has_errors type_checker_has_errors_impl
#define type_checker_has_warnings type_checker_has_warnings_impl
#define type_checker_error_count type_checker_error_count_impl
#define type_checker_get_error type_checker_get_error_impl
#define type_checker_print_errors type_checker_print_errors_impl
#define type_is_arithmetic type_is_arithmetic_impl
#define type_is_comparable type_is_comparable_impl
#define type_is_equatable type_is_equatable_impl
#define type_is_logical type_is_logical_impl
#define type_binary_result type_binary_result_impl
#define type_unary_result type_unary_result_impl
#define type_checker_enter_function type_checker_enter_function_impl
#define type_checker_exit_function type_checker_exit_function_impl
#define type_checker_enter_loop type_checker_enter_loop_impl
#define type_checker_exit_loop type_checker_exit_loop_impl
#define type_checker_in_function type_checker_in_function_impl
#define type_checker_in_loop type_checker_in_loop_impl
#define type_checker_current_return_type type_checker_current_return_type_impl
#define type_checker_resolve_type type_checker_resolve_type_impl
#define type_checker_resolve_type_expr type_checker_resolve_type_expr_impl
#define type_error_code_name type_error_code_name_impl
#define type_checker_types_compatible_cached type_checker_types_compatible_cached_impl
#define type_checker_get_stats type_checker_get_stats_impl
#define type_checker_print_stats type_checker_print_stats_impl
#define type_checker_clear_caches type_checker_clear_caches_impl
#define type_checker_enter_generic type_checker_enter_generic_impl
#define type_checker_exit_generic type_checker_exit_generic_impl
#define type_checker_lookup_type_param type_checker_lookup_type_param_impl
#define type_checker_in_generic_context type_checker_in_generic_context_impl
#define type_checker_infer_type_args type_checker_infer_type_args_impl
#define type_checker_generic_error type_checker_generic_error_impl

namespace vj::semantic {

static std::vector<CheckedParameterBound> checked_parameter_assumptions(const TypeChecker* checker) {
    std::vector<CheckedParameterBound> facts;
    for (const auto* scope=checker->current_generic;scope;scope=scope->parent)
        for (std::size_t i=0;i<scope->param_count;++i)
            if (scope->param_constraints[i]) {
                const auto* variable=scope->param_types[i];
                if (variable && variable->kind==TypeKind::TYPE_VAR)
                    facts.push_back({variable->as.var.origin,scope->param_constraints[i]});
            }
    return facts;
}
static Type* type_checker_instantiate(TypeChecker* checker,Type* generic,Type** arguments,std::size_t count) {
    const auto facts=checked_parameter_assumptions(checker);
    return vj::semantic::type_instantiate(checker->types,generic,arguments,count,facts);
}

static bool is_builtin_exception_type_name(const char* name, size_t length) {
    static const char* const names[] = {
        "Error", "TypeError", "ValueError", "IndexError", "KeyError", "NameError",
        "AttributeError", "RuntimeError", "MemoryError", "IOError", "AssertionError",
        "ImportError", "SyntaxError", "Exception"};
    for (const char* candidate : names) {
        const size_t candidate_length = strlen(candidate);
        if (candidate_length == length && memcmp(candidate, name, length) == 0) return true;
    }
    return false;
}

static bool type_checker_default_expr_is_self_contained(const ASTExpr* expr);
static bool type_checker_collect_enum_constructor_generic_arg(
    TypeChecker* checker, const ASTTypeExpr* declared_type, Type* actual_type,
    const ASTEnumDecl* enum_decl, Type** enum_args, size_t enum_arg_count);
static Type* type_checker_resolve_enum_pattern_payload_type(
    TypeChecker* checker, const ASTTypeExpr* type_expr, const ASTEnumDecl* enum_decl,
    VJModule* owner_module, Type* subject_type);
static bool type_checker_validate_match_pattern(TypeChecker* checker,
                                                const ASTPattern* pattern,
                                                Type* subject_type);
static VJModule* type_checker_resolve_enum_variant_owner(TypeChecker* checker,
                                                         const Symbol* variant);

static void type_checker_debug_mismatch(const char* phase, const Type* expected,
                                        const Type* actual, Location location) {
    const char* enabled = vj_platform_getenv("VJ_DEBUG_TYPE_MISMATCH");
    if (!enabled || strcmp(enabled, "1") != 0) {
        return;
    }

    char expected_buf[256];
    char actual_buf[256];
    type_to_string(expected, expected_buf, sizeof(expected_buf));
    type_to_string(actual, actual_buf, sizeof(actual_buf));
    fprintf(stderr, "[type-debug] %s line=%zu col=%zu expected=%s actual=%s\n", phase,
            location.line, location.column, expected_buf, actual_buf);
}


static bool type_checker_is_private_builtin_name(const char* name) {
    return (name != nullptr) && name[0] == '_' && name[1] != '\0';
}

static bool type_checker_path_ends_with(const char* path, const char* suffix) {
    if (!path || !suffix) return false;
    size_t const path_len = strlen(path);
    size_t const suffix_len = strlen(suffix);
    return path_len >= suffix_len && strcmp(path + path_len - suffix_len, suffix) == 0;
}

static bool type_checker_source_owns_builtin(const char* source_path, const char* owner_module) {
    if (!source_path || !owner_module) {
        return false;
    }
    if (vj_intrinsic_module_by_virtual_path(source_path))
        return vj_intrinsic_module_owns_builtin(source_path, owner_module);

    const char* module_name = nullptr;
    if (strncmp(owner_module, "std.", 4) == 0) {
        const auto cpp_source_prefix = "/engine/vj/cpp/std/";
        const auto product_source_prefix = "/engine/vj/cpp/product/std/";
        const auto legacy_source_prefix = "/stdlib/std/";
        module_name = owner_module + 4;
        size_t module_path_length = 0;
        char module_path[256];
        for (const char* cursor = module_name; *cursor && module_path_length + 1 < sizeof(module_path); ++cursor)
            module_path[module_path_length++] = *cursor == '.' ? '/' : *cursor;
        module_path[module_path_length] = '\0';
        char candidate[320];
        snprintf(candidate, sizeof(candidate), "%s%s.vj", cpp_source_prefix, module_path);
        if (type_checker_path_ends_with(source_path, candidate) ||
            type_checker_path_ends_with(source_path, candidate + 1)) return true;
        snprintf(candidate, sizeof(candidate), "%s%s.vj", product_source_prefix, module_path);
        if (type_checker_path_ends_with(source_path, candidate) ||
            type_checker_path_ends_with(source_path, candidate + 1)) return true;
        snprintf(candidate, sizeof(candidate), "%s%s.vj", legacy_source_prefix, module_path);
        return type_checker_path_ends_with(source_path, candidate) ||
            type_checker_path_ends_with(source_path, candidate + 1);
    } else {
        return false;
    }
}

static bool type_checker_current_program_owns_builtin(const TypeChecker* checker,
                                                      const char* owner_module) {
    if (!checker || !owner_module) return false;
    const auto* loader = checker->module_loader;
    if (loader && loader->cache && checker->current_program) {
        for (size_t index = 0; index < loader->cache->module_count; ++index) {
            const auto* module = loader->cache->module_list[index];
            if (module && module->ast == checker->current_program && module->resolved_path &&
                type_checker_source_owns_builtin(module->resolved_path, owner_module)) return true;
        }
    }
    return type_checker_source_owns_builtin(checker->source_path, owner_module);
}

static bool type_checker_can_access_private_builtin(const TypeChecker* checker,
                                                    const Symbol* symbol) {
    if (!checker || !symbol) {
        return false;
    }
#ifdef VJ_CPP_PRODUCT_EXECUTION
    if (symbol->flags & SYMBOL_FLAG_COMPILER_PRIVATE) {
        if (!symbol->name || !symbol->module_path) return false;
        const bool task_builtin = std::strcmp(symbol->name, "_task_close") == 0 ||
            std::strcmp(symbol->name, "_task_is_ready") == 0;
        const bool event_loop_builtin = std::strcmp(symbol->name, "_event_loop_next_tick_enqueue") == 0;
        const bool event_loop_await_builtin = std::strcmp(symbol->name, "_event_loop_next_tick_await") == 0;
        const bool event_loop_external_callback_builtin =
            std::strcmp(symbol->name, "_event_loop_external_callback_enqueue") == 0;
        return ((task_builtin && std::strcmp(symbol->module_path, "std.task") == 0) ||
                ((event_loop_builtin || event_loop_await_builtin || event_loop_external_callback_builtin) &&
                 std::strcmp(symbol->module_path, "std.eventLoop") == 0)) &&
            type_checker_current_program_owns_builtin(checker, symbol->module_path);
    }
    const auto* contract=vj_compiler_host_contract(static_cast<VJCompilerHostIdentity>(symbol->compiler_host_identity));
    if (contract && contract->publication==VJCompilerHostPublication::SourceIntrinsic) {
        const auto* loader=checker->module_loader;
        if (loader && loader->cache && checker->current_program) {
            for (size_t index=0;index<loader->cache->module_count;++index) {
                const auto* module=loader->cache->module_list[index];
                if (!module || module->ast!=checker->current_program || !module->resolved_path) continue;
                const auto* owner=module_compiler_intrinsic_owner(module);
                if (owner) {
                    return symbol->module_path && !std::strcmp(owner,symbol->module_path);
                }
            }
        }
    }
#endif
    if (type_checker_current_program_owns_builtin(checker, symbol->module_path)) {
        return true;
    }
    // Object CRUD natives are shared by the std.json and std.object facades.
    // Ownership stays recorded as std.json for ABI/history, but std.object is an
    // intentional co-owner of the `_json_object_*` / `_json_as_object` surface.
    if (symbol->module_path && strcmp(symbol->module_path, "std.json") == 0 && symbol->name &&
        (strncmp(symbol->name, "_json_object_", 13) == 0 ||
         strcmp(symbol->name, "_json_as_object") == 0)) {
        return type_checker_current_program_owns_builtin(checker, "std.object");
    }
    return false;
}




static bool type_checker_module_ready_for_lookup(const VJModule* module) {
    return module_is_ready_for_semantic_reuse(module);
}

static VJModule* type_checker_resolve_module_symbol_module_with_error(
    TypeChecker* checker, const Symbol* module_sym, const char** loader_error_out) {
    if (loader_error_out) {
        *loader_error_out = nullptr;
    }
    if (!module_sym || module_sym->kind != SYMBOL_MODULE) {
        return nullptr;
    }
    return module_loader_resolve_symbol_owner(
        checker ? static_cast<VJModuleLoader*>(checker->module_loader) : nullptr, module_sym,
        checker ? checker->source_path : nullptr, loader_error_out);
}

static VJModule* type_checker_resolve_module_symbol_module(TypeChecker* checker,
                                                           const Symbol* module_sym) {
    return type_checker_resolve_module_symbol_module_with_error(checker, module_sym, nullptr);
}

// Forward declarations
Type* type_check_match(TypeChecker* checker, const ASTExpr* expr);
static Type* type_check_match_with_expected(TypeChecker* checker, const ASTExpr* expr,
                                            Type* expected_type);
Type* type_check_cast(TypeChecker* checker, const ASTExpr* expr);
Type* type_check_scope_access(TypeChecker* checker, const ASTExpr* expr);

static bool type_checker_is_identifier_named(const ASTExpr* expr, const char* name);
static Type* type_checker_specialize_builtin_call_return(TypeChecker* checker,
                                                         const ASTExpr* expr);
static Type* type_check_struct_literal_with_expected(TypeChecker* checker,
                                                     const ASTExpr* expr,
                                                     Type* expected_type);
enum class ExpectedConversionOwner { Expression, EnclosingUse };
enum class ExpressionCompletionOwner { CurrentCheck, ExpectedCheck };
static Type* check_expression(TypeChecker* checker, const ASTExpr* expr,
                              ExpressionCompletionOwner completion_owner);
static Type* type_check_expr_with_expected(TypeChecker* checker, const ASTExpr* expr,
    Type* expected_type, ExpectedConversionOwner owner = ExpectedConversionOwner::Expression);
static bool checked_borrowable_access_chain(const ASTExpr* node, size_t depth = 0) {
    if (!node || depth > 256) return false;
    if (node->type == ASTExprType::EXPR_IDENTIFIER) return true;
    if (node->type == ASTExprType::EXPR_MEMBER)
        return checked_borrowable_access_chain(node->as.member.object, depth + 1);
    if (node->type == ASTExprType::EXPR_INDEX) {
        const auto* index = node->as.index.index;
        return index && (index->type == ASTExprType::EXPR_INTEGER ||
            index->type == ASTExprType::EXPR_IDENTIFIER) &&
            checked_borrowable_access_chain(node->as.index.array, depth + 1);
    }
    return false;
}

struct CheckedExpressionPublication {
    CheckedBodySummary* summary = nullptr;
    CheckedBodySummary::ExpressionPosition* position = nullptr;
};

static void publish_checked_body_fact(TypeChecker* checker, CheckedBodyFact::Kind kind,
                                      const ASTExpr* expression, const ASTDecl* declaration,
                                      const ASTPattern* pattern,
                                      const CheckedExpressionPublication* publication = nullptr);
static CheckedExpressionPublication register_checked_expression(
    TypeChecker* checker, const ASTExpr* expression);
static void publish_checked_struct_literal_fields(
    const CheckedBodySummary& summary, const ASTExpr* expression,
    CheckedExpressionStructure& structure);
static bool publish_checked_formals(TypeChecker* checker, const ASTParam* parameters,
    size_t parameter_count, const Type* signature, bool implicit_receiver,
    const Symbol* receiver_binding, const Symbol* receiver_alias,
    const ASTCheckedFormal*& published, size_t& published_count) {
    published = nullptr;
    published_count = 0;
    const size_t receiver_offset = implicit_receiver ? 1 : 0;
    if (parameter_count > SIZE_MAX - receiver_offset ||
        (parameter_count && !parameters)) return false;
    const size_t count = parameter_count + receiver_offset;
    if (!signature || signature->kind != TYPE_FUNCTION ||
        signature->as.function.param_count != count ||
        count > SIZE_MAX / sizeof(ASTCheckedFormal) ||
        (count && !signature->as.function.param_types)) return false;
    auto* formals = count ? static_cast<ASTCheckedFormal*>(
        arena_alloc(checker->arena, count * sizeof(ASTCheckedFormal))) : nullptr;
    if (count && !formals) return false;
    for (size_t index = 0; index < count; ++index) {
        const Symbol* binding = implicit_receiver && index == 0 ? receiver_binding :
            parameters[index - receiver_offset].checked_binding;
        const Type* type = signature->as.function.param_types[index];
        const Symbol* alias = index == 0 && receiver_binding ? receiver_alias : nullptr;
        if (!binding || !type || !type_equal(binding->type, type) ||
            (alias && !type_equal(alias->type, type))) return false;
        formals[index] = {binding, type, alias};
    }
    published = formals;
    published_count = count;
    return true;
}

static bool publish_checked_call_arguments(TypeChecker* checker, ASTCallExpr& call,
                                           size_t receiver_count, const Symbol* target,
                                           Type* signature) {
    if (receiver_count > 1 || call.arg_count > SIZE_MAX - receiver_count ||
        (call.arg_count && !call.arguments)) return false;
    if (!signature || signature->kind != TYPE_FUNCTION ||
        signature->as.function.param_count < receiver_count) return false;
    const size_t signature_count = signature->as.function.param_count;
    const bool variadic = signature->as.function.is_variadic;
    if (variadic && signature_count == 0) return false;
    const size_t fixed_count = variadic ? signature_count - 1 : signature_count;
    const size_t provided_count = call.arg_count + receiver_count;
    const size_t normalized_count = provided_count < fixed_count ? fixed_count : provided_count;
    if (normalized_count < provided_count || normalized_count > SIZE_MAX / sizeof(ASTExpr*))
        return false;
    const size_t missing_count = normalized_count - provided_count;
    const auto* declaration = target && target->kind == SYMBOL_FUNCTION &&
        target->declaration && target->declaration->type == ASTDeclType::DECL_FUNCTION
        ? &target->declaration->as.func : nullptr;
    const auto* parameter_types = signature->as.function.param_types;
    const bool explicit_self = receiver_count && declaration && declaration->param_count > 0 &&
        declaration->params && declaration->params[0].name &&
        declaration->params[0].name_length == 4 &&
        memcmp(declaration->params[0].name, "self", 4) == 0;
    const size_t declaration_receiver_offset = receiver_count && !explicit_self ? receiver_count : 0;
    const auto* defaults = declaration ? declaration->params : signature->as.function.default_parameters;
    if (missing_count && (!defaults || !parameter_types || (!declaration && receiver_count))) return false;
    if (missing_count && declaration && (
        declaration->param_count > SIZE_MAX - declaration_receiver_offset ||
        declaration->param_count + declaration_receiver_offset != signature_count)) return false;

    ASTExpr** arguments = call.arguments;
    if (receiver_count || missing_count) {
        auto** normalized = static_cast<ASTExpr**>(arena_alloc(
            checker->arena, normalized_count * sizeof(ASTExpr*)));
        if (normalized_count && !normalized) return false;
        if (receiver_count) {
            if (!call.callee || call.callee->type != EXPR_MEMBER || !call.callee->as.member.object)
                return false;
            normalized[0] = call.callee->as.member.object;
        }
        for (size_t index = 0; index < call.arg_count; ++index)
            normalized[index + receiver_count] = call.arguments[index];

        for (size_t index = provided_count; index < normalized_count; ++index) {
            const size_t parameter_index = index - declaration_receiver_offset;
            const ASTExpr* const declaration_default = defaults[parameter_index].default_expr;
            const Type* const expected = parameter_types[parameter_index];
            if (!declaration_default || !expected) return false;
            ASTExpr* const default_expr = ast_clone_expr(
                checker->arena, declaration_default, ASTCloneFlags::AST_CLONE_DEFAULT);
            if (!default_expr) return false;
            const auto* previous_conversion = default_expr->checked_conversion;
            Type* const actual = type_check_expr_with_expected(checker, default_expr,
                const_cast<Type*>(expected));
            if (!actual || !type_compatible(expected, actual)) {
                type_checker_add_error(checker, TYPE_ERROR_ERROR, TYPE_ERR_ARGUMENT_TYPE,
                    "Default argument type does not match its parameter",
                    default_expr->location, const_cast<Type*>(expected), actual);
                return false;
            }
            if (default_expr->checked_conversion != previous_conversion)
                publish_checked_body_fact(checker, CheckedBodyFact::Kind::Expression,
                                          default_expr, nullptr, nullptr);
            normalized[index] = default_expr;
        }
        arguments = normalized;
    } else if (!receiver_count) {
        call.checked_arguments = call.arguments;
        call.checked_argument_count = call.arg_count;
        return true;
    }
    call.checked_arguments = arguments;
    call.checked_argument_count = normalized_count;
    return true;
}

static const vj::semantic::SemanticDeclarationCatalogue* generic_function_owner(
    TypeChecker* checker, const Symbol* target, const ASTFuncDecl* function) {
    if (!checker || !target || !function) return nullptr;
    // A restored checked package may carry a synthesized declaration without
    // a source analyzer. Its generic signature and canonical parameter
    // variables are already authenticated in the package type graph; walking
    // every loader-cache analyzer here would silently reopen the replaced
    // source owner. Only an exact local catalogue or an explicit definition
    // owner may provide enclosing-method metadata.
    if (checker->declarations && checker->declarations->function(function)) return checker->declarations;
    if (target->definition_owner && target->definition_owner->semantic_analyzer &&
        target->definition_owner->semantic_analyzer->declarations.function(function))
        return &target->definition_owner->semantic_analyzer->declarations;
    return nullptr;
}

static Type* type_check_call_with_expected(TypeChecker* checker, const ASTExpr* expr,
                                           Type* expected_type);

static Type* type_checker_resolve_module_type_name(TypeChecker* checker, VJModule* module,
                                                   const char* type_name, size_t name_len);
static Type* type_checker_resolve_type_expr_from_module(TypeChecker* checker, VJModule* module,
                                                        const ASTTypeExpr* type_expr);
static Type* type_checker_try_get_imported_symbol_type(TypeChecker* checker, VJModule* owner_module,
                                                       Symbol* sym);
static Type* type_checker_build_imported_function_type(TypeChecker* checker, VJModule* module,
                                                       ASTFuncDecl* func_decl);
static bool type_checker_imported_function_signature_matches(TypeChecker* checker, Type* existing_type,
                                                            VJModule* module,
                                                            ASTFuncDecl* declaration);
static Type* type_checker_resolve_imported_module_function_type(TypeChecker* checker, VJModule* module,
                                                             Symbol* module_symbol,
                                                             VJModuleSymbol* module_entry);
static Type* type_checker_resolve_imported_type_member_from_module(TypeChecker* checker,
                                                                   VJModule* module,
                                                                   const char* type_name,
                                                                   const char* member_name,
                                                                   size_t member_name_len);
static Type* type_checker_resolve_module_alias_decl(TypeChecker* checker, VJModule* module,
                                                    ASTTypeAliasDecl* alias_decl);
static ASTTypeAliasDecl* type_checker_find_module_alias_decl(VJModule* module,
                                                             const char* name_buffer);
static ASTDecl* type_checker_unwrap_export_decl(ASTDecl* decl);
static ASTDecl* type_checker_symbol_data_as_decl(const Symbol* sym);
static ASTDecl* type_checker_module_symbol_decl(VJModule* module, const char* name);
static ASTFuncDecl* type_checker_decl_as_function(ASTDecl* decl);
static Type* type_checker_build_imported_struct_type(TypeChecker* checker, VJModule* module,
                                                     ASTDecl* declaration);
static Type* type_checker_build_imported_enum_type(TypeChecker* checker, VJModule* module,
                                                   ASTDecl* declaration,
                                                   const char* defining_module_path);
static Type* type_checker_rebuild_struct_from_module_name(TypeChecker* checker, VJModule* module,
                                                          const char* type_name, size_t name_len);
static Type* type_checker_resolve_qualified_type_name(TypeChecker* checker, const char* type_name,
                                                      size_t name_len);
static bool type_checker_struct_needs_rebuild(const Type* type);
static bool type_checker_has_concrete_function_signature(Type* type);
static ASTFuncDecl* type_checker_find_module_qualified_function_decl(VJModule* module,
                                                                     const char* qualified_name);
static Type* type_checker_lookup_local_qualified_symbol_type(TypeChecker* checker,
                                                             const char* qualified_name);

static ASTDecl* type_checker_unwrap_export_decl(ASTDecl* decl) {
    if (!decl || decl->type != DECL_EXPORT || !decl->as.export_decl) {
        return decl;
    }

    VJExportDecl const* export_decl = decl->as.export_decl;
    if (export_decl->kind != EXPORT_DECLARATION) {
        return decl;
    }

    return export_decl->as.decl.declaration ? export_decl->as.decl.declaration : decl;
}

static ASTDecl* type_checker_symbol_data_as_decl(const Symbol* sym) {
    if (!sym || !sym->declaration) {
        return nullptr;
    }

    switch (sym->kind) {
        case SYMBOL_FUNCTION:
        case SYMBOL_VARIABLE:
        case SYMBOL_CONSTANT:
        case SYMBOL_TYPE:
        case SYMBOL_STRUCT:
        case SYMBOL_TYPE_ALIAS:
            return type_checker_unwrap_export_decl(sym->declaration);
        default:
            return nullptr;
    }
}

static ASTDecl* type_checker_module_symbol_decl(VJModule* module, const char* name) {
    if (!module || !module->symbol_table || !name) return nullptr;
    VJModuleSymbol const* module_symbol =
        static_cast<VJModuleSymbol*>(hashtable_get(module->symbol_table, name));
    if (!module_symbol || !module_symbol->declaration) return nullptr;
    return type_checker_unwrap_export_decl(module_symbol->declaration);
}

static ASTFuncDecl* type_checker_decl_as_function(ASTDecl* decl) {
    ASTDecl* inner_decl = type_checker_unwrap_export_decl(decl);
    if (!inner_decl || inner_decl->type != DECL_FUNCTION) {
        return nullptr;
    }
    return &inner_decl->as.func;
}

static Type* type_checker_lookup_local_qualified_symbol_type(TypeChecker* checker,
                                                             const char* qualified_name) {
    if (!checker || !checker->symbols || !qualified_name || qualified_name[0] == '\0') {
        return nullptr;
    }

    Symbol const* symbol = symbol_table_lookup(checker->symbols, qualified_name);
    if (!symbol || (symbol->flags & SYMBOL_FLAG_IMPORTED)) {
        return nullptr;
    }

    if (symbol->type && vj::TypeView(symbol->type).kind() != vj::TypeKindEnum::Error) {
        // NOLINTNEXTLINE(misc-const-correctness): this helper returns mutable Type* through the checker API.
        Type* resolved = type_resolve(symbol->type);
        return resolved ? resolved : symbol->type;
    }

    ASTDecl* declaration = type_checker_symbol_data_as_decl(symbol);
    if (!declaration) {
        return nullptr;
    }

    if (declaration->type == DECL_FUNCTION) {
        return type_checker_build_imported_function_type(checker, nullptr,
                                                         &declaration->as.func);
    }
    if (declaration->type == DECL_STRUCT) {
        return type_checker_build_imported_struct_type(checker, nullptr, declaration);
    }

    return nullptr;
}

static ASTFuncDecl* type_checker_find_module_qualified_function_decl(VJModule* module,
                                                                     const char* qualified_name) {
    if (!module || !module->ast || !qualified_name || qualified_name[0] == '\0') {
        return nullptr;
    }

    const char* separator = strstr(qualified_name, "::");
    if (!separator) {
        return nullptr;
    }

    size_t const owner_len = (size_t)(separator - qualified_name);
    const char* method_name = separator + 2;
    size_t const method_len = strlen(method_name);
    if (owner_len == 0 || method_len == 0) {
        return nullptr;
    }

    for (size_t i = 0; i < module->ast->decl_count; i++) {
        ASTDecl* decl = module->ast->declarations[i];
        if (!decl) {
            continue;
        }

        ASTDecl const* target = type_checker_unwrap_export_decl(decl);
        if (!target) {
            continue;
        }

        if (target->type == DECL_STRUCT) {
            ASTStructDecl const* struct_decl = &target->as.struct_decl;
            if (!struct_decl->name || struct_decl->name_length != owner_len ||
                strncmp(struct_decl->name, qualified_name, owner_len) != 0) {
                continue;
            }
            for (size_t m = 0; m < struct_decl->method_count; m++) {
                ASTDecl* method_decl = struct_decl->methods[m];
                ASTFuncDecl* func_decl = type_checker_decl_as_function(method_decl);
                if (func_decl && func_decl->name_length == method_len &&
                    strncmp(func_decl->name, method_name, method_len) == 0) {
                    return func_decl;
                }
            }
            continue;
        }

        if (target->type == DECL_IMPL) {
            ASTImplDecl const* impl_decl = &target->as.impl;
            if (!impl_decl->type_name || impl_decl->type_name_length != owner_len ||
                strncmp(impl_decl->type_name, qualified_name, owner_len) != 0) {
                continue;
            }
            for (size_t m = 0; m < impl_decl->method_count; m++) {
                ASTDecl* method_decl = impl_decl->methods[m];
                ASTFuncDecl* func_decl = type_checker_decl_as_function(method_decl);
                if (func_decl && func_decl->name_length == method_len &&
                    strncmp(func_decl->name, method_name, method_len) == 0) {
                    return func_decl;
                }
            }
        }
    }

    return nullptr;
}

static Type* type_checker_build_imported_struct_type(TypeChecker* checker, VJModule* module, // NOLINT(readability-function-size): imported struct construction preserves one module/type contract.
                                                     ASTDecl* declaration) {
    if (!checker || !declaration || declaration->type != DECL_STRUCT) {
        return type_any(checker ? checker->types : nullptr);
    }
    ASTStructDecl* struct_decl = &declaration->as.struct_decl;
    Type* method_source_type = nullptr;
    VJModule* defining_module = module;
    const auto declaration_matches = [&](const ASTDecl* candidate) {
        candidate = type_checker_unwrap_export_decl(const_cast<ASTDecl*>(candidate));
        if (!candidate || candidate->type != DECL_STRUCT ||
            candidate->location.offset != declaration->location.offset) return false;
        const auto& candidate_struct = candidate->as.struct_decl;
        return candidate_struct.name_length == struct_decl->name_length &&
            candidate_struct.name && struct_decl->name &&
            std::memcmp(candidate_struct.name, struct_decl->name, struct_decl->name_length) == 0;
    };

    if (module && module->semantic_symbol_table && struct_decl->name &&
        struct_decl->name_length > 0) {
        char name_buffer[256];
        size_t const copy_len = struct_decl->name_length < sizeof(name_buffer) - 1
                                    ? struct_decl->name_length
                                    : sizeof(name_buffer) - 1;
        memcpy(name_buffer, struct_decl->name, copy_len);
        name_buffer[copy_len] = '\0';
        const auto* imported = symbol_table_lookup(
            static_cast<SymbolTable*>(module->semantic_symbol_table), name_buffer);
        if (imported && imported->kind == SYMBOL_STRUCT &&
            declaration_matches(imported->declaration) &&
            imported->definition_owner && imported->definition_owner->semantic_symbol_table) {
            defining_module = const_cast<VJModule*>(imported->definition_owner);
        }
    }

    if (module && module->symbol_table && checker->module_loader && struct_decl->name &&
        struct_decl->name_length > 0) {
        char name_buffer[256];
        size_t const copy_len = struct_decl->name_length < sizeof(name_buffer) - 1
                                    ? struct_decl->name_length
                                    : sizeof(name_buffer) - 1;
        memcpy(name_buffer, struct_decl->name, copy_len);
        name_buffer[copy_len] = '\0';
        const auto* module_entry = static_cast<const VJModuleSymbol*>(
            hashtable_get(module->symbol_table, name_buffer));
        if (defining_module == module && module_entry && module_entry->is_type &&
            declaration_matches(module_entry->declaration) &&
            module_entry->origin_module_path) {
            auto* loader = static_cast<VJModuleLoader*>(checker->module_loader);
            VJModule* origin = module_loader_get_semantic_ready_module(
                loader, module_entry->origin_module_path);
            if (!origin) origin = module_loader_get_cached(loader, module_entry->origin_module_path);
            if (origin && origin->semantic_symbol_table) {
                const auto* canonical = symbol_table_lookup(
                    static_cast<SymbolTable*>(origin->semantic_symbol_table), name_buffer);
                if (canonical && canonical->kind == SYMBOL_STRUCT &&
                    declaration_matches(canonical->declaration))
                    defining_module = origin;
            }
        }
    }

    // Reuse the defining module's resolved struct Type* when available. Rebuilding
    // from AST fails to resolve imported alias field types (jsonV.JVN) and collapses
    // them to `any`, creating a second Request/HttpError identity.
    if (defining_module && defining_module->semantic_symbol_table && struct_decl->name &&
        struct_decl->name_length > 0) {
        char name_buffer[256];
        size_t const copy_len = struct_decl->name_length < sizeof(name_buffer) - 1
                                    ? struct_decl->name_length
                                    : sizeof(name_buffer) - 1;
        memcpy(name_buffer, struct_decl->name, copy_len);
        name_buffer[copy_len] = '\0';
        Symbol const* existing =
            symbol_table_lookup((SymbolTable*)defining_module->semantic_symbol_table, name_buffer);
        if (existing && existing->type) {
            method_source_type = existing->type;
            // NOLINTNEXTLINE(misc-const-correctness): this helper returns mutable Type* through the checker API.
            Type* resolved = type_resolve(existing->type);
            const bool resolved_empty_declaration = resolved &&
                vj::TypeView(resolved).as_struct() &&
                type_struct_field_count(resolved) == 0 &&
                resolved->as.structure.definition_declaration == declaration;
            if (resolved && vj::TypeView(resolved).as_struct() &&
                (resolved_empty_declaration ||
                 (type_struct_field_count(resolved) > 0 &&
                  !type_checker_struct_needs_rebuild(resolved)))) {
                return vj::TypeView(existing->type).as_struct() ? existing->type : resolved;
            }
        }
    }

    GenericContext const* generic_context = nullptr;
    const size_t type_param_count = struct_decl->type_param_count;
    if (type_param_count > 0 && struct_decl->type_params) {
        const char** param_names = static_cast<const char**>(
            arena_alloc(checker->arena, type_param_count * sizeof(const char*)));
        size_t* param_name_lengths = static_cast<size_t*>(
            arena_alloc(checker->arena, type_param_count * sizeof(size_t)));
        Type** param_constraints = static_cast<Type**>(
            arena_alloc(checker->arena, type_param_count * sizeof(Type*)));
        if (!param_names || !param_name_lengths || !param_constraints) {
            return type_any(checker->types);
        }

        for (size_t i = 0; i < type_param_count; ++i) {
            param_names[i] = struct_decl->type_params[i].name;
            param_name_lengths[i] = struct_decl->type_params[i].name_length;
            param_constraints[i] = struct_decl->type_params[i].constraint
                                       ? type_checker_resolve_type_expr_from_module(
                                             checker, defining_module,
                                             struct_decl->type_params[i].constraint)
                                       : nullptr;
        }

        generic_context = type_checker_enter_generic(
            checker, param_names, param_name_lengths, param_constraints, type_param_count);
        if (!generic_context) {
            return type_any(checker->types);
        }
    }

    size_t const field_count = struct_decl->field_count;
    TypeField* fields = nullptr;
    if (field_count > 0) {
        fields = static_cast<TypeField*>(
            arena_alloc(checker->arena, field_count * sizeof(TypeField)));
        if (!fields) {
            if (generic_context) type_checker_exit_generic(checker);
            return type_any(checker->types);
        }

        for (size_t i = 0; i < field_count; i++) {
            ASTStructFieldDecl const* ast_field = &struct_decl->fields[i];
            fields[i].name = ast_field->name;
            fields[i].name_length = ast_field->name_length;
            fields[i].is_optional = false;
            fields[i].is_readonly = ast_field->is_readonly;
            vj::semantic::type_field_set_default(fields[i], ast_field->default_value);

            Type* field_type = type_any(checker->types);
            if (ast_field->type_expr) {
                ASTTypeExpr const* field_expr = ast_field->type_expr;
                if (generic_context &&
                    (field_expr->kind == AST_TYPE_NAMED ||
                     field_expr->kind == AST_TYPE_PRIMITIVE ||
                     field_expr->kind == AST_TYPE_GENERIC_PARAM)) {
                    for (size_t param = 0; param < type_param_count; ++param) {
                        if (generic_context->param_name_lengths[param] == field_expr->as.named.length &&
                            strncmp(generic_context->param_names[param], field_expr->as.named.name,
                                    field_expr->as.named.length) == 0) {
                            field_type = generic_context->param_types[param];
                            break;
                        }
                    }
                } else if (generic_context && field_expr->kind == AST_TYPE_ARRAY &&
                           field_expr->as.array.element_type &&
                           (field_expr->as.array.element_type->kind == AST_TYPE_NAMED ||
                            field_expr->as.array.element_type->kind == AST_TYPE_PRIMITIVE ||
                            field_expr->as.array.element_type->kind == AST_TYPE_GENERIC_PARAM)) {
                    ASTTypeExpr const* element_expr = field_expr->as.array.element_type;
                    for (size_t param = 0; param < type_param_count; ++param) {
                        if (generic_context->param_name_lengths[param] == element_expr->as.named.length &&
                            strncmp(generic_context->param_names[param], element_expr->as.named.name,
                                    element_expr->as.named.length) == 0) {
                            field_type = type_array(checker->types,
                                                    generic_context->param_types[param],
                                                    field_expr->as.array.size);
                            break;
                        }
                    }
                }
                if (vj::TypeView(field_type).kind() == vj::TypeKindEnum::Any) {
                    field_type = type_checker_resolve_type_expr_from_module(checker, defining_module,
                                                                            field_expr);
                }
                if (!field_type || vj::TypeView(field_type).kind() == vj::TypeKindEnum::Error) {
                    field_type = type_any(checker->types);
                }
            }

            fields[i].type = field_type;
        }
    }

    Type* result = nullptr;
    if (type_param_count > 0 && generic_context) {
        TypeParam* type_params = static_cast<TypeParam*>(
            arena_alloc(checker->arena, type_param_count * sizeof(TypeParam)));
        if (!type_params) {
            type_checker_exit_generic(checker);
            return type_any(checker->types);
        }
        for (size_t i = 0; i < type_param_count; ++i) {
            type_params[i].name = generic_context->param_names[i];
            type_params[i].name_length = generic_context->param_name_lengths[i];
            type_params[i].constraint = generic_context->param_constraints[i];
            type_params[i].default_type = struct_decl->type_params[i].default_type
                                               ? type_checker_resolve_type_expr_from_module(
                                                     checker, defining_module,
                                                     struct_decl->type_params[i].default_type)
                                               : nullptr;
        }
        result = type_struct_generic(checker->types, struct_decl->name,
                                     struct_decl->name_length, fields, field_count,
                                     type_params, type_param_count);
        type_checker_exit_generic(checker);
    } else {
        result = type_struct(checker->types, struct_decl->name, struct_decl->name_length,
                             fields, field_count);
    }
    const char* const owner_path = defining_module && defining_module->resolved_path
        ? defining_module->resolved_path : checker->source_path;
    if (!result || !type_struct_set_defining_module(checker->types, result, owner_path) ||
        !type_struct_set_declaration_offset(result, declaration->location.offset) ||
        !type_struct_set_definition_declaration(result, declaration)) {
        return type_error(checker->types);
    }

    if (!method_source_type && checker->symbols && struct_decl->name &&
        struct_decl->name_length > 0) {
        char name_buffer[256];
        size_t const copy_len = struct_decl->name_length < sizeof(name_buffer) - 1
                                    ? struct_decl->name_length
                                    : sizeof(name_buffer) - 1;
        memcpy(name_buffer, struct_decl->name, copy_len);
        name_buffer[copy_len] = '\0';
        Symbol const* existing = symbol_table_lookup(checker->symbols, name_buffer);
        if (existing) method_source_type = existing->type;
    }
    Type* resolved_method_source = method_source_type
        ? type_resolve(method_source_type) : nullptr;
    if (resolved_method_source &&
        type_struct_same_declaration(resolved_method_source, result)) {
        for (const TypeStructMethod& method :
             vj::TypeView(resolved_method_source).struct_methods()) {
            if (!type_struct_add_method(checker->types, result, method.name,
                                        method.name_length, method.function_type)) {
                return type_error(checker->types);
            }
        }
    }
    return result;
}

static Type* type_checker_build_imported_enum_type(TypeChecker* checker, VJModule* module,
                                                   ASTDecl* declaration,
                                                   const char* defining_module_path) {
    if (!checker || !declaration || declaration->type != DECL_ENUM) {
        return type_error(checker ? checker->types : nullptr);
    }

    ASTEnumDecl const* const enum_decl = &declaration->as.enum_decl;
    const size_t count = enum_decl->type_param_count;
    GenericContext const* generic_context = nullptr;
    if (count > 0 && enum_decl->type_params) {
        const char** names = static_cast<const char**>(
            arena_alloc(checker->arena, count * sizeof(const char*)));
        size_t* lengths = static_cast<size_t*>(
            arena_alloc(checker->arena, count * sizeof(size_t)));
        Type** constraints = static_cast<Type**>(
            arena_alloc(checker->arena, count * sizeof(Type*)));
        if (!names || !lengths || !constraints) {
            return type_error(checker->types);
        }
        for (size_t index = 0; index < count; ++index) {
            ASTTypeParam const* const parameter = &enum_decl->type_params[index];
            names[index] = parameter->name;
            lengths[index] = parameter->name_length;
            constraints[index] = parameter->constraint
                ? type_checker_resolve_type_expr_from_module(checker, module,
                                                              parameter->constraint)
                : nullptr;
        }
        generic_context = type_checker_enter_generic(checker, names, lengths,
                                                     constraints, count);
        if (!generic_context) {
            return type_error(checker->types);
        }
    }

    Type* result = nullptr;
    if (count > 0 && generic_context) {
        TypeParam* parameters = static_cast<TypeParam*>(
            arena_alloc(checker->arena, count * sizeof(TypeParam)));
        if (!parameters) {
            type_checker_exit_generic(checker);
            return type_error(checker->types);
        }
        memset(parameters, 0, count * sizeof(TypeParam));
        for (size_t index = 0; index < count; ++index) {
            parameters[index].name = generic_context->param_names[index];
            parameters[index].name_length = generic_context->param_name_lengths[index];
            parameters[index].constraint = generic_context->param_constraints[index];
            parameters[index].default_type = enum_decl->type_params[index].default_type
                ? type_checker_resolve_type_expr_from_module(
                      checker, module, enum_decl->type_params[index].default_type)
                : nullptr;
        }
        result = type_struct_generic(checker->types, enum_decl->name,
                                     enum_decl->name_length, nullptr, 0,
                                     parameters, count);
        type_checker_exit_generic(checker);
    } else {
        result = type_struct(checker->types, enum_decl->name,
                             enum_decl->name_length, nullptr, 0);
    }

    if (result) result->as.structure.enum_declaration = enum_decl;
    const char* const owner_path = defining_module_path
        ? defining_module_path
        : (module && module->resolved_path ? module->resolved_path
                                           : checker->source_path);
    if (!result || !type_struct_set_defining_module(checker->types, result, owner_path) ||
        !type_struct_set_declaration_offset(result, declaration->location.offset) ||
        !type_struct_set_definition_declaration(result, declaration)) {
        return type_error(checker->types);
    }
    return result;
}

static Type* type_checker_rebuild_struct_from_module_name(TypeChecker* checker, VJModule* module, // NOLINT(readability-function-size): module struct rebuilding keeps generic and field identity coupled.
                                                          const char* type_name, size_t name_len) {
    if (!checker || !module || !type_name || name_len == 0) {
        return nullptr;
    }

    // Prefer the defining module's already-resolved semantic Type* before any
    // AST rebuild. Rebuilding field types that mention imported aliases
    // (jsonValue.JsonValueOrNull) otherwise allocates a second struct identity
    // whose fields collapse to `any` and breaks cross-module function equality.
    if (module->semantic_symbol_table) {
        char name_buffer[256];
        size_t const copy_len =
            name_len < sizeof(name_buffer) - 1 ? name_len : sizeof(name_buffer) - 1;
        memcpy(name_buffer, type_name, copy_len);
        name_buffer[copy_len] = '\0';
        Symbol const* imported_sym =
            symbol_table_lookup((SymbolTable*)module->semantic_symbol_table, name_buffer);
        if (imported_sym && imported_sym->type) {
            // NOLINTNEXTLINE(misc-const-correctness): this helper returns mutable Type* through the checker API.
            Type* imported_resolved = type_resolve(imported_sym->type);
            if (imported_resolved && vj::TypeView(imported_resolved).as_struct() &&
                type_struct_field_count(imported_resolved) > 0 &&
                !type_checker_struct_needs_rebuild(imported_resolved)) {
                return vj::TypeView(imported_sym->type).as_struct() ? imported_sym->type
                                                                     : imported_resolved;
            }
        }
    }

    if (module->symbol_table || module->ast) {
        const char* current_name = type_name;
        size_t current_len = name_len;

        for (int depth = 0; depth < 8; depth++) {
            bool advanced = false;

            if (module->symbol_table) {
                char name_buffer[256];
                size_t const copy_len =
                    current_len < sizeof(name_buffer) - 1 ? current_len : sizeof(name_buffer) - 1;
                memcpy(name_buffer, current_name, copy_len);
                name_buffer[copy_len] = '\0';

                VJModuleSymbol const* module_entry =
                    static_cast<VJModuleSymbol*>(hashtable_get(module->symbol_table, name_buffer));
                if (module_entry && module_entry->is_type && module_entry->declaration) {
                    ASTDecl* type_decl =
                        type_checker_unwrap_export_decl(module_entry->declaration);
                    if (!type_decl) {
                        return nullptr;
                    }

                    if (type_decl->type == DECL_STRUCT) {
                        return type_checker_build_imported_struct_type(checker, module, type_decl);
                    }

                    if (type_decl->type == DECL_TYPE_ALIAS && type_decl->as.type_alias.aliased_type &&
                        type_decl->as.type_alias.aliased_type->kind == AST_TYPE_NAMED) {
                        current_name = type_decl->as.type_alias.aliased_type->as.named.name;
                        current_len = type_decl->as.type_alias.aliased_type->as.named.length;
                        advanced = true;
                    }
                }
            }

            if (module->semantic_symbol_table && !advanced) {
                char name_buffer[256];
                size_t const copy_len =
                    current_len < sizeof(name_buffer) - 1 ? current_len : sizeof(name_buffer) - 1;
                memcpy(name_buffer, current_name, copy_len);
                name_buffer[copy_len] = '\0';

                Symbol const* imported_sym =
                    symbol_table_lookup((SymbolTable*)module->semantic_symbol_table, name_buffer);
                if (imported_sym) {
                    if (imported_sym->type) {
                        Type* imported_resolved = type_resolve(imported_sym->type);
                        if (imported_resolved && vj::TypeView(imported_resolved).as_struct() &&
                            !type_checker_struct_needs_rebuild(imported_resolved)) {
                            return imported_resolved;
                        }
                    }

                    // Type symbols store specialized payloads in sym->data (for example
                    // ASTEnumDecl*), not an enclosing ASTDecl*. The module symbol table is
                    // the ownership path that retains the outer declaration wrapper.
                }
            }

            if (!advanced && module->ast) {
                for (size_t i = 0; i < module->ast->decl_count; i++) {
                    ASTDecl* decl = module->ast->declarations[i];
                    if (!decl) {
                        continue;
                    }

                    decl = type_checker_unwrap_export_decl(decl);
                    if (!decl) {
                        continue;
                    }

                    const char* decl_name = nullptr;
                    size_t decl_name_length = 0;
                    if (decl->type == DECL_STRUCT) {
                        decl_name = decl->as.struct_decl.name;
                        decl_name_length = decl->as.struct_decl.name_length;
                    } else if (decl->type == DECL_TYPE_ALIAS) {
                        decl_name = decl->as.type_alias.name;
                        decl_name_length = decl->as.type_alias.name_length;
                    } else if (decl->type == DECL_ENUM) {
                        decl_name = decl->as.enum_decl.name;
                        decl_name_length = decl->as.enum_decl.name_length;
                    }

                    if (!decl_name || decl_name_length != current_len ||
                        strncmp(decl_name, current_name, current_len) != 0) {
                        continue;
                    }

                    if (decl->type == DECL_STRUCT) {
                        return type_checker_build_imported_struct_type(checker, module, decl);
                    }

                    if (decl->type == DECL_TYPE_ALIAS && decl->as.type_alias.aliased_type &&
                        decl->as.type_alias.aliased_type->kind == AST_TYPE_NAMED) {
                        current_name = decl->as.type_alias.aliased_type->as.named.name;
                        current_len = decl->as.type_alias.aliased_type->as.named.length;
                        advanced = true;
                        break;
                    }

                    return nullptr;
                }
            }

            if (!advanced) {
                break;
            }
        }
    }

    return nullptr;
}

static bool type_checker_imported_function_signature_matches(TypeChecker* checker, Type* existing_type,
                                                            VJModule* module,
                                                            ASTFuncDecl* declaration) {
    if (!checker || !existing_type || !module || !declaration) {
        return false;
    }

    Type const* resolved_existing = type_resolve(existing_type);
    auto const* existing_function = resolved_existing
                                        ? vj::TypeView(resolved_existing).as_function()
                                        : nullptr;
    if (!existing_function) {
        return false;
    }

    if (existing_function->param_count != declaration->param_count ||
        existing_function->is_variadic != declaration->is_variadic ||
        existing_function->type_param_count != declaration->type_param_count) {
        return false;
    }

    for (size_t i = 0; i < declaration->param_count; i++) {
        ASTParam const* decl_param = &declaration->params[i];
        Type const* expected_param = type_any(checker->types);
        if (decl_param->type_expr) {
            expected_param =
                type_checker_resolve_type_expr_from_module(checker, module, decl_param->type_expr);
        } else if (decl_param->type_name && decl_param->type_name_length > 0) {
            expected_param =
                type_checker_resolve_module_type_name(checker, module, decl_param->type_name,
                                                     decl_param->type_name_length);
        }
        if (!expected_param ||
            vj::TypeView(expected_param).kind() == vj::TypeKindEnum::Error) {
            return false;
        }

        if (vj::TypeView(expected_param).as_struct() &&
            type_checker_struct_needs_rebuild(expected_param)) {
            return false;
        }

        Type* actual_param = existing_function->param_types
                                  ? existing_function->param_types[i]
                                  : nullptr;
        Type const* resolved_actual_param = actual_param ? type_resolve(actual_param) : nullptr;
        if (!resolved_actual_param ||
            !type_compat_equal(resolved_actual_param, expected_param)) {
            return false;
        }

        if (vj::TypeView(resolved_actual_param).as_struct() &&
            type_checker_struct_needs_rebuild(resolved_actual_param)) {
            return false;
        }
    }

    Type const* expected_return = type_void(checker->types);
    if (declaration->return_type_expr) {
        expected_return =
            type_checker_resolve_type_expr_from_module(checker, module,
                                                      declaration->return_type_expr);
    } else if (declaration->return_type && declaration->return_type_length > 0) {
        expected_return =
            type_checker_resolve_module_type_name(checker, module, declaration->return_type,
                                                 declaration->return_type_length);
    }
    if (!expected_return ||
        vj::TypeView(expected_return).kind() == vj::TypeKindEnum::Error) {
        return false;
    }

#ifdef VJ_CPP_PRODUCT_EXECUTION
    if (declaration->is_async)
        expected_return = vj::semantic::type_task(checker->types, const_cast<Type*>(expected_return));
    if (!expected_return) return false;
#endif

    if (vj::TypeView(expected_return).as_struct() &&
        type_checker_struct_needs_rebuild(expected_return)) {
        return false;
    }

    Type* actual_return = existing_function->return_type
                              ? existing_function->return_type
                              : type_void(checker->types);
    Type const* resolved_actual_return = type_resolve(actual_return);
    if (!resolved_actual_return ||
        !type_compat_equal(resolved_actual_return, expected_return)) {
        return false;
    }

    if (vj::TypeView(resolved_actual_return).as_struct() &&
        type_checker_struct_needs_rebuild(resolved_actual_return)) {
        return false;
    }

    return true;
}

static bool type_checker_struct_needs_rebuild(const Type* type) {
    if (!type) {
        return false;
    }

    Type const* resolved = type_resolve(const_cast<Type*>(type));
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
        if (!field_type ||
            ((vj::TypeView(resolved).flags() & TYPE_FLAG_GENERIC) &&
             vj::TypeView(field_type).kind() == vj::TypeKindEnum::Any) ||
            vj::TypeView(field_type).kind() == vj::TypeKindEnum::Unknown ||
            vj::TypeView(field_type).kind() == vj::TypeKindEnum::Error) {
            return true;
        }
    }

    return false;
}

static Type* type_checker_try_get_imported_symbol_type(TypeChecker* checker, VJModule* owner_module,
                                                       Symbol* sym) {
    if (!checker || !owner_module || !sym || !sym->module_path || !sym->name) {
        return nullptr;
    }

    const char* lookup_name =
        (sym->link_name && sym->link_name[0] != '\0') ? sym->link_name : sym->name;
    const char* owner_from_path =
        owner_module->resolved_path ? owner_module->resolved_path : checker->source_path;
    VJModule* dep = module_loader_resolve_imported_symbol_owner(
        checker->module_loader ? static_cast<VJModuleLoader*>(checker->module_loader) : nullptr,
        sym, owner_from_path, nullptr);
    if (!type_checker_module_ready_for_lookup(dep) || !dep->semantic_symbol_table) {
        return nullptr;
    }

    Symbol* imported_sym =
        symbol_table_lookup((SymbolTable*)dep->semantic_symbol_table, lookup_name);
    if (!imported_sym || !imported_sym->type ||
        vj::TypeView(imported_sym->type).kind() == vj::TypeKindEnum::Error) {
        return nullptr;
    }

    if (imported_sym->declaration) {
        ASTDecl* decl = type_checker_module_symbol_decl(dep, lookup_name);
        if (decl) {
            if (decl->type == DECL_STRUCT) {
                Type* rebuilt_struct =
                    type_checker_build_imported_struct_type(checker, dep, decl);
                if (rebuilt_struct) {
                    return rebuilt_struct;
                }
            } else if (decl->type == DECL_FUNCTION) {
                Type* rebuilt_func =
                    type_checker_build_imported_function_type(checker, dep, &decl->as.func);
                if (rebuilt_func) {
                    return rebuilt_func;
                }
            }
        }
    }

    Type const* resolved_imported = type_resolve(imported_sym->type);
    bool rebuild_function = false;
    if (resolved_imported && vj::TypeView(resolved_imported).as_function()) {
        Type const* return_type = type_resolve(type_function_return(resolved_imported));
        if ((return_type && vj::TypeView(return_type).as_struct() &&
             type_struct_field_count(return_type) == 0) ||
            !type_checker_has_concrete_function_signature(imported_sym->type)) {
            rebuild_function = true;
        }
    }

    if (rebuild_function && imported_sym->declaration) {
        ASTDecl* decl = type_checker_module_symbol_decl(dep, lookup_name);
        ASTFuncDecl* func_decl = type_checker_decl_as_function(decl);
        if (func_decl) {
            Type* rebuilt_func = type_checker_build_imported_function_type(checker, dep, func_decl);
            if (rebuilt_func) {
                return rebuilt_func;
            }
        }
    }
    if (resolved_imported && vj::TypeView(resolved_imported).as_struct() &&
        type_struct_field_count(resolved_imported) == 0) {
        Type* rebuilt =
            type_checker_rebuild_struct_from_module_name(checker, dep, lookup_name, strlen(lookup_name));
        if (rebuilt) {
            return rebuilt;
        }
    }

    if ((!resolved_imported || vj::TypeView(resolved_imported).as_alias()) &&
        imported_sym->declaration) {
        ASTDecl* resolved_decl = type_checker_module_symbol_decl(dep, lookup_name);
        if (resolved_decl && resolved_decl->type == DECL_TYPE_ALIAS &&
            resolved_decl->as.type_alias.aliased_type) {
            Type* alias_type =
                type_checker_resolve_module_alias_decl(checker, dep, &resolved_decl->as.type_alias);
            if (alias_type &&
                vj::TypeView(alias_type).kind() != vj::TypeKindEnum::Error) {
                imported_sym->type = alias_type;
                Type* alias_resolved = type_resolve(alias_type);
                if (alias_resolved && vj::TypeView(alias_resolved).as_struct()) {
                    if (type_checker_struct_needs_rebuild(alias_resolved)) {
                        Type* rebuilt_alias_struct =
                            type_checker_rebuild_struct_from_module_name(
                                checker, dep, lookup_name, strlen(lookup_name));
                        if (rebuilt_alias_struct) {
                            imported_sym->type = rebuilt_alias_struct;
                            return rebuilt_alias_struct;
                        }
                    }
                    return alias_resolved;
                }
            }
        }
    }
    if (imported_sym->type && imported_sym->declaration) {
        Type const* imported_resolved = type_resolve(imported_sym->type);
        if (imported_resolved && vj::TypeView(imported_resolved).as_struct() &&
            type_checker_struct_needs_rebuild(imported_resolved)) {
            ASTDecl* imported_decl = type_checker_module_symbol_decl(dep, lookup_name);
            if (imported_decl && imported_decl->type == DECL_STRUCT) {
                Type* rebuilt =
                    type_checker_build_imported_struct_type(checker, dep, imported_decl);
                if (rebuilt) {
                    imported_sym->type = rebuilt;
                    return rebuilt;
                }
            }
        }
    }

    return imported_sym->type;
}

static bool type_checker_is_identifier_named(const ASTExpr* expr, const char* name) {
    if (!expr || expr->type != EXPR_IDENTIFIER || !name) {
        return false;
    }

    size_t const expected_len = strlen(name);
    return expr->as.identifier.length == expected_len &&
           strncmp(expr->as.identifier.name, name, expected_len) == 0;
}

static bool type_checker_is_std_array_member(const TypeChecker* checker, const ASTExpr* expr,
                                             const char* member_name) {
    if (!checker || !checker->symbols || !expr || expr->type != EXPR_MEMBER || !member_name) {
        return false;
    }
    const ASTMemberExpr* member = &expr->as.member;
    if (!member->object || member->object->type != EXPR_IDENTIFIER) {
        return false;
    }
    size_t const member_length = strlen(member_name);
    if (member->member_length != member_length ||
        strncmp(member->member, member_name, member_length) != 0) {
        return false;
    }

    char alias[128];
    size_t const alias_length = member->object->as.identifier.length;
    if (alias_length >= sizeof(alias)) {
        return false;
    }
    memcpy(alias, member->object->as.identifier.name, alias_length);
    alias[alias_length] = '\0';
    Symbol const* module = symbol_table_lookup(checker->symbols, alias);
    return (module != nullptr) && (module->module_path != nullptr) &&
           strcmp(module->module_path, "std.array") == 0;
}

static const ASTExpr* type_checker_lookup_var_initializer(TypeChecker* checker, const Symbol* sym) {
    if (!checker || !sym || !checker->var_init_cache) {
        return nullptr;
    }

    for (size_t i = 0; i < checker->var_init_cache_size; i++) {
        if (checker->var_init_cache[i].symbol == sym) {
            return checker->var_init_cache[i].initializer;
        }
    }

    return nullptr;
}

static void type_checker_record_var_initializer(TypeChecker* checker, Symbol* sym,
                                                const ASTExpr* initializer) {
    if (!checker || !sym) {
        return;
    }

    for (size_t i = 0; i < checker->var_init_cache_size; i++) {
        if (checker->var_init_cache[i].symbol == sym) {
            checker->var_init_cache[i].initializer = initializer;
            return;
        }
    }

    if (checker->var_init_cache_size >= checker->var_init_cache_capacity) {
        return;
    }

    checker->var_init_cache[checker->var_init_cache_size].symbol = sym;
    checker->var_init_cache[checker->var_init_cache_size].initializer = initializer;
    checker->var_init_cache_size++;
}

static const ASTExpr* type_checker_resolve_constant_index_value(TypeChecker* checker,
                                                                const ASTExpr* expr,
                                                                unsigned depth) {
    if (!checker || !expr || depth > 32) return nullptr;

    if (expr->type == EXPR_GROUPING) {
        return type_checker_resolve_constant_index_value(checker, expr->as.grouping.expr,
                                                          depth + 1);
    }
    if (expr->type == EXPR_ARRAY || expr->type == EXPR_TUPLE) return expr;
    if (expr->type == EXPR_IDENTIFIER && checker->symbols) {
        char name[256];
        size_t length = expr->as.identifier.length;
        if (length >= sizeof(name)) length = sizeof(name) - 1;
        memcpy(name, expr->as.identifier.name, length);
        name[length] = '\0';
        const Symbol* symbol = symbol_table_lookup(checker->symbols, name);
        const ASTExpr* initializer = type_checker_lookup_var_initializer(checker, symbol);
        return type_checker_resolve_constant_index_value(checker, initializer, depth + 1);
    }
    if (expr->type != EXPR_INDEX) return nullptr;

    const ASTExpr* index_expr = expr->as.index.index;
    while (index_expr && index_expr->type == EXPR_GROUPING) {
        index_expr = index_expr->as.grouping.expr;
    }
    if (!index_expr || index_expr->type != EXPR_INTEGER || index_expr->as.integer_lit.value < 0) {
        return nullptr;
    }

    const ASTExpr* source = type_checker_resolve_constant_index_value(
        checker, expr->as.index.array, depth + 1);
    // An array index has the declared homogeneous element type, even at a
    // constant index. Substituting its initializer would erase conversions and
    // could resurrect a value/type that was replaced after initialization.
    if (!source || source->type != EXPR_TUPLE) return nullptr;

    size_t const index = (size_t)index_expr->as.integer_lit.value;
    return index < source->as.array.count ? source->as.array.elements[index] : nullptr;
}

// Anonymous object literals remain dynamically typed at module boundaries and
// for paths whose shape is not available locally.  When a path is rooted in a
// local variable initializer, however, retain the source expression for the
// field/index that is actually present.  This preserves callable field types
// without turning arbitrary object access into structural typing.
static const ASTExpr* type_checker_resolve_local_object_value(TypeChecker* checker,
                                                              const ASTExpr* expr,
                                                              unsigned depth) {
    if (!checker || !expr || depth > 32) return nullptr;

    if (expr->type == EXPR_GROUPING) {
        return type_checker_resolve_local_object_value(checker, expr->as.grouping.expr,
                                                       depth + 1);
    }

    if (expr->type == EXPR_IDENTIFIER && checker->symbols) {
        char name[256];
        size_t length = expr->as.identifier.length;
        if (length >= sizeof(name)) length = sizeof(name) - 1;
        memcpy(name, expr->as.identifier.name, length);
        name[length] = '\0';
        const Symbol* symbol = symbol_table_lookup(checker->symbols, name);
        const ASTExpr* initializer = type_checker_lookup_var_initializer(checker, symbol);
        return initializer
                   ? type_checker_resolve_local_object_value(checker, initializer, depth + 1)
                   : nullptr;
    }

    if (expr->type == EXPR_OBJECT) return expr;
    if (expr->type != EXPR_MEMBER && expr->type != EXPR_INDEX) return nullptr;

    const ASTExpr* source = expr->type == EXPR_MEMBER
                                ? expr->as.member.object
                                : expr->as.index.array;
    const ASTExpr* resolved_source =
        type_checker_resolve_local_object_value(checker, source, depth + 1);
    if (!resolved_source) return nullptr;

    if (expr->type == EXPR_MEMBER && resolved_source->type == EXPR_OBJECT) {
        const char* member = expr->as.member.member;
        size_t const member_length = expr->as.member.member_length;
        for (size_t i = 0; i < resolved_source->as.object_lit.field_count; ++i) {
            const ASTStructField* field = &resolved_source->as.object_lit.fields[i];
            if (!field->is_spread && field->name_length == member_length &&
                strncmp(field->name, member, member_length) == 0) {
                return field->value;
            }
        }
        return nullptr;
    }

    if (expr->type == EXPR_INDEX &&
        (resolved_source->type == EXPR_ARRAY || resolved_source->type == EXPR_TUPLE)) {
        const ASTExpr* index = expr->as.index.index;
        while (index && index->type == EXPR_GROUPING) index = index->as.grouping.expr;
        if (index && index->type == EXPR_INTEGER && index->as.integer_lit.value >= 0) {
            size_t const position = (size_t)index->as.integer_lit.value;
            if (position < resolved_source->as.array.count) {
                return resolved_source->as.array.elements[position];
            }
        }
    }
    return nullptr;
}

static bool type_checker_expr_is_fresh_empty_array(TypeChecker* checker, const ASTExpr* expr) {
    if (!expr) {
        return false;
    }

    if (expr->type == EXPR_GROUPING) {
        return type_checker_expr_is_fresh_empty_array(checker, expr->as.grouping.expr);
    }

    if (expr->type == EXPR_ARRAY) {
        return expr->as.array.count == 0;
    }

    if (expr->type != EXPR_IDENTIFIER || !checker || !checker->symbols) {
        return false;
    }

    char name_buffer[256];
    size_t const copy_len = expr->as.identifier.length < sizeof(name_buffer) - 1
                                ? expr->as.identifier.length
                                : sizeof(name_buffer) - 1;
    memcpy(name_buffer, expr->as.identifier.name, copy_len);
    name_buffer[copy_len] = '\0';

    const Symbol* sym = symbol_table_lookup(checker->symbols, name_buffer);
    const ASTExpr* initializer = type_checker_lookup_var_initializer(checker, sym);
    return (initializer != nullptr) && type_checker_expr_is_fresh_empty_array(checker, initializer);
}

static Type* type_checker_specialize_builtin_call_return(TypeChecker* checker,
                                                         const ASTExpr* expr) {
    if (!checker || !expr || expr->type != EXPR_CALL) {
        return nullptr;
    }

    const ASTCallExpr* call = &expr->as.call;
    bool const returns_element = type_checker_is_identifier_named(call->callee, "_array_get") ||
                                 type_checker_is_identifier_named(call->callee, "_array_get_at") ||
                                 type_checker_is_identifier_named(call->callee, "_array_pop") ||
                                 type_checker_is_std_array_member(checker, call->callee, "at") ||
                                 type_checker_is_std_array_member(checker, call->callee, "getAt") ||
                                 type_checker_is_std_array_member(checker, call->callee, "pop");
    bool const returns_nullable_element =
        type_checker_is_identifier_named(call->callee, "_array_pop") ||
        type_checker_is_std_array_member(checker, call->callee, "pop");
    bool const is_array_push = type_checker_is_identifier_named(call->callee, "_array_push") ||
                               type_checker_is_std_array_member(checker, call->callee, "push");
    bool const is_array_set = type_checker_is_identifier_named(call->callee, "_array_set") ||
                              type_checker_is_std_array_member(checker, call->callee, "set");
    bool const returns_array = is_array_push || is_array_set ||
                               type_checker_is_identifier_named(call->callee, "_array_reverse") ||
                               type_checker_is_identifier_named(call->callee, "_array_sort") ||
                               type_checker_is_std_array_member(checker, call->callee, "push") ||
                               type_checker_is_std_array_member(checker, call->callee, "set") ||
                               type_checker_is_std_array_member(checker, call->callee, "reverse") ||
                               type_checker_is_std_array_member(checker, call->callee, "sort");
    bool const returns_string_array =
        type_checker_is_identifier_named(call->callee, "_string_split") ||
        type_checker_is_identifier_named(call->callee, "_regex_find_all") ||
        type_checker_is_identifier_named(call->callee, "_regex_split") ||
        type_checker_is_identifier_named(call->callee, "_json_object_keys_value");

    if (!returns_element && !returns_array && !returns_string_array) {
        return nullptr;
    }

    if (returns_string_array) {
        return type_array(checker->types, type_string(checker->types), -1);
    }

    if (call->arg_count < 1 || !call->arguments[0]) {
        return type_error(checker->types);
    }

    Type* array_type = type_check_expr(checker, call->arguments[0]);
    Type* resolved_array_type = type_resolve(array_type);
    if (!resolved_array_type || !vj::TypeView(resolved_array_type).as_array()) {
        return type_any(checker->types);
    }

    if (returns_array) {
        Type* element_type = type_array_element(resolved_array_type);
        Type const* resolved_element_type = type_resolve(element_type);
        auto const element_kind = resolved_element_type
                                      ? vj::TypeView(resolved_element_type).kind()
                                      : vj::TypeKindEnum::Error;
        size_t const value_index = is_array_set ? 2 : 1;
        if ((is_array_push || is_array_set) && call->arg_count > value_index &&
            resolved_element_type && element_kind != vj::TypeKindEnum::Any &&
            element_kind != vj::TypeKindEnum::Unknown) {
            Type const* value_type = type_check_expr(checker, call->arguments[value_index]);
            if (!type_compatible(element_type, value_type)) {
                type_checker_add_error(
                    checker, TYPE_ERROR_ERROR, TYPE_ERR_TYPE_MISMATCH,
                    is_array_set ? "Array set value is incompatible with the element type"
                                 : "Array push value is incompatible with the element type",
                    call->arguments[value_index]->location, element_type, value_type);
                return type_error(checker->types);
            }
        }

        if (is_array_push &&
            call->arg_count >= 2 && type_checker_expr_is_fresh_empty_array(checker, call->arguments[0])) {
            if (resolved_element_type &&
                (element_kind == vj::TypeKindEnum::Any ||
                 element_kind == vj::TypeKindEnum::Unknown)) {
                Type* pushed_value_type = type_check_expr(checker, call->arguments[1]);
                Type* resolved_value_type = type_resolve(pushed_value_type);
                if (resolved_value_type &&
                    vj::TypeView(resolved_value_type).kind() != vj::TypeKindEnum::Any &&
                    vj::TypeView(resolved_value_type).kind() != vj::TypeKindEnum::Unknown &&
                    vj::TypeView(resolved_value_type).kind() != vj::TypeKindEnum::Error) {
                    Type* refined =
                        type_array(checker->types, resolved_value_type, -1);
                    if (call->arguments[0]->type == EXPR_IDENTIFIER && checker->symbols) {
                        char name_buffer[256];
                        size_t const copy_len =
                            call->arguments[0]->as.identifier.length < sizeof(name_buffer) - 1
                                ? call->arguments[0]->as.identifier.length
                                : sizeof(name_buffer) - 1;
                        memcpy(name_buffer, call->arguments[0]->as.identifier.name, copy_len);
                        name_buffer[copy_len] = '\0';
                        Symbol* sym = symbol_table_lookup(checker->definitions, name_buffer);
                        if (sym) {
                            sym->type = refined;
                        }
                    }
                    return refined;
                }
            }
        }
        return resolved_array_type;
    }

    Type* elem_type = type_array_element(resolved_array_type);
    if (!elem_type) {
        return type_error(checker->types);
    }

    Type* resolved_elem_type = type_resolve(elem_type);
    Type* result = resolved_elem_type ? resolved_elem_type : elem_type;
    return returns_nullable_element ? type_nullable(checker->types, result) : result;
}

static Type* type_checker_resolve_module_alias_decl(TypeChecker* checker, VJModule* module,
                                                    ASTTypeAliasDecl* alias_decl) {
    if (!checker || !alias_decl || !alias_decl->aliased_type) {
        return nullptr;
    }

    GenericContext const* generic_context = nullptr;
    if (alias_decl->type_param_count > 0 && alias_decl->type_params) {
        const char** param_names = static_cast<const char**>(arena_alloc(
            checker->arena, alias_decl->type_param_count * sizeof(const char*)));
        size_t* param_lengths = static_cast<size_t*>(arena_alloc(
            checker->arena, alias_decl->type_param_count * sizeof(size_t)));
        Type** param_constraints = static_cast<Type**>(arena_alloc(
            checker->arena, alias_decl->type_param_count * sizeof(Type*)));
        if (!param_names || !param_lengths || !param_constraints) {
            return nullptr;
        }
        for (size_t i = 0; i < alias_decl->type_param_count; ++i) {
            param_names[i] = alias_decl->type_params[i].name;
            param_lengths[i] = alias_decl->type_params[i].name_length;
            param_constraints[i] = nullptr;
        }
        generic_context = type_checker_enter_generic(
            checker, param_names, param_lengths, param_constraints,
            alias_decl->type_param_count);
        if (!generic_context) {
            return nullptr;
        }
    }

    Type* resolved =
        type_checker_resolve_type_expr_from_module(checker, module, alias_decl->aliased_type);
    if (generic_context) {
        type_checker_exit_generic(checker);
    }
    if (!resolved || vj::TypeView(resolved).kind() == vj::TypeKindEnum::Error) {
        return nullptr;
    }
    return resolved;
}

static Type* type_checker_build_imported_alias_type(TypeChecker* checker, VJModule* module,
                                                    ASTTypeAliasDecl* alias_decl) {
    if (!checker || !module || !alias_decl || !alias_decl->aliased_type) {
        return nullptr;
    }

    Symbol* placeholder_symbol = nullptr;

    // Reuse a resolved defining-module alias before rebuilding from AST. Direct
    // recursive exports crash otherwise when `[T]` re-resolves `T`.
    if (module->semantic_symbol_table && alias_decl->name && alias_decl->name_length > 0) {
        char name_buffer[256];
        size_t const copy_len = alias_decl->name_length < sizeof(name_buffer) - 1
                                    ? alias_decl->name_length
                                    : sizeof(name_buffer) - 1;
        memcpy(name_buffer, alias_decl->name, copy_len);
        name_buffer[copy_len] = '\0';
        Symbol* existing = symbol_table_lookup((SymbolTable*)module->semantic_symbol_table,
                                               name_buffer);
        auto const* existing_alias =
            existing && existing->type ? vj::TypeView(existing->type).as_alias() : nullptr;
        if (existing_alias && existing_alias->is_resolved) {
            return existing->type;
        }
        // Install an unresolved placeholder so recursive body lookups bind to
        // this alias instead of re-entering build.
        auto const* unresolved_alias =
            existing && existing->type ? vj::TypeView(existing->type).as_alias() : nullptr;
        if (existing && (!existing->type ||
                         vj::TypeView(existing->type).kind() == vj::TypeKindEnum::Error ||
                         (unresolved_alias && !unresolved_alias->is_resolved))) {
            if (!unresolved_alias) {
                existing->type = type_alias(checker->types, alias_decl->name,
                                            alias_decl->name_length, nullptr, nullptr, 0);
            }
            placeholder_symbol = existing;
        }
    }

    size_t const count = alias_decl->type_param_count;
    TypeParam* params = count > 0
                           ? static_cast<TypeParam*>(arena_alloc(
                                 checker->arena, count * sizeof(TypeParam)))
                           : nullptr;
    if (count > 0 && !params) {
        return nullptr;
    }
    for (size_t i = 0; i < count; ++i) {
        params[i].name = alias_decl->type_params[i].name;
        params[i].name_length = alias_decl->type_params[i].name_length;
        params[i].constraint = nullptr;
        params[i].default_type = nullptr;
    }

    Type* resolved_target =
        type_checker_resolve_module_alias_decl(checker, module, alias_decl);
    if (!resolved_target ||
        vj::TypeView(resolved_target).kind() == vj::TypeKindEnum::Error) {
        return nullptr;
    }

    // If a placeholder was installed above, complete it in place so recursive
    // references already bound to that Type* stay valid.
    if (module->semantic_symbol_table && alias_decl->name && alias_decl->name_length > 0) {
        char name_buffer[256];
        size_t const copy_len = alias_decl->name_length < sizeof(name_buffer) - 1
                                    ? alias_decl->name_length
                                    : sizeof(name_buffer) - 1;
        memcpy(name_buffer, alias_decl->name, copy_len);
        name_buffer[copy_len] = '\0';
        Symbol const* existing =
            symbol_table_lookup((SymbolTable*)module->semantic_symbol_table, name_buffer);
        auto const* existing_alias =
            existing && existing->type ? vj::TypeView(existing->type).as_alias() : nullptr;
        if (existing_alias) {
            auto* alias_data = const_cast<TypeAlias*>(existing_alias);
            alias_data->aliased_type = resolved_target;
            alias_data->is_resolved = true;
            placeholder_symbol = const_cast<Symbol*>(existing);
        }
    }

    GenericContext const* generic_context = nullptr;
    if (count > 0) {
        const char** names = static_cast<const char**>(
            arena_alloc(checker->arena, count * sizeof(const char*)));
        size_t* lengths =
            static_cast<size_t*>(arena_alloc(checker->arena, count * sizeof(size_t)));
        Type** constraints =
            static_cast<Type**>(arena_alloc(checker->arena, count * sizeof(Type*)));
        if (!names || !lengths || !constraints) {
            return nullptr;
        }
        for (size_t i = 0; i < count; ++i) {
            names[i] = alias_decl->type_params[i].name;
            lengths[i] = alias_decl->type_params[i].name_length;
            constraints[i] = nullptr;
        }
        generic_context =
            type_checker_enter_generic(checker, names, lengths, constraints, count);
        if (!generic_context) {
            return nullptr;
        }
    }

    if (generic_context) {
        for (size_t i = 0; i < count; ++i) {
            if (alias_decl->type_params[i].constraint) {
                params[i].constraint = type_checker_resolve_type_expr_from_module(
                    checker, module, alias_decl->type_params[i].constraint);
            }
            if (alias_decl->type_params[i].default_type) {
                params[i].default_type = type_checker_resolve_type_expr_from_module(
                    checker, module, alias_decl->type_params[i].default_type);
            }
        }
        type_checker_exit_generic(checker);
    }

    auto const* placeholder_alias =
        placeholder_symbol && placeholder_symbol->type
            ? vj::TypeView(placeholder_symbol->type).as_alias()
            : nullptr;
    if (placeholder_alias) {
        auto* alias_data = const_cast<TypeAlias*>(placeholder_alias);
        alias_data->aliased_type = resolved_target;
        alias_data->type_params = params;
        alias_data->type_param_count = count;
        alias_data->is_resolved = true;
        if (count > 0) {
            placeholder_symbol->type->flags |= TYPE_FLAG_GENERIC;
        }
        return placeholder_symbol->type;
    }

    Type* alias_type = type_alias(checker->types, alias_decl->name, alias_decl->name_length,
                                  resolved_target, params, count);
    return alias_type;
}

static ASTTypeAliasDecl* type_checker_find_module_alias_decl(VJModule* module,
                                                             const char* name_buffer) {
    if (!module || !module->symbol_table || !name_buffer) {
        return nullptr;
    }

    VJModuleSymbol const* module_entry =
        static_cast<VJModuleSymbol*>(hashtable_get(module->symbol_table, name_buffer));
    if (!module_entry || !module_entry->declaration) {
        return nullptr;
    }

    ASTDecl* type_decl = module_entry->declaration;
    if (type_decl->type != DECL_TYPE_ALIAS) {
        return nullptr;
    }

    return &type_decl->as.type_alias;
}

static Type* type_checker_resolve_module_type_name(TypeChecker* checker, VJModule* module, // NOLINT(readability-function-size): qualified module type resolution is one exhaustive semantic lookup.
                                                   const char* type_name, size_t name_len) {
    if (!checker || !type_name || name_len == 0) {
        return type_error(checker ? checker->types : nullptr);
    }

    Type* type_param = type_checker_lookup_type_param(checker, type_name, name_len);
    if (type_param) {
        return type_param;
    }

    if (strncmp(type_name, "int", name_len) == 0 && name_len == 3) {
        return type_int(checker->types);
    }
    if (strncmp(type_name, "float", name_len) == 0 && name_len == 5) {
        return type_float(checker->types);
    }
    if (strncmp(type_name, "bool", name_len) == 0 && name_len == 4) {
        return type_bool(checker->types);
    }
    if (strncmp(type_name, "string", name_len) == 0 && name_len == 6) {
        return type_string(checker->types);
    }
    if (strncmp(type_name, "void", name_len) == 0 && name_len == 4) {
        return type_void(checker->types);
    }
    if (strncmp(type_name, "null", name_len) == 0 && name_len == 4) {
        return type_null(checker->types);
    }
    if (strncmp(type_name, "any", name_len) == 0 && name_len == 3) {
        return type_any(checker->types);
    }
    if (strncmp(type_name, "object", name_len) == 0 && name_len == 6) {
        return type_object(checker->types);
    }
    if (strncmp(type_name, "array", name_len) == 0 && name_len == 5) {
        return type_array(checker->types, type_any(checker->types), -1);
    }
    // `unknown` is an internal inference state, not a source-level type
    // annotation. Keep it out of the fallback resolver so an invalid public
    // annotation cannot silently become TYPE_UNKNOWN or TYPE_ANY.
    if (name_len == 7 && strncmp(type_name, "unknown", 7) == 0) {
        return type_error(checker->types);
    }

    Type* qualified_type = type_checker_resolve_qualified_type_name(checker, type_name, name_len);
    if (qualified_type) {
        return qualified_type;
    }

    char name_buffer[256];
    size_t const copy_len = name_len < sizeof(name_buffer) - 1 ? name_len : sizeof(name_buffer) - 1;
    memcpy(name_buffer, type_name, copy_len);
    name_buffer[copy_len] = '\0';

    if (module && module->semantic_symbol_table) {
        Symbol* module_sym =
            symbol_table_lookup((SymbolTable*)module->semantic_symbol_table, name_buffer);
        if (module_sym && module_sym->type &&
            vj::TypeView(module_sym->type).kind() != vj::TypeKindEnum::Error) {
            Type* imported_type = type_checker_try_get_imported_symbol_type(checker, module, module_sym);
            if (imported_type &&
                vj::TypeView(imported_type).kind() != vj::TypeKindEnum::Error) {
                module_sym->type = imported_type;
            }

            if (module_sym->kind == SYMBOL_TYPE_ALIAS) {
                // Never re-resolve alias bodies on name lookup. Recursive
                // `export type T = ... | [T]` binds `[T]` to this TYPE_ALIAS
                // node; re-entering AST body resolution overflows the stack.
                if (module_sym->type && vj::TypeView(module_sym->type).as_alias()) {
                    return module_sym->type;
                }
                ASTTypeAliasDecl* alias_decl =
                    type_checker_find_module_alias_decl(module, name_buffer);
                Type* resolved_alias =
                    type_checker_build_imported_alias_type(checker, module, alias_decl);
                if (resolved_alias) {
                    module_sym->type = resolved_alias;
                    return resolved_alias;
                }
            }
            Type* resolved_module_sym = type_resolve(module_sym->type);
            if (resolved_module_sym && vj::TypeView(resolved_module_sym).as_struct() &&
                type_struct_field_count(resolved_module_sym) == 0 && module &&
                module->symbol_table) {
                Type* rebuilt = type_checker_rebuild_struct_from_module_name(
                    checker, module, name_buffer, name_len);
                if (rebuilt) {
                    return rebuilt;
                }
            }

            if (module && module->symbol_table) {
                VJModuleSymbol const* module_entry =
                    static_cast<VJModuleSymbol*>(hashtable_get(module->symbol_table, name_buffer));
                if (module_entry && module_entry->is_type && module_entry->declaration) {
                    ASTDecl* type_decl = type_checker_unwrap_export_decl(module_entry->declaration);
                    if (type_decl && type_decl->type == DECL_STRUCT) {
                        bool const needs_rebuild =
                            (resolved_module_sym == nullptr) ||
                            vj::TypeView(resolved_module_sym).kind() == vj::TypeKindEnum::Any ||
                            vj::TypeView(resolved_module_sym).kind() ==
                                vj::TypeKindEnum::Unknown ||
                            type_checker_struct_needs_rebuild(resolved_module_sym);
                        if (needs_rebuild) {
                            Type* rebuilt = type_checker_build_imported_struct_type(
                                checker, module, type_decl);
                            if (rebuilt) {
                                return rebuilt;
                            }
                        }
                    }
                }
            }

            return resolved_module_sym ? resolved_module_sym : module_sym->type;
        }
    }

    if (module && module->symbol_table) {
        VJModuleSymbol const* module_entry =
            static_cast<VJModuleSymbol*>(hashtable_get(module->symbol_table, name_buffer));
        if (module_entry && module_entry->is_type && module_entry->declaration) {
            ASTDecl* type_decl = module_entry->declaration;
            if (type_decl->type == DECL_STRUCT) {
                return type_checker_build_imported_struct_type(checker, module, type_decl);
            }
            if (type_decl->type == DECL_ENUM) {
                return type_checker_build_imported_enum_type(
                    checker, module, type_decl, module_entry->origin_module_path);
            }
            if (type_decl->type == DECL_TYPE_ALIAS &&
                type_decl->as.type_alias.aliased_type) {
                Type* resolved_alias = type_checker_build_imported_alias_type(
                    checker, module, &type_decl->as.type_alias);
                if (resolved_alias) {
                    return resolved_alias;
                }
            }
        }
    }

    if (checker->symbols) {
        const Symbol* existing = symbol_table_lookup(checker->symbols, name_buffer);
        if (existing && existing->type &&
            vj::TypeView(existing->type).kind() != vj::TypeKindEnum::Error) {
            auto const* existing_alias = vj::TypeView(existing->type).as_alias();
            if (existing->kind == SYMBOL_TYPE_ALIAS && existing_alias &&
                !existing_alias->is_resolved && module) {
                ASTTypeAliasDecl* alias_decl =
                    type_checker_find_module_alias_decl(module, name_buffer);
                Type* resolved_alias =
                    type_checker_resolve_module_alias_decl(checker, module, alias_decl);
                if (resolved_alias) {
                    return resolved_alias;
                }
            }
            Type* resolved_existing = type_resolve(existing->type);
            return resolved_existing ? resolved_existing : existing->type;
        }
    }

    Type* fallback = type_checker_resolve_type(checker, type_name, name_len);
    if (fallback && vj::TypeView(fallback).kind() != vj::TypeKindEnum::Error) {
        return fallback;
    }

    Type* builtin_like = type_from_typeof_name(checker->types, name_buffer);
    if (builtin_like) {
        return builtin_like;
    }

    return type_any(checker->types);
}

static Type* type_checker_resolve_type_expr_from_module(TypeChecker* checker, VJModule* module,
                                                        const ASTTypeExpr* type_expr) {
    if (!checker || !type_expr) {
        return type_error(checker ? checker->types : nullptr);
    }

    switch (type_expr->kind) {
        case AST_TYPE_PRIMITIVE:
        case AST_TYPE_NAMED:
            return type_checker_resolve_module_type_name(checker, module, type_expr->as.named.name,
                                                         type_expr->as.named.length);

        case AST_TYPE_GENERIC_PARAM: {
            Type* type_param = type_checker_lookup_type_param(
                checker, type_expr->as.named.name, type_expr->as.named.length);
            return type_param ? type_param : type_error(checker->types);
        }

        case AST_TYPE_APPLIED: {
#ifdef VJ_CPP_PRODUCT_EXECUTION
            if (vj_is_source_task_application(type_expr)) {
                if (type_expr->as.applied.arg_count != 1 || !type_expr->as.applied.type_args) {
                    type_checker_add_error(checker, TYPE_ERROR_ERROR, TYPE_ERR_UNDEFINED_TYPE,
                                           "Task requires exactly one result type", type_expr->location,
                                           nullptr, nullptr);
                    return type_error(checker->types);
                }
                Type* result = type_checker_resolve_type_expr_from_module(checker, module, type_expr->as.applied.type_args[0]);
                return type_is_error(result) ? result : vj::semantic::type_task(checker->types, result);
            }
#endif

            Type* base =
                type_checker_resolve_type_expr_from_module(checker, module, type_expr->as.applied.base);
            if (type_is_error(base)) {
                return base;
            }

            Type** type_args = static_cast<Type**>(
                arena_alloc(checker->arena, type_expr->as.applied.arg_count * sizeof(Type*)));
            if (!type_args) {
                return type_error(checker->types);
            }

            for (size_t i = 0; i < type_expr->as.applied.arg_count; i++) {
                type_args[i] = type_checker_resolve_type_expr_from_module(
                    checker, module, type_expr->as.applied.type_args[i]);
                if (type_is_error(type_args[i])) {
                    return type_args[i];
                }
            }

            return type_checker_instantiate(checker, base, type_args,
                                    type_expr->as.applied.arg_count);
        }

        case AST_TYPE_ARRAY: {
            Type* element = type_checker_resolve_type_expr_from_module(
                checker, module, type_expr->as.array.element_type);
            if (type_is_error(element)) {
                return element;
            }
            return type_array(checker->types, element, type_expr->as.array.size);
        }

        case AST_TYPE_FUNCTION: {
            Type** param_types = nullptr;
            if (type_expr->as.function.param_count > 0) {
                param_types = static_cast<Type**>(arena_alloc(
                    checker->arena, type_expr->as.function.param_count * sizeof(Type*)));
                if (!param_types) {
                    return type_error(checker->types);
                }

                for (size_t i = 0; i < type_expr->as.function.param_count; i++) {
                    param_types[i] = type_checker_resolve_type_expr_from_module(
                        checker, module, type_expr->as.function.param_types[i]);
                    if (type_is_error(param_types[i])) {
                        return param_types[i];
                    }
                }
            }

            Type* return_type = type_void(checker->types);
            if (type_expr->as.function.return_type) {
                return_type = type_checker_resolve_type_expr_from_module(
                    checker, module, type_expr->as.function.return_type);
                if (type_is_error(return_type)) {
                    return return_type;
                }
            }

            return type_function(checker->types, param_types, type_expr->as.function.param_count,
                                 return_type, type_expr->as.function.is_variadic);
        }

        case AST_TYPE_NULLABLE: {
            Type* inner = type_checker_resolve_type_expr_from_module(
                checker, module, type_expr->as.nullable.inner);
            if (type_is_error(inner)) {
                return inner;
            }
            return type_nullable(checker->types, inner);
        }

        case AST_TYPE_POINTER: {
            Type* pointee = type_checker_resolve_type_expr_from_module(
                checker, module, type_expr->as.pointer.pointee);
            if (type_is_error(pointee)) {
                return pointee;
            }
            return type_pointer(checker->types, pointee, true);
        }

        case AST_TYPE_REFERENCE: {
            Type* referenced = type_checker_resolve_type_expr_from_module(
                checker, module, type_expr->as.pointer.pointee);
            if (type_is_error(referenced)) {
                return referenced;
            }
            return type_reference(checker->types, referenced, false);
        }

        case AST_TYPE_UNION: {
            size_t const variant_count = type_expr->as.union_type.member_count;
            Type** variants =
                static_cast<Type**>(arena_alloc(checker->arena, sizeof(Type*) * variant_count));
            if (!variants) {
                return type_error(checker->types);
            }
            for (size_t i = 0; i < variant_count; i++) {
                variants[i] = type_checker_resolve_type_expr_from_module(
                    checker, module, type_expr->as.union_type.members[i]);
                if (type_is_error(variants[i])) {
                    return variants[i];
                }
            }
            return type_union(checker->types, variants, variant_count, nullptr, 0);
        }

        default:
            return type_checker_resolve_type_expr(checker, type_expr);
    }
}

static Type* type_checker_build_imported_function_type(TypeChecker* checker, VJModule* module,
                                                       ASTFuncDecl* func_decl) {
    if (!checker || !func_decl) {
        return type_error(checker ? checker->types : nullptr);
    }
#ifdef VJ_CPP_PRODUCT_EXECUTION
    if (module) {
        const auto* definition = vj::semantic::checked_module_function(module, func_decl);
        if (definition) return definition->type;
        // A package-owned dependency may be admitted through its declaration
        // interface before its body is materialized. Build the signature from
        // the authenticated declaration in that case; non-package loader
        // paths retain the fail-closed requirement for a checked owner.
        if (!checker->package_session) {
            type_checker_add_error(checker, TYPE_ERROR_ERROR, TYPE_ERR_UNDEFINED_FUNCTION,
                "Imported function lacks a completely checked defining source owner",
                func_decl->body ? func_decl->body->location : Location{}, nullptr, nullptr);
            return type_error(checker->types);
        }
    }
#endif

    GenericContext const* generic_context = nullptr;
    const size_t type_param_count = func_decl->type_param_count;
    if (type_param_count > 0 && func_decl->type_params) {
        const char** param_names = static_cast<const char**>(
            arena_alloc(checker->arena, type_param_count * sizeof(const char*)));
        size_t* param_name_lengths = static_cast<size_t*>(
            arena_alloc(checker->arena, type_param_count * sizeof(size_t)));
        Type** param_constraints = static_cast<Type**>(
            arena_alloc(checker->arena, type_param_count * sizeof(Type*)));
        if (!param_names || !param_name_lengths || !param_constraints) {
            return type_error(checker->types);
        }

        for (size_t i = 0; i < type_param_count; i++) {
            param_names[i] = func_decl->type_params[i].name;
            param_name_lengths[i] = func_decl->type_params[i].name_length;
            param_constraints[i] = nullptr;
        }

        generic_context = type_checker_enter_generic(
            checker, param_names, param_name_lengths, param_constraints, type_param_count);
        if (!generic_context) {
            return type_error(checker->types);
        }
        for (size_t i = 0; i < type_param_count; ++i) {
            if (!func_decl->type_params[i].constraint) continue;
            auto* constraint = type_checker_resolve_type_expr_from_module(
                checker, module, func_decl->type_params[i].constraint);
            if (!constraint || type_is_error(constraint)) {
                type_checker_exit_generic(checker);
                return type_error(checker->types);
            }
            generic_context->param_constraints[i] = constraint;
        }
    }

    size_t const param_count = func_decl->param_count;
    Type** param_types = nullptr;
    if (param_count > 0) {
        param_types =
            static_cast<Type**>(arena_alloc(checker->arena, param_count * sizeof(Type*)));
        if (!param_types) {
            if (generic_context) type_checker_exit_generic(checker);
            return type_error(checker->types);
        }

        for (size_t i = 0; i < param_count; i++) {
            ASTParam const* param = &func_decl->params[i];
            Type* pt = type_any(checker->types);

            if (param->type_expr) {
                pt = type_checker_resolve_type_expr_from_module(checker, module, param->type_expr);
                if (!pt || vj::TypeView(pt).kind() == vj::TypeKindEnum::Error) {
                    pt = type_any(checker->types);
                }
            } else if (param->type_name && param->type_name_length > 0) {
                pt = type_checker_resolve_module_type_name(checker, module, param->type_name,
                                                           param->type_name_length);
                if (!pt || vj::TypeView(pt).kind() == vj::TypeKindEnum::Error) {
                    pt = type_any(checker->types);
                }
            }

            param_types[i] = pt;
        }
    }

    Type* return_type = type_unknown(checker->types);
    if (func_decl->return_type_expr) {
        return_type =
            type_checker_resolve_type_expr_from_module(checker, module, func_decl->return_type_expr);
        if (!return_type || vj::TypeView(return_type).kind() == vj::TypeKindEnum::Error) {
            return_type = type_unknown(checker->types);
        }
    } else if (func_decl->return_type && func_decl->return_type_length > 0) {
        Type* rt = type_checker_resolve_module_type_name(checker, module, func_decl->return_type,
                                                         func_decl->return_type_length);
        if (rt && vj::TypeView(rt).kind() != vj::TypeKindEnum::Error) {
            return_type = rt;
        }
    }
#ifdef VJ_CPP_PRODUCT_EXECUTION
    if (func_decl->is_async) return_type = vj::semantic::type_task(checker->types, return_type);
#endif
    Type* function_type = type_function(checker->types, param_types, param_count, return_type,
                                        func_decl->is_variadic);
    if (type_param_count > 0 && generic_context) {
        TypeParam* generic_params = static_cast<TypeParam*>(
            arena_alloc(checker->arena, type_param_count * sizeof(TypeParam)));
        if (!generic_params) {
            type_checker_exit_generic(checker);
            return type_error(checker->types);
        }
        for (size_t i = 0; i < type_param_count; i++) {
            generic_params[i].name = generic_context->param_names[i];
            generic_params[i].name_length = generic_context->param_name_lengths[i];
            generic_params[i].constraint = generic_context->param_constraints[i];
            generic_params[i].default_type = func_decl->type_params[i].default_type
                                                  ? type_checker_resolve_type_expr_from_module(
                                                        checker, module,
                                                        func_decl->type_params[i].default_type)
                                                  : nullptr;
        }
        function_type = type_function_generic(checker->types, generic_params, type_param_count,
                                              param_types, param_count, return_type,
                                              func_decl->is_variadic);
        if (!function_type || !vj::semantic::bind_function_parameter_variables(*checker->types,
                *function_type, {generic_context->param_types, type_param_count})) {
            type_checker_exit_generic(checker);
            return type_error(checker->types);
        }
    }
    size_t min_arity = 0;
    while (min_arity < param_count && !func_decl->params[min_arity].default_expr &&
           !func_decl->params[min_arity].is_variadic) {
        min_arity++;
    }
    type_function_set_min_arity(function_type, min_arity);
    if (function_type && function_type->kind == TYPE_FUNCTION && min_arity < func_decl->param_count)
        function_type->as.function.default_parameters = func_decl->params;
    if (generic_context) type_checker_exit_generic(checker);
    return function_type;
}

static bool type_checker_has_concrete_function_signature(Type* type) {
    if (!type) {
        return false;
    }

    Type const* resolved = type_resolve(type);
    auto const* function_view = resolved ? vj::TypeView(resolved).as_function() : nullptr;
    if (!function_view) {
        return false;
    }

    if (!function_view->return_type) {
        return false;
    }

    Type const* return_type = type_resolve(function_view->return_type);
    auto const return_kind = return_type ? vj::TypeView(return_type).kind()
                                         : vj::TypeKindEnum::Error;
    if (!return_type || return_kind == vj::TypeKindEnum::Any ||
        return_kind == vj::TypeKindEnum::Unknown || return_kind == vj::TypeKindEnum::Error) {
        return false;
    }

    if (function_view->param_count > 0 && !function_view->param_types) {
        return false;
    }

    for (size_t i = 0; i < function_view->param_count; i++) {
        Type* param_type = function_view->param_types[i];
        if (!param_type) {
            return false;
        }
        Type const* resolved_param = type_resolve(param_type);
        auto const param_kind = resolved_param ? vj::TypeView(resolved_param).kind()
                                               : vj::TypeKindEnum::Error;
        if (!resolved_param || param_kind == vj::TypeKindEnum::Any ||
            param_kind == vj::TypeKindEnum::Unknown || param_kind == vj::TypeKindEnum::Error) {
            return false;
        }
        if (vj::TypeView(resolved_param).as_struct() &&
            type_checker_struct_needs_rebuild(resolved_param)) {
            return false;
        }
    }

    Type const* resolved_return = type_resolve(function_view->return_type);
    return (resolved_return == nullptr) || !vj::TypeView(resolved_return).as_struct() ||
           !type_checker_struct_needs_rebuild(resolved_return);
}

static Type* type_checker_resolve_imported_module_function_type(TypeChecker* checker, VJModule* module,
                                                             Symbol* module_symbol,
                                                             VJModuleSymbol* module_entry) {
    if (!checker || !module_entry) {
        return module_symbol && module_symbol->type ? module_symbol->type : nullptr;
    }

    ASTFuncDecl* declaration = nullptr;
    if (module_entry->declaration) {
        declaration = type_checker_decl_as_function(module_entry->declaration);
    } else if (module && module->ast && module_entry->name && module_entry->name_length > 0) {
        for (size_t i = 0; i < module->ast->decl_count; i++) {
            ASTDecl* ast_decl = module->ast->declarations[i];
            ASTFuncDecl* func_decl = type_checker_decl_as_function(ast_decl);
            if (!func_decl || !func_decl->name) {
                continue;
            }

            if (func_decl->name_length == module_entry->name_length &&
                memcmp(func_decl->name, module_entry->name,
                       module_entry->name_length) == 0) {
                declaration = func_decl;
                break;
            }
        }
    }

    if (!declaration) {
        return module_symbol && module_symbol->type ? module_symbol->type : nullptr;
    }

    VJModule* signature_module = module;
    if (module_entry->origin_module_path && checker->module_loader) {
        VJModule* origin = module_loader_get_semantic_ready_module(
            static_cast<VJModuleLoader*>(checker->module_loader),
            module_entry->origin_module_path);
        if (origin) {
            signature_module = origin;
        }
    }

    Type* existing_type = module_symbol ? module_symbol->type : nullptr;

    // A semantic interface pack already carries the canonical, fully resolved
    // function signature. Its synthesized declaration exists only to satisfy
    // legacy AST consumers; rebuilding the signature from that declaration can
    // lose the defining module context and degrade named return types to any.
    // Keep the restored type graph authoritative, as snapshot metadata must be
    // consumed directly rather than reparsed.
    if (module && module->semantic_interface_only && existing_type) {
        Type const* resolved_existing = type_resolve(existing_type);
        auto const* existing_function = resolved_existing
                                            ? vj::TypeView(resolved_existing).as_function()
                                            : nullptr;
        Type const* existing_return = existing_function
                                          ? type_resolve(existing_function->return_type)
                                          : nullptr;
        if (existing_function && existing_return &&
            vj::TypeView(existing_return).kind() != vj::TypeKindEnum::Any &&
            vj::TypeView(existing_return).kind() != vj::TypeKindEnum::Unknown &&
            vj::TypeView(existing_return).kind() != vj::TypeKindEnum::Error) {
            return existing_type;
        }
    }

    bool should_rebuild = (existing_type == nullptr) || type_is_error(existing_type);
    if (existing_type) {
        auto const* existing_function = vj::TypeView(existing_type).as_function();
        if (existing_function) {
            should_rebuild = should_rebuild ||
                             existing_function->param_count != declaration->param_count ||
                             existing_function->is_variadic != declaration->is_variadic ||
                             existing_function->type_param_count !=
                                 declaration->type_param_count ||
                             !type_checker_has_concrete_function_signature(existing_type) ||
                             !type_checker_imported_function_signature_matches(
                                 checker, existing_type, signature_module, declaration);
        } else {
            should_rebuild = true;
        }
    }

    if (!should_rebuild) {
        return existing_type;
    }

    return type_checker_build_imported_function_type(checker, signature_module, declaration);
}

static Type* type_checker_resolve_imported_type_member_from_module(TypeChecker* checker,
                                                                   VJModule* module,
                                                                   const char* type_name,
                                                                   const char* member_name,
                                                                   size_t member_name_len) {
    if (!checker || !module || !module->semantic_symbol_table || !type_name || !member_name ||
        member_name_len == 0) {
        return nullptr;
    }

    char qualified_name[512];
    int const written = snprintf(qualified_name, sizeof(qualified_name), "%s::%.*s", type_name,
                                 (int)member_name_len, member_name);
    if (written <= 0 || (size_t)written >= sizeof(qualified_name)) {
        return nullptr;
    }

    Symbol const* imported_member =
        symbol_table_lookup((SymbolTable*)module->semantic_symbol_table, qualified_name);
    if (!imported_member) {
        return nullptr;
    }

    if (imported_member->kind == SYMBOL_ENUM_MEMBER && imported_member->type) {
        return imported_member->type;
    }

    if (imported_member->type &&
        vj::TypeView(imported_member->type).kind() != vj::TypeKindEnum::Error) {
        return imported_member->type;
    }

    if (imported_member->kind == SYMBOL_FUNCTION) {
        ASTFuncDecl* func_decl =
            type_checker_find_module_qualified_function_decl(module, qualified_name);
        if (func_decl) {
            Type* fn_type = type_checker_build_imported_function_type(checker, module, func_decl);
            if (fn_type && vj::TypeView(fn_type).kind() != vj::TypeKindEnum::Error) {
                return fn_type;
            }
        }
    }

    return nullptr;
}

static VJModule* type_checker_lookup_admitted_import_module(TypeChecker* checker,
                                                            const char* alias) {
    if (!checker || !checker->current_program || !checker->current_program->imports || !alias) {
        return nullptr;
    }
    const size_t alias_length = strlen(alias);
    for (size_t i = 0; i < checker->current_program->import_count; ++i) {
        const VJImportDecl* import = checker->current_program->imports[i];
        if (!import || !import->resolved_module ||
            (import->kind != IMPORT_MODULE_ALIAS && import->kind != IMPORT_NAMESPACE)) {
            continue;
        }
        const char* local_name = import->namespace_alias;
        size_t local_length = import->namespace_alias_length;
        if ((!local_name || local_length == 0) && import->specifier_count > 0 &&
            import->specifiers) {
            local_name = import->specifiers[0].alias;
            local_length = import->specifiers[0].alias_length;
            if ((!local_name || local_length == 0) && import->kind == IMPORT_MODULE_ALIAS) {
                local_name = import->specifiers[0].name;
                local_length = import->specifiers[0].name_length;
            }
        }
        if (local_name && local_length == alias_length &&
            memcmp(local_name, alias, alias_length) == 0 &&
            module_is_ready_for_semantic_reuse(import->resolved_module)) {
            return import->resolved_module;
        }
    }
    return nullptr;
}

static Type* type_checker_lookup_qualified_member_type(TypeChecker* checker, const char* ns_name, // NOLINT(readability-function-size): qualified member lookup preserves namespace/type context in one pass.
                                                       const char* member_name,
                                                       size_t member_len,
                                                       const char** loader_error_out, const Symbol** checked_binding_out = nullptr) {
    if (checked_binding_out) *checked_binding_out = nullptr;
    if (!checker || !checker->symbols || !ns_name || !member_name) {
        return nullptr;
    }
    if (loader_error_out) {
        *loader_error_out = nullptr;
    }

    VJModule* admitted_module = type_checker_lookup_admitted_import_module(checker, ns_name);
    Symbol const* ns_sym = admitted_module ? nullptr : symbol_table_lookup(checker->symbols, ns_name);
    const bool inline_namespace = (ns_sym != nullptr) && ns_sym->kind == SYMBOL_MODULE &&
                                  (ns_sym->flags & SYMBOL_FLAG_IMPORTED) == 0 &&
                                  ns_sym->module_path == nullptr;

    // Inline `mod` declarations register their members as AST-backed qualified
    // symbols in the current semantic table. They do not have a loader-owned
    // VJModule, so resolve this ownership before entering the imported-module
    // path below. This also covers an arbitrary nested namespace prefix.
    char qualified_name[512];
    int written = snprintf(qualified_name, sizeof(qualified_name), "%s::%.*s", ns_name,
                           (int)member_len, member_name);
    if (inline_namespace && written > 0 && (size_t)written < sizeof(qualified_name)) {
        Type* local_type = type_checker_lookup_local_qualified_symbol_type(
            checker, qualified_name);
        if (local_type && vj::TypeView(local_type).kind() != vj::TypeKindEnum::Error) {
            if (checked_binding_out)
                *checked_binding_out = symbol_table_lookup(checker->symbols, qualified_name);
            return local_type;
        }
    }

    if (admitted_module || (ns_sym && ns_sym->kind == SYMBOL_MODULE)) {
        // Package admission publishes the authenticated owner directly on
        // namespace symbols. Reuse that identity before asking the loader to
        // resolve the raw import spelling again. The loader remains the
        // fallback for legacy or non-admitted module symbols.
        VJModule* module = admitted_module
            ? admitted_module
            : (ns_sym->module && module_is_ready_for_semantic_reuse(ns_sym->module)
            ? ns_sym->module
            : type_checker_resolve_module_symbol_module_with_error(
                  checker, ns_sym, loader_error_out));
        if (!module || !type_checker_module_ready_for_lookup(module)) {
            return nullptr;
        }

        char member_name_buf[256];
        size_t const member_copy_len =
            member_len < sizeof(member_name_buf) - 1 ? member_len : sizeof(member_name_buf) - 1;
        memcpy(member_name_buf, member_name, member_copy_len);
        member_name_buf[member_copy_len] = '\0';

        Symbol* module_member =
            module->semantic_symbol_table
                ? symbol_table_lookup((SymbolTable*)module->semantic_symbol_table, member_name_buf)
                : nullptr;
        VJModuleSymbol* module_entry =
            module->symbol_table
                ? static_cast<VJModuleSymbol*>(hashtable_get(module->symbol_table, member_name_buf))
                : nullptr;

        if (module_entry && module_entry->is_function) {
            const auto* binding=module_entry->checked_binding;
            const bool admitted_owner=module->semantic_interface_only
                ? module_is_authenticated_executable_owner(module) : module_is_body_complete_owner(module);
            if (!admitted_owner || !binding ||
                binding->kind!=SYMBOL_FUNCTION || !binding->type || !type_is_function(binding->type)) {
                if (loader_error_out) *loader_error_out="Function export lacks its admitted defining binding";
                return nullptr;
            }
            if (checked_binding_out) *checked_binding_out=binding;
            return binding->type;
        }

        if (module_member) {
            if ((module_member->kind == SYMBOL_VARIABLE ||
                 module_member->kind == SYMBOL_CONSTANT) &&
                module_member->type &&
                    vj::TypeView(module_member->type).kind() != vj::TypeKindEnum::Error) {
                return module_member->type;
            }

            if (module_member->kind==SYMBOL_FUNCTION) {
                if (loader_error_out) *loader_error_out="Function is absent from the checked module export catalog";
                return nullptr;
            }

            if (module_member->kind == SYMBOL_TYPE_ALIAS && module_member->type &&
                vj::TypeView(module_member->type).as_alias()) {
                if (vj::TypeView(module_member->type).as_alias()->is_resolved) {
                    return module_member->type;
                }
                ASTDecl* raw_alias_decl = module_entry ? module_entry->declaration : nullptr;
                ASTDecl* alias_decl_node = raw_alias_decl
                                               ? type_checker_unwrap_export_decl(raw_alias_decl)
                                               : nullptr;
            ASTTypeAliasDecl* alias_decl =
                alias_decl_node && alias_decl_node->type == DECL_TYPE_ALIAS
                    ? &alias_decl_node->as.type_alias
                    : type_checker_find_module_alias_decl(module, member_name_buf);
                VJModule* alias_owner = module;
                if (module_entry && module_entry->origin_module_path && checker->module_loader) {
                    VJModule* resolved_owner = module_loader_get_semantic_ready_module(
                        static_cast<VJModuleLoader*>(checker->module_loader),
                        module_entry->origin_module_path);
                    if (resolved_owner) {
                        alias_owner = resolved_owner;
                    }
                }
                Type* resolved_alias =
                    type_checker_build_imported_alias_type(checker, alias_owner, alias_decl);
                if (resolved_alias) {
                    module_member->type = resolved_alias;
                    return resolved_alias;
                }
                return module_member->type;
            }

            if (module_member->type &&
                vj::TypeView(module_member->type).kind() != vj::TypeKindEnum::Error) {
                return module_member->type;
            }
        }

        if (module_entry && module_entry->is_type) {
            ASTDecl* type_decl = module_entry->declaration
                                     ? type_checker_unwrap_export_decl(module_entry->declaration)
                                     : nullptr;
            if (type_decl && type_decl->type == DECL_TYPE_ALIAS) {
                VJModule* alias_owner = module;
                if (module_entry->origin_module_path && checker->module_loader) {
                    VJModule* resolved_owner = module_loader_get_semantic_ready_module(
                        static_cast<VJModuleLoader*>(checker->module_loader),
                        module_entry->origin_module_path);
                    if (resolved_owner) {
                        alias_owner = resolved_owner;
                    }
                }
                Type* alias_type = type_checker_build_imported_alias_type(
                    checker, alias_owner, &type_decl->as.type_alias);
                if (alias_type) {
                    return alias_type;
                }
            }
            Type* resolved = type_checker_resolve_module_type_name(
                checker, module, module_entry->name, module_entry->name_length);
            if (resolved && vj::TypeView(resolved).kind() != vj::TypeKindEnum::Error) {
                return resolved;
            }
        }


        return nullptr;
    }

    written = snprintf(qualified_name, sizeof(qualified_name), "%s::%.*s", ns_name,
                       (int)member_len, member_name);
    if (written <= 0 || (size_t)written >= sizeof(qualified_name)) {
        return nullptr;
    }

    Symbol const* member_sym = symbol_table_lookup(checker->symbols, qualified_name);
    if (!member_sym) {
        return nullptr;
    }

    if (member_sym->type) {
        return member_sym->type;
    }

    if (member_sym->kind == SYMBOL_FUNCTION && member_sym->declaration) {
        ASTDecl* decl = member_sym->declaration;
        ASTFuncDecl* func_decl = type_checker_decl_as_function(decl);
        if (func_decl) {
            return type_checker_build_imported_function_type(checker, nullptr, func_decl);
        }
    }

    return nullptr;
}

static Type* type_checker_resolve_qualified_type_name(TypeChecker* checker, const char* type_name,
                                                      size_t name_len) {
    if (!checker || !type_name || name_len == 0) {
        return nullptr;
    }

    const char* dot = static_cast<const char*>(memchr(type_name, '.', name_len));
    if (!dot) {
        return nullptr;
    }

    size_t const ns_len = (size_t)(dot - type_name);
    size_t const member_len = name_len - ns_len - 1;
    if (ns_len == 0 || member_len == 0) {
        return nullptr;
    }

    char ns_name[256];
    char member_name[256];
    size_t const ns_copy_len = ns_len < sizeof(ns_name) - 1 ? ns_len : sizeof(ns_name) - 1;
    size_t const member_copy_len =
        member_len < sizeof(member_name) - 1 ? member_len : sizeof(member_name) - 1;
    memcpy(ns_name, type_name, ns_copy_len);
    ns_name[ns_copy_len] = '\0';
    memcpy(member_name, dot + 1, member_copy_len);
    member_name[member_copy_len] = '\0';

    if (checker->symbols) {
        char local_qualified_name[512];
        int const local_written = snprintf(local_qualified_name, sizeof(local_qualified_name),
                                           "%s::%s", ns_name, member_name);
        if (local_written > 0 && (size_t)local_written < sizeof(local_qualified_name)) {
            const Symbol* local_member = symbol_table_lookup(checker->symbols, local_qualified_name);
            if (local_member && local_member->type &&
                vj::TypeView(local_member->type).kind() != vj::TypeKindEnum::Error) {
                if (checker->module_loader) {
                    Symbol const* namespace_symbol = symbol_table_lookup(checker->symbols, ns_name);
                    VJModule* owner_module = namespace_symbol
                                                 ? type_checker_resolve_module_symbol_module(
                                                       checker, namespace_symbol)
                                                 : nullptr;
                    VJModuleSymbol const* module_entry =
                        owner_module && owner_module->symbol_table
                            ? static_cast<VJModuleSymbol*>(
                                  hashtable_get(owner_module->symbol_table, member_name))
                            : nullptr;
                    ASTDecl* raw_decl = module_entry ? module_entry->declaration : nullptr;
                    ASTDecl* alias_node = raw_decl ? type_checker_unwrap_export_decl(raw_decl)
                                                   : nullptr;
                    ASTTypeAliasDecl* alias_decl =
                        alias_node && alias_node->type == DECL_TYPE_ALIAS
                            ? &alias_node->as.type_alias
                            : nullptr;
                    if (alias_decl) {
                        VJModule* alias_owner = owner_module;
                        if (module_entry->origin_module_path) {
                            VJModule* resolved_owner = module_loader_get_semantic_ready_module(
                                static_cast<VJModuleLoader*>(checker->module_loader),
                                module_entry->origin_module_path);
                            if (resolved_owner) {
                                alias_owner = resolved_owner;
                            }
                        }
                        Type* imported_alias = type_checker_build_imported_alias_type(
                            checker, alias_owner, alias_decl);
                        if (imported_alias) {
                            return imported_alias;
                        }
                    }
                }
                Type* resolved_local = type_resolve(local_member->type);
                return resolved_local ? resolved_local : local_member->type;
            }
        }
    }

    Type* qualified = type_checker_lookup_qualified_member_type(
        checker, ns_name, member_name, member_copy_len, nullptr);
    if (qualified && vj::TypeView(qualified).kind() != vj::TypeKindEnum::Error) {
        return qualified;
    }

    if (!checker->symbols) {
        return nullptr;
    }

    Symbol const* ns_sym = symbol_table_lookup(checker->symbols, ns_name);
    if (!ns_sym || ns_sym->kind != SYMBOL_MODULE) {
        return nullptr;
    }

    VJModule* module = type_checker_resolve_module_symbol_module(checker, ns_sym);
    if (!module || !type_checker_module_ready_for_lookup(module)) {
        return nullptr;
    }

    if (module->semantic_symbol_table) {
        Symbol const* member_sym =
            symbol_table_lookup((SymbolTable*)module->semantic_symbol_table, member_name);
        if (member_sym && member_sym->type &&
            vj::TypeView(member_sym->type).kind() != vj::TypeKindEnum::Error) {
            // NOLINTNEXTLINE(misc-const-correctness): this helper returns mutable Type* through the checker API.
            Type* resolved_member = type_resolve(member_sym->type);
            return resolved_member ? resolved_member : member_sym->type;
        }
    }

    if (module->symbol_table) {
        VJModuleSymbol const* module_entry =
            static_cast<VJModuleSymbol*>(hashtable_get(module->symbol_table, member_name));
        if (module_entry && module_entry->is_type && module_entry->declaration) {
            ASTDecl* type_decl = type_checker_unwrap_export_decl(module_entry->declaration);
            if (type_decl && type_decl->type == DECL_STRUCT) {
                return type_checker_build_imported_struct_type(checker, module, type_decl);
            }
            if (type_decl && type_decl->type == DECL_TYPE_ALIAS &&
                type_decl->as.type_alias.aliased_type) {
                VJModule* alias_owner = module;
                if (module_entry->origin_module_path && checker->module_loader) {
                    VJModule* resolved_owner = module_loader_get_semantic_ready_module(
                        static_cast<VJModuleLoader*>(checker->module_loader),
                        module_entry->origin_module_path);
                    if (resolved_owner) {
                        alias_owner = resolved_owner;
                    }
                }
                return type_checker_build_imported_alias_type(
                    checker, alias_owner, &type_decl->as.type_alias);
            }
        }
    }

    return nullptr;
}


// ============================================================================
// Type Checker Initialization
// ============================================================================

bool type_checker_init(TypeChecker* checker, TypeContext* types, SymbolTable* symbols,
                       Arena* arena) {
    if (!checker || !types || !arena) {
        return false;
    }

    memset(checker, 0, sizeof(TypeChecker));
    checker->types = types;
    checker->symbols = symbols;
    checker->definitions = symbols;
    checker->arena = arena;

    // Initialize error array
    checker->error_capacity = 16;
    checker->errors =
        static_cast<TypeError*>(arena_alloc(arena, checker->error_capacity * sizeof(TypeError)));
    if (!checker->errors) {
        return false;
    }

    // Initialize type comparison cache (small initial size)
    checker->type_cache_capacity = 64;
    checker->type_cache = static_cast<TypeCacheEntry*>(
        arena_alloc(arena, checker->type_cache_capacity * sizeof(TypeCacheEntry)));
    if (!checker->type_cache) {
        return false;
    }
    checker->type_cache_size = 0;

    checker->var_init_cache_capacity = 128;
    checker->var_init_cache = static_cast<VarInitCacheEntry*>(
        arena_alloc(arena, checker->var_init_cache_capacity * sizeof(VarInitCacheEntry)));
    if (!checker->var_init_cache) {
        return false;
    }
    checker->var_init_cache_size = 0;

    if (!type_guard_context_init(&checker->guard_context, arena, types)) {
        return false;
    }

    // Initialize performance stats
    memset(&checker->perf_stats, 0, sizeof(TypeCheckerStats));

    // Initialize recursion protection
    checker->type_resolution_depth = 0;
    checker->max_type_resolution_depth = 100;  // Default limit

    checker->checked_statement_stack = new (std::nothrow) std::vector<const ASTStmt*>();
    checker->checked_statement_child_ordinals =
        new (std::nothrow) std::unordered_map<const ASTStmt*, std::uint32_t>();
    if (!checker->checked_statement_stack || !checker->checked_statement_child_ordinals) {
        delete checker->checked_statement_stack;
        delete checker->checked_statement_child_ordinals;
        checker->checked_statement_stack = nullptr;
        checker->checked_statement_child_ordinals = nullptr;
        type_guard_context_destroy(&checker->guard_context);
        return false;
    }

    return true;
}

void type_checker_set_module_loader(TypeChecker* checker, VJModuleLoader* module_loader) {
    if (!checker) {
        return;
    }
    checker->module_loader = module_loader;
}

void type_checker_set_package_session(TypeChecker* checker,
                                      vj::PackageCompilationSession* package_session) {
    if (!checker) {
        return;
    }
    checker->package_session = package_session;
}

void type_checker_set_checked_call_facts(TypeChecker* checker,
                                         std::vector<CheckedCallFact>* facts,
                                         std::unordered_set<CheckedCallFactKey, CheckedCallFactKeyHash>* keys) {
    if (!checker) return;
    checker->checked_call_facts = facts;
    checker->checked_call_fact_keys = keys;
}

void type_checker_set_checked_body_summaries(TypeChecker* checker,
                                         std::unordered_map<const ASTFuncDecl*, CheckedBodySummary>* summaries,
                                         std::unordered_map<const ASTDecl*, CheckedBodySummary>* global_summaries) {
    if (!checker) return;
    checker->checked_body_summaries = summaries;
    checker->checked_global_summaries = global_summaries;
}

void type_checker_set_source_path(TypeChecker* checker, const char* source_path) {
    if (!checker) {
        return;
    }
    checker->source_path = source_path;
    const char* detail = vj_platform_getenv("VJ_SEMANTIC_PROFILE_DETAIL");
    const char* filter = vj_platform_getenv("VJ_SEMANTIC_PROFILE_DETAIL_MODULE");
    checker->observe_body_publication = detail && strcmp(detail, "0") != 0 &&
        (!filter || !source_path || strstr(source_path, filter));
}

void type_checker_destroy(TypeChecker* checker) {
    if (!checker) {
        return;
    }
    if (checker->observe_body_publication) {
        fprintf(stderr,
            "[semantic-body-publication-cost] source=%s attempts=%zu inserts=%zu refreshes=%zu wall_ns=%llu\n",
            checker->source_path ? checker->source_path : "<unknown>",
            checker->body_publication_attempts, checker->body_publication_inserts,
            checker->body_publication_refreshes,
            static_cast<unsigned long long>(checker->body_publication_wall_ns));
    }
    type_guard_context_destroy(&checker->guard_context);
    delete checker->checked_statement_stack;
    delete checker->checked_statement_child_ordinals;
    checker->checked_statement_stack = nullptr;
    checker->checked_statement_child_ordinals = nullptr;
    // Arena handles memory cleanup
    memset(checker, 0, sizeof(TypeChecker));
}

void type_checker_reset(TypeChecker* checker) {
    if (!checker) {
        return;
    }
    checker->error_count = 0;
    checker->expressions_checked = 0;
    checker->statements_checked = 0;
    checker->declarations_checked = 0;
    checker->body_publication_attempts = 0;
    checker->body_publication_inserts = 0;
    checker->body_publication_refreshes = 0;
    checker->body_publication_wall_ns = 0;
    checker->literals_checked = 0;
    checker->type_errors = 0;
    checker->type_warnings = 0;
    checker->current_function = nullptr;
    checker->current_loop = nullptr;
    checker->current_function_decl = nullptr;
    type_guard_context_destroy(&checker->guard_context);
    type_guard_context_init(&checker->guard_context, checker->arena, checker->types);

    // Clear caches
    checker->type_cache_size = 0;
    checker->var_init_cache_size = 0;
    if (checker->checked_statement_stack) checker->checked_statement_stack->clear();
    if (checker->checked_statement_child_ordinals)
        checker->checked_statement_child_ordinals->clear();
    memset(&checker->perf_stats, 0, sizeof(TypeCheckerStats));
}

// ============================================================================
// Error Handling
// ============================================================================

const char* type_error_code_name(TypeErrorCode code) {
    switch (code) {
        case TYPE_ERR_NONE:
            return "NONE";
        case TYPE_ERR_TYPE_MISMATCH:
            return "TYPE_MISMATCH";
        case TYPE_ERR_UNDEFINED_VARIABLE:
            return "UNDEFINED_VARIABLE";
        case TYPE_ERR_UNDEFINED_FUNCTION:
            return "UNDEFINED_FUNCTION";
        case TYPE_ERR_UNDEFINED_TYPE:
            return "UNDEFINED_TYPE";
        case TYPE_ERR_UNDEFINED_MEMBER:
            return "UNDEFINED_MEMBER";
        case TYPE_ERR_REDEFINITION:
            return "REDEFINITION";
        case TYPE_ERR_INVALID_OPERATION:
            return "INVALID_OPERATION";
        case TYPE_ERR_INVALID_CALL:
            return "INVALID_CALL";
        case TYPE_ERR_ARGUMENT_COUNT:
            return "ARGUMENT_COUNT";
        case TYPE_ERR_ARGUMENT_TYPE:
            return "ARGUMENT_TYPE";
        case TYPE_ERR_RETURN_TYPE:
            return "RETURN_TYPE";
        case TYPE_ERR_MISSING_RETURN:
            return "MISSING_RETURN";
        case TYPE_ERR_NOT_CALLABLE:
            return "NOT_CALLABLE";
        case TYPE_ERR_NOT_INDEXABLE:
            return "NOT_INDEXABLE";
        case TYPE_ERR_NOT_ASSIGNABLE:
            return "NOT_ASSIGNABLE";
        case TYPE_ERR_CONST_ASSIGNMENT:
            return "CONST_ASSIGNMENT";
        case TYPE_ERR_UNINITIALIZED:
            return "UNINITIALIZED";
        case TYPE_ERR_UNREACHABLE:
            return "UNREACHABLE";
        case TYPE_ERR_BREAK_OUTSIDE_LOOP:
            return "BREAK_OUTSIDE_LOOP";
        case TYPE_ERR_CONTINUE_OUTSIDE_LOOP:
            return "CONTINUE_OUTSIDE_LOOP";
        default:
            return "UNKNOWN";
    }
}

void type_checker_add_error(TypeChecker* checker, TypeErrorSeverity severity, TypeErrorCode code,
                            const char* message, Location location, const Type* expected,
                            const Type* actual) {
    if (!checker) {
        return;
    }

    // Grow error array if needed
    if (checker->error_count >= checker->error_capacity) {
        size_t const new_capacity = checker->error_capacity * 2;
        TypeError* new_errors =
            static_cast<TypeError*>(arena_alloc(checker->arena, new_capacity * sizeof(TypeError)));
        if (!new_errors) {
            return;
        }
        memcpy(new_errors, checker->errors, checker->error_count * sizeof(TypeError));
        checker->errors = new_errors;
        checker->error_capacity = new_capacity;
    }

    TypeError* error = &checker->errors[checker->error_count++];
    error->severity = severity;
    error->code = code;
    error->message = message;
    error->location = location;
    error->expected = expected;
    error->actual = actual;

    if (severity == TYPE_ERROR_ERROR) {
        checker->type_errors++;
    } else if (severity == TYPE_ERROR_WARNING) {
        checker->type_warnings++;
    }
}

void type_checker_add_error_fmt_v_impl(TypeChecker* checker, TypeErrorSeverity severity,
                                       TypeErrorCode code, Location location,
                                       const Type* expected, const Type* actual,
                                       const char* fmt, va_list args) {
    if (!checker) {
        return;
    }

    // Format the message
    char* buffer = static_cast<char*>(arena_alloc(checker->arena, 256));
    if (!buffer) {
        return;
    }

    vsnprintf(buffer, 256, fmt, args);
    type_checker_add_error(checker, severity, code, buffer, location, expected, actual);
}

void type_checker_add_error_fmt(TypeChecker* checker, TypeErrorSeverity severity,
                                TypeErrorCode code, Location location, const Type* expected,
                                const Type* actual, const char* fmt, ...) {
    if (!checker) {
        return;
    }

    va_list args;
    va_start(args, fmt);
    type_checker_add_error_fmt_v_impl(checker, severity, code, location, expected, actual, fmt,
                                      args);
    va_end(args);
}

bool type_checker_has_errors(const TypeChecker* checker) {
    if (!checker) {
        return false;
    }
    return checker->type_errors > 0;
}

bool type_checker_has_warnings(const TypeChecker* checker) {
    if (!checker) {
        return false;
    }
    return checker->type_warnings > 0;
}

size_t type_checker_error_count(const TypeChecker* checker) {
    if (!checker) {
        return 0;
    }
    return checker->error_count;
}

const TypeError* type_checker_get_error(const TypeChecker* checker, size_t index) {
    if (!checker || index >= checker->error_count) {
        return nullptr;
    }
    return &checker->errors[index];
}

void type_checker_print_errors(const TypeChecker* checker) {
    if (!checker) {
        return;
    }

    for (size_t i = 0; i < checker->error_count; i++) {
        const TypeError* err = &checker->errors[i];
        const char* severity_str = err->severity == TYPE_ERROR_WARNING ? "warning" : "error";

        fprintf(stderr, "%s:%zu:%zu: %s [%s]: %s\n", "source", err->location.line,
                err->location.column, severity_str, type_error_code_name(err->code), err->message);

        if (err->expected && err->actual) {
            char expected_buf[256];
            char actual_buf[256];
            type_to_string(err->expected, expected_buf, sizeof(expected_buf));
            type_to_string(err->actual, actual_buf, sizeof(actual_buf));
            fprintf(stderr, "  expected: %s, got: %s\n", expected_buf, actual_buf);
        }
    }
}

// ============================================================================
// Function/Loop Context Management
// ============================================================================

void type_checker_enter_function(TypeChecker* checker, Type* return_type, const char* name) {
    if (!checker) {
        return;
    }

    FunctionContext* ctx =
        static_cast<FunctionContext*>(arena_alloc(checker->arena, sizeof(FunctionContext)));
    if (!ctx) {
        return;
    }

    ctx->return_type = return_type;
    ctx->has_return = false;
    ctx->all_paths_return = false;
    ctx->name = name;
    ctx->parent = checker->current_function;

    checker->current_function = ctx;
}

void type_checker_exit_function(TypeChecker* checker) {
    if (!checker || !checker->current_function) {
        return;
    }
    checker->current_function = checker->current_function->parent;
}

void type_checker_enter_loop(TypeChecker* checker) {
    if (!checker) {
        return;
    }

    LoopContext* ctx = static_cast<LoopContext*>(arena_alloc(checker->arena, sizeof(LoopContext)));
    if (!ctx) {
        return;
    }

    ctx->depth = checker->current_loop ? checker->current_loop->depth + 1 : 1;
    ctx->has_break = false;
    ctx->has_return = false;
    ctx->parent = checker->current_loop;

    checker->current_loop = ctx;
}

void type_checker_exit_loop(TypeChecker* checker) {
    if (!checker || !checker->current_loop) {
        return;
    }
    checker->current_loop = checker->current_loop->parent;
}

bool type_checker_in_function(const TypeChecker* checker) {
    return (checker != nullptr) && checker->current_function != nullptr;
}

bool type_checker_in_loop(const TypeChecker* checker) {
    return (checker != nullptr) && checker->current_loop != nullptr;
}

Type* type_checker_current_return_type(const TypeChecker* checker) {
    if (!checker || !checker->current_function) {
        return nullptr;
    }
    return checker->current_function->return_type;
}

// ============================================================================
// Infinite Loop Detection Helper Functions
// ============================================================================

/**
 * @brief Maximum number of variables to track in loop condition analysis
 */
#define MAX_COND_VARS 16

/**
 * @brief Check if a loop condition is always true
 * @param expr The condition expression
 * @return true if condition is constant true
 */
static bool is_condition_always_true(const ASTExpr* expr) {
    if (!expr) {
        return true;  // for (;;) has nullptr condition
    }

    switch (expr->type) {
        case EXPR_BOOL:
            return expr->as.bool_lit.value;

        case EXPR_INTEGER:
            return expr->as.integer_lit.value != 0;

        case EXPR_GROUPING:
            return is_condition_always_true(expr->as.grouping.expr);

        default:
            return false;
    }
}

/**
 * @brief Variable tracking for condition analysis
 */
struct ConditionVar {
    const char* name;
    size_t length;
};

/**
 * @brief Extract identifiers from a condition expression
 * @param expr The condition expression
 * @param vars Output array for variable names
 * @param max_vars Maximum number of variables to collect
 * @return Number of variables found
 */
static size_t extract_condition_variables(const ASTExpr* expr, ConditionVar* vars,
                                          size_t max_vars) {
    if (!expr) {
        return 0;
    }

    size_t count = 0;

    switch (expr->type) {
        case EXPR_IDENTIFIER:
            if (count < max_vars) {
                vars[count].name = expr->as.identifier.name;
                vars[count].length = expr->as.identifier.length;
                count++;
            }
            break;

        case EXPR_BINARY:
            count +=
                extract_condition_variables(expr->as.binary.left, vars + count, max_vars - count);
            count +=
                extract_condition_variables(expr->as.binary.right, vars + count, max_vars - count);
            break;

        case EXPR_UNARY:
            count += extract_condition_variables(expr->as.unary.operand, vars, max_vars);
            break;

        case EXPR_GROUPING:
            count += extract_condition_variables(expr->as.grouping.expr, vars, max_vars);
            break;

        default:
            break;
    }

    return count;
}

static bool stmt_declares_variable_named(const ASTStmt* stmt, const ConditionVar* var) {
    if (!stmt || !var || !var->name || var->length == 0) {
        return false;
    }

    switch (stmt->type) {
        case STMT_DECL: {
            ASTDecl const* decl = stmt->as.decl_stmt.decl;
            if (!decl) {
                return false;
            }
            if (decl->type == DECL_VARIABLE) {
                return decl->as.var.name_length == var->length &&
                       strncmp(decl->as.var.name, var->name, var->length) == 0;
            }
            return false;
        }

        case STMT_BLOCK:
            if (stmt->as.block.statements) {
                for (size_t i = 0; i < stmt->as.block.count; i++) {
                    if (stmt_declares_variable_named(stmt->as.block.statements[i], var)) {
                        return true;
                    }
                }
            }
            return false;

        case STMT_IF:
            if (stmt_declares_variable_named(stmt->as.if_stmt.then_branch, var)) {
                return true;
            }
            return (stmt->as.if_stmt.else_branch != nullptr) &&
                   stmt_declares_variable_named(stmt->as.if_stmt.else_branch, var);

        case STMT_WHILE:
            return stmt_declares_variable_named(stmt->as.while_stmt.body, var);

        case STMT_FOR:
            return stmt_declares_variable_named(stmt->as.for_stmt.body, var);

        case STMT_TRY:
            if (stmt_declares_variable_named(stmt->as.try_catch.try_body, var)) {
                return true;
            }
            if (stmt->as.try_catch.catch_clauses) {
                for (size_t i = 0; i < stmt->as.try_catch.catch_count; i++) {
                    if (stmt_declares_variable_named(stmt->as.try_catch.catch_clauses[i].body,
                                                     var)) {
                        return true;
                    }
                }
            }
            return (stmt->as.try_catch.finally_body != nullptr) &&
                   stmt_declares_variable_named(stmt->as.try_catch.finally_body, var);

        default:
            return false;
    }
}

/**
 * @brief Check if a statement contains break or return
 * @param stmt The statement to check
 * @return true if statement contains break or return
 */

/**
 * @brief Check if an expression modifies any of the specified variables
 * @param expr The expression to check
 * @param vars Array of variable names to check
 * @param var_count Number of variables
 * @return true if any variable is modified
 */
static bool expr_modifies_variables(const ASTExpr* expr, const ConditionVar* vars,
                                    size_t var_count) {
    if (!expr || var_count == 0) {
        return false;
    }

    switch (expr->type) {
        case EXPR_ASSIGNMENT: {
            ASTExpr const* target = expr->as.assign.target;
            if (target && target->type == EXPR_IDENTIFIER) {
                for (size_t i = 0; i < var_count; i++) {
                    if (target->as.identifier.length == vars[i].length &&
                        strncmp(target->as.identifier.name, vars[i].name, vars[i].length) == 0) {
                        return true;
                    }
                }
            }
            // Also check if assignment itself modifies (e.g., +=, -=)
            ASTTokenKind const op = expr->as.assign.op;
            if (op == ASTTokenKind::PLUS_ASSIGN ||
                op == ASTTokenKind::MINUS_ASSIGN ||
                op == ASTTokenKind::STAR_ASSIGN ||
                op == ASTTokenKind::SLASH_ASSIGN ||
                op == ASTTokenKind::MODULO_ASSIGN) {
                // These are compound assignments that modify the target
                if (target && target->type == EXPR_IDENTIFIER) {
                    for (size_t i = 0; i < var_count; i++) {
                        if (target->as.identifier.length == vars[i].length &&
                            strncmp(target->as.identifier.name, vars[i].name, vars[i].length) ==
                                0) {
                            return true;
                        }
                    }
                }
            }
            break;
        }

        case EXPR_UNARY: {
            // Check for increment and decrement operators
            ASTTokenKind const op = expr->as.unary.op;
            if (op == ASTTokenKind::INCREMENT || op == ASTTokenKind::DECREMENT) {
                ASTExpr const* operand = expr->as.unary.operand;
                if (operand && operand->type == EXPR_IDENTIFIER) {
                    for (size_t i = 0; i < var_count; i++) {
                        if (operand->as.identifier.length == vars[i].length &&
                            strncmp(operand->as.identifier.name, vars[i].name, vars[i].length) ==
                                0) {
                            return true;
                        }
                    }
                }
            }
            // Also check recursively for nested operations
            if (expr_modifies_variables(expr->as.unary.operand, vars, var_count)) {
                return true;
            }
            break;
        }

        case EXPR_BINARY:
            if (expr_modifies_variables(expr->as.binary.left, vars, var_count)) {
                return true;
            }
            if (expr_modifies_variables(expr->as.binary.right, vars, var_count)) {
                return true;
            }
            break;

        case EXPR_GROUPING:
            if (expr_modifies_variables(expr->as.grouping.expr, vars, var_count)) {
                return true;
            }
            break;

        default:
            break;
    }

    return false;
}

/**
 * @brief Check if any of the specified variables are modified in a statement
 * @param stmt The statement to check
 * @param vars Array of variable names to check
 * @param var_count Number of variables
 * @return true if any variable is modified
 */
static bool stmt_modifies_variables(const ASTStmt* stmt, const ConditionVar* vars,
                                    size_t var_count) {
    if (!stmt || var_count == 0) {
        return false;
    }

    switch (stmt->type) {
        case STMT_EXPRESSION: {
            // Check for assignment expressions
            ASTExpr const* expr = stmt->as.expression.expr;
            if (expr && expr_modifies_variables(expr, vars, var_count)) {
                return true;
            }
            break;
        }

        case STMT_BLOCK:
            // Check all statements in block
            if (stmt->as.block.statements) {
                for (size_t i = 0; i < stmt->as.block.count; i++) {
                    if (stmt_modifies_variables(stmt->as.block.statements[i], vars, var_count)) {
                        return true;
                    }
                }
            }
            break;

        case STMT_IF:
            if (stmt_modifies_variables(stmt->as.if_stmt.then_branch, vars, var_count)) {
                return true;
            }
            if (stmt->as.if_stmt.else_branch &&
                stmt_modifies_variables(stmt->as.if_stmt.else_branch, vars, var_count)) {
                return true;
            }
            break;

        case STMT_WHILE:
            if (stmt_modifies_variables(stmt->as.while_stmt.body, vars, var_count)) {
                return true;
            }
            break;

        case STMT_FOR:
            if (stmt_modifies_variables(stmt->as.for_stmt.body, vars, var_count)) {
                return true;
            }
            break;

        default:
            break;
    }

    return false;
}

static bool stmt_progresses_condition_vars(const ASTStmt* stmt, const ConditionVar* vars,
                                           size_t var_count) {
    if (!stmt || !vars || var_count == 0) {
        return false;
    }

    if (stmt_modifies_variables(stmt, vars, var_count)) {
        return true;
    }

    for (size_t i = 0; i < var_count; i++) {
        if (stmt_declares_variable_named(stmt, &vars[i])) {
            return true;
        }
    }

    return false;
}

static size_t extract_unique_condition_variables(const ASTExpr* expr, ConditionVar* unique_vars,
                                                 size_t max_vars) {
    if (!expr || !unique_vars || max_vars == 0) {
        return 0;
    }

    ConditionVar cond_vars[MAX_COND_VARS];
    size_t const var_count = extract_condition_variables(expr, cond_vars, MAX_COND_VARS);
    size_t unique_count = 0;
    for (size_t i = 0; i < var_count && unique_count < max_vars; i++) {
        bool is_duplicate = false;
        for (size_t j = 0; j < unique_count; j++) {
            if (cond_vars[i].length == unique_vars[j].length &&
                strncmp(cond_vars[i].name, unique_vars[j].name, cond_vars[i].length) == 0) {
                is_duplicate = true;
                break;
            }
        }
        if (!is_duplicate) {
            unique_vars[unique_count++] = cond_vars[i];
        }
    }

    return unique_count;
}

static bool expr_has_condition_progress(const ASTExpr* expr, const ASTStmt* stmt) {
    if (!expr || !stmt) {
        return false;
    }

    if (expr->type == EXPR_BINARY) {
        if (expr->as.binary.op == ASTTokenKind::AND) {
            return expr_has_condition_progress(expr->as.binary.left, stmt) ||
                   expr_has_condition_progress(expr->as.binary.right, stmt);
        }
        if (expr->as.binary.op == ASTTokenKind::OR) {
            return expr_has_condition_progress(expr->as.binary.left, stmt) &&
                   expr_has_condition_progress(expr->as.binary.right, stmt);
        }
    }

    ConditionVar unique_vars[MAX_COND_VARS];
    size_t const unique_count =
        extract_unique_condition_variables(expr, unique_vars, MAX_COND_VARS);
    if (unique_count == 0) {
        return false;
    }

    return stmt_progresses_condition_vars(stmt, unique_vars, unique_count);
}

static bool expr_has_condition_progress_with_increment(const ASTExpr* expr, const ASTStmt* body,
                                                       const ASTExpr* increment) {
    if (!expr || !body) {
        return false;
    }

    if (expr->type == EXPR_BINARY) {
        if (expr->as.binary.op == ASTTokenKind::AND) {
            return expr_has_condition_progress_with_increment(expr->as.binary.left, body, increment) ||
                   expr_has_condition_progress_with_increment(expr->as.binary.right, body, increment);
        }
        if (expr->as.binary.op == ASTTokenKind::OR) {
            return expr_has_condition_progress_with_increment(expr->as.binary.left, body, increment) &&
                   expr_has_condition_progress_with_increment(expr->as.binary.right, body, increment);
        }
    }

    ConditionVar unique_vars[MAX_COND_VARS];
    size_t const unique_count =
        extract_unique_condition_variables(expr, unique_vars, MAX_COND_VARS);
    if (unique_count == 0) {
        return false;
    }

    if (stmt_progresses_condition_vars(body, unique_vars, unique_count)) {
        return true;
    }

    return (increment != nullptr) && expr_modifies_variables(increment, unique_vars, unique_count);
}

// ============================================================================
// Utility Functions
// ============================================================================

bool type_is_arithmetic(const Type* type) {
    if (!type) {
        return false;
    }
    Type const* resolved = type_resolve((Type*)type);
    auto const kind = vj::TypeView(resolved).kind();
    // Unknown types are allowed (for type inference in lambdas)
    return kind == vj::TypeKindEnum::Int || kind == vj::TypeKindEnum::Float ||
           kind == vj::TypeKindEnum::Unknown;
}

bool type_is_comparable(const Type* type) {
    if (!type) {
        return false;
    }
    Type const* resolved = type_resolve((Type*)type);
    auto const* union_data = vj::TypeView(resolved).as_union();
    if (union_data) {
        for (size_t i = 0; i < union_data->variant_count; i++) {
            if (!type_is_comparable(union_data->variants[i])) {
                return false;
            }
        }
        return true;
    }
    auto const kind = vj::TypeView(resolved).kind();
    return kind == vj::TypeKindEnum::Int || kind == vj::TypeKindEnum::Float ||
           kind == vj::TypeKindEnum::String || kind == vj::TypeKindEnum::Unknown ||
           kind == vj::TypeKindEnum::Any || kind == vj::TypeKindEnum::Var;
}

bool type_is_equatable(const Type* type) {
    if (!type) {
        return false;
    }
    Type const* resolved = type_resolve((Type*)type);
    switch (vj::TypeView(resolved).kind()) {
        case vj::TypeKindEnum::Bool:
        case vj::TypeKindEnum::Int:
        case vj::TypeKindEnum::Float:
        case vj::TypeKindEnum::String:
        case vj::TypeKindEnum::Null:
        case vj::TypeKindEnum::Unknown:
        case vj::TypeKindEnum::Array:
        case vj::TypeKindEnum::Struct:  // Enums are represented as TYPE_STRUCT; allow == and !=
        case vj::TypeKindEnum::Any:
        case vj::TypeKindEnum::Object:
        case vj::TypeKindEnum::Var:
            // Generic operator constraints are inferred after the function body
            // is checked. Permit the unresolved parameter through this phase so
            // `==`/`!=` can contribute Equatable; instantiation still validates
            // that every concrete argument satisfies the declared or inferred
            // constraint.
            return true;
        case vj::TypeKindEnum::Union: {
            auto const* union_data = vj::TypeView(resolved).as_union();
            for (size_t i = 0; union_data && i < union_data->variant_count; i++) {
                if (!type_is_equatable(union_data->variants[i])) {
                    return false;
                }
            }
            return true;
        }
        default:
            return false;
    }
}

static bool type_is_workflow_scalar(const Type* type) {
    if (type == nullptr) return false;
    Type const* resolved = type_resolve(const_cast<Type*>(type));
    if (resolved == nullptr) return false;
    switch (vj::TypeView(resolved).kind()) {
        case vj::TypeKindEnum::Bool:
        case vj::TypeKindEnum::Int:
        case vj::TypeKindEnum::Float:
        case vj::TypeKindEnum::String:
        case vj::TypeKindEnum::Null:
            return true;
        default:
            return false;
    }
}

static bool type_is_workflow_serializable(const Type* type) {
    if (type == nullptr) return false;
    Type const* resolved = type_resolve(const_cast<Type*>(type));
    if (resolved == nullptr) return false;
    auto const kind = vj::TypeView(resolved).kind();
    return type_is_workflow_scalar(resolved) || kind == vj::TypeKindEnum::Any ||
           kind == vj::TypeKindEnum::Object || kind == vj::TypeKindEnum::Array ||
           kind == vj::TypeKindEnum::Struct;
}

static bool type_is_workflow_input_scalar(const Type* type) {
    if (type == nullptr) return false;
    Type const* resolved = type_resolve(const_cast<Type*>(type));
    return resolved != nullptr && type_is_workflow_scalar(resolved);
}

bool type_is_logical(const Type* type) {
    if (!type) {
        return false;
    }
    Type const* resolved = type_resolve((Type*)type);
    auto const kind = vj::TypeView(resolved).kind();
    return kind == vj::TypeKindEnum::Bool || kind == vj::TypeKindEnum::Unknown ||
           kind == vj::TypeKindEnum::Any || type_is_nullable(resolved);
}

// ============================================================================
// Literal Type Checking
// ============================================================================

Type* type_check_integer(TypeChecker* checker, const ASTExpr* expr) {
    if (!checker || !expr) {
        return checker ? type_error(checker->types) : nullptr;
    }
    if (expr->type != EXPR_INTEGER) {
        return type_error(checker->types);
    }

    checker->literals_checked++;
    if (expr->as.integer_lit.requires_unary_minus) {
        type_checker_add_error(checker, TYPE_ERROR_ERROR, TYPE_ERR_INVALID_OPERATION,
                               "Integer literal is outside the signed 64-bit range",
                               expr->location, nullptr, nullptr);
        return type_error(checker->types);
    }
    return type_int(checker->types);
}

Type* type_check_float(TypeChecker* checker, const ASTExpr* expr) {
    if (!checker || !expr) {
        return checker ? type_error(checker->types) : nullptr;
    }
    if (expr->type != EXPR_FLOAT) {
        return type_error(checker->types);
    }

    checker->literals_checked++;
    return type_float(checker->types);
}

Type* type_check_string(TypeChecker* checker, const ASTExpr* expr) {
    if (!checker || !expr) {
        return checker ? type_error(checker->types) : nullptr;
    }
    if (expr->type != EXPR_STRING) {
        return type_error(checker->types);
    }

    checker->literals_checked++;
    return type_string(checker->types);
}

Type* type_check_interpolated_string(TypeChecker* checker, const ASTExpr* expr) {
    if (!checker || !expr) {
        return checker ? type_error(checker->types) : nullptr;
    }
    if (expr->type != EXPR_INTERPOLATED) {
        return type_error(checker->types);
    }

    checker->literals_checked++;

    // Type check all expression parts in the interpolation
    const ASTInterpolatedStr* interp = &expr->as.interpolated;
    for (size_t i = 0; i < interp->part_count; i++) {
        // Skip literal string parts - they're always valid
        if (interp->parts[i].is_literal) {
            continue;
        }

        // Type check the expression part
        ASTExpr const* part_expr = interp->parts[i].as.expr;
        if (!part_expr) {
            type_checker_add_error(checker, TYPE_ERROR_ERROR, TYPE_ERR_GENERIC,
                                   "Null expression in string interpolation", expr->location,
                                   nullptr, nullptr);
            return type_error(checker->types);
        }

        Type const* part_type = type_check_expr(checker, part_expr);
        if (!part_type || type_is_error(part_type)) {
            return type_error(checker->types);
        }

        // Note: We don't require the type to be explicitly stringifiable here
        // because the runtime will handle conversions. We just ensure the
        // expression is valid and has a type.
        // In the future, we could add a trait or interface check for
        // types that implement ToString/Display.
    }

    // Interpolated strings always result in a string type
    return type_string(checker->types);
}

Type* type_check_bool(TypeChecker* checker, const ASTExpr* expr) {
    if (!checker || !expr) {
        return checker ? type_error(checker->types) : nullptr;
    }
    if (expr->type != EXPR_BOOL) {
        return type_error(checker->types);
    }

    checker->literals_checked++;
    return type_bool(checker->types);
}

// Forward declarations for cache functions

Type* type_check_null(TypeChecker* checker, const ASTExpr* expr) {
    if (!checker || !expr) {
        return checker ? type_error(checker->types) : nullptr;
    }
    if (expr->type != EXPR_NULL) {
        return type_error(checker->types);
    }

    checker->literals_checked++;
    return type_null(checker->types);
}

Type* type_check_literal(TypeChecker* checker, const ASTExpr* expr) {
    if (!checker || !expr) {
        return nullptr;
    }

    switch (expr->type) {
        case EXPR_INTEGER:
            return type_check_integer(checker, expr);
        case EXPR_FLOAT:
            return type_check_float(checker, expr);
        case EXPR_STRING:
            return type_check_string(checker, expr);
        case EXPR_BOOL:
            return type_check_bool(checker, expr);
        case EXPR_NULL:
            return type_check_null(checker, expr);
        default:
            return type_error(checker->types);
    }
}

static Type* merge_array_element_types(TypeChecker* checker, Type* left, Type* right) {
    if (!checker || !left || !right) {
        return type_error(checker ? checker->types : nullptr);
    }

    left = type_resolve(left);
    right = type_resolve(right);
    size_t capacity = 2;
    auto const* left_union = vj::TypeView(left).as_union();
    auto const* right_union = vj::TypeView(right).as_union();
    if (left_union) {
        capacity += left_union->variant_count;
    }
    if (right_union) {
        capacity += right_union->variant_count;
    }

    Type** variants = static_cast<Type**>(arena_alloc(checker->arena, capacity * sizeof(Type*)));
    if (!variants) {
        return type_error(checker->types);
    }
    size_t count = 0;
    std::function<void(Type*)> append = [&](Type* type) {
        auto const* union_data = vj::TypeView(type).as_union();
        if (union_data) {
            for (size_t i = 0; i < union_data->variant_count; i++) {
                append(union_data->variants[i]);
            }
            return;
        }
        for (size_t i = 0; i < count; i++) {
            if (type_equal(variants[i], type)) {
                return;
            }
        }
        variants[count++] = type;
    };
    append(left);
    append(right);
    return type_union(checker->types, variants, count, nullptr, 0);
}

Type* type_check_array_literal(TypeChecker* checker, const ASTExpr* expr) {
    if (!checker || !expr) {
        return checker ? type_error(checker->types) : nullptr;
    }
    if (expr->type != EXPR_ARRAY) {
        return type_error(checker->types);
    }

    checker->literals_checked++;

    // Empty `[]` without an expected type is an open container: element type is
    // unknown until constrained by assignment, push, or an expected context.
    // Prefer unknown over any so Hard any shutoff does not freeze `[]` as [any].
    if (expr->as.array.count == 0) {
        return type_array(checker->types, type_unknown(checker->types), -1);
    }

    Type* element_type = nullptr;
    for (size_t i = 0; i < expr->as.array.count; i++) {
        const bool is_spread = (expr->as.array.is_spread != nullptr) && expr->as.array.is_spread[i];
        Type* elem_type = type_check_expr(checker, expr->as.array.elements[i]);
        if (!elem_type || type_is_error(elem_type)) {
            return type_error(checker->types);
        }
        Type const* resolved = type_resolve(elem_type);
        if (is_spread) {
            if (resolved && vj::TypeView(resolved).as_array()) {
                elem_type = type_array_element(resolved);
                if (!elem_type) {
                    elem_type = type_any(checker->types);
                }
            } else if (resolved &&
                       (vj::TypeView(resolved).kind() == vj::TypeKindEnum::Any ||
                        vj::TypeView(resolved).kind() == vj::TypeKindEnum::Unknown)) {
                elem_type = type_any(checker->types);
            } else {
                type_checker_add_error_fmt(
                    checker, TYPE_ERROR_ERROR, TYPE_ERR_INVALID_OPERATION,
                    expr->as.array.elements[i]->location, nullptr, elem_type,
                    "Array literal spread requires an array value");
                return type_error(checker->types);
            }
        }

        if (!element_type) {
            element_type = elem_type;
            continue;
        }
        Type* common = type_common(checker->types, element_type, elem_type);
        element_type = type_is_error(common)
                           ? merge_array_element_types(checker, element_type, elem_type)
                           : common;
    }

    return type_array(checker->types, element_type, -1);
}

// JV-004: when the expected type is a union that includes exactly one array
// variant (e.g. JsonValue = ... | [JsonValue]), adopt that array shape for
// array-literal checking. Nested/binary unions are walked; multiple array
// variants stay ambiguous — fall back.
static Type* expected_array_type_for_literal(Type* expected_type) {
    Type* resolved = type_resolve(expected_type);
    if (!resolved) {
        return nullptr;
    }
    if (vj::TypeView(resolved).as_array()) {
        return resolved;
    }
    if (!vj::TypeView(resolved).as_union()) {
        return nullptr;
    }

    Type* array_variant = nullptr;
    bool ambiguous = false;
    std::function<void(Type*)> walk = [&](Type* type) {
        Type* current = type_resolve(type);
        if (!current || ambiguous) {
            return;
        }
        if (vj::TypeView(current).as_array()) {
            if (array_variant && !type_equal(array_variant, current)) {
                ambiguous = true;
                array_variant = nullptr;
                return;
            }
            array_variant = current;
            return;
        }
        auto const* union_view = vj::TypeView(current).as_union();
        if (!union_view) {
            return;
        }
        for (size_t i = 0; i < union_view->variant_count; i++) {
            walk(union_view->variants[i]);
            if (ambiguous) {
                return;
            }
        }
    };
    walk(resolved);
    return ambiguous ? nullptr : array_variant;
}

static Type* type_check_array_literal_with_expected(TypeChecker* checker,
                                                    const ASTExpr* expr,
                                                    Type* expected_type) {
    if (!checker || !expr || expr->type != EXPR_ARRAY) {
        return type_error(checker ? checker->types : nullptr);
    }

    Type const* resolved_expected = expected_array_type_for_literal(expected_type);
    auto const* expected_array =
        resolved_expected ? vj::TypeView(resolved_expected).as_array() : nullptr;
    if (!expected_array) {
        return type_check_array_literal(checker, expr);
    }

    Type* expected_element = type_array_element(resolved_expected);
    if (expected_array->size >= 0 &&
        static_cast<int64_t>(expr->as.array.count) != expected_array->size) {
        char expected_buf[256] = {0};
        type_to_string(resolved_expected, expected_buf, sizeof(expected_buf));
        type_checker_add_error_fmt(
            checker, TYPE_ERROR_ERROR, TYPE_ERR_TYPE_MISMATCH, expr->location,
            resolved_expected, nullptr,
            "Array literal length mismatch: expected %s, got %zu elements",
            expected_buf, expr->as.array.count);
        return type_error(checker->types);
    }
    // Empty `[]` adopts the expected element type (Hard any: do not stick as [any]).
    if (expr->as.array.count == 0) {
        return type_array(checker->types, expected_element, expected_array->size);
    }
    for (size_t i = 0; i < expr->as.array.count; i++) {
        const bool is_spread = expr->as.array.is_spread && expr->as.array.is_spread[i];
        if (is_spread) {
            Type const* actual_container = type_check_expr_with_expected(
                checker, expr->as.array.elements[i], const_cast<Type*>(resolved_expected));
            const auto* actual_array = actual_container
                ? vj::TypeView(type_resolve(const_cast<Type*>(actual_container))).as_array() : nullptr;
            if (!actual_array || !type_compatible(expected_element, actual_array->element_type)) {
                char expected_buf[256] = {0};
                type_to_string(resolved_expected, expected_buf, sizeof(expected_buf));
                type_checker_add_error_fmt(
                    checker, TYPE_ERROR_ERROR, TYPE_ERR_TYPE_MISMATCH,
                    expr->as.array.elements[i]->location, resolved_expected, actual_container,
                    "Array literal spread requires %s", expected_buf);
            }
            continue;
        }
        Type const* actual_element =
            type_check_expr_with_expected(checker, expr->as.array.elements[i], expected_element);
        if (type_is_error(actual_element) || type_is_error(expected_element)) {
            continue;
        }
        if (!type_compatible(expected_element, actual_element)) {
            char expected_buf[256] = {0};
            char actual_buf[256] = {0};
            type_to_string(expected_element, expected_buf, sizeof(expected_buf));
            type_to_string(actual_element, actual_buf, sizeof(actual_buf));
            type_checker_add_error_fmt(
                checker, TYPE_ERROR_ERROR, TYPE_ERR_TYPE_MISMATCH,
                expr->as.array.elements[i]->location, expected_element, actual_element,
                "Array element type mismatch: expected %s, got %s", expected_buf, actual_buf);
        }
    }
    return type_array(checker->types, expected_element, expected_array->size);
}

static Type* type_check_tuple_literal(TypeChecker* checker, const ASTExpr* expr) {
    if (!checker || !expr || expr->type != EXPR_TUPLE) {
        return type_error(checker ? checker->types : nullptr);
    }

    checker->literals_checked++;
    Type* element_type = nullptr;
    for (size_t i = 0; i < expr->as.array.count; i++) {
        Type* item_type = type_check_expr(checker, expr->as.array.elements[i]);
        if (!element_type) {
            element_type = item_type;
            continue;
        }
        Type* common = type_common(checker->types, element_type, item_type);
        element_type = type_is_error(common)
                           ? merge_array_element_types(checker, element_type, item_type)
                           : common;
    }
    if (!element_type) {
        element_type = type_any(checker->types);
    }
    return type_array(checker->types, element_type, (int64_t)expr->as.array.count);
}

// Record an already accepted use-site decision. This does not introduce a
// second assignability policy or alter the expression's inferred result type.
static bool type_checker_record_conversion(TypeChecker* checker,
    const Type* source, const Type* target, ASTCheckedConversionKind kind,
    const Symbol* storage_binding, const ASTCheckedConversion*& destination) {
    if (!source || !target || type_equal(source, target)) return true;
    auto* record = static_cast<ASTCheckedConversion*>(
        arena_alloc(checker->arena, sizeof(ASTCheckedConversion)));
    if (!record) return false;
    *record = {kind, source, target, storage_binding, destination};
    destination = record;
    return true;
}

static Type* retain_expected_expression_type(TypeChecker* checker, const ASTExpr* expr,
    Type* result, Type* expected_type, ExpectedConversionOwner owner) {
    if (result && !type_is_error(result)) {
        auto& checked = *const_cast<ASTExpr*>(expr);
        checked.inferred_type = result;
        if (owner == ExpectedConversionOwner::Expression && expected_type &&
            type_compatible(expected_type, result) &&
            !type_checker_record_conversion(checker, result, expected_type,
                ASTCheckedConversionKind::Contextual, nullptr, checked.checked_conversion)) {
            type_checker_add_error(checker, TYPE_ERROR_ERROR, TYPE_ERR_GENERIC,
                "Unable to retain checked conversion evidence", expr->location, expected_type, result);
            return type_error(checker->types);
        }
    }
    return result;
}

static Type* type_check_expr_with_expected(TypeChecker* checker, const ASTExpr* expr,
    Type* expected_type, ExpectedConversionOwner owner) {
    if (!checker || !expr) {
        return type_error(checker ? checker->types : nullptr);
    }
    // Contextual checking handles aggregate and lambda expressions without
    // entering the ordinary dispatcher. Reserve the same stable identity;
    // completed semantic payloads are published after checking.
    const auto publication = register_checked_expression(checker, expr);
    // Unknown is an inference placeholder, never an executable conversion target.
    if (expected_type && type_is_unknown(expected_type)) expected_type = nullptr;
    const_cast<ASTExpr*>(expr)->checked_conversion = nullptr;
    Type* result = nullptr;
    switch (expr->type) {
        case EXPR_LAMBDA: {
            const auto* context = expected_type
                ? vj::TypeView(type_resolve(expected_type)).as_function() : nullptr;
            if (context && context->param_count == expr->as.lambda.param_count) {
                auto* parameters = context->param_count ? static_cast<Type**>(
                    arena_alloc(checker->arena, context->param_count * sizeof(Type*))) : nullptr;
                if (context->param_count && !parameters) return type_error(checker->types);
                for (size_t i = 0; i < context->param_count; ++i) {
                    const auto& parameter = expr->as.lambda.params[i];
                    parameters[i] = parameter.type_expr
                        ? type_checker_resolve_type_expr(checker, parameter.type_expr)
                        : parameter.type_name ? type_checker_resolve_type(checker,
                            parameter.type_name, parameter.type_name_length)
                        : context->param_types[i];
                }
                auto* contextual = type_function(checker->types, parameters, context->param_count,
                    context->return_type, context->is_variadic);
                if (!contextual) return type_error(checker->types);
                const_cast<ASTExpr*>(expr)->as.lambda.inferred_type = contextual;
            }
            result = type_check_lambda(checker, expr);
            Type const* resolved_expected = expected_type ? type_resolve(expected_type) : nullptr;
            Type const* resolved_result = result ? type_resolve(result) : nullptr;
            auto const* expected_function = resolved_expected
                                               ? vj::TypeView(resolved_expected).as_function()
                                               : nullptr;
            auto const* result_function = resolved_result
                                             ? vj::TypeView(resolved_result).as_function()
                                             : nullptr;
            if (expected_function && result_function && expected_function->return_type &&
                vj::TypeView(expected_function->return_type).kind() ==
                    vj::TypeKindEnum::Any) {
                Type** parameter_types = result_function->param_count > 0
                                             ? static_cast<Type**>(arena_alloc(
                                                   checker->arena,
                                                   result_function->param_count * sizeof(Type*)))
                                             : nullptr;
                if (result_function->param_count == 0 || parameter_types) {
                    for (size_t i = 0; i < result_function->param_count; ++i) {
                        parameter_types[i] = result_function->param_types[i];
                    }
                    Type* contextual_result = type_function(
                        checker->types, parameter_types, result_function->param_count,
                        expected_function->return_type, result_function->is_variadic);
                    size_t min_arity = 0;
                    while (min_arity < expr->as.lambda.param_count &&
                           !expr->as.lambda.params[min_arity].default_expr &&
                           !expr->as.lambda.params[min_arity].is_variadic) {
                        min_arity++;
                    }
                    type_function_set_min_arity(contextual_result, min_arity);
                    if (contextual_result && contextual_result->kind == TYPE_FUNCTION && min_arity < expr->as.lambda.param_count)
                        contextual_result->as.function.default_parameters = expr->as.lambda.params;
                    result = contextual_result;
                    const_cast<ASTExpr*>(expr)->inferred_type = contextual_result;
                    const_cast<ASTExpr*>(expr)->as.lambda.inferred_type = contextual_result;
                }
            }
            break;
        }
        case EXPR_STRUCT:
            result = type_check_struct_literal_with_expected(checker, expr, expected_type);
            break;
        case EXPR_ARRAY:
            result = type_check_array_literal_with_expected(checker, expr, expected_type);
            break;
        case EXPR_MATCH:
            result = type_check_match_with_expected(checker, expr, expected_type);
            break;
        case EXPR_GROUPING:
            result = type_check_expr_with_expected(checker, expr->as.grouping.expr,
                                                   expected_type, owner);
            // The child already owns the contextual adjustment. The grouping
            // observes that adjusted value rather than injecting a second time.
            if (result && !type_is_error(result) && expr->as.grouping.expr &&
                expr->as.grouping.expr->checked_conversion &&
                expr->as.grouping.expr->checked_conversion->kind == ASTCheckedConversionKind::Contextual)
                result = expected_type;
            break;
        case EXPR_MEMBER: {
            result = type_check_member(checker, expr);
            // VLDD-002: open-object fields stay dynamically typed (unknown).
            // Concrete expected contexts must use `as T` — do not silently
            // adopt the expected type here (that reopened soft any→T).
            break;
        }
        case EXPR_SCOPE_ACCESS: {
            result = type_check_scope_access(checker, expr);
            Type* resolved_expected = expected_type ? type_resolve(expected_type) : nullptr;
            if (resolved_expected && result && !type_is_error(result) &&
                expr->as.scope.object &&
                expr->as.scope.object->type == EXPR_IDENTIFIER && checker->symbols) {
                const ASTIdentifier* owner_ident =
                    &expr->as.scope.object->as.identifier;
                char owner_name[256];
                size_t const owner_length = owner_ident->length < sizeof(owner_name) - 1
                                                ? owner_ident->length
                                                : sizeof(owner_name) - 1;
                memcpy(owner_name, owner_ident->name, owner_length);
                owner_name[owner_length] = '\0';
                char variant_name[512];
                int const written = snprintf(
                    variant_name, sizeof(variant_name), "%s::%.*s", owner_name,
                    (int)expr->as.scope.name_length, expr->as.scope.name);
                Symbol const* owner_symbol = symbol_table_lookup(checker->symbols, owner_name);
                Symbol const* variant_symbol =
                    written > 0 && (size_t)written < sizeof(variant_name)
                        ? symbol_table_lookup(checker->symbols, variant_name)
                        : nullptr;
                if (owner_symbol && owner_symbol->kind == SYMBOL_ENUM && owner_symbol->type &&
                    variant_symbol && variant_symbol->kind == SYMBOL_ENUM_MEMBER &&
                    vj::TypeView(owner_symbol->type).kind() == vj::TypeKindEnum::Struct &&
                    (vj::TypeView(owner_symbol->type).flags() & TYPE_FLAG_GENERIC)) {
                    vj::TypeView const expected_view(resolved_expected);
                    auto const expected_args =
                        expected_view.kind() == vj::TypeKindEnum::Struct
                            ? expected_view.struct_applied_arguments()
                            : std::span<const Type* const>{};
                    if (expected_view.kind() == vj::TypeKindEnum::Struct &&
                        vj::TypeView(owner_symbol->type).name() == expected_view.name() &&
                        expected_args.size() ==
                            vj::TypeView(owner_symbol->type).struct_type_parameters().size()) {
                        result = resolved_expected;
                    }
                }
            }
            break;
        }
        case EXPR_CALL:
            result = type_check_call_with_expected(checker, expr, expected_type);
            break;
        case EXPR_BINARY: {
            ASTTokenKind const op = expr->as.binary.op;
            Type* resolved_expected = expected_type ? type_resolve(expected_type) : nullptr;
            // Coalesce owns its completion type; assignment applies the final
            // storage conversion after that value has been produced.
            if (owner == ExpectedConversionOwner::Expression && resolved_expected &&
                (op == ASTTokenKind::QUESTION_QUESTION ||
                 op == ASTTokenKind::QUESTION_COLON)) {
                Type* left = type_check_expr(checker, expr->as.binary.left);
                Type* right =
                    type_check_expr_with_expected(checker, expr->as.binary.right, expected_type);
                Type const* left_resolved = type_resolve(left);
                Type const* right_resolved = type_resolve(right);
                // Do not let any/unknown left sides of ?? silently become the
                // expected concrete type (VLDD-002 / hard-any honesty).
                if (left_resolved && right_resolved &&
                    type_compatible(resolved_expected, right_resolved) &&
                    (vj::TypeView(left_resolved).kind() == vj::TypeKindEnum::Object ||
                     vj::TypeView(left_resolved).kind() == vj::TypeKindEnum::Null ||
                     vj::TypeView(left_resolved).kind() == vj::TypeKindEnum::Union ||
                     type_is_nullable(left_resolved))) {
                    result = resolved_expected;
                    break;
                }
            }
            result = check_expression(checker, expr, ExpressionCompletionOwner::ExpectedCheck);
            break;
        }
        default:
            result = check_expression(checker, expr, ExpressionCompletionOwner::ExpectedCheck);
            break;
    }
    result = retain_expected_expression_type(checker, expr, result, expected_type, owner);
    // This check owns completion after retaining the final expected conversion.
    // Delegated ordinary checking publishes its children, not this expression.
    publish_checked_body_fact(checker, CheckedBodyFact::Kind::Expression,
                              expr, nullptr, nullptr, &publication);
    return result;
}

static Type* type_check_object_literal(TypeChecker* checker, const ASTExpr* expr) {
    if (!checker || !expr || expr->type != EXPR_OBJECT) {
        return type_error(checker ? checker->types : nullptr);
    }

    checker->literals_checked++;
    for (size_t i = 0; i < expr->as.object_lit.field_count; i++) {
        const ASTStructField* current = &expr->as.object_lit.fields[i];
        if (!current->is_spread) {
            for (size_t previous = 0; previous < i; previous++) {
                const ASTStructField* prior = &expr->as.object_lit.fields[previous];
                if (prior->is_spread) {
                    continue;
                }
                if (prior->name_length == current->name_length &&
                    strncmp(prior->name, current->name, current->name_length) == 0) {
                    type_checker_add_error_fmt(
                        checker, TYPE_ERROR_ERROR, TYPE_ERR_INVALID_OPERATION,
                        current->value ? current->value->location : expr->location, nullptr, nullptr,
                        "Duplicate object key '%.*s'", (int)current->name_length, current->name);
                    return type_error(checker->types);
                }
            }
        }
        Type* field_type = type_check_expr(checker, current->value);
        if (!field_type || type_is_error(field_type)) {
            return type_error(checker->types);
        }
        Type const* resolved_field_type = type_resolve(field_type);
        if (current->is_spread) {
            if (resolved_field_type && type_is_struct(resolved_field_type)) {
                type_checker_add_error_fmt(
                    checker, TYPE_ERROR_ERROR, TYPE_ERR_TYPE_MISMATCH,
                    current->value ? current->value->location : expr->location, nullptr, field_type,
                    "Object literal spread requires an object or any value");
                return type_error(checker->types);
            }
            continue;
        }
        if (resolved_field_type && type_is_struct(resolved_field_type)) {
            type_checker_add_error_fmt(
                checker, TYPE_ERROR_ERROR, TYPE_ERR_TYPE_MISMATCH,
                current->value ? current->value->location : expr->location, nullptr, field_type,
                "Object literal field '%.*s' cannot contain a typed struct; project its fields into a JSON-shaped value",
                (int)current->name_length, current->name);
            return type_error(checker->types);
        }
    }

    // Object literals are JSON-compatible open dynamic objects.
    // Runtime preserves object identity and nested values; semantic access
    // is dynamic (`object`, which is a subtype of `any`).
    return type_object(checker->types);
}

// ============================================================================
// Binary/Unary Result Types
// ============================================================================

/**
 * Look up an operator overload for a struct type
 *
 * Searches for a method like: func operator+(other: T) -> T
 * Returns the return type of the operator overload, or nullptr if not found.
 */
struct OperatorTypeBinding {
    const Type* variable;
    Type* type;
};

static bool bind_operator_owner_type(Type* pattern, Type* actual,
                                     OperatorTypeBinding* bindings,
                                     size_t* binding_count, size_t capacity) {
    pattern = type_resolve(pattern);
    actual = type_resolve(actual);
    if (!pattern || !actual) return false;
    auto const pattern_view = vj::TypeView(pattern);
    auto const actual_view = vj::TypeView(actual);
    if (pattern_view.kind() == vj::TypeKindEnum::Var) {
        if (!pattern->as.var.origin) return false;
        for (size_t i = 0; i < *binding_count; ++i) {
            if (bindings[i].variable->as.var.origin == pattern->as.var.origin) {
                return type_compatible(bindings[i].type, actual);
            }
        }
        if (*binding_count >= capacity) return false;
        bindings[*binding_count] = {pattern, actual};
        ++*binding_count;
        return true;
    }
    auto const* pattern_array = pattern_view.as_array();
    auto const* actual_array = actual_view.as_array();
    if (pattern_array && actual_array) {
        return bind_operator_owner_type(pattern_array->element_type,
                                        actual_array->element_type, bindings,
                                        binding_count, capacity);
    }
    auto const* pattern_struct = pattern_view.as_struct();
    auto const* actual_struct = actual_view.as_struct();
    if (pattern_struct && actual_struct) {
        if (!vj::semantic::type_struct_same_declaration(pattern, actual)) return false;
        if (pattern_struct->applied_arg_count) {
            if (pattern_struct->applied_arg_count != actual_struct->applied_arg_count ||
                !pattern_struct->applied_args || !actual_struct->applied_args) return false;
            for (size_t index = 0; index < pattern_struct->applied_arg_count; ++index)
                if (!bind_operator_owner_type(pattern_struct->applied_args[index],
                    actual_struct->applied_args[index], bindings, binding_count, capacity)) return false;
        }
        if (pattern_struct->field_count != actual_struct->field_count) return false;
        size_t const count = pattern_struct->field_count;
        for (size_t i = 0; i < count; ++i) {
            const auto& pattern_field = pattern_struct->fields[i];
            const auto& actual_field = actual_struct->fields[i];
            if (pattern_field.name_length != actual_field.name_length ||
                !pattern_field.name || !actual_field.name ||
                memcmp(pattern_field.name, actual_field.name, pattern_field.name_length) != 0) return false;
            if (!bind_operator_owner_type(pattern_struct->fields[i].type,
                                          actual_struct->fields[i].type, bindings,
                                          binding_count, capacity)) {
                return false;
            }
        }
        return true;
    }
    return type_compatible(pattern, actual);
}

static bool type_checker_receiver_compatible(Type* declared, Type* actual) {
    if (!declared || !actual) return false;
    if (type_compatible(declared, actual)) return true;

    OperatorTypeBinding bindings[32] = {};
    size_t binding_count = 0;
    return bind_operator_owner_type(declared, actual, bindings, &binding_count,
                                    sizeof(bindings) / sizeof(bindings[0]));
}

static Type* type_checker_specialize_receiver_method(TypeChecker* checker, Type* function_type,
                                                      Type* declared_receiver, Type* actual_receiver,
                                                      const TypeSubstitution** published = nullptr) {
    if (published) *published = nullptr;
    if (!checker || !function_type || !declared_receiver || !actual_receiver) return function_type;

    OperatorTypeBinding bindings[32] = {};
    size_t binding_count = 0;
    if (!bind_operator_owner_type(declared_receiver, actual_receiver, bindings, &binding_count,
                                  sizeof(bindings) / sizeof(bindings[0])) ||
        binding_count == 0) {
        return function_type;
    }

    const Type* variables[32];
    Type* types[32];
    for (size_t i = 0; i < binding_count; ++i) {
        variables[i] = bindings[i].variable;
        types[i] = bindings[i].type;
    }
    TypeSubstitution const* substitution =
        vj::semantic::type_substitution_for_variables(checker->types, variables, types, binding_count);
    if (!substitution) {
        type_checker_add_error(checker, TYPE_ERROR_ERROR, TYPE_ERR_INVALID_OPERATION,
            "Cannot publish receiver type substitutions", Location{}, nullptr, nullptr);
        return type_error(checker->types);
    }
    Type* result = type_substitute(checker->types, function_type, substitution);
    if (published && result && !type_is_error(result)) *published = substitution;
    return result;
}

static Type* lookup_operator_overload(TypeChecker* checker, ASTTokenKind op, const Type* type, // NOLINT(readability-function-size): operator overload resolution is one exhaustive candidate dispatch.
                                      const Type* arg_type, const Symbol** selected_target = nullptr,
                                      const Type** selected_signature = nullptr) {
    if (selected_target) *selected_target = nullptr;
    if (selected_signature) *selected_signature = nullptr;
    if (!checker || !type) {
        return nullptr;
    }

    // Only check for struct types
    if (vj::TypeView(type).kind() != vj::TypeKindEnum::Struct) {
        return nullptr;
    }

    // Get the operator name based on the token
    const char* op_name = nullptr;
    switch (op) {
        case ASTTokenKind::PLUS:
            op_name = "+";
            break;
        case ASTTokenKind::MINUS:
            op_name = "-";
            break;
        case ASTTokenKind::STAR:
            op_name = "*";
            break;
        case ASTTokenKind::SLASH:
            op_name = "/";
            break;
        case ASTTokenKind::MODULO:
            op_name = "%";
            break;
        case ASTTokenKind::POWER:
            op_name = "**";
            break;
        case ASTTokenKind::EQUAL:
            op_name = "==";
            break;
        case ASTTokenKind::NOT_EQUAL:
            op_name = "!=";
            break;
        case ASTTokenKind::LESS:
            op_name = "<";
            break;
        case ASTTokenKind::GREATER:
            op_name = ">";
            break;
        case ASTTokenKind::LESS_EQUAL:
            op_name = "<=";
            break;
        case ASTTokenKind::GREATER_EQUAL:
            op_name = ">=";
            break;
        case ASTTokenKind::BIT_AND:
            op_name = "&";
            break;
        case ASTTokenKind::BIT_OR:
            op_name = "|";
            break;
        case ASTTokenKind::BIT_XOR:
            op_name = "^";
            break;
        case ASTTokenKind::BIT_NOT:
            op_name = "~";
            break;
        case ASTTokenKind::NOT:
            op_name = "!";
            break;
        case ASTTokenKind::LEFT_SHIFT:
            op_name = "<<";
            break;
        case ASTTokenKind::RIGHT_SHIFT:
            op_name = ">>";
            break;
        case ASTTokenKind::LBRACKET:
            op_name = "[]";
            break;
        default:
            return nullptr;
    }

    const char* owner_name = type_struct_name(type);
    if (!checker->symbols || !owner_name) return nullptr;
    char qualified_name[512];
    int const written =
        snprintf(qualified_name, sizeof(qualified_name), "%s::%s", owner_name, op_name);
    if (written <= 0 || (size_t)written >= sizeof(qualified_name)) return nullptr;

    Symbol const* owner_binding = symbol_table_lookup(checker->symbols, owner_name);
    Symbol const* sym = symbol_table_lookup(checker->symbols, qualified_name);
    if (!sym && owner_binding && owner_binding->module_path && checker->module_loader) {
        VJModule const* owner_module = module_loader_resolve_imported_symbol_owner(
            static_cast<VJModuleLoader*>(checker->module_loader), owner_binding,
            checker->source_path, nullptr);
        if (type_checker_module_ready_for_lookup(owner_module) &&
            owner_module->semantic_symbol_table) {
            Symbol const* source_operator = symbol_table_lookup(
                static_cast<SymbolTable*>(owner_module->semantic_symbol_table), qualified_name);
            if (source_operator && source_operator->kind == SYMBOL_FUNCTION) {
                Scope* global_scope = symbol_table_global_scope(checker->symbols);
                Symbol* imported_operator = global_scope
                    ? symbol_table_define_in_scope(
                          global_scope, qualified_name, SYMBOL_FUNCTION,
                          SYMBOL_FLAG_IMPORTED, source_operator->location)
                    : nullptr;
                if (imported_operator) {
                    imported_operator->type = source_operator->type;
                    imported_operator->declaration = source_operator->declaration;
                    imported_operator->link_name = source_operator->link_name
                                                       ? source_operator->link_name
                                                       : source_operator->name;
                    imported_operator->module_path = owner_module->resolved_path;
                    symbol_mark_initialized(imported_operator);
                    sym = imported_operator;
                }
            }
        }
    }
    Type* operator_type = sym ? sym->type : nullptr;
    if (operator_type && type_is_function(operator_type)) {
        // Specialize from the operator's declared receiver rather than relying
        // on the owner symbol retaining its generic declaration flag. Applied
        // struct values can reach this lookup through a specialized symbol,
        // while the method receiver still owns the authoritative `Box<T>`
        // pattern needed to bind union and nullable arguments.
        Type* declared_receiver = type_function_param(operator_type, 0);
        OperatorTypeBinding bindings[32] = {};
        size_t binding_count = 0;
        if (declared_receiver &&
            bind_operator_owner_type(declared_receiver, const_cast<Type*>(type), bindings,
                                     &binding_count, 32) && binding_count > 0) {
            const Type* variables[32];
            Type* types[32];
            for (size_t i = 0; i < binding_count; ++i) {
                variables[i] = bindings[i].variable;
                types[i] = bindings[i].type;
            }
            TypeSubstitution const* substitution =
                vj::semantic::type_substitution_for_variables(checker->types, variables, types, binding_count);
            if (substitution) {
                operator_type = type_substitute(checker->types, operator_type, substitution);
            } else {
                type_checker_add_error(checker, TYPE_ERROR_ERROR, TYPE_ERR_INVALID_OPERATION,
                    "Cannot publish operator type substitutions", Location{}, nullptr, nullptr);
                return nullptr;
            }
        }
    }
    size_t const expected_param_count = arg_type ? 2 : 1;
    if (!sym || sym->kind != SYMBOL_FUNCTION || !type_is_function(operator_type) ||
        type_function_param_count(operator_type) != expected_param_count) {
        return nullptr;
    }
    Type const* receiver = type_function_param(operator_type, 0);
    if (!receiver || !type_compatible(receiver, type)) {
        return nullptr;
    }
    if (arg_type) {
        Type const* argument = type_function_param(operator_type, 1);
        if (!argument || !type_compatible(argument, arg_type)) return nullptr;
    }
    if (selected_target) *selected_target = sym;
    if (selected_signature) *selected_signature = operator_type;
    Type* result_type = type_function_return(operator_type);
    Type const* resolved_result = result_type ? type_resolve(result_type) : nullptr;
    if (resolved_result && vj::TypeView(resolved_result).as_struct()) {
        const char* result_owner = type_struct_name(resolved_result);
        if (result_owner && owner_name && strcmp(result_owner, owner_name) == 0) {
            return const_cast<Type*>(type);
        }
    }
    return result_type;
}

Type* type_binary_result_impl(TypeChecker* checker, ASTTokenKind op, const Type* left,
                              const Type* right, const Symbol** operator_target,
                              const Type** operator_signature) {
    if (operator_target) *operator_target = nullptr;
    if (operator_signature) *operator_signature = nullptr;
    if (!checker) {
        return nullptr;
    }
    if (!left || !right) {
        return type_error(checker->types);
    }

    Type* left_resolved = type_resolve((Type*)left);
    Type* right_resolved = type_resolve((Type*)right);
    auto const left_kind = vj::TypeView(left_resolved).kind();
    auto const right_kind = vj::TypeView(right_resolved).kind();

    // Comparing absence does not compare the inner value. Nullable Bytes and
    // other non-equatable inner types still support a null presence check.
    if ((op == ASTTokenKind::EQUAL || op == ASTTokenKind::NOT_EQUAL) &&
        ((left_kind == vj::TypeKindEnum::Null && (type_is_nullable(right) || type_is_nullable(right_resolved))) ||
         (right_kind == vj::TypeKindEnum::Null && (type_is_nullable(left) || type_is_nullable(left_resolved)))))
        return type_bool(checker->types);

    // Check for operator overload on struct types first
    if (left_kind == vj::TypeKindEnum::Struct) {
        Type* overload_result =
            lookup_operator_overload(checker, op, left_resolved, right_resolved,
                                     operator_target, operator_signature);
        if (overload_result) {
            return overload_result;
        }
    }

    switch (op) {
        // Arithmetic operators: require numeric, return numeric
        case ASTTokenKind::PLUS:
            // Special case: string concatenation (both sides must be strings)
            if (left_kind == vj::TypeKindEnum::String && right_kind == vj::TypeKindEnum::String) {
                return type_string(checker->types);
            }
            // If only one side is a string, it's an error
            if (left_kind == vj::TypeKindEnum::String || right_kind == vj::TypeKindEnum::String) {
                return type_error(checker->types);
            }
            // Fall through for numeric addition
        case ASTTokenKind::MINUS:
        case ASTTokenKind::STAR:
        case ASTTokenKind::SLASH:
        case ASTTokenKind::POWER:
            if (!type_is_arithmetic(left_resolved) || !type_is_arithmetic(right_resolved)) {
                return type_error(checker->types);
            }
            // Unknown if either operand is unknown (for type inference)
            if (left_kind == vj::TypeKindEnum::Unknown || right_kind == vj::TypeKindEnum::Unknown) {
                return type_unknown(checker->types);
            }
            // Float if either operand is float
            if (left_kind == vj::TypeKindEnum::Float || right_kind == vj::TypeKindEnum::Float) {
                return type_float(checker->types);
            }
            return type_int(checker->types);

        // Modulo follows the same numeric promotion rule as the other
        // arithmetic operators: an int operand widens to float when paired
        // with a float operand.
        case ASTTokenKind::MODULO:
            if ((left_kind != vj::TypeKindEnum::Int && left_kind != vj::TypeKindEnum::Float &&
                 left_kind != vj::TypeKindEnum::Unknown) ||
                (right_kind != vj::TypeKindEnum::Int && right_kind != vj::TypeKindEnum::Float &&
                 right_kind != vj::TypeKindEnum::Unknown)) {
                return type_error(checker->types);
            }
            if (left_kind == vj::TypeKindEnum::Unknown || right_kind == vj::TypeKindEnum::Unknown) {
                return type_unknown(checker->types);
            }
            return (left_kind == vj::TypeKindEnum::Float ||
                    right_kind == vj::TypeKindEnum::Float)
                       ? type_float(checker->types)
                       : type_int(checker->types);

        // Comparison operators: require comparable, return bool
        case ASTTokenKind::LESS:
        case ASTTokenKind::LESS_EQUAL:
        case ASTTokenKind::GREATER:
        case ASTTokenKind::GREATER_EQUAL:
            if (!type_is_comparable(left_resolved) || !type_is_comparable(right_resolved)) {
                return type_error(checker->types);
            }
            // Unknown result if either is unknown
            if (left_kind == vj::TypeKindEnum::Unknown || right_kind == vj::TypeKindEnum::Unknown) {
                return type_unknown(checker->types);
            }
            // Must be same type for comparison
            if (left_kind != right_kind) {
                // Allow int/float comparison
                if (!type_is_arithmetic(left_resolved) || !type_is_arithmetic(right_resolved)) {
                    return type_error(checker->types);
                }
            }
            return type_bool(checker->types);

        // Equality operators: require equatable, return bool
        case ASTTokenKind::EQUAL:
        case ASTTokenKind::NOT_EQUAL:
#ifdef VJ_CPP_PRODUCT_EXECUTION
            if (left_kind == vj::TypeKindEnum::Function && right_kind == vj::TypeKindEnum::Function &&
                !type_is_nullable(left_resolved) && !type_is_nullable(right_resolved) &&
                type_equal(left_resolved, right_resolved)) {
                return type_bool(checker->types);
            }
#endif
            if (!type_is_equatable(left_resolved) || !type_is_equatable(right_resolved)) {
                return type_error(checker->types);
            }
            // Unknown result if either is unknown
            if (left_kind == vj::TypeKindEnum::Unknown || right_kind == vj::TypeKindEnum::Unknown) {
                return type_unknown(checker->types);
            }
            return type_bool(checker->types);

        // Logical operators: require bool, return bool
        case ASTTokenKind::AND:
        case ASTTokenKind::OR:
            if (!type_is_logical(left_resolved) || !type_is_logical(right_resolved)) {
                return type_error(checker->types);
            }
            // Unknown result if either is unknown
            if (left_kind == vj::TypeKindEnum::Unknown || right_kind == vj::TypeKindEnum::Unknown) {
                return type_unknown(checker->types);
            }
            return type_bool(checker->types);

        // Bitwise operators: require int (or unknown), return int
        case ASTTokenKind::BIT_AND:
        case ASTTokenKind::BIT_OR:
        case ASTTokenKind::BIT_XOR:
        case ASTTokenKind::LEFT_SHIFT:
        case ASTTokenKind::RIGHT_SHIFT:
            if ((left_kind != vj::TypeKindEnum::Int && left_kind != vj::TypeKindEnum::Unknown) ||
                (right_kind != vj::TypeKindEnum::Int && right_kind != vj::TypeKindEnum::Unknown)) {
                return type_error(checker->types);
            }
            if (left_kind == vj::TypeKindEnum::Unknown || right_kind == vj::TypeKindEnum::Unknown) {
                return type_unknown(checker->types);
            }
            return type_int(checker->types);

        // Nullish coalescing: null/undefined on the left selects the right.
        case ASTTokenKind::QUESTION_QUESTION:
        case ASTTokenKind::QUESTION_COLON: {
            Type const* non_null_left = left_resolved;
            if (left_kind == vj::TypeKindEnum::Null) {
                return right_resolved;
            }
            if (type_is_nullable(left_resolved) || left_kind == vj::TypeKindEnum::Any ||
                left_kind == vj::TypeKindEnum::Object || left_kind == vj::TypeKindEnum::Unknown ||
                left_kind == vj::TypeKindEnum::Union) {
                Type* stripped = type_remove_null(checker->types, left_resolved, checker->arena);
                if (stripped) {
                    non_null_left = type_resolve(stripped);
                }
            }
            Type* common = type_common(checker->types, non_null_left, right_resolved);
            if (common && vj::TypeView(common).kind() != vj::TypeKindEnum::Error) {
                return common;
            }
            return type_any(checker->types);
        }

        default:
            return type_error(checker->types);
    }
}

Type* type_unary_result_impl(TypeChecker* checker, ASTTokenKind op, const Type* operand) {
    if (!checker) {
        return nullptr;
    }
    if (!operand) {
        return type_error(checker->types);
    }

    Type* resolved = type_resolve((Type*)operand);

    if (vj::TypeView(resolved).kind() == vj::TypeKindEnum::Struct) {
        Type* overload_result = lookup_operator_overload(checker, op, resolved, nullptr);
        if (overload_result) return overload_result;
    }

    switch (op) {
        // Negation: requires numeric, returns same type
        case ASTTokenKind::MINUS:
            if (!type_is_arithmetic(resolved)) {
                return type_error(checker->types);
            }
            return resolved;

        // Logical not: requires bool, returns bool
        case ASTTokenKind::NOT:
            if (!type_is_logical(resolved)) {
                return type_error(checker->types);
            }
            return type_bool(checker->types);

        // Bitwise not: requires int, returns int
        case ASTTokenKind::BIT_NOT:
            if (vj::TypeView(resolved).kind() != vj::TypeKindEnum::Int) {
                return type_error(checker->types);
            }
            return type_int(checker->types);

        // Increment/decrement: requires numeric, returns same type
        case ASTTokenKind::INCREMENT:
        case ASTTokenKind::DECREMENT:
            if (!type_is_arithmetic(resolved)) {
                return type_error(checker->types);
            }
            return resolved;

        default:
            return type_error(checker->types);
    }
}

// ============================================================================
// Expression Type Checking
// ============================================================================

Type* type_check_binary(TypeChecker* checker, const ASTExpr* expr) {
    if (!checker || !expr) {
        return checker ? type_error(checker->types) : nullptr;
    }
    if (expr->type != EXPR_BINARY) {
        return type_error(checker->types);
    }

    if (expr->as.binary.op == ASTTokenKind::QUESTION_DOT) {
        ASTExpr* left = expr->as.binary.left;
        ASTExpr const* right = expr->as.binary.right;
        if (!left || !right || right->type != EXPR_IDENTIFIER) {
            type_checker_add_error(checker, TYPE_ERROR_ERROR, TYPE_ERR_INVALID_OPERATION,
                                   "safe navigation '?.' requires an identifier member",
                                   expr->location, nullptr, nullptr);
            return type_error(checker->types);
        }

        Type* left_type = type_check_expr(checker, left);
        Type const* left_resolved = type_resolve(left_type);
        if (left_resolved &&
            vj::TypeView(left_resolved).kind() == vj::TypeKindEnum::Null) {
            return type_any(checker->types);
        }

        ASTExpr member_expr;
        memset(&member_expr, 0, sizeof(member_expr));
        member_expr.type = EXPR_MEMBER;
        member_expr.location = expr->location;
        member_expr.as.member.object = left;
        member_expr.as.member.member = right->as.identifier.name;
        member_expr.as.member.member_length = right->as.identifier.length;
        Type* field_type = type_check_member(checker, &member_expr);
        if (!field_type || type_is_error(field_type)) {
            return type_error(checker->types);
        }
        Type* resolved_field = type_resolve(field_type);
        if (resolved_field &&
            vj::TypeView(resolved_field).kind() == vj::TypeKindEnum::Any) {
            return type_any(checker->types);
        }
        if (resolved_field && !type_is_nullable(resolved_field)) {
            Type* nullable = type_nullable(checker->types, resolved_field);
            return nullable ? nullable : type_any(checker->types);
        }
        return resolved_field ? resolved_field : type_any(checker->types);
    }
    if (expr->as.binary.op == ASTTokenKind::DOT_DOT ||
        expr->as.binary.op == ASTTokenKind::DOT_DOT_EQ) {
        type_checker_add_error(checker, TYPE_ERROR_ERROR, TYPE_ERR_INVALID_OPERATION,
                               "range expressions are reserved until runtime range values are implemented",
                               expr->location, nullptr, nullptr);
        return type_error(checker->types);
    }

    Type* left_type = type_check_expr(checker, expr->as.binary.left);
    Type* fallback_expected = nullptr;
    if (expr->as.binary.op == ASTTokenKind::QUESTION_QUESTION ||
        expr->as.binary.op == ASTTokenKind::QUESTION_COLON) {
        Type* present = type_remove_null(checker->types, left_type, checker->arena);
        Type* resolved = present ? type_resolve(present) : nullptr;
        if (resolved && vj::TypeView(resolved).as_array()) fallback_expected = resolved;
    }
    Type const* right_type = fallback_expected
        ? type_check_expr_with_expected(checker, expr->as.binary.right, fallback_expected)
        : type_check_expr(checker, expr->as.binary.right);

    auto* binary = const_cast<ASTBinaryExpr*>(&expr->as.binary);
    binary->checked_operator_target = nullptr;
    binary->checked_operator_signature = nullptr;
    Type* result = type_binary_result_impl(checker, expr->as.binary.op, left_type, right_type,
        &binary->checked_operator_target, &binary->checked_operator_signature);

    if (type_is_error(result)) {
        type_checker_add_error(checker, TYPE_ERROR_ERROR, TYPE_ERR_INVALID_OPERATION,
                               "Invalid operand types for binary operator", expr->location,
                               left_type, right_type);
        return result;
    }

    // Numeric promotion belongs to the checked operand, so all consumers of
    // the sealed body see the same accepted int-to-float conversion.
    if (!binary->checked_operator_target) {
        const auto op = expr->as.binary.op;
        const bool numeric_operator = op == ASTTokenKind::PLUS || op == ASTTokenKind::MINUS ||
            op == ASTTokenKind::STAR || op == ASTTokenKind::SLASH || op == ASTTokenKind::MODULO ||
            op == ASTTokenKind::POWER || op == ASTTokenKind::LESS || op == ASTTokenKind::LESS_EQUAL ||
            op == ASTTokenKind::GREATER || op == ASTTokenKind::GREATER_EQUAL ||
            op == ASTTokenKind::EQUAL || op == ASTTokenKind::NOT_EQUAL;
        const auto left_kind = vj::TypeView(type_resolve(left_type)).kind();
        const auto right_kind = vj::TypeView(type_resolve(const_cast<Type*>(right_type))).kind();
        ASTExpr* integer_operand = nullptr;
        const Type* integer_type = nullptr;
        if (numeric_operator && left_kind == vj::TypeKindEnum::Int && right_kind == vj::TypeKindEnum::Float) {
            integer_operand = expr->as.binary.left;
            integer_type = left_type;
        } else if (numeric_operator && left_kind == vj::TypeKindEnum::Float && right_kind == vj::TypeKindEnum::Int) {
            integer_operand = expr->as.binary.right;
            integer_type = right_type;
        }
        if (integer_operand) {
            const auto* previous = integer_operand->checked_conversion;
            if (!type_checker_record_conversion(checker, integer_type, type_float(checker->types),
                    ASTCheckedConversionKind::Contextual, nullptr, integer_operand->checked_conversion)) {
                type_checker_add_error(checker, TYPE_ERROR_ERROR, TYPE_ERR_GENERIC,
                    "Unable to retain numeric promotion", expr->location, nullptr, integer_type);
                return type_error(checker->types);
            }
            if (integer_operand->checked_conversion != previous)
                publish_checked_body_fact(checker, CheckedBodyFact::Kind::Expression,
                    integer_operand, nullptr, nullptr);
        }
    }

    return result;
}

Type* type_check_cast(TypeChecker* checker, const ASTExpr* expr) {
    if (!checker || !expr || expr->type != EXPR_CAST) {
        return type_error(checker ? checker->types : nullptr);
    }

    if (!expr->as.cast.operand || !expr->as.cast.target_type) {
        type_checker_add_error(checker, TYPE_ERROR_ERROR, TYPE_ERR_INVALID_OPERATION,
                               "cast expression requires an operand and target type",
                               expr->location, nullptr, nullptr);
        return type_error(checker->types);
    }

    Type* source_type = type_check_expr(checker, expr->as.cast.operand);
    Type* target_type = type_checker_resolve_type_expr(checker, expr->as.cast.target_type);
    if (type_is_error(target_type)) {
        return target_type;
    }

    Type* resolved_source = type_resolve(source_type);
    Type* resolved_target = type_resolve(target_type);
    auto const source_kind = resolved_source ? vj::TypeView(resolved_source).kind()
                                             : vj::TypeKindEnum::Error;
    bool allowed = false;
    if (resolved_source &&
        (source_kind == vj::TypeKindEnum::Any || source_kind == vj::TypeKindEnum::Unknown ||
         source_kind == vj::TypeKindEnum::Object)) {
        // Explicit `as T` narrows gradual tops and open-object bags (VLDD / hard-any).
        // Soft assignment `let x: T = objectValue` stays forbidden separately.
        allowed = true;
    } else if (resolved_source && resolved_target &&
               vj::TypeView(resolved_source).as_array() &&
               vj::TypeView(resolved_target).as_array()) {
        // Explicit `as [T]` from `[any]` / `[unknown]` is the Hard-any narrowing path
        // for JSON arrays and other open containers.
        Type const* source_element = type_resolve(type_array_element(resolved_source));
        if (source_element &&
            (vj::TypeView(source_element).kind() == vj::TypeKindEnum::Any ||
             vj::TypeView(source_element).kind() == vj::TypeKindEnum::Unknown)) {
            allowed = true;
        }
    } else if (resolved_source && resolved_target &&
               vj::TypeView(resolved_source).as_union()) {
        // Explicit `as T` may narrow a union (including JsonValue / JsonValue?) to
        // one of its variants. Soft assignment into concrete targets stays forbidden.
        // Parser/type lowering may nest unions as binary trees (`A | (B | C)`), so
        // walk nested TYPE_UNION variants recursively.
        std::function<bool(Type*)> union_contains_target = [&](Type* union_type) -> bool {
            Type const* resolved_union = type_resolve(union_type);
            if (!resolved_union || !vj::TypeView(resolved_union).as_union()) {
                return false;
            }
            for (size_t i = 0; i < type_union_variant_count(resolved_union); i++) {
                Type* variant = type_resolve(type_union_variant(resolved_union, i));
                if (!variant) {
                    continue;
                }
                if (type_equal(variant, resolved_target) ||
                    type_compatible(resolved_target, variant)) {
                    return true;
                }
                if (vj::TypeView(variant).as_union() && union_contains_target(variant)) {
                    return true;
                }
            }
            return false;
        };
        allowed = union_contains_target(resolved_source);
    }
    if (!allowed) {
        TypeCompatChecker local_compat;
        if (type_compat_init(&local_compat, checker->types, checker->arena) &&
            type_compat_castable(&local_compat, target_type, source_type)) {
            allowed = true;
        }
        type_compat_destroy(&local_compat);
    }

    if (!allowed) {
        type_checker_add_error(checker, TYPE_ERROR_ERROR, TYPE_ERR_TYPE_MISMATCH,
                               "invalid cast", expr->location, target_type, source_type);
        return type_error(checker->types);
    }

    return target_type;
}

static bool type_checker_struct_has_method(TypeChecker* checker, Type* receiver,
                                           const char* member, size_t member_length);

Type* type_check_unary(TypeChecker* checker, const ASTExpr* expr) {
    if (!checker || !expr) {
        return checker ? type_error(checker->types) : nullptr;
    }
    if (expr->type != EXPR_UNARY) {
        return type_error(checker->types);
    }

    if ((expr->as.unary.op == ASTTokenKind::INCREMENT ||
         expr->as.unary.op == ASTTokenKind::DECREMENT) &&
        (!expr->as.unary.operand || expr->as.unary.operand->type != EXPR_IDENTIFIER)) {
        type_checker_add_error(
            checker, TYPE_ERROR_ERROR, TYPE_ERR_INVALID_OPERATION,
            "increment and decrement currently require a variable identifier",
            expr->location, nullptr, nullptr);
        return type_error(checker->types);
    }
    if (expr->as.unary.op == ASTTokenKind::STAR ||
        expr->as.unary.op == ASTTokenKind::BIT_AND) {
        type_checker_add_error(
            checker, TYPE_ERROR_ERROR, TYPE_ERR_INVALID_OPERATION,
            "address-of and dereference expressions are reserved until value-level pointer semantics are implemented",
            expr->location, nullptr, nullptr);
        return type_error(checker->types);
    }

    Type const* operand_type = type_check_expr(checker, expr->as.unary.operand);
#ifdef VJ_CPP_PRODUCT_EXECUTION
    if (expr->as.unary.op == ASTTokenKind::KW_AWAIT) {
        Type* task = type_resolve(const_cast<Type*>(operand_type));
        if (task && task->kind == TypeKind::TYPE_STRUCT && !type_is_nullable(task) &&
            type_checker_struct_has_method(checker, task, "ready", 5)) {
            // Lower through normal method resolution so IR awaits one Task and
            // evaluates the receiver exactly once, including a factory call.
            auto* member = ast_member_expr(checker->arena, expr->as.unary.operand,
                                           "ready", 5, expr->location);
            auto* call = member ? ast_call_expr(checker->arena, member, nullptr, 0, expr->location)
                                : nullptr;
            if (!call) {
                type_checker_add_error(checker, TYPE_ERROR_ERROR, TYPE_ERR_INVALID_OPERATION,
                                       "Cannot allocate await readiness call", expr->location,
                                       nullptr, operand_type);
                return type_error(checker->types);
            }
            task = type_resolve(type_check_expr(checker, call));
            if (!task || task->kind != TypeKind::TYPE_TASK || type_is_nullable(task)) {
                type_checker_add_error(checker, TYPE_ERROR_ERROR, TYPE_ERR_INVALID_OPERATION,
                                       "ready() must return a nonnullable Task for await",
                                       expr->location, nullptr, task);
                return type_error(checker->types);
            }
            const_cast<ASTExpr*>(expr)->as.unary.operand = call;
        }
        if (!task || task->kind != TypeKind::TYPE_TASK || type_is_nullable(task)) {
            type_checker_add_error(checker, TYPE_ERROR_ERROR, TYPE_ERR_INVALID_OPERATION,
                                   "await requires a nonnullable Task", expr->location, nullptr, operand_type);
            return type_error(checker->types);
        }
        return task->as.task.result_type;
    }
#endif

    Type* result = type_unary_result_impl(checker, expr->as.unary.op, operand_type);

    if (type_is_error(result)) {
        type_checker_add_error(checker, TYPE_ERROR_ERROR, TYPE_ERR_INVALID_OPERATION,
                               "Invalid operand type for unary operator", expr->location, nullptr,
                               operand_type);
    }

    return result;
}

Type* type_check_ternary(TypeChecker* checker, const ASTExpr* expr) {
    if (!checker || !expr) {
        return checker ? type_error(checker->types) : nullptr;
    }
    if (expr->type != EXPR_TERNARY) {
        return type_error(checker->types);
    }

    // Check condition is bool
    Type const* cond_type = type_check_expr(checker, expr->as.ternary.condition);
    if (!type_is_logical(cond_type)) {
        type_checker_add_error(
            checker, TYPE_ERROR_ERROR, TYPE_ERR_TYPE_MISMATCH, "Ternary condition must be boolean",
            expr->as.ternary.condition->location, type_bool(checker->types), cond_type);
    }

    // Check then and else branches
    Type const* then_type = type_check_expr(checker, expr->as.ternary.then_expr);
    Type const* else_type = type_check_expr(checker, expr->as.ternary.else_expr);

    // Find common type
    Type* result = type_common(checker->types, then_type, else_type);

    if (type_is_error(result)) {
        type_checker_add_error(checker, TYPE_ERROR_ERROR, TYPE_ERR_TYPE_MISMATCH,
                               "Ternary branches have incompatible types", expr->location,
                               then_type, else_type);
    }

    return result;
}

static Type* type_check_destruct_assignment(TypeChecker* checker, const ASTExpr* expr);

// Complete a defining body before any dependent expression observes its result.
// Imported definitions already own checked signatures and never enter this path.
static bool type_checker_complete_function_result(TypeChecker* checker, const Symbol* symbol,
                                                  Location location, bool selected_overload = false) {
    if (!checker->declarations || !symbol || symbol->kind != SYMBOL_FUNCTION ||
        (symbol->flags & SYMBOL_FLAG_IMPORTED)) return true;
    // A group head is not a call target. Argument-side selection owns overload
    // identity before any definition body can contribute its result.
    if (!selected_overload && symbol_table_overload_next(symbol)) return true;
    Type* signature = type_resolve(symbol->type);
    const auto* function_type = vj::TypeView(signature).as_function();
    if (!function_type) return true;
    Type* result = type_resolve(function_type->return_type);
    if (const auto* task = vj::TypeView(result).as_task()) result = type_resolve(task->result_type);
    auto* declaration = type_checker_unwrap_export_decl(symbol->declaration);
    if (!declaration || declaration->type != DECL_FUNCTION) return true;
    if (declaration->as.func.return_type_expr || declaration->as.func.return_type) return true;
    // A qualified call can retain the canonical symbol from a dependency
    // module instead of an importer-owned binding.  If that owner has already
    // published a concrete result, its body query is complete for this
    // package generation.  Re-entering it here duplicates package work.
    if (symbol->definition_owner && symbol->definition_owner->resolved_path &&
        checker->source_path &&
        std::strcmp(symbol->definition_owner->resolved_path, checker->source_path) != 0 &&
        module_is_ready_for_semantic_reuse(symbol->definition_owner) && result &&
        !type_is_unknown(result) && !type_is_error(result)) {
        return true;
    }
    auto* owner = checker->declarations->find(declaration);
    if (!owner || owner->symbol != symbol) {
        type_checker_add_error(checker, TYPE_ERROR_ERROR, TYPE_ERR_RETURN_TYPE,
            "Inferred function result lacks its collected definition owner", location, nullptr, nullptr);
        return false;
    }
    using State = vj::semantic::SemanticDeclarationCatalogue::BodyCheckState;
    if (owner->body_check_state == State::Checking && result &&
        !type_is_unknown(result) && !type_is_error(result)) return true;
    if (owner->body_check_state == State::Checking) {
        type_checker_add_error(checker, TYPE_ERROR_ERROR, TYPE_ERR_RETURN_TYPE,
            "Recursive inferred function result requires an explicit return type", location, nullptr, nullptr);
        return false;
    }
    if (owner->body_check_state == State::Complete && result &&
        !type_is_unknown(result) && !type_is_error(result)) return true;
    if (owner->body_check_state == State::Complete || owner->body_check_state == State::Failed) {
        type_checker_add_error(checker, TYPE_ERROR_ERROR, TYPE_ERR_RETURN_TYPE,
            "Function result was not completed by its defining body", location, nullptr, nullptr);
        return false;
    }
    if (checker->function_completion_depth >= static_cast<unsigned>(checker->max_type_resolution_depth)) {
        type_checker_add_error(checker, TYPE_ERROR_ERROR, TYPE_ERR_RETURN_TYPE,
            "Function result dependency depth exceeds the checking limit", location, nullptr, nullptr);
        return false;
    }

    struct Context {
        TypeChecker* checker;
        Scope* scope;
        FunctionContext* function;
        LoopContext* loop;
        GenericContext* generic;
        Type* receiver;
        bool method;
        TypeGuardContext guards;
        ~Context() {
            --checker->function_completion_depth;
            checker->definitions->current_scope = scope;
            checker->current_function = function;
            checker->current_loop = loop;
            checker->current_generic = generic;
            checker->current_method_receiver = receiver;
            checker->in_method_context = method;
            checker->guard_context = guards;
        }
    } context{checker, checker->definitions->current_scope, checker->current_function,
              checker->current_loop, checker->current_generic, checker->current_method_receiver,
              checker->in_method_context, checker->guard_context};
    ++checker->function_completion_depth;
    checker->definitions->current_scope = owner->lexical_scope;
    checker->current_function = nullptr;
    checker->current_loop = nullptr;
    checker->current_generic = nullptr;
    checker->current_method_receiver = nullptr;
    checker->in_method_context = false;
    if (!type_guard_context_init(&checker->guard_context, checker->arena, checker->types)) return false;
    if (owner->enclosing_declaration) {
        auto* enclosing = checker->declarations->find(owner->enclosing_declaration);
        if (!enclosing) {
            type_checker_add_error(checker, TYPE_ERROR_ERROR, TYPE_ERR_RETURN_TYPE,
                "Method result lacks its enclosing definition owner", location, nullptr, nullptr);
            return false;
        }
        if (enclosing->body_check_state == State::Checking) {
            if (!enclosing->active_method_scope || !enclosing->active_method_receiver) {
                type_checker_add_error(checker, TYPE_ERROR_ERROR, TYPE_ERR_RETURN_TYPE,
                    "Method result lacks its active enclosing checking context", location, nullptr, nullptr);
                return false;
            }
            checker->definitions->current_scope = enclosing->active_method_scope;
            checker->current_method_receiver = enclosing->active_method_receiver;
            checker->in_method_context = true;
            checker->current_generic = enclosing->active_method_generic;
            if (!type_check_decl(checker, declaration)) return false;
        } else if (!type_check_decl(checker, owner->enclosing_declaration)) {
            return false;
        }
    } else if (!type_check_decl(checker, declaration)) {
        return false;
    }
    signature = type_resolve(symbol->type);
    function_type = vj::TypeView(signature).as_function();
    result = function_type ? type_resolve(function_type->return_type) : nullptr;
    if (const auto* task = vj::TypeView(result).as_task()) result = type_resolve(task->result_type);
    if (!result || type_is_unknown(result) || type_is_error(result)) {
        type_checker_add_error(checker, TYPE_ERROR_ERROR, TYPE_ERR_RETURN_TYPE,
            "Function result remains unresolved after body checking", location, nullptr, nullptr);
        return false;
    }
    return true;
}

static CheckedBodySummary* active_checked_summary(TypeChecker* checker) {
    if (!checker) return nullptr;
    if (checker->current_function_decl && checker->checked_body_summaries)
        return &(*checker->checked_body_summaries)[checker->current_function_decl];
    if (checker->current_global_decl && checker->checked_global_summaries)
        return &(*checker->checked_global_summaries)[checker->current_global_decl];
    return nullptr;
}

static void publish_checked_struct_literal_fields(
    const CheckedBodySummary& summary, const ASTExpr* expression,
    CheckedExpressionStructure& structure) {
    if (!expression || expression->type != ASTExprType::EXPR_STRUCT) return;
    const auto& literal = expression->as.struct_lit;
    structure.operands.clear();
    structure.field_names.clear();
    structure.field_is_spread.clear();
    for (size_t index = 0; index < literal.field_count; ++index) {
        const auto& field = literal.fields[index];
        structure.operands.push_back(field.value);
        structure.field_names.emplace_back(field.name ? field.name : "", field.name_length);
        structure.field_is_spread.push_back(field.is_spread);
    }
    const auto defaults = summary.struct_default_fields.find(expression);
    if (defaults == summary.struct_default_fields.end()) return;
    for (const auto& field : defaults->second) {
        structure.operands.push_back(field.value);
        structure.field_names.push_back(field.name);
        structure.field_is_spread.push_back(false);
    }
}

static bool copy_checked_conversion_chain(
    const ASTCheckedConversion* conversion, std::vector<CheckedConversionRecord>& output) {
    if (!conversion) return true;
    std::array<const ASTCheckedConversion*, 64> reverse;
    size_t count = 0;
    for (auto* current = conversion; current; current = current->previous) {
        if (count == reverse.size()) return false;
        reverse[count++] = current;
    }
    output.reserve(count);
    while (count) {
        const auto* current = reverse[--count];
        output.push_back({current->kind, current->source_type,
            current->target_type, current->storage_binding});
    }
    return true;
}

static void publish_checked_body_fact(TypeChecker* checker, CheckedBodyFact::Kind kind,
                                      const ASTExpr* expression, const ASTDecl* declaration,
                                      const ASTPattern* pattern,
                                      const CheckedExpressionPublication* publication) {
    if (!checker) return;
    const auto call_has_callee_operand = [](const ASTExpr* call_expression) {
        if (!call_expression || call_expression->type != ASTExprType::EXPR_CALL) return false;
        const auto* callee = call_expression->as.call.callee;
        const auto* target = call_expression->as.call.checked_target;
        if (!callee) return false;
        const bool enum_member_callee = callee->type == ASTExprType::EXPR_MEMBER &&
            callee->as.member.checked_binding &&
            (callee->as.member.checked_binding->enum_variant ||
             callee->as.member.checked_binding->enum_decl);
        const bool retain_indirect_member = callee->type == ASTExprType::EXPR_MEMBER &&
            !enum_member_callee;
        const bool direct_member = callee->type == ASTExprType::EXPR_MEMBER &&
            callee->as.member.checked_operation != ASTMemberOperation::None &&
            target && target->kind == SYMBOL_FUNCTION && target->declaration &&
            !enum_member_callee &&
            !(callee->as.member.object && callee->as.member.object->inferred_type &&
              type_resolve(callee->as.member.object->inferred_type) &&
              type_resolve(callee->as.member.object->inferred_type)->kind == TypeKind::TYPE_STRUCT &&
              type_resolve(callee->as.member.object->inferred_type)->as.structure.enum_declaration) &&
            !(callee->as.member.object && callee->as.member.object->type == EXPR_IDENTIFIER &&
              callee->as.member.object->as.identifier.checked_binding &&
              callee->as.member.object->as.identifier.checked_binding->kind == SYMBOL_ENUM);
        const bool ordinary_indirect = !target && callee->type != ASTExprType::EXPR_SCOPE_ACCESS &&
            (callee->type != ASTExprType::EXPR_MEMBER || retain_indirect_member);
        return direct_member || ordinary_indirect;
    };
    const auto call_variant_for = [](const ASTExpr* call_expression) -> const Symbol* {
        if (!call_expression || call_expression->type != ASTExprType::EXPR_CALL) return nullptr;
        if (call_expression->as.call.checked_target &&
            call_expression->as.call.checked_target->kind == SYMBOL_ENUM_MEMBER)
            return call_expression->as.call.checked_target;
        const auto* callee = call_expression->as.call.callee;
        if (!callee) return nullptr;
        if (callee->type == ASTExprType::EXPR_SCOPE_ACCESS) return callee->as.scope.checked_binding;
        if (callee->type == ASTExprType::EXPR_MEMBER) return callee->as.member.checked_binding;
        return nullptr;
    };
    const ASTFuncDecl* owner = checker->current_function_decl;
    CheckedBodySummary* active_summary = publication ? publication->summary
                                                     : active_checked_summary(checker);
    if (!active_summary) return;
    struct PublicationCost {
        TypeChecker* checker;
        std::chrono::steady_clock::time_point started;
        ~PublicationCost() {
            if (!checker->observe_body_publication) return;
            checker->body_publication_wall_ns += static_cast<uint64_t>(
                std::chrono::duration_cast<std::chrono::nanoseconds>(
                    std::chrono::steady_clock::now() - started).count());
        }
    } cost{checker, checker->observe_body_publication ? std::chrono::steady_clock::now()
                                                    : std::chrono::steady_clock::time_point{}};
    if (checker->observe_body_publication) ++checker->body_publication_attempts;
    auto& body_facts = active_summary->mutable_facts();
    const CheckedBodyFactKey key{kind, owner, expression, declaration, pattern};
    CheckedBodyFact fact{};
    fact.kind = kind;
    fact.owner = owner;
    fact.expression = expression;
    fact.declaration = declaration;
    fact.pattern = pattern;
    if (expression) {
        fact.expression_kind = expression->type;
        fact.checked_type = expression->inferred_type;
        switch (expression->type) {
            case ASTExprType::EXPR_IDENTIFIER: fact.binding = expression->as.identifier.checked_binding; break;
            case ASTExprType::EXPR_MEMBER: fact.binding = expression->as.member.checked_binding; break;
            case ASTExprType::EXPR_SCOPE_ACCESS: fact.binding = expression->as.scope.checked_binding; break;
            case ASTExprType::EXPR_CALL: {
                fact.call_target = expression->as.call.checked_target;
                fact.call_signature = expression->as.call.checked_signature;
                break;
            }
            default: break;
        }
    }
    if (pattern) {
        fact.checked_type = pattern->checked_type;
        fact.binding = pattern->checked_binding;
        auto topology = std::make_shared<CheckedPatternFact>();
        topology->pattern_kind = pattern->kind;
        if (pattern->kind == ASTPatternKind::PATTERN_LITERAL) {
            topology->pattern_literal_expression = pattern->as.literal.value;
        } else if (pattern->kind == ASTPatternKind::PATTERN_RANGE) {
            topology->pattern_range_start = pattern->as.range.start;
            topology->pattern_range_end = pattern->as.range.end;
            topology->pattern_range_inclusive = pattern->as.range.inclusive;
        } else if (pattern->kind == ASTPatternKind::PATTERN_GUARD) {
            topology->pattern_guard_condition = pattern->as.guard.condition;
            if (pattern->as.guard.pattern)
                topology->pattern_alternatives.push_back(pattern->as.guard.pattern);
        } else if (pattern->kind == ASTPatternKind::PATTERN_OR) {
            if (pattern->as.or_pattern.pattern_count && !pattern->as.or_pattern.patterns) {
                topology->pattern_alternatives.clear();
            } else if (pattern->as.or_pattern.patterns) {
                topology->pattern_alternatives.assign(pattern->as.or_pattern.patterns,
                    pattern->as.or_pattern.patterns + pattern->as.or_pattern.pattern_count);
            }
        }
        if (pattern->kind == ASTPatternKind::PATTERN_VARIANT) {
            topology->pattern_variant = pattern->checked_variant;
            topology->pattern_variant_is_type_pattern = pattern->as.variant.is_type_pattern;
            topology->pattern_variant_inner = pattern->as.variant.inner;
            topology->pattern_variant_inner_kind = topology->pattern_variant_inner
                ? topology->pattern_variant_inner->kind : ASTPatternKind::PATTERN_WILDCARD;
        }
        if (pattern->kind == ASTPatternKind::PATTERN_ARRAY ||
            pattern->kind == ASTPatternKind::PATTERN_TUPLE) {
            topology->pattern_variant_inner_has_rest = pattern->as.array.rest != nullptr;
            topology->pattern_variant_inner = pattern->as.array.rest;
            if (pattern->as.array.element_count && !pattern->as.array.elements) {
                topology->pattern_variant_elements.clear();
            } else if (pattern->as.array.elements) {
                topology->pattern_variant_elements.assign(pattern->as.array.elements,
                                                     pattern->as.array.elements + pattern->as.array.element_count);
            }
        } else if (pattern->kind == ASTPatternKind::PATTERN_STRUCT) {
            topology->pattern_variant_inner_has_rest = pattern->as.struct_pattern.rest != nullptr;
            topology->pattern_variant_inner = pattern->as.struct_pattern.rest;
            topology->pattern_variant_field_patterns.reserve(pattern->as.struct_pattern.field_count);
            topology->pattern_variant_field_names.reserve(pattern->as.struct_pattern.field_count);
            for (size_t index = 0; index < pattern->as.struct_pattern.field_count && pattern->as.struct_pattern.fields; ++index) {
                const auto& field = pattern->as.struct_pattern.fields[index];
                topology->pattern_variant_field_names.emplace_back(field.name ? field.name : "", field.name_length);
                topology->pattern_variant_field_patterns.push_back(field.pattern);
            }
        }
        fact.pattern_topology = std::move(topology);
    }
    const auto next_fact = body_facts.records.size();
    auto* expression_position = publication ? publication->position
        : expression ? &active_summary->register_expression(expression) : nullptr;
    std::size_t fact_position;
    if (expression_position) {
        fact_position = expression_position->fact;
        if (fact_position == SIZE_MAX) {
            fact_position = next_fact;
            expression_position->fact = fact_position;
        }
    } else {
        fact_position = body_facts.publication_index().try_emplace(key, next_fact).first->second;
    }
    if (fact_position != next_fact) {
        if (checker->observe_body_publication) ++checker->body_publication_refreshes;
        body_facts.records.at(fact_position) = std::move(fact);
        if (expression_position) {
            auto& structure = active_summary->expression_structures.at(expression_position->structure);
            structure.kind = expression->type;
            structure.borrowable_access_chain = checked_borrowable_access_chain(expression);
            structure.borrowable_access_chain_complete = true;
            structure.conversions.clear();
            structure.storage_conversions.clear();
            structure.conversion_chain_complete = copy_checked_conversion_chain(
                expression->checked_conversion, structure.conversions);
            structure.storage_conversion_chain_complete = true;
            if (expression->type == ASTExprType::EXPR_ASSIGNMENT)
                structure.storage_conversion_chain_complete = copy_checked_conversion_chain(
                    expression->as.assign.checked_storage_conversion, structure.storage_conversions);
            if (expression->type == ASTExprType::EXPR_LAMBDA) {
                structure.lambda_parameter_count = static_cast<std::uint32_t>(expression->as.lambda.param_count);
                structure.lambda_is_expression = expression->as.lambda.is_expression;
                structure.lambda_asynchronous = expression->as.lambda.is_async;
                structure.lambda_body_expression = expression->as.lambda.body_expr;
                structure.lambda_body_block = expression->as.lambda.body_block;
                structure.lambda_formals.clear();
                for (size_t index = 0; index < expression->as.lambda.checked_formal_count; ++index) {
                    const auto& formal = expression->as.lambda.checked_formals[index];
                    structure.lambda_formals.push_back({formal.binding, formal.type, formal.alias});
                }
                structure.captures.clear();
                for (size_t index = 0; index < expression->as.lambda.capture_count; ++index) {
                    const auto& capture = expression->as.lambda.captures[index];
                    structure.captures.push_back({capture.checked_binding, capture.is_mutable});
                }
            }
            if (expression->type == ASTExprType::EXPR_IDENTIFIER)
                structure.binding = expression->as.identifier.checked_binding;
            else if (expression->type == ASTExprType::EXPR_MEMBER) {
                structure.binding = expression->as.member.checked_binding;
                structure.member_operation = expression->as.member.checked_operation;
                structure.operands.clear();
                const auto* object = expression->as.member.object;
                const auto* object_binding = object && object->type == ASTExprType::EXPR_IDENTIFIER
                    ? object->as.identifier.checked_binding : nullptr;
                const auto* object_type = object_binding && object_binding->type
                    ? type_resolve(object_binding->type) : nullptr;
                const bool module_namespace = object_binding && object_binding->kind == SYMBOL_MODULE;
                const bool enum_namespace = object_binding && object_binding->kind == SYMBOL_ENUM;
                const bool enum_type = object_type && object_type->kind == TypeKind::TYPE_STRUCT &&
                    object_type->as.structure.enum_declaration;
                const bool enum_member = expression->as.member.checked_binding &&
                    (expression->as.member.checked_binding->enum_variant ||
                     expression->as.member.checked_binding->enum_decl);
            if (object && !module_namespace && !enum_namespace && !enum_type && !enum_member)
                    structure.operands.push_back(object);
            } else if (expression->type == ASTExprType::EXPR_SCOPE_ACCESS) {
                structure.binding = expression->as.scope.checked_binding;
                structure.operands.clear();
                const auto* object = expression->as.scope.object;
                const auto* object_binding = object && object->type == ASTExprType::EXPR_IDENTIFIER
                    ? object->as.identifier.checked_binding : nullptr;
                const auto* object_type = object_binding && object_binding->type
                    ? type_resolve(object_binding->type) : nullptr;
                const bool module_namespace = object_binding && object_binding->kind == SYMBOL_MODULE;
                const bool enum_namespace = object_binding && object_binding->kind == SYMBOL_ENUM;
                const bool enum_type = object_type && object_type->kind == TypeKind::TYPE_STRUCT &&
                    object_type->as.structure.enum_declaration;
                const bool enum_member = expression->as.scope.checked_binding &&
                    (expression->as.scope.checked_binding->enum_variant ||
                     expression->as.scope.checked_binding->enum_decl);
                if (object && !module_namespace && !enum_namespace && !enum_type && !enum_member)
                    structure.operands.push_back(object);
            } else if (expression->type == ASTExprType::EXPR_ARRAY ||
                       expression->type == ASTExprType::EXPR_TUPLE) {
                structure.operands.clear();
                structure.operand_is_spread.clear();
                for (size_t index = 0; index < expression->as.array.count; ++index) {
                    structure.operands.push_back(expression->as.array.elements[index]);
                    structure.operand_is_spread.push_back(
                        expression->type == ASTExprType::EXPR_ARRAY &&
                        expression->as.array.is_spread && expression->as.array.is_spread[index]);
                }
            } else if (expression->type == ASTExprType::EXPR_DESTRUCT_ASSIGN) {
                structure.assignment_pattern = expression->as.destruct_assign.pattern;
                structure.operands.clear();
                structure.operands.push_back(expression->as.destruct_assign.value);
            } else if (expression->type == ASTExprType::EXPR_STRUCT) {
                publish_checked_struct_literal_fields(*active_summary, expression, structure);
            } else if (expression->type == ASTExprType::EXPR_OBJECT) {
                structure.operands.clear();
                structure.field_names.clear();
                structure.field_is_spread.clear();
                for (size_t index = 0; index < expression->as.object_lit.field_count; ++index) {
                    const auto& field = expression->as.object_lit.fields[index];
                    structure.operands.push_back(field.value);
                    structure.field_names.emplace_back(field.name ? field.name : "", field.name_length);
                    structure.field_is_spread.push_back(field.is_spread);
                }
            }
            else if (expression->type == ASTExprType::EXPR_CALL) {
                structure.call_target = expression->as.call.checked_target;
                structure.call_signature = expression->as.call.checked_signature;
                structure.call_receiver_parameter_count = static_cast<std::uint32_t>(
                    expression->as.call.checked_receiver_parameter_count);
                structure.call_argument_count = static_cast<std::uint32_t>(expression->as.call.arg_count);
                structure.call_checked_argument_count = static_cast<std::uint32_t>(
                    expression->as.call.checked_argument_count);
                structure.call_has_type_arguments = expression->as.call.type_arg_count != 0;
                structure.call_has_workflow_input = expression->as.call.workflow_with_expr != nullptr;
                structure.operands.clear();
                const auto* callee = expression->as.call.callee;
                const bool retain_callee = call_has_callee_operand(expression);
                structure.call_has_callee_operand = retain_callee;
                structure.call_instantiation = CheckedCallInstantiation::publish(expression->as.call, retain_callee);
                structure.call_variant = call_variant_for(expression);
                if (retain_callee) structure.operands.push_back(callee);
                structure.checked_arguments.clear();
                if (expression->as.call.checked_arguments) {
                    for (size_t index = 0; index < expression->as.call.checked_argument_count; ++index) {
                        const auto* argument = expression->as.call.checked_arguments[index];
                        if (argument) {
                            structure.operands.push_back(argument);
                            structure.checked_arguments.push_back(argument);
                        }
                    }
                } else {
                    for (size_t index = 0; index < expression->as.call.arg_count; ++index)
                        if (expression->as.call.arguments[index])
                            structure.operands.push_back(expression->as.call.arguments[index]);
                }
            } else if (expression->type == ASTExprType::EXPR_MATCH) {
                structure.match_arms.clear();
                structure.match_arms.reserve(expression->as.match.arm_count);
                for (size_t index = 0; index < expression->as.match.arm_count; ++index) {
                    const auto& arm = expression->as.match.arms[index];
                    structure.match_arms.push_back({arm.pattern, arm.is_block ? nullptr : arm.value,
                        arm.is_block ? arm.body : nullptr, arm.is_block});
                }
            }
        }
        return;
    }
    body_facts.records.push_back(std::move(fact));
    if (checker->observe_body_publication) ++checker->body_publication_inserts;
    // A first-class callable carries the checked defaults of its own
    // declaration. Seal them here so indirect dispatch never consults syntax.
    if (expression && expression->inferred_type && expression->inferred_type->kind == TYPE_FUNCTION) {
        const auto* binding = expression->type == EXPR_IDENTIFIER ? expression->as.identifier.checked_binding
            : expression->type == EXPR_SCOPE_ACCESS ? expression->as.scope.checked_binding
            : expression->type == EXPR_MEMBER ? expression->as.member.checked_binding : nullptr;
        const auto& fn = expression->inferred_type->as.function;
        if ((expression->type == EXPR_LAMBDA || (binding && binding->kind == SYMBOL_FUNCTION)) &&
            fn.default_parameters && !fn.type_param_count && fn.param_count >= size_t(fn.is_variadic)) {
            const auto end = fn.param_count - size_t(fn.is_variadic);
            for (size_t i = fn.min_arity; i < end; ++i) {
                const auto* source = fn.default_parameters[i].default_expr;
                if (!source) break;
                auto* arg = ast_clone_expr(checker->arena, source, ASTCloneFlags::AST_CLONE_DEFAULT);
                if (!arg || !type_check_expr_with_expected(checker, arg, fn.param_types[i])) break;
                auto& callable = active_summary->expression_structures.at(expression_position->structure);
                callable.checked_arguments.push_back(arg);
                ++callable.call_checked_argument_count;
            }
        }
    }
    auto& summary = *active_summary;
    if (expression) {
        auto& structure = summary.expression_structures.at(expression_position->structure);
        structure.kind = expression->type;
        structure.borrowable_access_chain = checked_borrowable_access_chain(expression);
        structure.borrowable_access_chain_complete = true;
        structure.conversion_chain_complete = copy_checked_conversion_chain(expression->checked_conversion, structure.conversions);
        structure.storage_conversion_chain_complete = true;
        if (expression->type == ASTExprType::EXPR_ASSIGNMENT)
            structure.storage_conversion_chain_complete = copy_checked_conversion_chain(
                expression->as.assign.checked_storage_conversion, structure.storage_conversions);
        switch (expression->type) {
            case ASTExprType::EXPR_INTEGER:
                structure.integer_value = expression->as.integer_lit.value;
                structure.has_literal_value = true;
                break;
            case ASTExprType::EXPR_NULL:
                structure.null_literal_is_undefined = expression->as.null_literal_is_undefined;
                break;
            case ASTExprType::EXPR_FLOAT:
                structure.float_value = expression->as.float_lit.value;
                structure.has_literal_value = true;
                break;
            case ASTExprType::EXPR_STRING:
                if (expression->as.string_lit.value)
                    structure.string_value.assign(expression->as.string_lit.value, expression->as.string_lit.length);
                structure.has_literal_value = true;
                break;
            case ASTExprType::EXPR_BOOL:
                structure.bool_value = expression->as.bool_lit.value;
                structure.has_literal_value = true;
                break;
            case ASTExprType::EXPR_MEMBER:
                structure.member_operation = expression->as.member.checked_operation;
                structure.binding = expression->as.member.checked_binding;
                if (expression->as.member.member)
                    structure.member_name.assign(expression->as.member.member, expression->as.member.member_length);
                break;
            case ASTExprType::EXPR_IDENTIFIER:
                structure.binding = expression->as.identifier.checked_binding;
                break;
            case ASTExprType::EXPR_SCOPE_ACCESS:
                structure.binding = expression->as.scope.checked_binding;
                break;
            case ASTExprType::EXPR_UNARY:
                structure.operation = expression->as.unary.op;
                structure.unary_prefix = expression->as.unary.prefix;
                break;
            default: break;
        }
        const auto add = [&](const ASTExpr* child) {
            if (child) structure.operands.push_back(child);
        };
        switch (expression->type) {
            case ASTExprType::EXPR_INTERPOLATED:
                structure.template_is_backtick = expression->as.interpolated.is_template;
                for (size_t index = 0; index < expression->as.interpolated.part_count; ++index) {
                    const auto& part = expression->as.interpolated.parts[index];
                    structure.template_part_is_expression.push_back(!part.is_literal);
                    if (part.is_literal) {
                        structure.template_parts.emplace_back(part.as.string.value, part.as.string.length);
                    } else {
                        structure.template_parts.emplace_back();
                        add(part.as.expr);
                    }
                }
                break;
            case ASTExprType::EXPR_BINARY:
                structure.operation = expression->as.binary.op;
                structure.operator_target = expression->as.binary.checked_operator_target;
                structure.operator_signature = expression->as.binary.checked_operator_signature;
                add(expression->as.binary.left);
                add(expression->as.binary.right);
                break;
            case ASTExprType::EXPR_UNARY: structure.operation = expression->as.unary.op; add(expression->as.unary.operand); break;
            case ASTExprType::EXPR_TERNARY: add(expression->as.ternary.condition); add(expression->as.ternary.then_expr); add(expression->as.ternary.else_expr); break;
            case ASTExprType::EXPR_GROUPING: add(expression->as.grouping.expr); break;
            case ASTExprType::EXPR_CALL: {
                structure.call_target = expression->as.call.checked_target;
                structure.call_signature = expression->as.call.checked_signature;
                structure.call_receiver_parameter_count = static_cast<std::uint32_t>(
                    expression->as.call.checked_receiver_parameter_count);
                structure.call_argument_count = static_cast<std::uint32_t>(expression->as.call.arg_count);
                structure.call_checked_argument_count = static_cast<std::uint32_t>(
                    expression->as.call.checked_argument_count);
                structure.call_has_type_arguments = expression->as.call.type_arg_count != 0;
                structure.call_has_workflow_input = expression->as.call.workflow_with_expr != nullptr;
                // Direct function callees are resolved into checked_target and
                // do not need an expression operand. Preserve a callee
                // topology only for member/indirect calls, where lowering
                // still needs the receiver or callable value.
                const auto* call_callee = expression->as.call.callee;
                const bool retain_callee = call_has_callee_operand(expression);
                structure.call_has_callee_operand = retain_callee;
                structure.call_instantiation = CheckedCallInstantiation::publish(expression->as.call, retain_callee);
                structure.call_variant = call_variant_for(expression);
                if (retain_callee) add(call_callee);
                if (expression->as.call.checked_arguments && expression->as.call.checked_argument_count) {
                    for (size_t index = 0; index < expression->as.call.checked_argument_count; ++index) {
                        const auto* argument = expression->as.call.checked_arguments[index];
                        if (argument) {
                            add(argument);
                            structure.checked_arguments.push_back(argument);
                        }
                    }
                } else {
                    for (size_t index = 0; index < expression->as.call.arg_count; ++index)
                        add(expression->as.call.arguments[index]);
                }
                add(expression->as.call.workflow_with_expr); break;
            }
            case ASTExprType::EXPR_INDEX: add(expression->as.index.array); add(expression->as.index.index); break;
            case ASTExprType::EXPR_MEMBER: {
                const auto* object = expression->as.member.object;
                const auto* object_binding = object && object->type == ASTExprType::EXPR_IDENTIFIER
                    ? object->as.identifier.checked_binding : nullptr;
                const auto* object_type = object_binding && object_binding->type
                    ? type_resolve(object_binding->type) : nullptr;
                const bool module_namespace = object_binding && object_binding->kind == SYMBOL_MODULE;
                    const bool enum_namespace = object_binding && object_binding->kind == SYMBOL_ENUM;
                const bool enum_type = object_type && object_type->kind == TypeKind::TYPE_STRUCT &&
                    object_type->as.structure.enum_declaration;
                const bool enum_member = expression->as.member.checked_binding &&
                    (expression->as.member.checked_binding->enum_variant ||
                     expression->as.member.checked_binding->enum_decl);
                if (object && !module_namespace && !enum_namespace && !enum_type && !enum_member) add(object);
                break;
            }
            case ASTExprType::EXPR_SCOPE_ACCESS: {
                const auto* object = expression->as.scope.object;
                const auto* object_binding = object && object->type == ASTExprType::EXPR_IDENTIFIER
                    ? object->as.identifier.checked_binding : nullptr;
                const auto* object_type = object_binding && object_binding->type
                    ? type_resolve(object_binding->type) : nullptr;
                const bool module_namespace = object_binding && object_binding->kind == SYMBOL_MODULE;
                    const bool enum_namespace = object_binding && object_binding->kind == SYMBOL_ENUM;
                const bool enum_type = object_type && object_type->kind == TypeKind::TYPE_STRUCT &&
                    object_type->as.structure.enum_declaration;
                const bool enum_member = expression->as.scope.checked_binding &&
                    (expression->as.scope.checked_binding->enum_variant ||
                     expression->as.scope.checked_binding->enum_decl);
                if (object && !module_namespace && !enum_namespace && !enum_type && !enum_member) add(object);
                break;
            }
            case ASTExprType::EXPR_ARRAY:
            case ASTExprType::EXPR_TUPLE:
                for (size_t index = 0; index < expression->as.array.count; ++index) {
                    add(expression->as.array.elements[index]);
                    structure.operand_is_spread.push_back(
                        expression->type == ASTExprType::EXPR_ARRAY &&
                        expression->as.array.is_spread && expression->as.array.is_spread[index]);
                }
                break;
            case ASTExprType::EXPR_STRUCT:
                publish_checked_struct_literal_fields(summary, expression, structure);
                break;
            case ASTExprType::EXPR_OBJECT: {
                const auto* fields = expression->as.object_lit.fields;
                const auto field_count = expression->as.object_lit.field_count;
                for (size_t index = 0; index < field_count; ++index) {
                    const auto& field = fields[index];
                    add(field.value);
                    structure.field_names.emplace_back(field.name ? field.name : "", field.name_length);
                    structure.field_is_spread.push_back(field.is_spread);
                }
                break;
            }
            case ASTExprType::EXPR_ASSIGNMENT: structure.operation = expression->as.assign.op; add(expression->as.assign.target); add(expression->as.assign.value); break;
            case ASTExprType::EXPR_DESTRUCT_ASSIGN:
                structure.assignment_pattern = expression->as.destruct_assign.pattern;
                add(expression->as.destruct_assign.value);
                break;
            case ASTExprType::EXPR_LAMBDA:
                structure.lambda_parameter_count = static_cast<std::uint32_t>(expression->as.lambda.param_count);
                structure.lambda_is_expression = expression->as.lambda.is_expression;
                structure.lambda_asynchronous = expression->as.lambda.is_async;
                structure.lambda_body_expression = expression->as.lambda.body_expr;
                structure.lambda_body_block = expression->as.lambda.body_block;
                for (size_t index = 0; index < expression->as.lambda.checked_formal_count; ++index) {
                    const auto& formal = expression->as.lambda.checked_formals[index];
                    structure.lambda_formals.push_back({formal.binding, formal.type, formal.alias});
                }
                // The lambda body is checked under the lambda's own function
                // owner and is published in that owner's typed body. It is
                // not an operand of the enclosing lambda expression.
                for (size_t index = 0; index < expression->as.lambda.capture_count; ++index) {
                    const auto& capture = expression->as.lambda.captures[index];
                    structure.captures.push_back({capture.checked_binding, capture.is_mutable});
                }
                break;
            case ASTExprType::EXPR_COMPTIME:
                add(expression->as.comptime.materialized
                    ? expression->as.comptime.materialized : expression->as.comptime.expr);
                break;
            case ASTExprType::EXPR_MACRO_CALL: for (size_t index = 0; index < expression->as.macro_call.arg_count; ++index) add(expression->as.macro_call.args[index]); break;
            case ASTExprType::EXPR_MATCH:
                add(expression->as.match.subject);
                structure.match_arms.reserve(expression->as.match.arm_count);
                for (size_t index = 0; index < expression->as.match.arm_count; ++index) {
                    const auto& arm = expression->as.match.arms[index];
                    structure.match_arms.push_back({arm.pattern, arm.is_block ? nullptr : arm.value,
                        arm.is_block ? arm.body : nullptr, arm.is_block});
                    if (!arm.is_block) add(arm.value);
                }
                break;
            case ASTExprType::EXPR_CAST: add(expression->as.cast.operand); break;
            default: break;
        }
    }
}

// Semantic completion owns execution-root classification. Declaration templates
// used only as direct static callees are not runtime function values. All other
// authenticated facts retain their result, conversion, binding and capture roots.
static void finalize_checked_body_execution_metadata(CheckedBodySummary& summary,
        const ASTFuncDecl* owner, const Type* result_type = nullptr,
        const ASTCheckedFormal* formals = nullptr, size_t formal_count = 0) {
    std::unordered_set<const ASTExpr*> static_callees;
    for (const auto& structure : summary.expression_structures) {
        const bool statically_bound_function = structure.call_target &&
            structure.call_target->kind == SYMBOL_FUNCTION;
        const bool statically_bound_enum_constructor = structure.call_target &&
            structure.call_target->kind == SYMBOL_ENUM_MEMBER &&
            structure.call_target->enum_variant;
        if (structure.kind == ASTExprType::EXPR_CALL && structure.expression &&
            (statically_bound_function || statically_bound_enum_constructor) &&
            !structure.call_has_callee_operand) {
            const auto* callee = structure.expression->as.call.callee;
            if (callee) static_callees.emplace(callee);
        }
    }
    // Collect execution metadata from the final facts, without another AST walk.
    summary.roots.clear(); summary.root_keys.clear();
    summary.lambda_bodies.clear(); summary.lambda_keys.clear();
    summary.callable_uses.clear(); summary.callable_use_keys.clear();
    summary.host_signatures.clear();
    const auto add_root = [&](const Type* type) {
        if (type && summary.root_keys.emplace(type).second) summary.roots.push_back(type);
    };
    const auto add_conversion = [&](const ASTCheckedConversion* conversion) {
        for (size_t depth = 0; conversion && depth++ < 64; conversion = conversion->previous) {
            add_root(conversion->source_type); add_root(conversion->target_type);
        }
    };
    add_root(result_type);
    for (size_t index = 0; index < formal_count; ++index)
        add_root(formals[index].type);
    for (const auto& statement : summary.statement_structures) {
        if (statement.conditional_binding) add_root(statement.conditional_binding->type);
        add_root(statement.failure_diagnostic_type);
        for (const auto& clause : statement.catch_clauses) add_root(clause.type);
    }
    for (const auto& fact : summary.facts()) {
        if (fact.owner != owner) continue;
        if (fact.expression) {
            const auto* expression = fact.expression;
            if (static_callees.contains(expression)) continue;
            add_root(fact.checked_type);
            add_conversion(expression->checked_conversion);
            if (expression->type == EXPR_ASSIGNMENT)
                add_conversion(expression->as.assign.checked_storage_conversion);
            const Symbol* binding = expression->type == EXPR_IDENTIFIER ? expression->as.identifier.checked_binding
                : expression->type == EXPR_MEMBER ? expression->as.member.checked_binding
                : expression->type == EXPR_SCOPE_ACCESS ? expression->as.scope.checked_binding
                : expression->type == EXPR_CALL ? expression->as.call.checked_target : nullptr;
            const bool checked_call = expression->type == EXPR_CALL && expression->as.call.checked_signature;
            // A unit enum value is checked in its expected applied type. The
            // enum-member symbol still points at the generic declaration
            // template, which is not an execution root for that value.
            if (!checked_call && binding && binding->kind != SYMBOL_ENUM_MEMBER)
                add_root(binding->type);
            if (!checked_call) add_root(expression->inferred_type);
            if (binding && binding->kind == SYMBOL_FUNCTION && binding->compiler_host_identity)
                summary.host_signatures.emplace(binding->compiler_host_identity, binding->type);
            else if (binding && binding->kind == SYMBOL_FUNCTION && !checked_call &&
                     summary.callable_use_keys.emplace(expression).second)
                summary.callable_uses.push_back(expression);
            if (checked_call) add_root(expression->as.call.checked_signature);
            if (expression->type == EXPR_LAMBDA) {
                const auto* lambda = &expression->as.lambda;
                if (summary.lambda_keys.emplace(lambda).second) summary.lambda_bodies.push_back(lambda);
                add_root(lambda->inferred_type);
                for (size_t i = 0; i < lambda->capture_count; ++i)
                    if (lambda->captures[i].checked_binding) add_root(lambda->captures[i].checked_binding->type);
                for (size_t i = 0; i < lambda->param_count; ++i)
                    if (lambda->params[i].checked_binding) add_root(lambda->params[i].checked_binding->type);
            }
        } else if (fact.declaration && fact.declaration->type == ASTDeclType::DECL_VARIABLE &&
                   fact.declaration->as.var.checked_binding)
            add_root(fact.declaration->as.var.checked_binding->type);
        else if (fact.pattern) {
            add_root(fact.pattern->checked_type);
            if (fact.pattern->checked_binding) add_root(fact.pattern->checked_binding->type);
            if (fact.pattern->kind == PATTERN_VARIANT && fact.pattern->checked_variant &&
                fact.pattern->checked_variant->enum_variant &&
                fact.pattern->checked_variant->enum_decl) {
                const auto* variant = fact.pattern->checked_variant;
                const auto* owner = type_resolve(const_cast<Type*>(fact.pattern->checked_type));
                const Type* signature = nullptr;
                if (owner && type_is_struct(owner) &&
                    owner->as.structure.checked_enum_constructors &&
                    variant->enum_discriminant < owner->as.structure.checked_enum_constructor_count)
                    signature = owner->as.structure.checked_enum_constructors[variant->enum_discriminant];
                if (signature && type_is_function(signature)) {
                    for (size_t index = 0; index < signature->as.function.param_count; ++index)
                        add_root(signature->as.function.param_types[index]);
                }
            }
        }
    }
}

static void publish_checked_call_fact(TypeChecker* checker, const ASTExpr* expression,
                                      const Symbol* target, const Type* signature) {
    if (!checker || !checker->checked_call_facts || !checker->current_function_decl ||
        !expression || !target || !signature) return;
    const CheckedCallFactKey key{expression, checker->current_function_decl};
    if (checker->checked_call_fact_keys) {
        if (!checker->checked_call_fact_keys->emplace(key).second) return;
    } else {
        for (const auto& fact : *checker->checked_call_facts)
            if (fact.expression == expression && fact.caller == checker->current_function_decl) return;
    }
    checker->checked_call_facts->push_back(CheckedCallFact{
        expression, checker->current_function_decl, target, signature});
}

static void clear_checked_function_publication(TypeChecker* checker, const ASTFuncDecl* owner) {
    if (!checker || !owner) return;
    const char* detail = vj_platform_getenv("VJ_SEMANTIC_PROFILE_DETAIL");
    const char* module_filter = vj_platform_getenv("VJ_SEMANTIC_PROFILE_DETAIL_MODULE");
    const bool observe = detail && strcmp(detail, "0") != 0 &&
        (!module_filter || !checker->source_path || strstr(checker->source_path, module_filter));
    struct ResetCost {
        TypeChecker* checker;
        const ASTFuncDecl* owner;
        bool enabled;
        std::chrono::steady_clock::time_point started;
        size_t scanned = 0, remaining = 0, removed = 0;
        bool complete = false;
        ~ResetCost() {
            if (!enabled) return;
            const auto elapsed = std::chrono::duration_cast<std::chrono::nanoseconds>(
                std::chrono::steady_clock::now() - started).count();
            fprintf(stderr,
                "[semantic-call-reset-cost] source=%s function=%.*s scanned=%zu remaining=%zu "
                "removed=%zu elapsed_ns=%lld complete=%d\n",
                checker->source_path ? checker->source_path : "<unknown>",
                static_cast<int>(owner->name ? owner->name_length : 0), owner->name ? owner->name : "",
                scanned, remaining, removed, static_cast<long long>(elapsed), complete ? 1 : 0);
        }
    } cost{checker, owner, observe, observe ? std::chrono::steady_clock::now()
                                          : std::chrono::steady_clock::time_point{}};
    if (checker->checked_call_facts) {
        auto& calls = *checker->checked_call_facts;
        cost.scanned = calls.size();
        auto* keys = checker->checked_call_fact_keys;
        calls.erase(std::remove_if(calls.begin(), calls.end(),
            [owner, keys](const CheckedCallFact& fact) {
                if (fact.caller != owner) return false;
                if (keys) keys->erase(CheckedCallFactKey{fact.expression, fact.caller});
                return true;
            }), calls.end());
        cost.remaining = calls.size();
        cost.removed = cost.scanned - cost.remaining;
    }
    if (checker->checked_body_summaries) {
        (*checker->checked_body_summaries)[owner] = CheckedBodySummary{};
    }
    cost.complete = true;
}

static CheckedExpressionPublication register_checked_expression(
    TypeChecker* checker, const ASTExpr* expression) {
    if (auto* summary = active_checked_summary(checker))
        return {summary, &summary->register_expression(expression)};
    return {};
}

Type* type_check_expr(TypeChecker* checker, const ASTExpr* expr) {
    return check_expression(checker, expr, ExpressionCompletionOwner::CurrentCheck);
}

static Type* check_expression(TypeChecker* checker, const ASTExpr* expr,
                              ExpressionCompletionOwner completion_owner) { // NOLINT(readability-function-size): expression checking is one exhaustive AST-kind type dispatch.
    if (!checker || !expr) {
        return checker ? type_error(checker->types) : nullptr;
    }
    CheckedExpressionPublication publication;
    if (completion_owner == ExpressionCompletionOwner::CurrentCheck)
        publication = register_checked_expression(checker, expr);
    // Contextual records describe a particular checked use, not a cached type.
    const_cast<ASTExpr*>(expr)->checked_conversion = nullptr;

    // AST identity does not identify the checking context. Always visit child
    // expressions so storage types, guards and conversion evidence are current.
    checker->expressions_checked++;

    Type* result = nullptr;

    switch (expr->type) {
        // Literals - fast path, no need to cache
        case EXPR_INTEGER:
            result = type_check_integer(checker, expr);
            break;
        case EXPR_FLOAT:
            result = type_check_float(checker, expr);
            break;
        case EXPR_STRING:
            result = type_check_string(checker, expr);
            break;
        case EXPR_INTERPOLATED:
            result = type_check_interpolated_string(checker, expr);
            break;
        case EXPR_BOOL:
            result = type_check_bool(checker, expr);
            break;
        case EXPR_NULL:
            result = type_check_null(checker, expr);
            break;

        // Array literal
        case EXPR_ARRAY:
            result = type_check_array_literal(checker, expr);
            break;
        case EXPR_TUPLE:
            result = type_check_tuple_literal(checker, expr);
            break;
        case EXPR_OBJECT:
            result = type_check_object_literal(checker, expr);
            break;

        // Grouping just unwraps
        case EXPR_GROUPING:
            result = type_check_expr(checker, expr->as.grouping.expr);
            break;

        // Operators
        case EXPR_BINARY:
            result = type_check_binary(checker, expr);
            break;
        case EXPR_UNARY:
            result = type_check_unary(checker, expr);
            break;
        case EXPR_TERNARY:
            result = type_check_ternary(checker, expr);
            break;

        // Identifier - requires symbol table lookup
        case EXPR_IDENTIFIER:
            result = type_check_identifier(checker, expr);
            break;

        // Complex expressions
        case EXPR_CALL:
            result = type_check_call_with_expected(checker, expr, nullptr);
            break;
        case EXPR_MEMBER:
            result = type_check_member(checker, expr);
            break;
        case EXPR_SCOPE_ACCESS:
            result = type_check_scope_access(checker, expr);
            break;
        case EXPR_INDEX:
            result = type_check_index(checker, expr);
            break;
        case EXPR_ASSIGNMENT:
            result = type_check_assignment(checker, expr);
            break;
        case EXPR_DESTRUCT_ASSIGN:
            result = type_check_destruct_assignment(checker, expr);
            break;
        case EXPR_LAMBDA:
            result = type_check_lambda(checker, expr);
            break;
        case EXPR_STRUCT:
            result = type_check_struct_literal(checker, expr);
            break;
        case EXPR_MATCH:
            result = type_check_match(checker, expr);
            break;
        case EXPR_CAST:
            result = type_check_cast(checker, expr);
            break;
        case EXPR_COMPTIME: {
            if (expr->as.comptime.is_block || !expr->as.comptime.expr) {
                type_checker_add_error(
                    checker, TYPE_ERROR_ERROR, TYPE_ERR_INVALID_OPERATION,
                    "comptime blocks are not supported; use a pure comptime expression",
                    expr->location, nullptr, nullptr);
                result = type_error(checker->types);
                break;
            }

            // Validate the source expression before compile-time evaluation. The
            // evaluator materializes values, but it is not the owner of generic
            // call constraints or ordinary call diagnostics.
            Type const* source_type = type_check_expr(checker, expr->as.comptime.expr);
            if (!source_type || type_is_error(source_type)) {
                result = type_error(checker->types);
                break;
            }

            ComptimeContext context = comptime_context_init(checker->arena);
            comptime_context_set_program(&context, checker->current_program);
            comptime_context_set_module_loader(&context, checker->module_loader);
            ComptimeValue const value = comptime_eval_expr(&context, expr->as.comptime.expr);
            if (value.kind == COMPTIME_ERROR) {
                type_checker_add_error_fmt(
                    checker, TYPE_ERROR_ERROR, TYPE_ERR_INVALID_OPERATION,
                    expr->location, nullptr, nullptr, "comptime evaluation failed: %s",
                    value.as.error.message ? value.as.error.message : "unknown error");
                result = type_error(checker->types);
                break;
            }
            ASTExpr const* materialized =
                comptime_value_to_expr(checker->arena, value, expr->location);
            if (!materialized) {
                type_checker_add_error(
                    checker, TYPE_ERROR_ERROR, TYPE_ERR_INVALID_OPERATION,
                    "comptime value cannot be materialized", expr->location,
                    nullptr, nullptr);
                result = type_error(checker->types);
                break;
            }
            const_cast<ASTExpr*>(expr)->as.comptime.materialized =
                const_cast<ASTExpr*>(materialized);
            result = type_check_expr(checker, materialized);
            break;
        }

        case EXPR_MACRO_CALL:
            type_checker_add_error(
                checker, TYPE_ERROR_ERROR, TYPE_ERR_INVALID_OPERATION,
                "unexpanded language macro call reached type checking",
                expr->location, nullptr, nullptr);
            result = type_error(checker->types);
            break;

        default:
            result = type_error(checker->types);
            break;
    }

    const Symbol* callable_binding = expr->type == EXPR_IDENTIFIER ? expr->as.identifier.checked_binding
        : expr->type == EXPR_MEMBER ? expr->as.member.checked_binding
        : expr->type == EXPR_SCOPE_ACCESS ? expr->as.scope.checked_binding : nullptr;
    if (result && !type_is_error(result) && callable_binding && callable_binding->kind == SYMBOL_FUNCTION) {
        Type* previous_signature = callable_binding->type;
        if (!type_checker_complete_function_result(checker, callable_binding, expr->location))
            result = type_error(checker->types);
        else if (callable_binding->type != previous_signature)
            result = callable_binding->type;
    }
    if (result && !type_is_error(result)) {
        const_cast<ASTExpr*>(expr)->inferred_type = result;
    }

    // Expected checking owns the final conversion and publication for this
    // expression. Child checks keep their independent completion boundary.
    if (completion_owner == ExpressionCompletionOwner::CurrentCheck)
        publish_checked_body_fact(checker, CheckedBodyFact::Kind::Expression,
                                  expr, nullptr, nullptr, &publication);
    return result;
}

// ============================================================================
// Identifier Type Checking
// ============================================================================

Type* type_check_identifier(TypeChecker* checker, const ASTExpr* expr) {
    if (!checker || !expr) {
        return checker ? type_error(checker->types) : nullptr;
    }
    if (expr->type != EXPR_IDENTIFIER) {
        return type_error(checker->types);
    }

    const_cast<ASTExpr*>(expr)->checked_conversion = nullptr;
    auto& checked_identifier = const_cast<ASTExpr*>(expr)->as.identifier;
    checked_identifier.checked_binding = nullptr;
    const char* name = expr->as.identifier.name;
    size_t const length = expr->as.identifier.length;

    // If no symbol table, return unknown
    if (!checker->symbols) {
        return type_unknown(checker->types);
    }

    // Create null-terminated copy for symbol lookup
    // (AST identifiers are not null-terminated)
    char* null_term_name = static_cast<char*>(arena_alloc(checker->arena, length + 1));
    if (!null_term_name) {
        return type_error(checker->types);
    }
    memcpy(null_term_name, name, length);
    null_term_name[length] = '\0';

    // Look up the symbol
    const Symbol* sym = symbol_table_lookup(
        static_cast<const SymbolTable*>(checker->symbols), null_term_name);
    if (!sym) {
        type_checker_add_error_fmt(checker, TYPE_ERROR_ERROR, TYPE_ERR_UNDEFINED_VARIABLE,
                                   expr->location, nullptr, nullptr, "Undefined variable '%s'",
                                   null_term_name);
        return type_error(checker->types);
    }

    if ((sym->flags & SYMBOL_FLAG_BUILTIN) &&
        type_checker_is_private_builtin_name(null_term_name) &&
        !type_checker_can_access_private_builtin(checker, sym)) {
        type_checker_add_error_fmt(checker, TYPE_ERROR_ERROR, TYPE_ERR_UNDEFINED_FUNCTION,
                                   expr->location, nullptr, nullptr,
                                   "Private builtin '%s' is only available through its owning module",
                                   null_term_name);
        return type_error(checker->types);
    }

#ifdef VJ_CPP_PRODUCT_EXECUTION
    if ((sym->flags & SYMBOL_FLAG_IMPORTED) && sym->kind == SYMBOL_FUNCTION) {
        // Interface-pack imports intentionally have no checked source body.
        // Their authenticated symbol type is the definition-owned signature
        // for this boundary; applying the source-owner assertion here would
        // reject the very package representation used to avoid reparsing.
        if (!checker->package_session &&
            !(sym->definition_owner && sym->definition_owner->semantic_interface_only) &&
            !(sym->flags & SYMBOL_FLAG_PACKAGE_INDEXED)) {
            ASTFuncDecl* function = type_checker_decl_as_function(
                type_checker_unwrap_export_decl(sym->declaration));
            const auto* definition = vj::semantic::checked_module_function(sym->definition_owner, function);
            if (!definition || sym->type != definition->type) {
                type_checker_add_error(checker, TYPE_ERROR_ERROR, TYPE_ERR_UNDEFINED_FUNCTION,
                    "Imported function does not retain its checked definition-owned signature",
                    expr->location, nullptr, nullptr);
                return type_error(checker->types);
            }
        }
    }
#endif
    checked_identifier.checked_binding = sym;
    Type* narrowed = type_guard_lookup_narrowed(&checker->guard_context, name, length);
    if (narrowed) {
        if (!type_checker_record_conversion(checker, sym->type, narrowed,
                ASTCheckedConversionKind::FlowNarrowing, sym,
                const_cast<ASTExpr*>(expr)->checked_conversion)) {
            type_checker_add_error(checker, TYPE_ERROR_ERROR, TYPE_ERR_GENERIC,
                "Unable to retain checked narrowing evidence", expr->location, narrowed, sym->type);
            return type_error(checker->types);
        }
        return narrowed;
    }


#ifndef VJ_CPP_PRODUCT_EXECUTION
    if ((sym->flags & SYMBOL_FLAG_IMPORTED) && sym->declaration &&
        (sym->kind == SYMBOL_FUNCTION || sym->kind == SYMBOL_VARIABLE)) {
        ASTDecl* imported_decl = type_checker_unwrap_export_decl(
            sym->declaration);
        ASTFuncDecl* imported_func = type_checker_decl_as_function(imported_decl);
        if (imported_func) {
            if (sym->type) {
                Type const* resolved_type = type_resolve(sym->type);
                auto const* function_type = resolved_type
                                                ? vj::TypeView(resolved_type).as_function()
                                                : nullptr;
                Type const* return_type = function_type
                                              ? type_resolve(function_type->return_type)
                                              : nullptr;
                if (function_type && return_type &&
                    vj::TypeView(return_type).kind() != vj::TypeKindEnum::Any &&
                    vj::TypeView(return_type).kind() != vj::TypeKindEnum::Unknown &&
                    vj::TypeView(return_type).kind() != vj::TypeKindEnum::Error) {
                    return sym->type;
                }
            }
            // A checked import owns its defining module. Only incomplete
            // signatures need hydration; already concrete types return above.
            VJModule* imported_owner = sym->definition_owner;
            if (imported_owner == nullptr && checker->module_loader && sym->module_path) {
                imported_owner = module_loader_get_semantic_ready_module(
                    static_cast<VJModuleLoader*>(checker->module_loader), sym->module_path);
            }
            Type* imported_type = type_checker_build_imported_function_type(
                checker, imported_owner, imported_func);
            if (imported_type &&
                vj::TypeView(imported_type).kind() != vj::TypeKindEnum::Error) {
                // Legacy hydration may update only its own importer binding.
                auto* local = symbol_table_lookup_local(checker->definitions, null_term_name);
                if (local != sym) {
                    type_checker_add_error(checker, TYPE_ERROR_ERROR, TYPE_ERR_UNDEFINED_FUNCTION,
                        "Imported signature hydration requires an importer-owned binding",
                        expr->location, nullptr, nullptr);
                    return type_error(checker->types);
                }
                local->type = imported_type;
                return imported_type;
            }
        }
    }
#endif

    // Return the symbol's type
    if (sym->type) {
        return sym->type;
    }

    return type_unknown(checker->types);
}

// ============================================================================
// Function Call Type Checking
// ============================================================================

struct GenericCallBinding {
    const char* name;
    size_t name_length;
    Type* type;
    bool explicit_type_arg;
};

static bool type_checker_bind_generic_call_type(TypeChecker* checker, Type* parameter,
                                                Type* argument, GenericCallBinding* bindings,
                                                size_t* binding_count, size_t binding_capacity) {
    if (!checker || !parameter || !argument || !bindings || !binding_count) {
        return false;
    }

    Type const* param = type_resolve(parameter);
    Type* arg = type_resolve(argument);
    if (!param || !arg) {
        return false;
    }

    // A generic function value used as a higher-order argument owns a separate
    // type-parameter scope. Do not bind those inner variables to the enclosing
    // call here; the enclosing call's concrete arguments establish its own T.
    // Ordinary TYPE_VAR arguments still need to bind, which is required when a
    // generic function directly forwards an outer type parameter to another
    // generic function.
    auto const* param_function = vj::TypeView(param).as_function();
    auto const* arg_function = vj::TypeView(arg).as_function();
    if (param_function && arg_function && arg_function->type_param_count > 0) {
        return true;
    }

    const char* param_name = vj::TypeView(param).var_name();
    if (param_name) {
        size_t const name_length = strlen(param_name);
        for (size_t i = 0; i < *binding_count; ++i) {
            if (bindings[i].name_length == name_length &&
                strncmp(bindings[i].name, param_name, name_length) == 0) {
                if (bindings[i].explicit_type_arg) {
                    return type_compatible(bindings[i].type, arg);
                }
                Type* common = type_common(checker->types, bindings[i].type, arg);
                if (!common || type_is_error(common)) {
                    return false;
                }
                bindings[i].type = common;
                return true;
            }
        }
        if (*binding_count >= binding_capacity) {
            return false;
        }
        bindings[*binding_count] = {param_name, name_length, arg, false};
        ++*binding_count;
        return true;
    }

    auto const* param_array = vj::TypeView(param).as_array();
    auto const* arg_array = vj::TypeView(arg).as_array();
    if (param->kind == TypeKind::TYPE_TASK && arg->kind == TypeKind::TYPE_TASK) {
        return type_checker_bind_generic_call_type(
            checker, param->as.task.result_type, arg->as.task.result_type, bindings,
            binding_count, binding_capacity);
    }
    if (param_array && arg_array) {
        return type_checker_bind_generic_call_type(
            checker, param_array->element_type, arg_array->element_type, bindings,
            binding_count, binding_capacity);
    }
    auto const* param_struct = vj::TypeView(param).as_struct();
    auto const* arg_struct = vj::TypeView(arg).as_struct();
    if (param_struct && arg_struct) {
        const char* param_name = type_struct_name(param);
        const char* arg_name = type_struct_name(arg);
        if (param_name && arg_name && strcmp(param_name, arg_name) != 0) {
            return false;
        }
        if (param_struct->applied_args && arg_struct->applied_args) {
            size_t const count =
                param_struct->applied_arg_count < arg_struct->applied_arg_count
                    ? param_struct->applied_arg_count
                    : arg_struct->applied_arg_count;
            for (size_t i = 0; i < count; ++i) {
                if (!type_checker_bind_generic_call_type(
                        checker, param_struct->applied_args[i],
                        arg_struct->applied_args[i], bindings, binding_count,
                        binding_capacity)) {
                    return false;
                }
            }
            return count > 0 || type_compatible(param, arg);
        }
        return type_compatible(param, arg);
    }
    auto const* param_pointer = vj::TypeView(param).as_pointer();
    auto const* arg_pointer = vj::TypeView(arg).as_pointer();
    if (param_pointer && arg_pointer) {
        return type_checker_bind_generic_call_type(
            checker, param_pointer->pointee_type, arg_pointer->pointee_type, bindings,
            binding_count, binding_capacity);
    }
    auto const* param_reference = vj::TypeView(param).as_reference();
    auto const* arg_reference = vj::TypeView(arg).as_reference();
    if (param_reference && arg_reference) {
        return type_checker_bind_generic_call_type(
            checker, param_reference->referenced_type, arg_reference->referenced_type,
            bindings, binding_count, binding_capacity);
    }
    if (param_function && arg_function) {
        size_t const count = param_function->param_count < arg_function->param_count
                                 ? param_function->param_count
                                 : arg_function->param_count;
        for (size_t i = 0; i < count; ++i) {
            if (!type_checker_bind_generic_call_type(
                    checker, param_function->param_types[i], arg_function->param_types[i],
                    bindings, binding_count, binding_capacity)) {
                return false;
            }
        }
        return type_checker_bind_generic_call_type(
            checker, param_function->return_type, arg_function->return_type, bindings,
            binding_count, binding_capacity);
    }
    return true;
}

static Type* type_checker_specialize_function_argument(TypeChecker* checker,
                                                       Type* expected,
                                                       Type* actual) {
    if (!checker || !expected || !actual) {
        return actual;
    }

    Type const* expected_fn = type_resolve(expected);
    Type* actual_fn = type_resolve(actual);
    auto const* expected_function =
        expected_fn ? vj::TypeView(expected_fn).as_function() : nullptr;
    auto const* actual_function = actual_fn ? vj::TypeView(actual_fn).as_function() : nullptr;
    if (!expected_function || !actual_function || actual_function->type_param_count == 0) {
        return actual;
    }

    GenericCallBinding bindings[32];
    memset(bindings, 0, sizeof(bindings));
    size_t binding_count = 0;
    size_t const count = expected_function->param_count < actual_function->param_count
                             ? expected_function->param_count
                             : actual_function->param_count;
    for (size_t i = 0; i < count; ++i) {
        if (!type_checker_bind_generic_call_type(
                checker, actual_function->param_types[i],
                expected_function->param_types[i], bindings, &binding_count,
                sizeof(bindings) / sizeof(bindings[0]))) {
            return actual;
        }
    }
    if (!type_checker_bind_generic_call_type(
            checker, actual_function->return_type, expected_function->return_type,
            bindings, &binding_count, sizeof(bindings) / sizeof(bindings[0]))) {
        return actual;
    }
    if (binding_count == 0) {
        return actual;
    }

    const char* names[32];
    size_t lengths[32];
    Type* types[32];
    for (size_t i = 0; i < binding_count; ++i) {
        names[i] = bindings[i].name;
        lengths[i] = bindings[i].name_length;
        types[i] = bindings[i].type;
    }
    TypeSubstitution const* substitution =
        type_substitution_create(checker->types, names, lengths, types, binding_count);
    return substitution ? type_substitute(checker->types, actual_fn, substitution) : actual;
}

static bool type_checker_call_has_implicit_receiver(TypeChecker* checker, const ASTExpr* expr,
                                                    Type** receiver_type) {
    if (receiver_type) *receiver_type = nullptr;
    if (!checker || !expr || expr->type != EXPR_CALL || !expr->as.call.callee ||
        expr->as.call.callee->type != EXPR_MEMBER) {
        return false;
    }

    const ASTMemberExpr* member = &expr->as.call.callee->as.member;
    Type* object_type = type_resolve(type_check_expr(checker, member->object));
    if (!object_type || !type_is_struct(object_type)) {
        return false;
    }
    const bool has_field = type_struct_find_field(
        object_type, member->member, member->member_length) != nullptr;
    const Symbol* checked_member = member->checked_binding;
    const bool checked_method = checked_member &&
        checked_member->kind == SYMBOL_FUNCTION && checked_member->declaration &&
        checked_member->declaration->type == ASTDeclType::DECL_FUNCTION;
    if (has_field && !checked_method) {
        return false;
    }

    const char* owner_name = type_struct_name(object_type);
    if (!owner_name || !checker->symbols) return false;
    char qualified_name[512];
    int const written = snprintf(qualified_name, sizeof(qualified_name), "%s::%.*s", owner_name,
                                 (int)member->member_length, member->member);
    if (written <= 0 || (size_t)written >= sizeof(qualified_name)) return false;
    Symbol const* method = member->checked_binding;
    if (!method || method->kind != SYMBOL_FUNCTION || !type_is_function(method->type)) {
        method = symbol_table_lookup(checker->symbols, qualified_name);
    }
    if (!method && object_type->as.structure.defining_module_path && checker->module_loader) {
        VJModule* nominal_owner = module_loader_get_semantic_ready_module(
            static_cast<VJModuleLoader*>(checker->module_loader),
            object_type->as.structure.defining_module_path);
        SymbolTable* const owner_symbols = nominal_owner
            ? module_get_semantic_symbols_for_reuse_typed(nominal_owner)
            : nullptr;
        if (owner_symbols) {
            method = symbol_table_lookup(owner_symbols, qualified_name);
        }
    }
    if (!method || method->kind != SYMBOL_FUNCTION || !type_is_function(method->type)) {
        return false;
    }
    if (receiver_type) *receiver_type = object_type;
    return true;
}

static Type* type_checker_qualified_activity_type(TypeChecker* checker, const ASTExpr* callee) {
    if (checker == nullptr || checker->symbols == nullptr || callee == nullptr ||
        callee->type != EXPR_MEMBER) return nullptr;
    const char* path = nullptr;
    size_t path_length = 0;
    if (!type_guard_build_expression_path(checker->arena, callee, &path, &path_length) ||
        path == nullptr || path_length == 0) return nullptr;
    char* name = static_cast<char*>(arena_alloc(checker->arena, path_length + 1));
    if (name == nullptr) return nullptr;
    memcpy(name, path, path_length);
    name[path_length] = '\0';
    const Symbol* symbol = symbol_table_lookup(checker->symbols, name);
    while (symbol != nullptr) {
        if (symbol_table_symbol_visible(checker->symbols, symbol) &&
            symbol->kind == SYMBOL_FUNCTION && symbol->declaration != nullptr &&
            type_is_function(symbol->type)) {
            auto* declaration = symbol->declaration;
            if (declaration->type == DECL_FUNCTION && declaration->as.func.is_activity) {
                const_cast<ASTExpr*>(callee)->is_workflow_activity = true;
                return symbol->type;
            }
        }
        symbol = symbol_table_overload_next(symbol);
    }
    return nullptr;
}

static bool type_checker_bound_generic_satisfies_constraint(TypeChecker* checker,
                                                            Type* bound_type,
                                                            Type* target_constraint) {
    if (!checker) return false;
    const auto facts=checked_parameter_assumptions(checker);
    return CheckedParameterEnvironment(facts).satisfies(checker->types,bound_type,target_constraint);
}

enum class GenericCallCompletionStatus {
    Complete, NeedsContext, InvalidOwnership, InvalidDefault, ConstraintFailure, AllocationFailure
};

struct GenericCallCompletion {
    GenericCallCompletionStatus status = GenericCallCompletionStatus::Complete;
    Type** arguments = nullptr;
    const TypeSubstitution* substitution = nullptr;
    size_t parameter_index = 0;
    Type* constraint = nullptr;
};

// Defaults use a prefix environment; requirements use the completed environment.
// Both overload probing and selected calls consume this one declaration-owned proof.
static GenericCallCompletion complete_generic_call(TypeChecker* checker,
    const TypeFunction& function, std::span<const GenericCallBinding> bindings) {
    using Status = GenericCallCompletionStatus;
    const size_t count = function.type_param_count;
    if (!count) return {};
    if (!vj::semantic::function_parameter_variables_valid(function))
        return {Status::InvalidOwnership};
    auto** arguments = static_cast<Type**>(arena_alloc(checker->arena, count * sizeof(Type*)));
    if (!arguments) return {Status::AllocationFailure};
    std::vector<const Type*> variables(function.type_param_variables,
                                      function.type_param_variables + count);
    for (size_t index = 0; index < count; ++index) {
        const auto& parameter = function.type_params[index];
        arguments[index] = nullptr;
        for (const auto& binding : bindings) {
            if (parameter.name_length == binding.name_length &&
                memcmp(parameter.name, binding.name, parameter.name_length) == 0) {
                arguments[index] = binding.type;
                break;
            }
        }
        if (!arguments[index] && parameter.default_type) {
            TypeSubstitution empty{};
            const auto* prefix = index ? vj::semantic::type_substitution_for_variables(
                checker->types, variables.data(), arguments, index) : &empty;
            if (!prefix) return {Status::AllocationFailure};
            TypeSubstitutionGraph graph(*checker->types, *prefix);
            auto* value = graph.resolve(parameter.default_type);
            std::pmr::unordered_map<const Type*, const Type*> closure;
            if (!value || graph.failed() || !graph.capture_resolutions(closure))
                return {Status::AllocationFailure};
            for (const auto& [source, resolved] : closure) {
                (void)source;
                if (!resolved || type_is_error(resolved))
                    return {Status::InvalidDefault, arguments, nullptr, index};
                if (resolved->kind != TYPE_VAR) continue;
                for (size_t unresolved = index; unresolved < count; ++unresolved)
                    if (resolved->as.var.origin == variables[unresolved])
                        return {Status::InvalidDefault, arguments, nullptr, index};
            }
            arguments[index] = value;
        }
        if (!arguments[index]) return {Status::NeedsContext, arguments, nullptr, index};
        if (type_is_error(arguments[index])) return {Status::InvalidDefault, arguments, nullptr, index};
    }
    const auto* substitution = vj::semantic::type_substitution_for_variables(
        checker->types, variables.data(), arguments, count);
    if (!substitution) return {Status::AllocationFailure};
    for (size_t index = 0; index < count; ++index) {
        if (!function.type_params[index].constraint) continue;
        auto* constraint = type_substitute(checker->types,
            function.type_params[index].constraint, substitution);
        if (!constraint) return {Status::AllocationFailure};
        if (type_is_error(constraint) ||
            !type_checker_bound_generic_satisfies_constraint(checker, arguments[index], constraint))
            return {Status::ConstraintFailure, arguments, substitution, index, constraint};
    }
    return {Status::Complete, arguments, substitution};
}

static bool type_checker_object_is_module_namespace(TypeChecker* checker,
                                                    const ASTExpr* object) {
    if (!checker || !checker->symbols || !object || object->type != EXPR_IDENTIFIER) {
        return false;
    }
    const ASTIdentifier& identifier = object->as.identifier;
    if (!identifier.name || identifier.length == 0 || identifier.length >= 256) return false;
    char name[256];
    memcpy(name, identifier.name, identifier.length);
    name[identifier.length] = '\0';
    const Symbol* symbol = symbol_table_lookup_local(checker->symbols, name);
    return symbol && symbol->kind == SYMBOL_MODULE;
}

// Score a constrained-interface method against concrete call arguments.
// Exact display-type matches score +2 (same policy as native/TS LSP overload
// selection). Incompatible concrete pairs reject the candidate.
static int type_checker_constrained_method_score(const TypeInterfaceMethod* method,
                                                 Type* const* arg_types, size_t arg_count,
                                                 bool* compatible_out) {
    if (!method || !compatible_out) {
        if (compatible_out) *compatible_out = false;
        return -1;
    }
    if (method->param_count != arg_count) {
        *compatible_out = false;
        return -1;
    }
    int score = 0;
    for (size_t i = 0; i < arg_count; ++i) {
        Type* expected = method->param_types ? method->param_types[i] : nullptr;
        Type* actual = arg_types ? arg_types[i] : nullptr;
        Type const* expected_resolved = expected ? type_resolve(expected) : nullptr;
        Type const* actual_resolved = actual ? type_resolve(actual) : nullptr;
        if (!expected_resolved || !actual_resolved) continue;
        if (vj::TypeView(expected_resolved).kind() == vj::TypeKindEnum::Any ||
            vj::TypeView(expected_resolved).kind() == vj::TypeKindEnum::Unknown ||
            vj::TypeView(actual_resolved).kind() == vj::TypeKindEnum::Any ||
            vj::TypeView(actual_resolved).kind() == vj::TypeKindEnum::Unknown) {
            continue;
        }
        char expected_text[256] = {0};
        char actual_text[256] = {0};
        type_to_string(expected_resolved, expected_text, sizeof(expected_text));
        type_to_string(actual_resolved, actual_text, sizeof(actual_text));
        if (expected_text[0] && actual_text[0] && strcmp(expected_text, actual_text) == 0) {
            score += 2;
            continue;
        }
        if (!type_compatible(expected_resolved, actual_resolved)) {
            *compatible_out = false;
            return -1;
        }
    }
    *compatible_out = true;
    return score;
}

// Resolve `T.method(...)` when T is a constrained type parameter. Returns the
// uniquely best-scoring interface method type, or nullptr when no candidate
// applies. Sets *ambiguous when two distinct constraint owners tie.
static Type* type_checker_resolve_constrained_method_call(
    TypeChecker* checker, Type* receiver_type, const char* member, size_t member_len,
    Type* const* arg_types, size_t arg_count, bool* ambiguous_out) {
    if (ambiguous_out) *ambiguous_out = false;
    if (!checker || !receiver_type || !member || !checker->current_generic) return nullptr;
    Type* resolved = type_resolve(receiver_type);
    if (!resolved || !vj::TypeView(resolved).var_name()) return nullptr;

    Type* best = nullptr;
    int best_score = -1;
    bool ambiguous = false;
    for (GenericContext const* context = checker->current_generic; context;
         context = context->parent) {
        for (size_t i = 0; i < context->param_count; ++i) {
            if (!context->param_names[i] ||
                strlen(context->param_names[i]) != strlen(vj::TypeView(resolved).var_name()) ||
                strcmp(context->param_names[i], vj::TypeView(resolved).var_name()) != 0) {
                continue;
            }
            Type* constraint = context->param_constraints[i]
                                         ? type_resolve(context->param_constraints[i])
                                         : nullptr;
            // NOLINTNEXTLINE(misc-const-correctness): candidate slots are populated incrementally.
            Type* candidates[32] = {};
            size_t candidate_count = 0;
            auto const* constraint_union =
                constraint ? vj::TypeView(constraint).as_union() : nullptr;
            if (constraint_union) {
                for (size_t variant_index = 0;
                     variant_index < constraint_union->variant_count &&
                     candidate_count < 32; ++variant_index) {
                    candidates[candidate_count++] =
                        type_resolve(constraint_union->variants[variant_index]);
                }
            } else if (constraint) {
                candidates[candidate_count++] = constraint;
            }
            for (size_t candidate_index = 0; candidate_index < candidate_count;
                 ++candidate_index) {
                Type const* candidate = candidates[candidate_index];
                if (!candidate || vj::TypeView(candidate).kind() !=
                                      vj::TypeKindEnum::Interface) {
                    continue;
                }
                for (const TypeInterfaceMethod& method_value :
                     vj::TypeView(candidate).interface_methods()) {
                    const TypeInterfaceMethod* method = &method_value;
                    if (method->name_length != member_len ||
                        strncmp(method->name, member, member_len) != 0) {
                        continue;
                    }
                    bool compatible = false;
                    const int score = type_checker_constrained_method_score(
                        method, arg_types, arg_count, &compatible);
                    if (!compatible || score < 0) continue;
                    Type** parameters = static_cast<Type**>(arena_alloc(
                        checker->arena, (method->param_count + 1) * sizeof(Type*)));
                    if (!parameters) return nullptr;
                    parameters[0] = resolved;
                    for (size_t parameter = 0; parameter < method->param_count; ++parameter)
                        parameters[parameter + 1] = method->param_types[parameter];
                    Type* function_type = type_function(checker->types, parameters,
                                                        method->param_count + 1,
                                                        method->return_type, false);
                    if (score > best_score) {
                        best = function_type;
                        best_score = score;
                        ambiguous = false;
                    } else if (score == best_score && best && function_type) {
                        // Distinct constraint owners at the same score stay ambiguous even
                        // when the function types are display-identical.
                        ambiguous = true;
                    }
                }
            }
            break;
        }
    }
    if (ambiguous_out) *ambiguous_out = ambiguous;
    return ambiguous ? nullptr : best;
}

static Type* type_checker_async_result_type(TypeChecker* checker, const ASTExpr* expr) {
    if (!checker || !expr || expr->type != EXPR_CALL || !expr->as.call.callee ||
        !checker->symbols) {
        return nullptr;
    }
    Type* result = nullptr;
    const ASTExpr* callee = expr->as.call.callee;
    if (callee->type == EXPR_IDENTIFIER) {
        const ASTIdentifier* identifier = &callee->as.identifier;
        char* name = static_cast<char*>(arena_alloc(checker->arena, identifier->length + 1));
        if (!name) return nullptr;
        memcpy(name, identifier->name, identifier->length);
        name[identifier->length] = '\0';
        const Symbol* symbol = symbol_table_lookup(checker->symbols, name);
        if (!symbol || symbol->kind != SYMBOL_FUNCTION || !symbol->declaration) {
            return nullptr;
        }
        ASTDecl* declaration = type_checker_unwrap_export_decl(symbol->declaration);
        if (!declaration || declaration->type != DECL_FUNCTION ||
            !declaration->as.func.is_async_wrapper ||
            !declaration->as.func.async_result_type_expr) {
            return nullptr;
        }
        result = type_checker_resolve_type_expr(
            checker, declaration->as.func.async_result_type_expr);
    } else if (callee->type == EXPR_MEMBER && callee->as.member.object &&
               callee->as.member.object->type == EXPR_IDENTIFIER) {
        const ASTIdentifier* object = &callee->as.member.object->as.identifier;
        char* namespace_name = static_cast<char*>(
            arena_alloc(checker->arena, object->length + 1));
        if (!namespace_name) return nullptr;
        memcpy(namespace_name, object->name, object->length);
        namespace_name[object->length] = '\0';

        // The imported function type describes the async transport boundary.
        // The value after await is defined by the wrapper declaration's
        // async-result metadata, so preserve that type before using the
        // ordinary qualified-member fallback.
        Symbol const* namespace_symbol = symbol_table_lookup(checker->symbols, namespace_name);
        if (namespace_symbol && namespace_symbol->kind == SYMBOL_MODULE) {
            VJModule* module = type_checker_resolve_module_symbol_module(checker,
                                                                          namespace_symbol);
            if (type_checker_module_ready_for_lookup(module)) {
                char member_name[256];
                size_t const member_copy_len =
                    callee->as.member.member_length < sizeof(member_name) - 1
                        ? callee->as.member.member_length
                        : sizeof(member_name) - 1;
                memcpy(member_name, callee->as.member.member, member_copy_len);
                member_name[member_copy_len] = '\0';

                ASTDecl* declaration = type_checker_module_symbol_decl(module, member_name);
                ASTFuncDecl* function_decl = type_checker_decl_as_function(declaration);
                if (function_decl && function_decl->is_async_wrapper &&
                    function_decl->async_result_type_expr) {
                    result = type_checker_resolve_type_expr_from_module(
                        checker, module, function_decl->async_result_type_expr);
                }
            }
        }
        if (result && !type_is_error(result)) {
            return result;
        }

        Type* function_type = type_checker_lookup_qualified_member_type(
            checker, namespace_name, callee->as.member.member,
            callee->as.member.member_length, nullptr);
        if (!function_type || !type_is_function(function_type)) return nullptr;
        result = type_resolve(type_function_return(function_type));
    }
    return result && !type_is_error(result) ? result : nullptr;
}

static bool bind_candidate_argument(TypeChecker* checker, Type* expected,
    const CallCandidateArgument& argument, GenericCallBinding* bindings,
    size_t* count, size_t capacity) {
    if (argument.type) return type_checker_bind_generic_call_type(checker,
        expected, argument.type, bindings, count, capacity);
    Type* resolved = type_resolve(expected);
    const auto* array = resolved ? vj::TypeView(resolved).as_array() : nullptr;
    const auto* callable = resolved ? vj::TypeView(resolved).as_function() : nullptr;
    if (argument.contextual_callable && callable) {
        for (size_t i = 0; i < argument.elements.size() && i < callable->param_count; ++i)
            if (argument.elements[i].type && !type_checker_bind_generic_call_type(checker,
                callable->param_types[i], argument.elements[i].type, bindings, count, capacity))
                return false;
    }
    if (argument.array_literal && array) {
        for (const auto& element : argument.elements)
            if (!bind_candidate_argument(checker, element.array_spread ? expected : array->element_type,
                element, bindings, count, capacity)) return false;
    }
    return true;
}

static CallCandidateResult match_candidate_argument(TypeChecker* checker, Type* expected,
    const CallCandidateArgument& argument) {
    using Status = CallCandidateStatus;
    expected = type_resolve(expected);
    if (!expected) return {Status::Inapplicable};
    if (argument.array_literal) {
        const auto* array = vj::TypeView(expected).as_array();
        if (!array) {
            if (vj::TypeView(expected).kind() == vj::TypeKindEnum::Any)
                return {Status::Applicable, expected, 10};
            if (argument.type && type_compatible(expected, argument.type))
                return {Status::Applicable, expected, 10};
            return {Status::Inapplicable};
        }
        size_t length = 0;
        bool known_length = true;
        for (const auto& element : argument.elements) {
            if (!element.array_spread) { ++length; continue; }
            const auto* spread = element.type ? vj::TypeView(type_resolve(element.type)).as_array() : nullptr;
            if (!spread || spread->size < 0) { known_length = false; break; }
            length += static_cast<size_t>(spread->size);
        }
        if (array->size >= 0 && known_length && static_cast<uint64_t>(array->size) != length)
            return {Status::Inapplicable};
        size_t cost = 0;
        bool needs_context = array->size >= 0 && !known_length;
        for (const auto& element : argument.elements) {
            Type* element_expected = array->element_type;
            if (element.array_spread) {
                element_expected = type_array(checker->types, array->element_type, -1);
                if (!element_expected) return {Status::AllocationFailure};
            }
            auto match = match_candidate_argument(checker,
                element_expected, element);
            if (match.status == Status::Inapplicable || match.status == Status::AllocationFailure)
                return match;
            needs_context |= match.status == Status::NeedsContext;
            cost += match.conversion_cost;
        }
        return {needs_context ? Status::NeedsContext : Status::Applicable, expected, cost};
    }
    if (!argument.type) {
        if (!argument.contextual_callable) return {Status::NeedsContext};
        if (!type_is_function(expected) ||
            type_function_param_count(expected) != argument.callable_arity)
            return {Status::Inapplicable};
        auto* parameters = argument.callable_arity ? static_cast<Type**>(
            arena_alloc(checker->arena, argument.callable_arity * sizeof(Type*))) : nullptr;
        if (argument.callable_arity && !parameters) return {Status::AllocationFailure};
        for (size_t i = 0; i < argument.callable_arity; ++i)
            parameters[i] = i < argument.elements.size() && argument.elements[i].type
                ? argument.elements[i].type : type_function_param(expected, i);
        auto* callable = type_function(checker->types, parameters, argument.callable_arity,
            type_function_return(expected), type_function_is_variadic(expected));
        if (!callable) return {Status::AllocationFailure};
        if (!type_compatible(expected, callable)) return {Status::Inapplicable};
        return {Status::Applicable, expected, 10};
    }
    Type* actual = type_resolve(argument.type);
    actual = type_checker_specialize_function_argument(checker, expected, actual);
    if (!actual || type_is_error(actual) || !type_compatible(expected, actual))
        return {Status::Inapplicable};
    return {Status::Applicable, expected, type_equal(expected, actual) ? size_t{0} : size_t{10}};
}

CallCandidateResult probe_call_candidate(TypeChecker* checker, Type* signature,
    std::span<const CallCandidateArgument> arguments, std::span<Type* const> explicit_types) {
    using Status = CallCandidateStatus;
    if (!checker || !checker->types || !signature) return {Status::Inapplicable};
    signature = type_resolve(signature);
    auto* function = signature ? vj::TypeView(signature).as_function() : nullptr;
    if (!function || explicit_types.size() > function->type_param_count ||
        arguments.size() < type_function_min_arity(signature) ||
        (!function->is_variadic && arguments.size() > function->param_count))
        return {Status::Inapplicable};
    const size_t fixed = function->is_variadic && function->param_count
        ? function->param_count - 1 : function->param_count;
    const size_t binding_capacity = function->type_param_count;
    auto* bindings = binding_capacity ? static_cast<GenericCallBinding*>(
        arena_alloc(checker->arena, binding_capacity * sizeof(GenericCallBinding))) : nullptr;
    if (binding_capacity && !bindings) return {Status::AllocationFailure};
    size_t binding_count = 0;
    for (size_t i = 0; i < explicit_types.size(); ++i) {
        if (!explicit_types[i] || type_is_error(explicit_types[i])) return {Status::Inapplicable};
        const auto& parameter = function->type_params[i];
        bindings[binding_count++] = {parameter.name, parameter.name_length, explicit_types[i], true};
    }
    for (size_t i = 0; i < arguments.size(); ++i) {
        const size_t index = function->is_variadic && i >= fixed ? fixed : i;
        if (function->is_variadic && function->param_count == 0) {
            if (arguments[i].type && type_is_error(arguments[i].type)) return {Status::Inapplicable};
            continue;
        }
        if (index >= function->param_count) return {Status::Inapplicable};
        if (arguments[i].type && type_is_error(arguments[i].type)) return {Status::Inapplicable};
        if (function->type_param_count && !bind_candidate_argument(checker,
            function->param_types[index], arguments[i], bindings,
            &binding_count, binding_capacity)) return {Status::Inapplicable};
    }
    const auto completion = complete_generic_call(checker, *function, {bindings, binding_count});
    if (completion.status == GenericCallCompletionStatus::AllocationFailure)
        return {Status::AllocationFailure};
    if (completion.status == GenericCallCompletionStatus::NeedsContext)
        return {Status::NeedsContext};
    if (completion.status != GenericCallCompletionStatus::Complete)
        return {Status::Inapplicable};
    if (completion.substitution) {
        signature = type_substitute(checker->types, signature, completion.substitution);
        if (!signature || type_is_error(signature)) return {Status::AllocationFailure};
    }
    size_t cost = function->is_variadic ? 100 : 0;
    bool needs_context = false;
    for (size_t i = 0; i < arguments.size(); ++i) {
        if (function->is_variadic && function->param_count == 0) continue;
        const size_t index = function->is_variadic && i >= fixed ? fixed : i;
        auto match = match_candidate_argument(checker, type_function_param(signature, index), arguments[i]);
        if (match.status == Status::Inapplicable || match.status == Status::AllocationFailure) return match;
        needs_context |= match.status == Status::NeedsContext;
        cost += match.conversion_cost;
    }
    if (needs_context) return {Status::NeedsContext, signature, cost};
    return {Status::Applicable, signature, cost, completion.arguments, function->type_param_count};
}

CallSelectionResult select_call_candidate(std::span<const CallCandidateResult> candidates) {
    bool found = false;
    bool ambiguous = false;
    bool needs_context = false;
    size_t best_index = 0;
    size_t best_cost = 0;
    for (size_t i = 0; i < candidates.size(); ++i) {
        const auto& candidate = candidates[i];
        if (candidate.status == CallCandidateStatus::AllocationFailure)
            return {CallSelectionStatus::AllocationFailure};
        if (candidate.status == CallCandidateStatus::NeedsContext) {
            needs_context = true;
            continue;
        }
        if (candidate.status != CallCandidateStatus::Applicable) continue;
        if (!found || candidate.conversion_cost < best_cost) {
            found = true;
            best_index = i;
            best_cost = candidate.conversion_cost;
            ambiguous = false;
        } else if (candidate.conversion_cost == best_cost) {
            ambiguous = true;
        }
    }
    if (needs_context) return {CallSelectionStatus::NeedsContext};
    if (!found) return {CallSelectionStatus::NoMatch};
    if (ambiguous) return {CallSelectionStatus::Ambiguous};
    return {CallSelectionStatus::Selected, best_index};
}

static Type* type_checker_await_result_type(TypeChecker* checker, const ASTExpr* expr) {
    if (!checker || !expr || expr->type != EXPR_CALL || expr->as.call.arg_count != 1 ||
        !expr->as.call.callee || expr->as.call.callee->type != EXPR_MEMBER) {
        return nullptr;
    }
    const ASTMemberExpr* member = &expr->as.call.callee->as.member;
    if (!member->object || member->object->type != EXPR_IDENTIFIER ||
        member->object->as.identifier.length != 7 ||
        strncmp(member->object->as.identifier.name, "promise", 7) != 0) {
        return nullptr;
    }
    if (member->member_length == 10 && strncmp(member->member, "awaitValue", 10) == 0) {
        return type_checker_async_result_type(checker, expr->as.call.arguments[0]);
    }
    if (member->member_length == 9 && strncmp(member->member, "awaitCall", 9) == 0) {
        const ASTExpr* work = expr->as.call.arguments[0];
        if (work && work->type == EXPR_LAMBDA && work->as.lambda.body_expr) {
            return type_checker_async_result_type(checker, work->as.lambda.body_expr);
        }
    }
    return nullptr;
}

static bool collect_candidate_argument(TypeChecker* checker, const ASTExpr* expression,
    CallCandidateArgument* result) {
    while (expression && expression->type == EXPR_GROUPING) expression = expression->as.grouping.expr;
    if (!expression || !result) return false;
    *result = {};
    if (expression->type == EXPR_LAMBDA) {
        result->contextual_callable = true;
        result->callable_arity = expression->as.lambda.param_count;
        const auto& lambda = expression->as.lambda;
        auto* parameters = lambda.param_count ? static_cast<CallCandidateArgument*>(
            arena_alloc(checker->arena, lambda.param_count * sizeof(CallCandidateArgument))) : nullptr;
        if (lambda.param_count && !parameters) return false;
        for (size_t i = 0; i < lambda.param_count; ++i) {
            parameters[i] = {};
            const auto& parameter = lambda.params[i];
            if (parameter.type_expr) parameters[i].type = type_checker_resolve_type_expr(checker, parameter.type_expr);
            else if (parameter.type_name) parameters[i].type = type_checker_resolve_type(checker,
                parameter.type_name, parameter.type_name_length);
        }
        result->elements = {parameters, lambda.param_count};
        return true;
    }
    if (expression->type == EXPR_ARRAY) {
        const auto& array = expression->as.array;
        auto* elements = array.count ? static_cast<CallCandidateArgument*>(
            arena_alloc(checker->arena, array.count * sizeof(CallCandidateArgument))) : nullptr;
        if (array.count && !elements) return false;
        for (size_t i = 0; i < array.count; ++i) {
            if (!collect_candidate_argument(checker, array.elements[i], &elements[i])) return false;
            elements[i].array_spread = array.is_spread && array.is_spread[i];
        }
        result->array_literal = true;
        result->elements = {elements, array.count};
        Type* element_type = nullptr;
        bool known = array.count > 0;
        for (size_t i = 0; i < array.count; ++i) {
            Type* type = elements[i].type;
            if (elements[i].array_spread) {
                const auto* spread = type ? vj::TypeView(type_resolve(type)).as_array() : nullptr;
                type = spread ? spread->element_type : nullptr;
            }
            if (!type) { known = false; break; }
            element_type = element_type ? type_common(checker->types, element_type, type) : type;
            if (!element_type || type_is_error(element_type)) { known = false; break; }
        }
        if (known) result->type = type_array(checker->types, element_type, -1);
        return true;
    }
    result->type = type_check_expr(checker, expression);
    return true;
}

static Type* type_check_call_with_expected(TypeChecker* checker, const ASTExpr* expr,
                                           Type* expected_type) { // NOLINT(readability-function-size): call checking couples callee, overload, and argument validation in one pass.
    if (!checker || !expr) {
        return checker ? type_error(checker->types) : nullptr;
    }
    if (expr->type != EXPR_CALL) {
        return type_error(checker->types);
    }

    auto& checked_call = const_cast<ASTExpr*>(expr)->as.call;
    checked_call.checked_signature = nullptr;
    checked_call.checked_receiver_parameter_count = 0;
    checked_call.checked_target = nullptr;
    checked_call.checked_arguments = nullptr;
    checked_call.checked_argument_count = 0;
    checked_call.checked_generic_arguments = nullptr;
    checked_call.checked_generic_argument_count = 0;
    checked_call.checked_receiver_substitution = nullptr;
    const size_t call_errors_before = checker->error_count;

    // Constrained receivers must score every interface owner before the ordinary
    // member path locks onto the first arity match (equal-score ambiguity).
    Type* const activity_callee =
        type_checker_qualified_activity_type(checker, expr->as.call.callee);
    Type* constrained_callee = nullptr;
    if (activity_callee == nullptr && expr->as.call.callee &&
        expr->as.call.callee->type == EXPR_MEMBER &&
        expr->as.call.callee->as.member.object && checker->current_generic &&
        !type_checker_object_is_module_namespace(
            checker, expr->as.call.callee->as.member.object)) {
        ASTExpr* member_expr = expr->as.call.callee;
        Type* object_type = type_check_expr(checker, member_expr->as.member.object);
        Type* object_resolved = type_resolve(object_type);
        if (object_resolved && vj::TypeView(object_resolved).kind() == vj::TypeKindEnum::Var &&
            checker->current_generic) {
            Type* arg_types_storage[64] = {};
            size_t const arg_count = expr->as.call.arg_count;
            Type** arg_types = arg_count > 0 ? arg_types_storage : nullptr;
            if (arg_count > 64) {
                arg_types = static_cast<Type**>(
                    arena_alloc(checker->arena, arg_count * sizeof(Type*)));
            }
            if (arg_count > 0 && !arg_types) {
                return type_error(checker->types);
            }
            for (size_t i = 0; i < arg_count; ++i) {
                arg_types[i] = type_check_expr(checker, expr->as.call.arguments[i]);
            }
            bool ambiguous = false;
            constrained_callee = type_checker_resolve_constrained_method_call(
                checker, object_resolved, member_expr->as.member.member,
                member_expr->as.member.member_length, arg_types, arg_count, &ambiguous);
            if (ambiguous) {
                type_checker_add_error_fmt(
                    checker, TYPE_ERROR_ERROR, TYPE_ERR_UNDEFINED_MEMBER,
                    member_expr->location, nullptr, nullptr,
                    "Ambiguous constrained method '%.*s'",
                    (int)member_expr->as.member.member_length,
                    member_expr->as.member.member);
                return type_error(checker->types);
            }
            if (constrained_callee) {
                const_cast<ASTExpr*>(member_expr)->inferred_type = constrained_callee;
                // Constrained calls resolve the member without passing through
                // type_check_expr(member_expr). Publish the checked callee so
                // the sealed call topology retains a complete operand fact.
                publish_checked_body_fact(checker, CheckedBodyFact::Kind::Expression,
                                          member_expr, nullptr, nullptr, nullptr);
            }
        }
    }

    // Check the callee expression
    const ASTExpr* const previous_method_call_callee = checker->method_call_callee;
    if (expr->as.call.callee && expr->as.call.callee->type == EXPR_MEMBER)
        checker->method_call_callee = expr->as.call.callee;
    Type* callee_type = activity_callee != nullptr
        ? activity_callee
        : (constrained_callee ? constrained_callee
                              : type_check_expr(checker, expr->as.call.callee));
    checker->method_call_callee = previous_method_call_callee;
    Type* resolved = type_resolve(callee_type);
    const Symbol* selected_target = nullptr;
    Type* selected_signature = nullptr;
    Type* const* selected_generic_arguments = nullptr;
    size_t selected_generic_argument_count = 0;
    const TypeSubstitution* receiver_substitution = nullptr;
    Type* explicit_receiver_type = nullptr;
    const Symbol* first = nullptr;
    bool exported_module_call = false;
    if (checker->symbols && checked_call.callee &&
        checked_call.callee->type == EXPR_IDENTIFIER) {
        const auto& name = checked_call.callee->as.identifier;
        auto* lookup_name = static_cast<char*>(arena_alloc(checker->arena, name.length + 1));
        if (!lookup_name) return type_error(checker->types);
        memcpy(lookup_name, name.name, name.length);
        lookup_name[name.length] = '\0';
        first = symbol_table_lookup(checker->symbols, lookup_name);
    } else if (checked_call.callee && checked_call.callee->type == EXPR_MEMBER) {
        const auto& member = checked_call.callee->as.member;
        const auto* owner = member.object && member.object->type == EXPR_IDENTIFIER
            ? member.object->as.identifier.checked_binding : nullptr;
        exported_module_call = owner && owner->kind == SYMBOL_MODULE && owner->module;
        // Successful member checking authenticates nominal method declarations.
        // Function-valued fields have a value binding and remain indirect.
        if ((owner && owner->kind == SYMBOL_MODULE) ||
            (member.checked_binding && member.checked_binding->kind == SYMBOL_ENUM_MEMBER) ||
            (member.checked_binding && member.checked_binding->kind == SYMBOL_FUNCTION &&
             member.checked_binding->declaration &&
             member.checked_binding->declaration->type == ASTDeclType::DECL_FUNCTION))
            first = member.checked_binding;
        // Enum constructors may be parsed as member-shaped callees and their
        // provisional binding can look function-like. Resolve the canonical
        // enum member identity before call admission so typed lowering gets a
        // durable variant symbol instead of falling into indirect-call logic.
        if (member.object && member.object->type == EXPR_IDENTIFIER &&
            member.object->as.identifier.name && member.member) {
            char qualified_name[512];
            const int written = snprintf(qualified_name, sizeof(qualified_name), "%.*s::%.*s",
                static_cast<int>(member.object->as.identifier.length), member.object->as.identifier.name,
                static_cast<int>(member.member_length), member.member);
            if (written > 0 && static_cast<size_t>(written) < sizeof(qualified_name)) {
                if (const auto* enum_member = symbol_table_lookup(checker->symbols, qualified_name);
                    enum_member && enum_member->enum_variant)
                    first = enum_member;
            }
        }
    } else if (checked_call.callee && checked_call.callee->type == EXPR_SCOPE_ACCESS) {
        const auto* object = checked_call.callee->as.scope.object;
        const auto* owner = object && object->type == EXPR_IDENTIFIER
            ? object->as.identifier.checked_binding : nullptr;
        exported_module_call = owner && owner->kind == SYMBOL_MODULE && owner->module;
        first = checked_call.callee->as.scope.checked_binding;
        if (!first && checked_call.callee->as.scope.object &&
            checked_call.callee->as.scope.object->type == EXPR_IDENTIFIER &&
            checked_call.callee->as.scope.object->as.identifier.name &&
            checked_call.callee->as.scope.name) {
            char qualified_name[512];
            const int written = snprintf(qualified_name, sizeof(qualified_name), "%.*s::%.*s",
                static_cast<int>(checked_call.callee->as.scope.object->as.identifier.length),
                checked_call.callee->as.scope.object->as.identifier.name,
                static_cast<int>(checked_call.callee->as.scope.name_length),
                checked_call.callee->as.scope.name);
            if (written > 0 && static_cast<size_t>(written) < sizeof(qualified_name)) {
                if (const auto* enum_member = symbol_table_lookup(checker->symbols, qualified_name);
                    enum_member && enum_member->enum_variant)
                    first = enum_member;
            }
        }
    }
    {
        if (first && first->kind == SYMBOL_FUNCTION) {
            selected_target = first;
            if (symbol_table_overload_next(first)) {
                const bool authenticated_member_method =
                    checked_call.callee->type == EXPR_MEMBER &&
                    checked_call.callee->as.member.checked_binding == first &&
                    first->declaration && first->declaration->type == ASTDeclType::DECL_FUNCTION;
                const auto candidate_visible = [&](const Symbol* candidate) {
                    if (exported_module_call)
                        return (candidate->flags & SYMBOL_FLAG_EXPORTED) != 0;
                    return authenticated_member_method ||
                        symbol_table_symbol_visible(checker->symbols, candidate);
                };
                size_t candidate_count = 0;
                for (const Symbol* candidate = first; candidate;
                     candidate = symbol_table_overload_next(candidate))
                    if (candidate_visible(candidate)) ++candidate_count;
                auto* candidates = static_cast<CallCandidateResult*>(arena_alloc(checker->arena,
                    candidate_count * sizeof(CallCandidateResult)));
                auto* targets = static_cast<const Symbol**>(arena_alloc(checker->arena,
                    candidate_count * sizeof(Symbol*)));
                const bool overload_has_implicit_receiver = activity_callee == nullptr &&
                    type_checker_call_has_implicit_receiver(checker, expr, nullptr);
                const size_t candidate_argument_count = checked_call.arg_count +
                    (overload_has_implicit_receiver ? 1 : 0);
                auto* arguments = candidate_argument_count
                    ? static_cast<CallCandidateArgument*>(arena_alloc(
                          checker->arena, candidate_argument_count * sizeof(CallCandidateArgument)))
                    : nullptr;
                auto* explicit_types = checked_call.type_arg_count ? static_cast<Type**>(
                    arena_alloc(checker->arena, checked_call.type_arg_count * sizeof(Type*))) : nullptr;
                if (!candidates || !targets || (candidate_argument_count && !arguments) ||
                    (checked_call.type_arg_count && !explicit_types)) return type_error(checker->types);
                const size_t candidate_argument_offset = overload_has_implicit_receiver ? 1 : 0;
                if (overload_has_implicit_receiver) {
                    arguments[0] = {};
                    arguments[0].type = type_function_param(first->type, 0);
                }
                for (size_t i = 0; i < checked_call.arg_count; ++i) {
                    if (!collect_candidate_argument(
                            checker, checked_call.arguments[i],
                            &arguments[i + candidate_argument_offset]))
                        return type_error(checker->types);
                }
                for (size_t i = 0; i < checked_call.type_arg_count; ++i)
                    explicit_types[i] = type_checker_resolve_type_expr(checker, checked_call.type_args[i]);
                size_t index = 0;
                for (const Symbol* candidate = first; candidate;
                     candidate = symbol_table_overload_next(candidate)) {
                    if (!candidate_visible(candidate)) continue;
                    targets[index] = candidate;
                    candidates[index++] = probe_call_candidate(checker, candidate->type,
                        {arguments, candidate_argument_count},
                        {explicit_types, checked_call.type_arg_count});
                }
                const auto selection = select_call_candidate({candidates, candidate_count});
                if (selection.status != CallSelectionStatus::Selected) {
                    const char* message = selection.status == CallSelectionStatus::Ambiguous
                        ? "Ambiguous function overload" : selection.status == CallSelectionStatus::NeedsContext
                        ? "Function overload requires additional type context"
                        : selection.status == CallSelectionStatus::AllocationFailure
                        ? "Cannot allocate overload inference types" : "No matching function overload";
                    type_checker_add_error(checker, TYPE_ERROR_ERROR, TYPE_ERR_ARGUMENT_TYPE,
                        message, expr->location, nullptr, nullptr);
                    return type_error(checker->types);
                }
                selected_target = targets[selection.index];
                if (!type_checker_complete_function_result(checker, selected_target, expr->location, true))
                    return type_error(checker->types);
                candidates[selection.index] = probe_call_candidate(checker, selected_target->type,
                    {arguments, candidate_argument_count},
                    {explicit_types, checked_call.type_arg_count});
                if (candidates[selection.index].status != CallCandidateStatus::Applicable) {
                    type_checker_add_error(checker, TYPE_ERROR_ERROR, TYPE_ERR_ARGUMENT_TYPE,
                        "Selected overload signature is invalid after result completion",
                        expr->location, nullptr, nullptr);
                    return type_error(checker->types);
                }
                selected_signature = candidates[selection.index].signature;
                selected_generic_arguments = candidates[selection.index].generic_arguments;
                selected_generic_argument_count = candidates[selection.index].generic_argument_count;
                resolved = selected_signature;
                checked_call.callee->inferred_type = resolved;
                if (checked_call.callee->type == EXPR_IDENTIFIER)
                    checked_call.callee->as.identifier.checked_binding = selected_target;
                else if (checked_call.callee->type == EXPR_SCOPE_ACCESS)
                    checked_call.callee->as.scope.checked_binding = selected_target;
                else
                    checked_call.callee->as.member.checked_binding = selected_target;
            }
        } else if (first && first->enum_variant &&
                   (first->kind == SYMBOL_ENUM_MEMBER || first->enum_decl)) {
            // Enum constructors are callable through the synthesized function type
            // attached to the variant, but their semantic owner is the enum-member
            // symbol itself. Preserve that owner for checked-call publication so the
            // typed CFG can admit construction without treating it as an untyped
            // indirect call.
            selected_target = first;
            if (checked_call.callee->type == EXPR_SCOPE_ACCESS)
                checked_call.callee->as.scope.checked_binding = selected_target;
            else if (checked_call.callee->type == EXPR_MEMBER)
                checked_call.callee->as.member.checked_binding = selected_target;
        }
    }
    Type* specialized_builtin_return = type_checker_specialize_builtin_call_return(checker, expr);
    Type* receiver_type = nullptr;
    bool has_implicit_receiver = false;
    if (constrained_callee && expr->as.call.callee &&
        expr->as.call.callee->type == EXPR_MEMBER) {
        receiver_type = type_check_expr(
            checker, expr->as.call.callee->as.member.object);
        has_implicit_receiver = receiver_type != nullptr;
    } else {
        has_implicit_receiver = activity_callee == nullptr &&
            type_checker_call_has_implicit_receiver(checker, expr, &receiver_type);
    }
    size_t const param_offset = has_implicit_receiver ? 1 : 0;

    Type* enum_constructor_return = nullptr;
    TypeSubstitution const* enum_constructor_substitution = nullptr;
    Type** enum_constructor_context_args = nullptr;
    size_t enum_constructor_context_arg_count = 0;
    std::span<const TypeParam> enum_constructor_context_params;
    bool enum_constructor_payload_invalid = false;

    // Resolve the applied owner of an enum constructor from its concrete payload arguments. This
    // is needed before ordinary function generic inference because enum constructors are symbols
    // synthesized from the enum declaration, not source-level generic functions.
    if (expr->as.call.callee && expr->as.call.callee->type == EXPR_SCOPE_ACCESS &&
        expr->as.call.callee->as.scope.object &&
        expr->as.call.callee->as.scope.object->type == EXPR_IDENTIFIER) {
        const ASTIdentifier* owner_ident =
            &expr->as.call.callee->as.scope.object->as.identifier;
        char owner_name[256];
        size_t const owner_length = owner_ident->length < sizeof(owner_name) - 1
                                        ? owner_ident->length
                                        : sizeof(owner_name) - 1;
        memcpy(owner_name, owner_ident->name, owner_length);
        owner_name[owner_length] = '\0';
        char variant_name[512];
        int const written = snprintf(variant_name, sizeof(variant_name), "%s::%.*s", owner_name,
                                     (int)expr->as.call.callee->as.scope.name_length,
                                     expr->as.call.callee->as.scope.name);
        Symbol const* owner_symbol = symbol_table_lookup(checker->symbols, owner_name);
        Symbol const* variant_symbol = written > 0 && (size_t)written < sizeof(variant_name)
                                           ? symbol_table_lookup(checker->symbols, variant_name)
                                           : nullptr;
        const auto owner_type_params =
            owner_symbol && owner_symbol->type &&
                    vj::TypeView(owner_symbol->type).kind() == vj::TypeKindEnum::Struct
                ? vj::TypeView(owner_symbol->type).struct_type_parameters()
                : std::span<const TypeParam>{};
        if (owner_symbol && owner_symbol->kind == SYMBOL_ENUM && !owner_type_params.empty() &&
            (vj::TypeView(owner_symbol->type).flags() & TYPE_FLAG_GENERIC) && variant_symbol &&
            variant_symbol->enum_variant) {
            const ASTEnumDecl* enum_decl = variant_symbol->enum_decl;
            const ASTEnumVariant* variant = variant_symbol->enum_variant;
            size_t const enum_param_count = owner_type_params.size();
            Type** enum_args = static_cast<Type**>(
                arena_alloc(checker->arena, enum_param_count * sizeof(Type*)));
            bool complete = enum_args != nullptr;
            Type* resolved_expected = expected_type ? type_resolve(expected_type) : nullptr;
            std::span<const Type* const> expected_args;
            std::string_view expected_type_name;
            if (resolved_expected) {
                vj::TypeView const expected_view(resolved_expected);
                if (expected_view.kind() == vj::TypeKindEnum::Struct) {
                    expected_args = expected_view.struct_applied_arguments();
                    expected_type_name = expected_view.name();
                }
            }
            std::string_view const owner_type_name = vj::TypeView(owner_symbol->type).name();
            bool expected_args_concrete = expected_args.size() == enum_param_count;
            for (Type const* expected_arg : expected_args) {
                if (!expected_arg || type_has_unresolved_vars(expected_arg)) {
                    expected_args_concrete = false;
                    break;
                }
            }
            bool const expected_matches_owner =
                resolved_expected && !expected_type_name.empty() &&
                owner_type_name == expected_type_name &&
                expected_args_concrete;
            if (expected_matches_owner) {
                for (size_t i = 0; i < enum_param_count; ++i) {
                    enum_args[i] = const_cast<Type*>(expected_args[i]);
                    if (!enum_args[i]) complete = false;
                }
                if (complete) {
                    enum_constructor_context_args = enum_args;
                    enum_constructor_context_arg_count = enum_param_count;
                    enum_constructor_context_params = owner_type_params;

                    for (size_t payload = 0; payload < expr->as.call.arg_count; ++payload) {
                        ASTTypeExpr const* declared_payload =
                            variant->is_struct_variant
                                ? (payload < variant->field_count
                                       ? variant->fields[payload].type_expr
                                       : nullptr)
                                : (payload < variant->tuple_type_count
                                       ? variant->tuple_types[payload]
                                       : nullptr);
                        Type* actual_payload = type_check_expr(
                            checker, expr->as.call.arguments[payload]);
                        Type* expected_payload = declared_payload
                                                      ? type_checker_resolve_enum_pattern_payload_type(
                                                            checker, declared_payload, enum_decl,
                                                            nullptr, resolved_expected)
                                                      : nullptr;
                        if (!expected_payload || !actual_payload ||
                            !type_compatible(expected_payload, actual_payload)) {
                            enum_constructor_payload_invalid = true;
                            type_checker_add_error_fmt(
                                checker, TYPE_ERROR_ERROR, TYPE_ERR_ARGUMENT_TYPE,
                                expr->as.call.arguments[payload]->location,
                                expected_payload, actual_payload,
                                "Enum constructor payload type mismatch at argument %zu",
                                payload + 1);
                        }
                    }
                }
            } else {
                for (size_t i = 0; complete && i < enum_param_count; ++i) {
                    enum_args[i] = nullptr;
                    if (variant->is_struct_variant) {
                        for (size_t field = 0; field < variant->field_count && !enum_args[i]; ++field) {
                            Type* actual = field < expr->as.call.arg_count
                                               ? type_check_expr(checker, expr->as.call.arguments[field])
                                               : nullptr;
                            type_checker_collect_enum_constructor_generic_arg(
                                checker, variant->fields[field].type_expr, actual, enum_decl,
                                enum_args, enum_param_count);
                        }
                    } else {
                        for (size_t payload = 0;
                             payload < variant->tuple_type_count && !enum_args[i]; ++payload) {
                            Type* actual = payload < expr->as.call.arg_count
                                               ? type_check_expr(checker, expr->as.call.arguments[payload])
                                               : nullptr;
                            type_checker_collect_enum_constructor_generic_arg(
                                checker, variant->tuple_types[payload], actual, enum_decl,
                                enum_args, enum_param_count);
                        }
                    }
                    if (!enum_args[i]) complete = false;
                }
            }
            if (complete && enum_decl) {
                enum_constructor_return = type_checker_instantiate(
                    checker, owner_symbol->type, enum_args, enum_param_count);
                const char** names = static_cast<const char**>(
                    arena_alloc(checker->arena, enum_param_count * sizeof(const char*)));
                size_t* lengths = static_cast<size_t*>(
                    arena_alloc(checker->arena, enum_param_count * sizeof(size_t)));
                if (names && lengths) {
                    for (size_t i = 0; i < enum_param_count; ++i) {
                        names[i] = enum_decl->type_params[i].name;
                        lengths[i] = enum_decl->type_params[i].name_length;
                    }
                    enum_constructor_substitution = type_substitution_create(
                        checker->types, names, lengths, enum_args, enum_param_count);
                }
            }
        }
    }
    if (enum_constructor_payload_invalid) {
        return type_error(checker->types);
    }

    if (resolved && (vj::TypeView(resolved).kind() == vj::TypeKindEnum::Any ||
                     vj::TypeView(resolved).kind() == vj::TypeKindEnum::Object ||
                     vj::TypeView(resolved).kind() == vj::TypeKindEnum::Unknown)) {
        for (size_t i = 0; i < expr->as.call.arg_count; i++) {
            type_check_expr(checker, expr->as.call.arguments[i]);
        }
        if (vj::TypeView(resolved).kind() == vj::TypeKindEnum::Any) {
            // Preserve source order until the boxed callable supplies its signature.
            checked_call.checked_arguments = checked_call.arguments;
            checked_call.checked_argument_count = checked_call.arg_count;
        }
        return type_any(checker->types);
    }

    // Must be a function type
    if (!resolved || !type_is_function(resolved)) {
        type_checker_add_error(checker, TYPE_ERROR_ERROR, TYPE_ERR_NOT_CALLABLE,
                               "Expression is not callable", expr->location, nullptr, callee_type);
        return type_error(checker->types);
    }
    if (expr->as.call.type_arg_count > 0 &&
        (vj::TypeView(resolved).flags() & TYPE_FLAG_GENERIC) == 0) {
        type_checker_add_error_fmt(
            checker, TYPE_ERROR_ERROR, TYPE_ERR_ARGUMENT_TYPE, expr->location, nullptr,
            resolved, "Explicit type arguments require a generic function");
        return type_error(checker->types);
    }
    if (has_implicit_receiver) {
        Type* declared_receiver = type_function_param(resolved, 0);
        if (!type_checker_receiver_compatible(declared_receiver, receiver_type)) {
            type_checker_add_error(checker, TYPE_ERROR_ERROR, TYPE_ERR_ARGUMENT_TYPE,
                                   "Method receiver type does not match its owner struct",
                                   expr->as.call.callee->location, declared_receiver,
                                   receiver_type);
            return type_error(checker->types);
        }
        resolved = type_checker_specialize_receiver_method(checker, resolved, declared_receiver,
                                                           receiver_type, &receiver_substitution);
        if (!resolved || !type_is_function(resolved)) return type_error(checker->types);
    }

    // Qualified method calls supply the receiver as their first ordinary
    // operand. Its impl variables still need specialization before inferring
    // the method's own parameters, just as for member-call syntax.
    if (!has_implicit_receiver && selected_target && checked_call.arg_count &&
        type_function_param_count(resolved)) {
        const auto* definition = type_checker_decl_as_function(selected_target->declaration);
        const auto* owner = generic_function_owner(checker, selected_target, definition);
        const auto* record = owner && definition ? owner->function(definition) : nullptr;
        if (record && record->enclosing_declaration) {
            Type* explicit_receiver = type_check_expr(checker, checked_call.arguments[0]);
            explicit_receiver_type = explicit_receiver;
            Type* declared_receiver = type_function_param(resolved, 0);
            if (!type_checker_receiver_compatible(declared_receiver, explicit_receiver)) {
                type_checker_add_error(checker, TYPE_ERROR_ERROR, TYPE_ERR_ARGUMENT_TYPE,
                    "Method receiver type does not match its owner struct", expr->location,
                    declared_receiver, explicit_receiver);
                return type_error(checker->types);
            }
            resolved = type_checker_specialize_receiver_method(checker, resolved, declared_receiver,
                explicit_receiver, &receiver_substitution);
            if (!resolved || !type_is_function(resolved)) return type_error(checker->types);
        }
    }
    // If the function is generic, infer type arguments from actual argument types
    Type* inferred_return_type = nullptr;
    if (vj::TypeView(resolved).flags() & TYPE_FLAG_GENERIC) {
        auto const* resolved_function = vj::TypeView(resolved).as_function();
        if (!resolved_function) {
            return type_error(checker->types);
        }
        // Type-check arguments first to bind generic variables in both scalar and compound types.
        size_t const actual_args = expr->as.call.arg_count;
        Type** arg_types = nullptr;
        if (actual_args > 0) {
            arg_types =
                static_cast<Type**>(arena_alloc(checker->arena, actual_args * sizeof(Type*)));
            if (!arg_types) {
                return type_error(checker->types);
            }
            for (size_t i = 0; i < actual_args; i++) {
                Type* expected_param = nullptr;
                if (i + param_offset < type_function_param_count(resolved)) {
                    expected_param = type_function_param(resolved, i + param_offset);
                }
                if (i == 0 && explicit_receiver_type) {
                    arg_types[i] = retain_expected_expression_type(checker, expr->as.call.arguments[i],
                        explicit_receiver_type, expected_param, ExpectedConversionOwner::Expression);
                    continue;
                }
                const ASTExpr* argument = expr->as.call.arguments[i];
                while (argument && argument->type == EXPR_GROUPING) argument = argument->as.grouping.expr;
                // Synthesize noncontextual arguments before generic binding.
                // A rigid declaration variable is not a concrete literal context.
                // Lambdas retain signature context for their implicit parameters.
                const bool contextual_callable = argument && argument->type == EXPR_LAMBDA;
                arg_types[i] = expected_param && (contextual_callable || !type_has_unresolved_vars(expected_param))
                                   ? type_check_expr_with_expected(
                                         checker, expr->as.call.arguments[i], expected_param)
                                   : type_check_expr(checker, expr->as.call.arguments[i]);
            }
        }

#define MAX_GENERIC_CALL_BINDINGS 32
        GenericCallBinding bindings[MAX_GENERIC_CALL_BINDINGS];
        memset(bindings, 0, sizeof(bindings));
        size_t binding_count = 0;
        if (resolved_function->type_param_count > MAX_GENERIC_CALL_BINDINGS ||
            (selected_generic_argument_count && selected_generic_argument_count != resolved_function->type_param_count)) {
            type_checker_add_error(checker, TYPE_ERROR_ERROR, TYPE_ERR_ARGUMENT_TYPE,
                "Generic call parameter environment exceeds checking limits or differs from its selected candidate",
                expr->location, nullptr, nullptr);
            return type_error(checker->types);
        }
        if (selected_generic_argument_count) {
            for (size_t index = 0; index < selected_generic_argument_count; ++index) {
                const auto& parameter = resolved_function->type_params[index];
                bindings[binding_count++] = {parameter.name, parameter.name_length, selected_generic_arguments[index], true};
            }
        }
        // Enum constructors inherit their generic parameters from the owning
        // enum. When the call has an expected applied enum type, seed those
        // owner bindings before completing the synthesized constructor
        // signature. Payload inference alone cannot complete unused variant
        // parameters (for example Result::Err(value) leaves T unresolved).
        if (enum_constructor_context_args && !selected_generic_argument_count) {
            for (size_t enum_index = 0;
                 enum_index < enum_constructor_context_arg_count &&
                 enum_index < enum_constructor_context_params.size();
                 ++enum_index) {
                TypeParam const& enum_parameter = enum_constructor_context_params[enum_index];
                for (size_t parameter_index = 0;
                     parameter_index < resolved_function->type_param_count;
                     ++parameter_index) {
                    if (parameter_index < expr->as.call.type_arg_count) continue;
                    TypeParam const& function_parameter =
                        resolved_function->type_params[parameter_index];
                    if (enum_parameter.name_length != function_parameter.name_length ||
                        strncmp(enum_parameter.name, function_parameter.name,
                                enum_parameter.name_length) != 0) {
                        continue;
                    }
                    bindings[binding_count++] = {
                        function_parameter.name, function_parameter.name_length,
                        enum_constructor_context_args[enum_index], true};
                    break;
                }
            }
        }
        if (expr->as.call.type_arg_count > resolved_function->type_param_count) {
            type_checker_add_error_fmt(
                checker, TYPE_ERROR_ERROR, TYPE_ERR_ARGUMENT_COUNT, expr->location, nullptr,
                nullptr, "Expected at most %zu explicit type arguments, got %zu",
                resolved_function->type_param_count, expr->as.call.type_arg_count);
            return type_error(checker->types);
        }
        for (size_t i = 0; !selected_generic_argument_count && i < expr->as.call.type_arg_count; ++i) {
            Type* explicit_type = type_checker_resolve_type_expr(
                checker, expr->as.call.type_args[i]);
            if (!explicit_type || type_is_error(explicit_type)) {
                return type_error(checker->types);
            }
            TypeParam const* param = &resolved_function->type_params[i];
            bindings[binding_count++] = {param->name, param->name_length, explicit_type, true};
        }
        size_t const visible_param_count = type_function_param_count(resolved) >= param_offset
                                               ? type_function_param_count(resolved) - param_offset
                                               : 0;
        size_t const bind_count =
            actual_args < visible_param_count ? actual_args : visible_param_count;
        for (size_t i = 0; i < bind_count; ++i) {
            // Explicit type arguments own their corresponding bindings. Do
            // not re-infer them from nullable/null actual arguments.
            if (selected_generic_argument_count || i < expr->as.call.type_arg_count) continue;
            if (!type_checker_bind_generic_call_type(
                    checker, type_function_param(resolved, i + param_offset), arg_types[i], bindings,
                    &binding_count, MAX_GENERIC_CALL_BINDINGS)) {
                type_checker_add_error(checker, TYPE_ERROR_ERROR, TYPE_ERR_ARGUMENT_TYPE,
                                       "Conflicting generic type arguments", expr->location,
                                       type_function_param(resolved, i + param_offset), arg_types[i]);
                return type_error(checker->types);
            }
        }

        const auto completion = complete_generic_call(checker, *resolved_function,
                                                       {bindings, binding_count});
        if (completion.status == GenericCallCompletionStatus::ConstraintFailure) {
            const auto& parameter = resolved_function->type_params[completion.parameter_index];
            char type_name[128] = {};
            char constraint_name[128] = {};
            type_to_string(completion.arguments[completion.parameter_index], type_name, sizeof(type_name));
            type_to_string(completion.constraint, constraint_name, sizeof(constraint_name));
            type_checker_add_error_fmt(checker, TYPE_ERROR_ERROR, TYPE_ERR_ARGUMENT_TYPE,
                expr->location, completion.constraint, completion.arguments[completion.parameter_index],
                "Generic type '%s' does not satisfy constraint '%s' for parameter '%.*s'",
                type_name, constraint_name, (int)parameter.name_length, parameter.name);
            return type_error(checker->types);
        }
        if (completion.status != GenericCallCompletionStatus::Complete) {
            const auto& parameter = resolved_function->type_params[completion.parameter_index];
            type_checker_add_error_fmt(checker, TYPE_ERROR_ERROR, TYPE_ERR_ARGUMENT_TYPE,
                expr->location, nullptr, nullptr,
                "Cannot complete generic argument '%.*s' (missing context, invalid default or declaration ownership)",
                (int)parameter.name_length, parameter.name);
            return type_error(checker->types);
        }
        Type** ordered_arguments = completion.arguments;
        const TypeSubstitution* substitution = completion.substitution;
        Type* instantiated_signature = substitution ? type_substitute(checker->types, resolved, substitution) : resolved;
        if (!instantiated_signature || !type_is_function(instantiated_signature)) return type_error(checker->types);
        inferred_return_type = type_function_return(instantiated_signature);
        if (enum_constructor_return) {
            inferred_return_type = enum_constructor_return;
        }

        // Enum constructors are generic through their enum owner rather than through a
        // standalone source-level function declaration. Rebuild the applied owner type from the
        // inferred constructor bindings so `GenericSignal::Value(7)` has the concrete return type
        // `GenericSignal<int>`, including applied arguments used by later pattern narrowing.
        if (expr->as.call.callee &&
            expr->as.call.callee->type == EXPR_SCOPE_ACCESS &&
            expr->as.call.callee->as.scope.object &&
            expr->as.call.callee->as.scope.object->type == EXPR_IDENTIFIER) {
            const ASTIdentifier* owner_ident =
                &expr->as.call.callee->as.scope.object->as.identifier;
            char variant_name[512];
            int const written =
                snprintf(variant_name, sizeof(variant_name), "%.*s::%.*s", (int)owner_ident->length,
                         owner_ident->name, (int)expr->as.call.callee->as.scope.name_length,
                         expr->as.call.callee->as.scope.name);
            Symbol const* variant_symbol = written > 0 && (size_t)written < sizeof(variant_name)
                                               ? symbol_table_lookup(checker->symbols, variant_name)
                                               : nullptr;
            char owner_name[256];
            size_t const owner_length = owner_ident->length < sizeof(owner_name) - 1
                                            ? owner_ident->length
                                            : sizeof(owner_name) - 1;
            memcpy(owner_name, owner_ident->name, owner_length);
            owner_name[owner_length] = '\0';
            Symbol const* owner_symbol =
                variant_symbol && variant_symbol->kind == SYMBOL_ENUM_MEMBER
                    ? symbol_table_lookup(checker->symbols, owner_name)
                    : nullptr;
            if (owner_symbol && owner_symbol->kind == SYMBOL_ENUM && owner_symbol->type &&
                vj::TypeView(owner_symbol->type).kind() == vj::TypeKindEnum::Struct &&
                (vj::TypeView(owner_symbol->type).flags() & TYPE_FLAG_GENERIC)) {
                auto const enum_type_params =
                    vj::TypeView(owner_symbol->type).struct_type_parameters();
                size_t const enum_param_count = enum_type_params.size();
                Type** enum_args = static_cast<Type**>(
                    arena_alloc(checker->arena, enum_param_count * sizeof(Type*)));
                bool complete = enum_args != nullptr;
                for (size_t i = 0; complete && i < enum_param_count; ++i) {
                    enum_args[i] = i < resolved_function->type_param_count
                        ? ordered_arguments[i] : nullptr;
                    if (!enum_args[i]) complete = false;
                }
                if (complete) {
                    Type* instantiated = type_checker_instantiate(
                        checker, owner_symbol->type, enum_args, enum_param_count);
                    if (instantiated && !type_is_error(instantiated)) {
                        inferred_return_type = instantiated;
                    }
                }
            }
        }
#undef MAX_GENERIC_CALL_BINDINGS

        // Argument count/type checking still needed
        // (fall through to normal checking below, but skip re-checking arg types
        //  since we already did it above)
        size_t const expected_params = visible_param_count;
        bool const is_variadic = type_function_is_variadic(resolved);

        if (is_variadic) {
            size_t const total_min_arity = type_function_min_arity(resolved);
            size_t const min_required =
                total_min_arity >= param_offset ? total_min_arity - param_offset : 0;
            if (actual_args < min_required) {
                type_checker_add_error_fmt(
                    checker, TYPE_ERROR_ERROR, TYPE_ERR_ARGUMENT_COUNT, expr->location, nullptr,
                    nullptr, "Expected at least %zu arguments, got %zu", min_required, actual_args);
                return type_error(checker->types);
            }
        } else {
            size_t const total_min_arity = type_function_min_arity(resolved);
            size_t const min_required =
                total_min_arity >= param_offset ? total_min_arity - param_offset : 0;
            if (actual_args < min_required || actual_args > expected_params) {
                type_checker_add_error_fmt(
                    checker, TYPE_ERROR_ERROR, TYPE_ERR_ARGUMENT_COUNT, expr->location, nullptr,
                    nullptr, "Expected between %zu and %zu arguments, got %zu", min_required,
                    expected_params, actual_args);
                return type_error(checker->types);
            }
        }

        size_t const generic_check_count =
            is_variadic && expected_params > 0 ? expected_params - 1 : expected_params;
        for (size_t i = 0; i < generic_check_count && i < actual_args; ++i) {
            Type* expected = type_function_param(resolved, i + param_offset);
            if (enum_constructor_context_args && expected) {
                Type* resolved_expected = type_resolve(expected);
                const char* expected_name = resolved_expected
                                                ? vj::TypeView(resolved_expected).var_name()
                                                : nullptr;
                if (expected_name) {
                    size_t expected_name_length = strlen(expected_name);
                    if (expected_name[0] == '$' && expected_name_length > 1) {
                        expected_name++;
                        expected_name_length--;
                    }
                    for (size_t enum_index = 0;
                         enum_index < enum_constructor_context_arg_count &&
                         enum_index < enum_constructor_context_params.size();
                         ++enum_index) {
                        TypeParam const& enum_param = enum_constructor_context_params[enum_index];
                        if (enum_param.name_length == expected_name_length &&
                            strncmp(enum_param.name, expected_name, expected_name_length) == 0) {
                            expected = enum_constructor_context_args[enum_index];
                            break;
                        }
                    }
                }
            }
            if (expected == type_function_param(resolved, i + param_offset) && substitution) {
                expected = type_substitute(checker->types, expected, substitution);
            } else if (expected == type_function_param(resolved, i + param_offset) &&
                       enum_constructor_substitution) {
                expected = type_substitute(checker->types, expected,
                                           enum_constructor_substitution);
            }
            Type* actual = arg_types ? arg_types[i] : nullptr;
            actual = type_checker_specialize_function_argument(checker, expected, actual);
            if (!expected || !actual || !type_compatible(expected, actual)) {
                char expected_type[256] = {0};
                char actual_type[256] = {0};
                if (expected) type_to_string(expected, expected_type, sizeof(expected_type));
                if (actual) type_to_string(actual, actual_type, sizeof(actual_type));
                type_checker_add_error_fmt(
                    checker, TYPE_ERROR_ERROR, TYPE_ERR_ARGUMENT_TYPE,
                    expr->as.call.arguments[i]->location, expected, actual,
                    "Argument %zu type mismatch: expected %s, got %s (%s)", i + 1,
                    expected_type[0] ? expected_type : "?", actual_type[0] ? actual_type : "?",
                    checker->source_path ? checker->source_path : "<unknown>");
                return type_error(checker->types);
            }
            // Inference checked the source operands before binding parameters.
            // Retain the accepted use-site conversion after specialization,
            // continuing any context already supplied to a concrete argument.
            auto& argument = *const_cast<ASTExpr*>(expr->as.call.arguments[i]);
            const auto* previous_conversion = argument.checked_conversion;
            const auto* consumed = argument.checked_conversion
                ? argument.checked_conversion->target_type : actual;
            if (!type_checker_record_conversion(checker, consumed, expected,
                    ASTCheckedConversionKind::Contextual, nullptr, argument.checked_conversion)) {
                type_checker_add_error(checker, TYPE_ERROR_ERROR, TYPE_ERR_GENERIC,
                    "Unable to retain checked conversion evidence", argument.location, expected, actual);
                return type_error(checker->types);
            }
            if (argument.checked_conversion != previous_conversion)
                publish_checked_body_fact(checker, CheckedBodyFact::Kind::Expression,
                                          &argument, nullptr, nullptr);
        }

        if (checker->error_count == call_errors_before) {
            if (!publish_checked_call_arguments(checker, checked_call, param_offset,
                                                selected_target, instantiated_signature)) {
                type_checker_add_error(checker, TYPE_ERROR_ERROR, TYPE_ERR_INVALID_OPERATION,
                    "Cannot publish checked call operands", expr->location, nullptr, nullptr);
                return type_error(checker->types);
            }
            auto* published_signature = type_function(checker->types,
                instantiated_signature->as.function.param_types, instantiated_signature->as.function.param_count,
                enum_constructor_return ? enum_constructor_return : inferred_return_type,
                instantiated_signature->as.function.is_variadic);
            if (!published_signature) {
                type_checker_add_error(checker, TYPE_ERROR_ERROR, TYPE_ERR_INVALID_OPERATION,
                    "Cannot publish instantiated call signature", expr->location, nullptr, nullptr);
                checked_call.checked_arguments = nullptr;
                checked_call.checked_argument_count = 0;
                return type_error(checker->types);
            }
            type_function_set_min_arity(published_signature, instantiated_signature->as.function.min_arity);
            published_signature->flags = instantiated_signature->flags & ~static_cast<uint32_t>(TYPE_FLAG_GENERIC);
            checked_call.checked_signature = published_signature;
            checked_call.checked_receiver_parameter_count = param_offset;
            checked_call.checked_target = selected_target;
            checked_call.checked_generic_arguments = ordered_arguments;
            checked_call.checked_generic_argument_count = resolved_function->type_param_count;
            checked_call.checked_receiver_substitution = receiver_substitution;
            publish_checked_call_fact(checker, expr, selected_target, published_signature);
        }
        Type* await_result = type_checker_await_result_type(checker, expr);
        if (await_result) return await_result;
        if (specialized_builtin_return) return specialized_builtin_return;
        if (enum_constructor_return) {
            return enum_constructor_return;
        }
        if (inferred_return_type) {
            return type_resolve(inferred_return_type);
        }
        return type_resolve(type_function_return(resolved));
    }
    // Get function type info
    size_t const total_params = type_function_param_count(resolved);
    size_t const expected_params = total_params >= param_offset ? total_params - param_offset : 0;
    size_t const actual_args = expr->as.call.arg_count;
    bool const is_variadic = type_function_is_variadic(resolved);
    size_t const total_min_arity = type_function_min_arity(resolved);
    size_t const min_arity = total_min_arity >= param_offset ? total_min_arity - param_offset : 0;

    // Check argument count
    if (actual_args < min_arity) {
        type_checker_add_error_fmt(
            checker, TYPE_ERROR_ERROR, TYPE_ERR_ARGUMENT_COUNT, expr->location, nullptr,
            nullptr, "Expected at least %zu arguments, got %zu", min_arity, actual_args);
        return type_error(checker->types);
    }
    if (!is_variadic && actual_args > expected_params) {
        type_checker_add_error_fmt(
            checker, TYPE_ERROR_ERROR, TYPE_ERR_ARGUMENT_COUNT, expr->location, nullptr,
            nullptr, "Expected at most %zu arguments, got %zu", expected_params, actual_args);
        return type_error(checker->types);
    }
    // Check fixed parameters against their declared types. A variadic tail
    // still contains ordinary source expressions and must be validated even
    // when the signature has no fixed parameters.
    size_t check_count = 0;
    if (expected_params > 0) {
        check_count = is_variadic ? expected_params - 1 : expected_params;
    }
    for (size_t i = 0; i < check_count && i < actual_args; i++) {
        Type* expected = type_function_param(resolved, i + param_offset);
        // An unknown parameter type removes the compatibility constraint,
        // not recursive validation of the argument expression.
        if (!expected) {
            (void)type_check_expr(checker, expr->as.call.arguments[i]);
            continue;
        }

        const ASTExpr* argument = expr->as.call.arguments[i];
        Type const* actual = i == 0 && explicit_receiver_type
            ? retain_expected_expression_type(checker, argument, explicit_receiver_type, expected,
                ExpectedConversionOwner::Expression)
            : type_check_expr_with_expected(checker, argument, expected);

        if (!type_compatible(expected, actual)) {
            type_checker_debug_mismatch("arg", expected, actual,
                                        expr->as.call.arguments[i]->location);
            char expected_type[256] = {0};
            char actual_type[256] = {0};
            type_to_string(expected, expected_type, sizeof(expected_type));
            type_to_string(actual, actual_type, sizeof(actual_type));
            type_checker_add_error_fmt(
                checker, TYPE_ERROR_ERROR, TYPE_ERR_ARGUMENT_TYPE,
                expr->as.call.arguments[i]->location, expected, actual,
                "Argument %zu type mismatch: expected %s, got %s (%s)", i + 1, expected_type,
                actual_type, checker->source_path ? checker->source_path : "<unknown>");
        }
    }
    for (size_t i = check_count; i < actual_args; ++i) {
        (void)type_check_expr(checker, expr->as.call.arguments[i]);
    }
    if (checker->error_count == call_errors_before) {
        if (!publish_checked_call_arguments(checker, checked_call, param_offset,
                                            selected_target, resolved)) {
            type_checker_add_error(checker, TYPE_ERROR_ERROR, TYPE_ERR_INVALID_OPERATION,
                "Cannot publish checked call operands", expr->location, nullptr, nullptr);
            return type_error(checker->types);
        }
        checked_call.checked_signature = resolved;
        checked_call.checked_receiver_parameter_count = param_offset;
        checked_call.checked_target = selected_target;
        checked_call.checked_receiver_substitution = receiver_substitution;
        publish_checked_call_fact(checker, expr, selected_target, checked_call.checked_signature);
    }

    Type* await_result = type_checker_await_result_type(checker, expr);
    if (await_result) return await_result;
    if (specialized_builtin_return) return specialized_builtin_return;
    if (enum_constructor_return) {
        return enum_constructor_return;
    }
    return type_resolve(type_function_return(resolved));
}

Type* type_check_call(TypeChecker* checker, const ASTExpr* expr) {
    return type_check_call_with_expected(checker, expr, nullptr);
}

// ============================================================================
// Index Expression Type Checking
// ============================================================================

Type* type_check_index(TypeChecker* checker, const ASTExpr* expr) {
    if (!checker || !expr) {
        return checker ? type_error(checker->types) : nullptr;
    }
    if (expr->type != EXPR_INDEX) {
        return type_error(checker->types);
    }

    const char* narrowed_path = nullptr;
    size_t narrowed_path_len = 0;
    if (type_guard_build_expression_path(checker->arena, expr, &narrowed_path,
                                         &narrowed_path_len)) {
        Type* narrowed = type_guard_lookup_narrowed(&checker->guard_context, narrowed_path,
                                                    narrowed_path_len);
        if (narrowed) return narrowed;
    }

    Type* arr_type = type_check_expr(checker, expr->as.index.array);
    Type* idx_type = type_check_expr(checker, expr->as.index.index);
    Type const* resolved = type_resolve(arr_type);

    // Dynamic `object` index uses the JSON runtime representation.
    // Bare `any` must be narrowed first.
    if (resolved && vj::TypeView(resolved).kind() == vj::TypeKindEnum::Object) {
        Type const* resolved_index = type_resolve(idx_type);
        if (!resolved_index ||
            (vj::TypeView(resolved_index).kind() != vj::TypeKindEnum::String &&
             vj::TypeView(resolved_index).kind() != vj::TypeKindEnum::Int)) {
            type_checker_add_error(
                checker, TYPE_ERROR_ERROR, TYPE_ERR_TYPE_MISMATCH,
                "Dynamic index must be a string key or integer index",
                expr->as.index.index->location, nullptr, idx_type);
            return type_error(checker->types);
        }
        return type_unknown(checker->types);
    }
    if (resolved && vj::TypeView(resolved).kind() == vj::TypeKindEnum::Unknown) {
        Type const* resolved_index = type_resolve(idx_type);
        if (!resolved_index ||
            (vj::TypeView(resolved_index).kind() != vj::TypeKindEnum::String &&
             vj::TypeView(resolved_index).kind() != vj::TypeKindEnum::Int)) {
            type_checker_add_error(
                checker, TYPE_ERROR_ERROR, TYPE_ERR_TYPE_MISMATCH,
                "Dynamic index must be a string key or integer index",
                expr->as.index.index->location, nullptr, idx_type);
            return type_error(checker->types);
        }
        return type_unknown(checker->types);
    }
    if (resolved && vj::TypeView(resolved).kind() == vj::TypeKindEnum::Any) {
        type_checker_add_error(
            checker, TYPE_ERROR_ERROR, TYPE_ERR_INVALID_OPERATION,
            "index access on any requires narrowing to object (use `value as object` or asObject)",
            expr->location, nullptr, arr_type);
        return type_error(checker->types);
    }

    if (resolved && vj::TypeView(resolved).as_struct()) {
        // The receiver is the third argument; the index is the fourth.
        Type* overload_result = lookup_operator_overload( // NOLINT(readability-suspicious-call-argument)
            checker, ASTTokenKind::LBRACKET, resolved, idx_type);
        if (overload_result) return overload_result;
    }

    // Check indexable
    if (!resolved || (!type_is_array(resolved) &&
                      vj::TypeView(resolved).kind() != vj::TypeKindEnum::String)) {
        type_checker_add_error(checker, TYPE_ERROR_ERROR, TYPE_ERR_NOT_INDEXABLE,
                               "Expression is not indexable", expr->location, nullptr, arr_type);
        return type_error(checker->types);
    }

    // Index must be integer
    if (vj::TypeView(type_resolve(idx_type)).kind() != vj::TypeKindEnum::Int) {
        type_checker_add_error(checker, TYPE_ERROR_ERROR, TYPE_ERR_TYPE_MISMATCH,
                               "Array index must be integer", expr->as.index.index->location,
                               type_int(checker->types), idx_type);
    }

    // Constant tuple positions retain their exact element type. Dynamic array
    // indexing continues to use the homogeneous element type below.
    Type* element_type = type_array_element(resolved);
    if (!element_type ||
        vj::TypeView(type_resolve(element_type)).kind() != vj::TypeKindEnum::Any) {
        const ASTExpr* constant_value =
            type_checker_resolve_constant_index_value(checker, expr, 0);
        if (constant_value && constant_value != expr && constant_value->inferred_type) {
            // This is the already checked tuple initializer's value type, not a
            // new evaluation in the index use site's guard/context.
            return const_cast<Type*>(constant_value->checked_conversion
                ? constant_value->checked_conversion->target_type : constant_value->inferred_type);
        }
    }

    // For string indexing, return string (character)
    if (vj::TypeView(resolved).kind() == vj::TypeKindEnum::String) {
        return type_string(checker->types);
    }

    // Get element type
    return element_type ? element_type : type_error(checker->types);
}

// ============================================================================
// Member Access Type Checking
// ============================================================================

static void type_checker_collect_inherited_interface_method(
    TypeChecker* checker, const Type* interface_type, const char* member, size_t member_len,
    const Type** visited, size_t visited_count, Type** found, bool* ambiguous) {
    if (!checker || !interface_type ||
        vj::TypeView(interface_type).kind() != vj::TypeKindEnum::Interface || !member) {
        return;
    }
    if (visited_count >= 64) return;
    for (size_t i = 0; i < visited_count; ++i) {
        if (visited[i] == interface_type) return;
    }
    visited[visited_count++] = interface_type;

    for (const Type* base_value : vj::TypeView(interface_type).interface_bases()) {
        Type* base = type_resolve(const_cast<Type*>(base_value));
        if (!base || vj::TypeView(base).kind() != vj::TypeKindEnum::Interface) continue;
        for (const TypeInterfaceMethod& method_value : vj::TypeView(base).interface_methods()) {
            const TypeInterfaceMethod* method = &method_value;
            if (method->name_length == member_len &&
                strncmp(method->name, member, member_len) == 0) {
                Type* candidate = type_function(checker->types, method->param_types,
                                                method->param_count, method->return_type, false);
                if (!*found) {
                    *found = candidate;
                } else {
                    char found_text[512];
                    char candidate_text[512];
                    type_to_string(*found, found_text, sizeof(found_text));
                    type_to_string(candidate, candidate_text, sizeof(candidate_text));
                    if (strcmp(found_text, candidate_text) != 0) *ambiguous = true;
                }
            }
        }
        type_checker_collect_inherited_interface_method(
            checker, base, member, member_len, visited, visited_count, found, ambiguous);
    }
}

static Type* type_checker_substitute_struct_field_type(TypeChecker* checker, Type* struct_type,
                                                       Type* field_type) {
    if (!checker || !struct_type || !field_type || !vj::TypeView(struct_type).as_struct()) {
        return field_type;
    }
    auto const* struct_data = vj::TypeView(struct_type).as_struct();
    if (struct_data->type_param_count > 0 && struct_data->applied_arg_count > 0 &&
        struct_data->type_params && struct_data->applied_args) {
        size_t const count = struct_data->type_param_count;
        const char** names =
            static_cast<const char**>(arena_alloc(checker->arena, count * sizeof(const char*)));
        size_t* lengths =
            static_cast<size_t*>(arena_alloc(checker->arena, count * sizeof(size_t)));
        Type** args =
            static_cast<Type**>(arena_alloc(checker->arena, count * sizeof(Type*)));
        if (names && lengths && args) {
            for (size_t i = 0; i < count; ++i) {
                names[i] = struct_data->type_params[i].name;
                lengths[i] = struct_data->type_params[i].name_length;
                args[i] = i < struct_data->applied_arg_count
                              ? struct_data->applied_args[i]
                              : struct_data->type_params[i].default_type;
            }
            TypeSubstitution const* substitution =
                type_substitution_create(checker->types, names, lengths, args, count);
            if (substitution) {
                field_type = type_substitute(checker->types, field_type, substitution);
            }
        }
    }
    return field_type ? type_resolve(field_type) : nullptr;
}

// Union receivers expose only fields present on every variant (LSP common-field
// intersection). Agreeing field types collapse; disagreeing types form a field
// union. This is the language prerequisite for GUARD_COMPARISON tag reads.
static Type* type_check_union_common_field(TypeChecker* checker, Type* union_type,
                                           const char* member, size_t member_len,
                                           const ASTExpr* expr) {
    if (!checker || !union_type || vj::TypeView(union_type).kind() != vj::TypeKindEnum::Union ||
        !member || !expr) {
        return type_error(checker ? checker->types : nullptr);
    }

    size_t const variant_count = type_union_variant_count(union_type);
    if (variant_count == 0) {
        return type_error(checker->types);
    }

    Type** field_types =
        static_cast<Type**>(arena_alloc(checker->arena, variant_count * sizeof(Type*)));
    if (!field_types) {
        return type_error(checker->types);
    }

    for (size_t i = 0; i < variant_count; ++i) {
        Type* variant = type_resolve(type_union_variant(union_type, i));
        if (!variant || !type_is_struct(variant)) {
            type_checker_add_error(checker, TYPE_ERROR_ERROR, TYPE_ERR_INVALID_OPERATION,
                                   "Cannot access member of non-struct type", expr->location,
                                   nullptr, union_type);
            return type_error(checker->types);
        }
        const TypeField* field = type_struct_find_field(variant, member, member_len);
        if (!field || !field->type) {
            type_checker_add_error_fmt(
                checker, TYPE_ERROR_ERROR, TYPE_ERR_UNDEFINED_MEMBER, expr->location, nullptr,
                nullptr, "Union member '%.*s' is not common to all variants", (int)member_len,
                member);
            return type_error(checker->types);
        }
        field_types[i] =
            type_checker_substitute_struct_field_type(checker, variant, field->type);
        if (!field_types[i] || type_is_error(field_types[i])) {
            return type_error(checker->types);
        }
    }

    Type** distinct =
        static_cast<Type**>(arena_alloc(checker->arena, variant_count * sizeof(Type*)));
    if (!distinct) {
        return type_error(checker->types);
    }
    size_t distinct_count = 0;
    for (size_t i = 0; i < variant_count; ++i) {
        bool seen = false;
        for (size_t j = 0; j < distinct_count; ++j) {
            if (type_equal(distinct[j], field_types[i])) {
                seen = true;
                break;
            }
        }
        if (!seen) {
            distinct[distinct_count++] = field_types[i];
        }
    }
    if (distinct_count == 1) {
        return distinct[0];
    }
    return type_union(checker->types, distinct, distinct_count, nullptr, 0);
}

// Assignments and mutating intrinsic methods share one lvalue policy.
static bool type_checker_validate_mutation_target(TypeChecker* checker,
                                                   const ASTExpr* target,
                                                   Type* value_type) {
    if (!target) return false;
    // Check if target is assignable (identifier, index, or member)
    if (target->type != EXPR_IDENTIFIER && target->type != EXPR_INDEX &&
        target->type != EXPR_MEMBER) {
        type_checker_add_error(checker, TYPE_ERROR_ERROR, TYPE_ERR_NOT_ASSIGNABLE,
                               "Cannot assign to this expression", target->location, nullptr,
                               nullptr);
        return false;
    }

    const ASTExpr* binding_target = target;
    while (binding_target && (binding_target->type == EXPR_MEMBER ||
                              binding_target->type == EXPR_INDEX)) {
    if (binding_target->type == EXPR_INDEX) {
        Type const* indexed_type = type_resolve(type_check_expr(checker, binding_target->as.index.array));
        if (indexed_type && vj::TypeView(indexed_type).kind() == vj::TypeKindEnum::Struct &&
            lookup_operator_overload(checker, ASTTokenKind::LBRACKET, indexed_type,
                                     type_check_expr(checker, binding_target->as.index.index))) {
            type_checker_add_error(
                checker, TYPE_ERROR_ERROR, TYPE_ERR_NOT_ASSIGNABLE,
                "Overloaded index access is read-only until an index-set operator contract exists",
                binding_target->location, nullptr, nullptr);
            return false;
        }
    }

    if (binding_target->type == EXPR_MEMBER) {
        Type const* object_type = type_resolve(type_check_expr(checker, binding_target->as.member.object));
        if (object_type && vj::TypeView(object_type).kind() == vj::TypeKindEnum::Array &&
            binding_target->as.member.member_length == 6 &&
            memcmp(binding_target->as.member.member, "length", 6) == 0) {
            type_checker_add_error(checker, TYPE_ERROR_ERROR, TYPE_ERR_CONST_ASSIGNMENT,
                                   "Array length is readonly", binding_target->location, nullptr, value_type);
            return false;
        }
        if (object_type && type_is_struct(object_type)) {
            const TypeField* field = type_struct_find_field(
                object_type, binding_target->as.member.member, binding_target->as.member.member_length);
            if (field && field->is_readonly) {
                type_checker_add_error_fmt(
                    checker, TYPE_ERROR_ERROR, TYPE_ERR_CONST_ASSIGNMENT, binding_target->location,
                    field->type, value_type, "Cannot assign to readonly field '%.*s'",
                    (int)binding_target->as.member.member_length, binding_target->as.member.member);
                return false;
            }
        }
    }

        binding_target = binding_target->type == EXPR_MEMBER
                             ? binding_target->as.member.object
                             : binding_target->as.index.array;
    }
    if (binding_target && binding_target->type == EXPR_IDENTIFIER && checker->symbols) {
        char target_name[256];
        size_t const target_length = binding_target->as.identifier.length < sizeof(target_name) - 1
                                         ? binding_target->as.identifier.length
                                         : sizeof(target_name) - 1;
        memcpy(target_name, binding_target->as.identifier.name, target_length);
        target_name[target_length] = '\0';
        Symbol const* sym = symbol_table_lookup(checker->symbols, target_name);
        if (sym && !symbol_has_flags(sym, SYMBOL_FLAG_MUTABLE)) {
            type_checker_add_error_fmt(
                checker, TYPE_ERROR_ERROR, TYPE_ERR_CONST_ASSIGNMENT, target->location, nullptr,
                nullptr, "Cannot assign to immutable binding '%s'", target_name);
            return false;
        }
    }

    return true;
}

static bool type_checker_struct_has_method(TypeChecker* checker, Type* receiver,
                                           const char* member, size_t member_length) {
    if (!checker || !receiver || !member || !member_length ||
        !type_is_struct(receiver)) return false;
    const char* const type_name = type_struct_name(receiver);
    if (!type_name || !checker->symbols) return false;
    char qualified_name[512];
    const int written = snprintf(qualified_name, sizeof(qualified_name), "%s::%.*s",
        type_name, static_cast<int>(member_length), member);
    if (written <= 0 || static_cast<size_t>(written) >= sizeof(qualified_name)) return false;
    const Symbol* method = symbol_table_lookup(checker->symbols, qualified_name);
    if (!method && receiver->as.structure.defining_module_path && checker->module_loader) {
        VJModule* owner = module_loader_get_semantic_ready_module(
            checker->module_loader, receiver->as.structure.defining_module_path);
        SymbolTable* owner_symbols = owner
            ? module_get_semantic_symbols_for_reuse_typed(owner) : nullptr;
        if (owner_symbols) method = symbol_table_lookup(owner_symbols, qualified_name);
    }
    return method && method->kind == SYMBOL_FUNCTION && method->declaration &&
        method->declaration->type == ASTDeclType::DECL_FUNCTION;
}

#ifdef VJ_CPP_PRODUCT_EXECUTION
// A getPropertyX method and optional setPropertyX opt a struct into computed
// access. Real fields and explicit method calls retain their existing lookup.
static ASTExpr* computed_property_call(TypeChecker* checker, Type* receiver,
                                      const ASTExpr* member, ASTExpr* value) {
    if (!receiver || !type_is_struct(receiver) || type_is_nullable(receiver)) return nullptr;
    const auto& access = member->as.member;
    if (!access.member_length || type_struct_find_field(receiver, access.member, access.member_length))
        return nullptr;
    std::string name("getProperty");
    const auto initial = name.size();
    name.append(access.member, access.member_length);
    if (name[initial] >= 'a' && name[initial] <= 'z') name[initial] -= 'a' - 'A';
    if (!type_checker_struct_has_method(checker, receiver, name.data(), name.size())) return nullptr;
    name[0] = 's';
    if (value && !type_checker_struct_has_method(checker, receiver, name.data(), name.size())) return nullptr;
    if (!value) name[0] = 'g';
    auto* stored = static_cast<char*>(arena_alloc(checker->arena, name.size() + 1));
    if (!stored) return nullptr;
    std::memcpy(stored, name.c_str(), name.size() + 1);
    auto* method = ast_member_expr(checker->arena, access.object, stored, name.size(), member->location);
    ASTExpr** args = nullptr;
    if (value) {
        args = static_cast<ASTExpr**>(arena_alloc(checker->arena, sizeof(ASTExpr*)));
        if (!args) return nullptr;
        args[0] = value;
    }
    return method ? ast_call_expr(checker->arena, method, args, value ? 1 : 0, member->location) : nullptr;
}
#endif

Type* type_check_member(TypeChecker* checker, const ASTExpr* expr) { // NOLINT(readability-function-size): member checking preserves receiver and qualified-type context in one dispatch.
    if (expr && expr->type == EXPR_MEMBER) {
        const_cast<ASTExpr*>(expr)->as.member.checked_binding = nullptr;
        const_cast<ASTExpr*>(expr)->as.member.checked_operation = ASTMemberOperation::None;
    }
    if (!checker || !expr) {
        return nullptr;
    }
    if (expr->type != EXPR_MEMBER) {
        return type_error(checker->types);
    }

    const_cast<ASTExpr*>(expr)->as.member.checked_binding = nullptr;
    const char* narrowed_path = nullptr;
    size_t narrowed_path_len = 0;
    if (type_guard_build_expression_path(checker->arena, expr, &narrowed_path,
                                         &narrowed_path_len)) {
        Type* narrowed = type_guard_lookup_narrowed(&checker->guard_context, narrowed_path,
                                                    narrowed_path_len);
        if (narrowed) return narrowed;
    }

    const char* member = expr->as.member.member;
    size_t const member_len = expr->as.member.member_length;

    // STEP 1: Check if object is a module identifier (module.member syntax)
    // Before type-checking the object normally, check if it's a module identifier
    if (expr->as.member.object->type == EXPR_IDENTIFIER) {
        expr->as.member.object->as.identifier.checked_binding = nullptr;
        const char* obj_name = expr->as.member.object->as.identifier.name;
        size_t const obj_name_len = expr->as.member.object->as.identifier.length;

        if (checker->symbols && obj_name && obj_name_len > 0) {
            char obj_buffer[256];
            size_t const copy_len =
                obj_name_len < sizeof(obj_buffer) - 1 ? obj_name_len : sizeof(obj_buffer) - 1;
            memcpy(obj_buffer, obj_name, copy_len);
            obj_buffer[copy_len] = '\0';

            Symbol const* obj_sym = symbol_table_lookup(checker->symbols, obj_buffer);

            // If this is a module symbol, handle module member access
            if (obj_sym && obj_sym->kind == SYMBOL_MODULE) {
                expr->as.member.object->as.identifier.checked_binding = obj_sym;
                const bool builtin_module_namespace = (obj_sym->flags & SYMBOL_FLAG_BUILTIN) != 0;

                const char* loader_error = nullptr;
                Type* qualified_member_type = type_checker_lookup_qualified_member_type(
                    checker, obj_buffer, member, member_len, &loader_error,
                    &const_cast<ASTExpr*>(expr)->as.member.checked_binding);
                if (qualified_member_type) {
                    return qualified_member_type;
                }
                if (loader_error && loader_error[0] != '\0' && !builtin_module_namespace) {
                    type_checker_add_error_fmt(
                        checker, TYPE_ERROR_ERROR, TYPE_ERR_UNDEFINED_MEMBER, expr->location,
                        nullptr, nullptr, "Failed to resolve module member %s::%.*s: %s",
                        obj_buffer, (int)member_len, member, loader_error);
                    return type_error(checker->types);
                }

                // Builtin namespaces may still expose a native-only member,
                // but that is a fallback. A public VJ module member must be
                // resolved first so its typed wrapper signature is preserved.
                if (builtin_module_namespace && obj_sym->module_path &&
                    obj_sym->module_path[0] != '\0') {
                    const char* module_name = strrchr(obj_sym->module_path, '.');
                    module_name = module_name ? module_name + 1 : obj_sym->module_path;
                    char native_name[512];
                    const int native_written = snprintf(
                        native_name, sizeof(native_name), "_%s_%.*s", module_name,
                        (int)member_len, member);
                    if (native_written > 0 && (size_t)native_written < sizeof(native_name)) {
                        Symbol const* builtin =
                            symbol_table_lookup(checker->symbols, native_name);
                        if (builtin && builtin->type && type_is_function(builtin->type)) {
                            return builtin->type;
                        }
                    }
                }

                // Determine the ORIGINAL module name for _module_func lookup.
                // For aliases (e.g., import std.math as m), obj_buffer is "m"
                // but we need "math" to find _math_sqrt.
                char real_module_name[256];
                loader_error = nullptr;
                VJModule* resolved_module = type_checker_resolve_module_symbol_module_with_error(
                    checker, obj_sym, &loader_error);
                if (resolved_module) {
                    VJModule const* mod_ref = resolved_module;
                    size_t const rn_len = mod_ref->name_length < sizeof(real_module_name) - 1
                                              ? mod_ref->name_length
                                              : sizeof(real_module_name) - 1;
                    memcpy(real_module_name, mod_ref->name, rn_len);
                    real_module_name[rn_len] = '\0';
                } else if (obj_sym->module_path) {
                    // Fallback: extract last segment from module_path
                    const char* last_dot = strrchr(obj_sym->module_path, '.');
                    const char* seg = last_dot ? last_dot + 1 : obj_sym->module_path;
                    strncpy(real_module_name, seg, sizeof(real_module_name) - 1);
                    real_module_name[sizeof(real_module_name) - 1] = '\0';
                } else {
                    // No better info, use the identifier as-is
                    strncpy(real_module_name, obj_buffer, sizeof(real_module_name) - 1);
                    real_module_name[sizeof(real_module_name) - 1] = '\0';
                }

                // Case 1: Module with loaded VJModule data (from .vj file)
                if (resolved_module) {
                    VJModule* module = resolved_module;
                    if (!type_checker_module_ready_for_lookup(module)) {
                        type_checker_add_error_fmt(checker, TYPE_ERROR_ERROR,
                                                   TYPE_ERR_UNDEFINED_MEMBER, expr->location,
                                                   nullptr, nullptr,
                                                   "Module '%s' is not finalized", obj_buffer);
                        return type_error(checker->types);
                    }

                    // Look up the member in module's exported symbols
                    for (size_t i = 0; i < module->symbol_count; i++) {
                        VJModuleSymbol* mod_sym = &module->symbols[i];
                        if (mod_sym->name_length == member_len &&
                            strncmp(mod_sym->name, member, member_len) == 0) {
                            if (module->semantic_symbol_table) {
                                char member_name_buf[256];
                                size_t const member_name_len =
                                    member_len < sizeof(member_name_buf) - 1
                                        ? member_len
                                        : sizeof(member_name_buf) - 1;
                                memcpy(member_name_buf, member, member_name_len);
                                member_name_buf[member_name_len] = '\0';

                                Symbol* module_member = symbol_table_lookup(
                                    (SymbolTable*)module->semantic_symbol_table, member_name_buf);
                                if (module_member && module_member->type &&
                                    vj::TypeView(module_member->type).kind() !=
                                        vj::TypeKindEnum::Error) {
                                    // A semantic-interface owner already carries the
                                    // authenticated function type graph. Rebuilding from
                                    // its synthesized AST declaration can re-enter source
                                    // intrinsic imports and erase that type.
                                    if (module->semantic_interface_only) {
                                        return module_member->type;
                                    }
                                    Type* resolved_member_type =
                                        type_checker_resolve_imported_module_function_type(
                                            checker, module, module_member, mod_sym);
                                    if (resolved_member_type) {
                                        return resolved_member_type;
                                    }
                                }
                            }

                            // First check if there's a builtin with _module_func naming
                            // Builtins may have more permissive types (e.g., variadic)
                            {
                                char native_name[512];
                                char mbuf[256];
                                size_t const ml =
                                    member_len < sizeof(mbuf) - 1 ? member_len : sizeof(mbuf) - 1;
                                memcpy(mbuf, member, ml);
                                mbuf[ml] = '\0';
                                snprintf(native_name, sizeof(native_name), "_%s_%s",
                                         real_module_name, mbuf);
                                Symbol const* builtin =
                                    symbol_table_lookup(checker->symbols, native_name);
                                if (builtin && builtin->type && type_is_function(builtin->type)) {
                                    return builtin->type;
                                }
                            }

                            // Found the member - get type from its declaration
                            if (!mod_sym->declaration) {
                                type_checker_add_error_fmt(
                                    checker, TYPE_ERROR_ERROR, TYPE_ERR_UNDEFINED_MEMBER,
                                    expr->location, nullptr, nullptr,
                                    "Cannot determine type of '%.*s' in module '%s'",
                                    (int)member_len, member, obj_buffer);
                                return type_error(checker->types);
                            }

                            ASTDecl* decl = mod_sym->declaration;
                            Type* member_type = nullptr;

                            // Extract type based on declaration kind
                            ASTFuncDecl* func_decl = type_checker_decl_as_function(decl);
                            if (func_decl) {
                                member_type = type_checker_build_imported_function_type(
                                    checker, module, func_decl);

                            } else if (decl->type == DECL_VARIABLE) {
                                // For variables/constants, get the type from type_name
                                ASTVarDecl const* var_decl = &decl->as.var;
                                if (var_decl->type_expr) {
                                    member_type = type_checker_resolve_type_expr_from_module(
                                        checker, module, var_decl->type_expr);
                                } else if (var_decl->type_name && var_decl->type_name_length > 0) {
                                    member_type = type_checker_resolve_module_type_name(
                                        checker, module, var_decl->type_name,
                                        var_decl->type_name_length);
                                }
                            }

                            if (member_type) {
                                return member_type;
                            }

                            // Type not determinable
                            type_checker_add_error_fmt(
                                checker, TYPE_ERROR_ERROR, TYPE_ERR_UNDEFINED_MEMBER,
                                expr->location, nullptr, nullptr,
                                "Cannot determine type of '%.*s' in module '%s'", (int)member_len,
                                member, obj_buffer);
                            return type_error(checker->types);
                        }
                    }

                    // Member not found in module
                    type_checker_add_error_fmt(checker, TYPE_ERROR_ERROR, TYPE_ERR_UNDEFINED_MEMBER,
                                               expr->location, nullptr, nullptr,
                                               "Module '%s' has no exported member '%.*s'",
                                               obj_buffer, (int)member_len, member);
                    return type_error(checker->types);
                }
                if (loader_error && loader_error[0] != '\0' && !builtin_module_namespace) {
                    type_checker_add_error_fmt(checker, TYPE_ERROR_ERROR, TYPE_ERR_UNDEFINED_MEMBER,
                                               expr->location, nullptr, nullptr,
                                               "Failed to resolve module member %s.%.*s: %s",
                                               obj_buffer, (int)member_len, member, loader_error);
                    return type_error(checker->types);
                }  // Case 2: Builtin module without VJModule data
                // Resolve member via _module_func naming convention
                char native_name[512];
                char member_buf[256];
                size_t const mlen =
                    member_len < sizeof(member_buf) - 1 ? member_len : sizeof(member_buf) - 1;
                memcpy(member_buf, member, mlen);
                member_buf[mlen] = '\0';

                snprintf(native_name, sizeof(native_name), "_%s_%s", real_module_name, member_buf);

                Symbol const* func_sym = symbol_table_lookup(checker->symbols, native_name);
                if (func_sym && func_sym->type) {
                    return func_sym->type;
                }

                // Try without prefix (just the member name)
                func_sym = symbol_table_lookup(checker->symbols, member_buf);
                if (func_sym && func_sym->type) {
                    return func_sym->type;
                }

                // Return unknown type to allow codegen to resolve at runtime
                return type_unknown(checker->types);
            }
        }
    }

    // STEP 2: Normal member access (struct fields, enum variants)
    Type* obj_type = type_check_expr(checker, expr->as.member.object);
    Type* resolved = type_resolve(obj_type);

    if (resolved && vj::TypeView(resolved).kind() == vj::TypeKindEnum::Array &&
        member_len == 6 && memcmp(member, "length", 6) == 0) {
        const_cast<ASTExpr*>(expr)->as.member.checked_operation = ASTMemberOperation::ArrayLength;
        return type_int(checker->types);
    }

    if (resolved && vj::TypeView(resolved).kind() == vj::TypeKindEnum::Array &&
        member_len == 6 && memcmp(member, "append", 6) == 0) {
        const auto* array = vj::TypeView(resolved).as_array();
        if (!array || array->size >= 0) {
            type_checker_add_error(checker, TYPE_ERROR_ERROR, TYPE_ERR_INVALID_OPERATION,
                                   "Cannot append to a fixed-length array", expr->location,
                                   nullptr, obj_type);
            return type_error(checker->types);
        }
        if (!type_checker_validate_mutation_target(checker, expr->as.member.object,
                                                    array->element_type))
            return type_error(checker->types);
        Type* parameters[]{array->element_type};
        const_cast<ASTExpr*>(expr)->as.member.checked_operation = ASTMemberOperation::ArrayAppend;
        return type_function(checker->types, parameters, 1, type_void(checker->types), false);
    }

    // Open-object fields are dynamically typed as unknown (VLDD-002 / TSGO-004).
    // Callable values stored in bags must not soft-recover as concrete
    // `func(...)` on member read — that reopened unknown→T honesty holes.
    // Narrow with `as func(...)` before assigning; dynamic calls may still
    // proceed through the unknown-callee path.
    if (resolved && vj::TypeView(resolved).kind() == vj::TypeKindEnum::Object) {
        const ASTExpr* known_value = type_checker_resolve_local_object_value(
            checker, expr, 0);
        if (known_value && known_value != expr) {
            return type_check_expr(checker, known_value);
        }
        return type_unknown(checker->types);
    }
    if (resolved && vj::TypeView(resolved).kind() == vj::TypeKindEnum::Unknown) {
        const ASTExpr* known_value = type_checker_resolve_local_object_value(
            checker, expr, 0);
        if (known_value && known_value != expr) {
            return type_check_expr(checker, known_value);
        }
        // Dynamic value from an open-object field: further member access stays
        // dynamically typed until a concrete expected context narrows it.
        return type_unknown(checker->types);
    }
    if (resolved && vj::TypeView(resolved).kind() == vj::TypeKindEnum::Any) {
        if (std::getenv("VJ_TRACE_ANY_MEMBER")) {
            const ASTExpr* object = expr->as.member.object;
            const char* object_name = "<expression>";
            if (object && object->type == ASTExprType::EXPR_IDENTIFIER &&
                object->as.identifier.name) {
                object_name = object->as.identifier.name;
            }
            fprintf(stderr, "[VJ_TRACE_ANY_MEMBER] module=%s line=%zu column=%zu "
                    "member=%.*s object=%s obj_kind=%d\n",
                    checker->source_path ? checker->source_path : "<unknown>",
                    expr->location.line, expr->location.column,
                    static_cast<int>(expr->as.member.member_length),
                    expr->as.member.member ? expr->as.member.member : "",
                    object_name, static_cast<int>(vj::TypeView(resolved).kind()));
        }
        type_checker_add_error(
            checker, TYPE_ERROR_ERROR, TYPE_ERR_INVALID_OPERATION,
            "member access on any requires narrowing to object (use `value as object` or asObject)",
            expr->location, nullptr, obj_type);
        return type_error(checker->types);
    }

    // Resolve constrained generic members from the active interface owner.
    // The concrete type is unavailable while the generic body is checked;
    // concrete instantiation remains responsible for implementation validity.
    if (resolved && vj::TypeView(resolved).kind() == vj::TypeKindEnum::Var &&
        checker->current_generic && vj::TypeView(resolved).var_name()) {
        const char* const resolved_var_name = vj::TypeView(resolved).var_name();
        for (GenericContext const* context = checker->current_generic; context;
             context = context->parent) {
            for (size_t i = 0; i < context->param_count; ++i) {
                if (!context->param_names[i] ||
                    strlen(context->param_names[i]) != strlen(resolved_var_name) ||
                    strcmp(context->param_names[i], resolved_var_name) != 0) {
                    continue;
                }
                Type* constraint = context->param_constraints[i]
                                             ? type_resolve(context->param_constraints[i])
                                             : nullptr;
                // NOLINTNEXTLINE(misc-const-correctness): candidate slots are populated incrementally.
                Type* candidates[32] = {};
                size_t candidate_count = 0;
                if (constraint && vj::TypeView(constraint).kind() == vj::TypeKindEnum::Union) {
                    const TypeUnion* union_data = vj::TypeView(constraint).as_union();
                    for (size_t variant_index = 0;
                         union_data && variant_index < union_data->variant_count &&
                         candidate_count < 32; ++variant_index) {
                        candidates[candidate_count++] = type_resolve(
                            union_data->variants[variant_index]);
                    }
                } else if (constraint) {
                    candidates[candidate_count++] = constraint;
                }
                // Member access has no argument vector, so every same-named owner
                // ties. Do not silently pick the first interface constraint.
                Type* best = nullptr;
                bool ambiguous = false;
                for (size_t candidate_index = 0; candidate_index < candidate_count;
                     ++candidate_index) {
                    Type const* candidate = candidates[candidate_index];
                    if (!candidate ||
                        vj::TypeView(candidate).kind() != vj::TypeKindEnum::Interface) {
                        continue;
                    }
                    for (const TypeInterfaceMethod& method_value :
                         vj::TypeView(candidate).interface_methods()) {
                        const TypeInterfaceMethod* method = &method_value;
                        if (method->name_length != member_len ||
                            strncmp(method->name, member, member_len) != 0) {
                            continue;
                        }
                        Type* function_type =
                            type_function(checker->types, method->param_types,
                                          method->param_count, method->return_type, false);
                        if (!best) {
                            best = function_type;
                        } else {
                            ambiguous = true;
                        }
                    }
                }
                if (best && ambiguous) {
                    type_checker_add_error_fmt(
                        checker, TYPE_ERROR_ERROR, TYPE_ERR_UNDEFINED_MEMBER, expr->location,
                        nullptr, nullptr, "Ambiguous constrained method '%.*s'",
                        (int)member_len, member);
                    return type_error(checker->types);
                }
                if (best) return best;
                break;
            }
        }
    }

    // Applied interface values expose their substituted method signatures in
    // the same way struct values expose fields and impl methods. Interface
    // method signatures do not carry an implicit receiver in the call AST, so
    // return the method parameter list directly.
    if (resolved && vj::TypeView(resolved).kind() == vj::TypeKindEnum::Interface) {
        const std::string_view interface_name = vj::TypeView(resolved).name();
        auto const interface_methods = vj::TypeView(resolved).interface_methods();
        for (const TypeInterfaceMethod& method_value : interface_methods) {
            const TypeInterfaceMethod* method = &method_value;
            if (method->name_length != member_len ||
                strncmp(method->name, member, member_len) != 0) {
                continue;
            }
            return type_function(checker->types, method->param_types, method->param_count,
                                 method->return_type, false);
        }
        const Type* visited[64] = {};
        Type* inherited_method = nullptr;
        bool inherited_method_ambiguous = false;
        type_checker_collect_inherited_interface_method(
            checker, resolved, member, member_len, visited, 0, &inherited_method,
            &inherited_method_ambiguous);
        if (inherited_method_ambiguous) {
            type_checker_add_error_fmt(
                checker, TYPE_ERROR_ERROR, TYPE_ERR_UNDEFINED_MEMBER, expr->location, nullptr,
                nullptr, "Interface '%.*s' has ambiguous inherited method '%.*s'",
                (int)interface_name.size(), interface_name.data(), (int)member_len, member);
            return type_error(checker->types);
        }
        if (inherited_method) return inherited_method;
        type_checker_add_error_fmt(
            checker, TYPE_ERROR_ERROR, TYPE_ERR_UNDEFINED_MEMBER, expr->location, nullptr,
            nullptr, "Interface '%.*s' has no method '%.*s'",
            (int)interface_name.size(), interface_name.data(), (int)member_len, member);
        return type_error(checker->types);
    }

    // Check if this is an enum variant access (Type::Variant)
    // For enum types, construct the qualified name and look it up
    if (type_is_struct(resolved)) {
        // Get the enum/struct name
        const char* type_name = type_struct_name(resolved);
        if (type_name) {
            // Try to find it as an enum variant first
            // Construct "TypeName::VariantName"
            char qualified_name[512];
            int const written = snprintf(qualified_name, sizeof(qualified_name), "%s::%.*s",
                                         type_name, (int)member_len, member);
            if (written > 0 && (size_t)written < sizeof(qualified_name)) {
                Symbol const* variant_sym = symbol_table_lookup(checker->symbols, qualified_name);
                if (variant_sym && variant_sym->kind == SYMBOL_ENUM_MEMBER) {
                    // This is an enum variant - return the enum type
                    return variant_sym->type;
                }
            }
        }
    }

    // Union receivers: only common fields across all variants.
    if (resolved && vj::TypeView(resolved).kind() == vj::TypeKindEnum::Union) {
        return type_check_union_common_field(checker, resolved, member, member_len, expr);
    }

    // Not an enum variant - check for struct field or method
    if (!type_is_struct(resolved)) {
        // Namespace lookup is owned by the resolved SYMBOL_MODULE branch.
        // A lexical value cannot acquire a module function by its spelling.
        type_checker_add_error(checker, TYPE_ERROR_ERROR, TYPE_ERR_INVALID_OPERATION,
                               "Cannot access member of non-struct type", expr->location, nullptr,
                               obj_type);
        return type_error(checker->types);
    }

    // Look up the field first
    const TypeField* field = type_struct_find_field(resolved, member, member_len);
    const bool called_method_hides_field = field &&
        checker->method_call_callee == expr &&
        type_checker_struct_has_method(checker, resolved, member, member_len);
    if (resolved && field && !called_method_hides_field) {
        Type* field_type =
            type_checker_substitute_struct_field_type(checker, resolved, field->type);
        if (field_type) {
            return field_type;
        }
    }

#ifdef VJ_CPP_PRODUCT_EXECUTION
    if (!field && checker->method_call_callee != expr) {
        if (auto* call = computed_property_call(checker, resolved, expr, nullptr)) {
            *const_cast<ASTExpr*>(expr) = *call;
            return type_check_call_with_expected(checker, expr, nullptr);
        }
    }
#endif
    // If not a field, check for a method on the struct
    // Methods are stored as "StructName::method_name"
    const char* type_name = type_struct_name(resolved);
    if (type_name && expr->as.member.object &&
        expr->as.member.object->type == EXPR_MEMBER &&
        expr->as.member.object->as.member.object &&
        expr->as.member.object->as.member.object->type == EXPR_IDENTIFIER &&
        checker->symbols) {
        ASTMemberExpr const* parent_member = &expr->as.member.object->as.member;
        char module_alias[256];
        size_t const alias_len =
            parent_member->object->as.identifier.length < sizeof(module_alias) - 1
                ? parent_member->object->as.identifier.length
                : sizeof(module_alias) - 1;
        memcpy(module_alias, parent_member->object->as.identifier.name, alias_len);
        module_alias[alias_len] = '\0';

        Symbol const* module_sym = symbol_table_lookup(checker->symbols, module_alias);
        const char* loader_error = nullptr;
        VJModule* module =
            (module_sym && module_sym->kind == SYMBOL_MODULE)
                ? type_checker_resolve_module_symbol_module_with_error(checker, module_sym,
                                                                       &loader_error)
                : nullptr;
        if (module) {
            Type* imported_member_type = type_checker_resolve_imported_type_member_from_module(
                checker, module, type_name, member, member_len);
            if (imported_member_type) {
                return imported_member_type;
            }
            type_checker_add_error_fmt(checker, TYPE_ERROR_ERROR, TYPE_ERR_UNDEFINED_MEMBER,
                                       expr->location, nullptr, nullptr,
                                       "Undefined imported module member %s.%.*s.%.*s",
                                       module_alias, (int)parent_member->member_length,
                                       parent_member->member, (int)member_len, member);
            return type_error(checker->types);
        }
        if (loader_error && loader_error[0] != '\0') {
            type_checker_add_error_fmt(
                checker, TYPE_ERROR_ERROR, TYPE_ERR_UNDEFINED_MEMBER, expr->location, nullptr,
                nullptr, "Failed to resolve module member %s.%.*s.%.*s: %s", module_alias,
                (int)parent_member->member_length, parent_member->member, (int)member_len, member,
                loader_error);
            return type_error(checker->types);
        }
    }

    if (type_name && checker->symbols) {
        char method_name[512];
        int const written = snprintf(method_name, sizeof(method_name), "%s::%.*s", type_name,
                                     (int)member_len, member);
        if (written > 0 && (size_t)written < sizeof(method_name)) {
            Symbol const* method_sym = symbol_table_lookup(checker->symbols, method_name);
            VJModule* nominal_owner = nullptr;
            const bool method_from_nominal_owner = method_sym == nullptr;
            if (method_from_nominal_owner && resolved->as.structure.defining_module_path &&
                checker->module_loader) {
                nominal_owner = module_loader_get_semantic_ready_module(
                    static_cast<VJModuleLoader*>(checker->module_loader),
                    resolved->as.structure.defining_module_path);
                SymbolTable* const owner_symbols = nominal_owner
                    ? module_get_semantic_symbols_for_reuse_typed(nominal_owner)
                    : nullptr;
                if (owner_symbols) {
                    method_sym = symbol_table_lookup(owner_symbols, method_name);
                }
            }
            ASTFuncDecl* method_decl = method_sym && method_sym->declaration
                                           ? type_checker_decl_as_function(
                                                 method_sym->declaration)
                                           : nullptr;
            if (method_sym && method_decl) {
                if (!method_from_nominal_owner &&
                    !type_checker_complete_function_result(checker, method_sym, expr->location))
                    return type_error(checker->types);
                const_cast<ASTExpr*>(expr)->as.member.checked_binding = method_sym;
            }
            if (!method_from_nominal_owner && method_sym && method_sym->type &&
                type_is_function(method_sym->type) &&
                !vj::TypeView(method_sym->type).function_type_parameters().empty()) {
                // Imported semantic symbol construction can preserve generic parameter metadata
                // while omitting the aggregate generic flag. Restore the function type invariant
                // before call checking selects its generic binding path.
                method_sym->type->flags |= TYPE_FLAG_GENERIC;
            }
            if (!method_from_nominal_owner && method_sym && method_sym->type &&
                type_is_function(method_sym->type) &&
                ((method_sym->flags & SYMBOL_FLAG_IMPORTED) == 0 ||
                 !method_decl || method_decl->type_param_count == 0 ||
                 !vj::TypeView(method_sym->type).function_type_parameters().empty())) {
                // Semantic analysis owns the canonical method signature, including the
                // implicit receiver, method-level generic parameters, and defaulted arguments.
                // Rebuilding generic impl methods from the AST loses that ownership and can
                // collapse the visible parameter list to the receiver only. Imported methods
                // whose symbol cache still lacks method-level generic metadata are rebuilt by
                // the declaration-owned path below.
                return method_sym->type;
            }
            if (method_sym && method_sym->declaration) {
                if (method_decl) {
                    VJModule* method_owner = nullptr;
                    if ((method_sym->flags & SYMBOL_FLAG_IMPORTED) &&
                        checker->module_loader && method_sym->module_path) {
                        method_owner = module_loader_get_semantic_ready_module(
                            static_cast<VJModuleLoader*>(checker->module_loader),
                            method_sym->module_path);
                    }
                    if (!method_owner) {
                        method_owner = nominal_owner;
                    }
                    Type* method_type = type_checker_build_imported_function_type(
                        checker, method_owner, method_decl);
                    if (method_type &&
                        vj::TypeView(method_type).kind() == vj::TypeKindEnum::Function) {
                        size_t const method_param_count = type_function_param_count(method_type);
                        if (method_param_count > 0 &&
                            type_checker_receiver_compatible(
                                type_function_param(method_type, 0), resolved)) {
                            return method_type;
                        }
                        size_t const total_param_count = method_param_count + 1;
                        Type** param_types = static_cast<Type**>(arena_alloc(
                            checker->arena, total_param_count * sizeof(Type*)));
                        if (param_types) {
                            param_types[0] = resolved;
                            for (size_t i = 0; i < method_param_count; i++) {
                                param_types[i + 1] = type_function_param(method_type, i);
                            }

                            Type* receiver_method_type = nullptr;
                            auto const method_type_params =
                                vj::TypeView(method_type).function_type_parameters();
                            if (!method_type_params.empty()) {
                                receiver_method_type = type_function_generic(
                                    checker->types,
                                    const_cast<TypeParam*>(method_type_params.data()),
                                    method_type_params.size(), param_types,
                                    total_param_count, type_function_return(method_type),
                                    type_function_is_variadic(method_type));
                                if (receiver_method_type &&
                                    !vj::semantic::bind_function_parameter_variables(*checker->types,
                                        *receiver_method_type, {method_type->as.function.type_param_variables,
                                            method_type_params.size()})) return type_error(checker->types);
                            } else {
                                receiver_method_type = type_function(
                                    checker->types, param_types, total_param_count,
                                    type_function_return(method_type),
                                    type_function_is_variadic(method_type));
                            }
                            if (receiver_method_type) {
                                type_function_set_min_arity(
                                    receiver_method_type,
                                    type_function_min_arity(method_type) + 1);
                                return receiver_method_type;
                            }
                        }
                    }
                }
            }
        }
    }

    // Not found as field or method
    type_checker_add_error_fmt(
        checker, TYPE_ERROR_ERROR, TYPE_ERR_UNDEFINED_MEMBER, expr->location, nullptr, nullptr,
        "Struct '%s' has no member or method '%.*s'",
        type_struct_name(resolved) ? type_struct_name(resolved) : "<anonymous>", (int)member_len,
        member);
    return type_error(checker->types);
}

// ============================================================================
// Scope Access Type Checking (:: operator)
// ============================================================================

Type* type_check_scope_access(TypeChecker* checker, const ASTExpr* expr) { // NOLINT(readability-function-size): scope access checking is one exhaustive access-kind dispatch.
    if (expr && expr->type == EXPR_SCOPE_ACCESS)
        const_cast<ASTExpr*>(expr)->as.scope.checked_binding = nullptr;
    if (!checker || !expr) {
        return checker ? type_error(checker->types) : nullptr;
    }
    if (expr->type != EXPR_SCOPE_ACCESS) {
        return type_error(checker->types);
    }

    ASTExpr const* object = expr->as.scope.object;
    const char* name = expr->as.scope.name;
    size_t const name_len = expr->as.scope.name_length;

    // If object is an identifier, it might be a module namespace or a type name
    if (object->type == EXPR_IDENTIFIER) {
        const_cast<ASTExpr*>(object)->as.identifier.checked_binding = nullptr;
        const char* namespace_name = object->as.identifier.name;
        size_t const namespace_len = object->as.identifier.length;

        // Look up the namespace/type in the symbol table
        if (checker->symbols) {
            char ns_buffer[256];
            size_t const copy_len =
                namespace_len < sizeof(ns_buffer) - 1 ? namespace_len : sizeof(ns_buffer) - 1;
            memcpy(ns_buffer, namespace_name, copy_len);
            ns_buffer[copy_len] = '\0';

            Symbol const* ns_sym = symbol_table_lookup(checker->symbols, ns_buffer);

            if (ns_sym) {
                // Case 1: Module namespace (import * as math from "math")
                if (ns_sym->kind == SYMBOL_MODULE) {
                    const_cast<ASTExpr*>(object)->as.identifier.checked_binding = ns_sym;
                    const char* loader_error = nullptr;
                    const Symbol* qualified_binding = nullptr;
                    Type* qualified_member_type = type_checker_lookup_qualified_member_type( // NOLINT(readability-suspicious-call-argument)
                        checker, ns_buffer, name, name_len, &loader_error,
                        &qualified_binding);
                    if (qualified_member_type) {
                        const_cast<ASTExpr*>(expr)->as.scope.checked_binding = qualified_binding;
                        return qualified_member_type;
                    }
                    if (loader_error && loader_error[0] != '\0') {
                        type_checker_add_error_fmt(
                            checker, TYPE_ERROR_ERROR, TYPE_ERR_UNDEFINED_MEMBER,
                            expr->location, nullptr, nullptr,
                            "Failed to resolve module member %s::%.*s: %s", ns_buffer,
                            (int)name_len, name, loader_error);
                        return type_error(checker->types);
                    }

                    loader_error = nullptr;
                    VJModule* module = type_checker_resolve_module_symbol_module_with_error(
                        checker, ns_sym, &loader_error);
                    if (!module || !type_checker_module_ready_for_lookup(module)) {
                        if (loader_error && loader_error[0] != '\0') {
                            type_checker_add_error_fmt(
                                checker, TYPE_ERROR_ERROR, TYPE_ERR_UNDEFINED_MEMBER,
                                expr->location, nullptr, nullptr,
                                "Failed to resolve module member %s::%.*s: %s", ns_buffer,
                                (int)name_len, name, loader_error);
                        } else {
                            type_checker_add_error_fmt(checker, TYPE_ERROR_ERROR,
                                                       TYPE_ERR_UNDEFINED_MEMBER, expr->location,
                                                       nullptr, nullptr,
                                                       "Module '%s' is not finalized",
                                                       ns_buffer);
                        }
                        return type_error(checker->types);
                    }

                    // Look up the symbol in the module's exported symbols
                    for (size_t i = 0; i < module->symbol_count; i++) {
                        VJModuleSymbol* mod_sym = &module->symbols[i];
                        if (mod_sym->name_length == name_len &&
                            strncmp(mod_sym->name, name, name_len) == 0) {
                            if (module->semantic_symbol_table) {
                                char member_name_buf[256];
                                size_t const member_name_len =
                                    name_len < sizeof(member_name_buf) - 1
                                        ? name_len
                                        : sizeof(member_name_buf) - 1;
                                memcpy(member_name_buf, name, member_name_len);
                                member_name_buf[member_name_len] = '\0';

                                Symbol* module_member = symbol_table_lookup(
                                    (SymbolTable*)module->semantic_symbol_table, member_name_buf);
                                if (module_member && module_member->type &&
                                    vj::TypeView(module_member->type).kind() !=
                                        vj::TypeKindEnum::Error) {
                                    if (module_member->kind == SYMBOL_VARIABLE ||
                                        module_member->kind == SYMBOL_CONSTANT) {
                                        return module_member->type;
                                    }
                                    Type* resolved_member_type =
                                        type_checker_resolve_imported_module_function_type(
                                            checker, module, module_member, mod_sym);
                                    if (resolved_member_type) {
                                        const_cast<ASTExpr*>(expr)->as.scope.checked_binding = module_member;
                                        return resolved_member_type;
                                    }
                                }
                            }

                            // Found the symbol - determine its type
                            ASTFuncDecl* imported_func_decl =
                                type_checker_decl_as_function(mod_sym->declaration);
                            if (mod_sym->is_function && imported_func_decl) {
                                return type_checker_build_imported_function_type(
                                    checker, module, imported_func_decl);
                            }
                            if (mod_sym->is_type) {
                                Type* resolved = type_checker_resolve_module_type_name(
                                    checker, module, mod_sym->name, mod_sym->name_length);
                                if (resolved &&
                                    vj::TypeView(resolved).kind() != vj::TypeKindEnum::Error) {
                                    return resolved;
                                }
                            }
                            return type_unknown(checker->types);
                        }
                    }

                    // Symbol not found in module
                    type_checker_add_error_fmt(checker, TYPE_ERROR_ERROR, TYPE_ERR_UNDEFINED_MEMBER,
                                               expr->location, nullptr, nullptr,
                                               "Module '%s' does not export '%.*s'", ns_buffer,
                                               (int)name_len, name);
                    return type_error(checker->types);
                }

                // Case 1b: Inline module namespace (mod math { ... })
                // For inline modules, look up the qualified name directly
                if (ns_sym->kind == SYMBOL_MODULE) {
                    char qualified_name[512];
                    int const written = snprintf(qualified_name, sizeof(qualified_name), "%s::%.*s",
                                                 ns_buffer, (int)name_len, name);
                    if (written > 0 && (size_t)written < sizeof(qualified_name)) {
                        Symbol const* member_sym =
                            symbol_table_lookup(checker->symbols, qualified_name);
                        if (member_sym) {
                            // Return the type if available
                            if (member_sym->type) {
                                const_cast<ASTExpr*>(expr)->as.scope.checked_binding = member_sym;
                                return member_sym->type;
                            }
                            // For functions without explicit type, try to build from declaration
                            if (member_sym->kind == SYMBOL_FUNCTION && member_sym->declaration) {
                                ASTDecl* decl = member_sym->declaration;
                                ASTFuncDecl const* func_decl = type_checker_decl_as_function(decl);
                                if (func_decl) {
                                    size_t const param_count = func_decl->param_count;
                                    Type** param_types = nullptr;
                                    if (param_count > 0) {
                                        param_types = static_cast<Type**>(arena_alloc(
                                            checker->arena, param_count * sizeof(Type*)));
                                        for (size_t p = 0; p < param_count; p++) {
                                            // Try to resolve parameter type from annotation
                                            if (func_decl->params[p].type_name &&
                                                func_decl->params[p].type_name_length > 0) {
                                                param_types[p] = type_checker_resolve_type(
                                                    checker, func_decl->params[p].type_name,
                                                    func_decl->params[p].type_name_length);
                                            } else {
                                                param_types[p] = type_any(checker->types);
                                            }
                                        }
                                    }
                                    // Resolve return type
                                    Type* return_type = type_void(checker->types);
                                    if (func_decl->return_type &&
                                        func_decl->return_type_length > 0) {
                                        return_type = type_checker_resolve_type(
                                            checker, func_decl->return_type,
                                            func_decl->return_type_length);
                                    }
                                    return type_function(checker->types, param_types, param_count,
                                                         return_type, false);
                                }
                            }
                            // Fallback: assume variadic function
                            if (member_sym->kind == SYMBOL_FUNCTION) {
                                return type_function(checker->types, nullptr, 0,
                                                     type_unknown(checker->types), true);
                            }
                            return type_unknown(checker->types);
                        }
                    }

                    // Try builtin naming convention: _module_func
                    // Use real module name for alias resolution
                    char real_mod_name_sc[256];
                    if (ns_sym->module) {
                        VJModule const* mod_ref = ns_sym->module;
                        size_t const rn = mod_ref->name_length < sizeof(real_mod_name_sc) - 1
                                              ? mod_ref->name_length
                                              : sizeof(real_mod_name_sc) - 1;
                        memcpy(real_mod_name_sc, mod_ref->name, rn);
                        real_mod_name_sc[rn] = '\0';
                    } else if (ns_sym->module_path) {
                        const char* ld = strrchr(ns_sym->module_path, '.');
                        const char* sg = ld ? ld + 1 : ns_sym->module_path;
                        strncpy(real_mod_name_sc, sg, sizeof(real_mod_name_sc) - 1);
                        real_mod_name_sc[sizeof(real_mod_name_sc) - 1] = '\0';
                    } else {
                        strncpy(real_mod_name_sc, ns_buffer, sizeof(real_mod_name_sc) - 1);
                        real_mod_name_sc[sizeof(real_mod_name_sc) - 1] = '\0';
                    }

                    char native_name[512];
                    char name_buf[256];
                    size_t const nlen =
                        name_len < sizeof(name_buf) - 1 ? name_len : sizeof(name_buf) - 1;
                    memcpy(name_buf, name, nlen);
                    name_buf[nlen] = '\0';
                    snprintf(native_name, sizeof(native_name), "_%s_%s", real_mod_name_sc,
                             name_buf);
                    Symbol const* builtin_sym = symbol_table_lookup(checker->symbols, native_name);
                    if (builtin_sym && builtin_sym->type) {
                        return builtin_sym->type;
                    }
                    // Try without prefix
                    builtin_sym = symbol_table_lookup(checker->symbols, name_buf);
                    if (builtin_sym && builtin_sym->type) {
                        return builtin_sym->type;
                    }

                    type_checker_add_error_fmt(checker, TYPE_ERROR_ERROR, TYPE_ERR_UNDEFINED_MEMBER,
                                               expr->location, nullptr, nullptr,
                                               "Module '%s' does not contain '%.*s'", ns_buffer,
                                               (int)name_len, name);
                    return type_error(checker->types);
                }

                // Case 2: Enum/Struct type - look for variant or method (Type::Variant)
                if (ns_sym->kind == SYMBOL_TYPE || ns_sym->kind == SYMBOL_ENUM ||
                    ns_sym->kind == SYMBOL_STRUCT || ns_sym->type) {
                    // Try to find the enum variant
                    char qualified_name[512];
                    int const written = snprintf(qualified_name, sizeof(qualified_name), "%s::%.*s",
                                                 ns_buffer, (int)name_len, name);
                    if (written > 0 && (size_t)written < sizeof(qualified_name)) {
                        Symbol const* variant_sym =
                            symbol_table_lookup(checker->symbols, qualified_name);
                        if (variant_sym && variant_sym->kind == SYMBOL_ENUM_MEMBER) {
                            const_cast<ASTExpr*>(expr)->as.scope.checked_binding = variant_sym;
                            return variant_sym->type;
                        }
                        // Also check for static methods
                        Symbol const* method_sym =
                            symbol_table_lookup(checker->symbols, qualified_name);
                        if (method_sym && method_sym->type) {
                            const_cast<ASTExpr*>(expr)->as.scope.checked_binding = method_sym;
                            return method_sym->type;
                        }
                    }

                    type_checker_add_error_fmt(checker, TYPE_ERROR_ERROR, TYPE_ERR_UNDEFINED_MEMBER,
                                               expr->location, nullptr, nullptr,
                                               "Type '%s' has no member '%.*s'", ns_buffer,
                                               (int)name_len, name);
                    return type_error(checker->types);
                }
            }

            // Maybe it's a qualified name we can look up directly
            char qualified_name[512];
            int const written = snprintf(qualified_name, sizeof(qualified_name), "%.*s::%.*s",
                                         (int)namespace_len, namespace_name, (int)name_len, name);
            if (written > 0 && (size_t)written < sizeof(qualified_name)) {
                Symbol const* sym = symbol_table_lookup(checker->symbols, qualified_name);
                if (sym && sym->type) {
                    const_cast<ASTExpr*>(expr)->as.scope.checked_binding = sym;
                    return sym->type;
                }
            }
        }

        type_checker_add_error_fmt(
            checker, TYPE_ERROR_ERROR, TYPE_ERR_UNDEFINED_VARIABLE, expr->location, nullptr,
            nullptr, "Unknown namespace or type '%.*s'", (int)namespace_len, namespace_name);
        return type_error(checker->types);
    }

    // Handle chained scope access: a::b::c
    if (object->type == EXPR_SCOPE_ACCESS) {
        ASTScopeExpr const* parent_scope = &object->as.scope;

        if (parent_scope->object && parent_scope->object->type == EXPR_IDENTIFIER &&
            checker->symbols) {
            char module_alias[256];
            size_t const alias_len =
                parent_scope->object->as.identifier.length < sizeof(module_alias) - 1
                    ? parent_scope->object->as.identifier.length
                    : sizeof(module_alias) - 1;
            memcpy(module_alias, parent_scope->object->as.identifier.name, alias_len);
            module_alias[alias_len] = '\0';

            char local_namespace[512];
            int const namespace_written =
                snprintf(local_namespace, sizeof(local_namespace), "%s::%.*s", module_alias,
                         (int)parent_scope->name_length, parent_scope->name);
            Symbol const* module_sym = symbol_table_lookup(checker->symbols, module_alias);
            const bool inline_namespace = (module_sym != nullptr) &&
                                          module_sym->kind == SYMBOL_MODULE &&
                                          (module_sym->flags & SYMBOL_FLAG_IMPORTED) == 0 &&
                                          module_sym->module_path == nullptr;
            if (inline_namespace && namespace_written > 0 &&
                (size_t)namespace_written < sizeof(local_namespace)) {
                char local_qualified_name[512];
                int const qualified_written =
                    snprintf(local_qualified_name, sizeof(local_qualified_name), "%s::%.*s",
                             local_namespace, (int)name_len, name);
                if (qualified_written > 0 &&
                    (size_t)qualified_written < sizeof(local_qualified_name)) {
                    Type* local_type = type_checker_lookup_local_qualified_symbol_type(
                        checker, local_qualified_name);
                    if (local_type &&
                        vj::TypeView(local_type).kind() != vj::TypeKindEnum::Error) {
                        const_cast<ASTExpr*>(expr)->as.scope.checked_binding =
                            symbol_table_lookup(checker->symbols, local_qualified_name);
                        return local_type;
                    }
                }
            }

            if (module_sym && module_sym->kind == SYMBOL_MODULE) {
                const char* loader_error = nullptr;
                VJModule* module = type_checker_resolve_module_symbol_module_with_error(
                    checker, module_sym, &loader_error);
                if (!module || !type_checker_module_ready_for_lookup(module)) {
                    if (loader_error && loader_error[0] != '\0') {
                        type_checker_add_error_fmt(
                            checker, TYPE_ERROR_ERROR, TYPE_ERR_UNDEFINED_MEMBER,
                            expr->location, nullptr, nullptr,
                            "Failed to resolve module member %s::%.*s::%.*s: %s", module_alias,
                            (int)parent_scope->name_length, parent_scope->name, (int)name_len,
                            name, loader_error);
                    } else {
                        type_checker_add_error_fmt(checker, TYPE_ERROR_ERROR,
                                                   TYPE_ERR_UNDEFINED_MEMBER, expr->location,
                                                   nullptr, nullptr,
                                                   "Module '%s' is not finalized", module_alias);
                    }
                    return type_error(checker->types);
                }

                if (module->semantic_symbol_table) {
                    char qualified_name[512];
                    int const written = snprintf(qualified_name, sizeof(qualified_name),
                                                 "%.*s::%.*s", (int)parent_scope->name_length,
                                                 parent_scope->name, (int)name_len, name);
                    if (written > 0 && (size_t)written < sizeof(qualified_name)) {
                        Symbol const* chained_sym = symbol_table_lookup(
                            (SymbolTable*)module->semantic_symbol_table, qualified_name);
                        if (chained_sym) {
                            if (chained_sym->type) {
                                const_cast<ASTExpr*>(expr)->as.scope.checked_binding = chained_sym;
                                return chained_sym->type;
                            }
                            if (chained_sym->kind == SYMBOL_FUNCTION) {
                                ASTFuncDecl* func_decl =
                                    type_checker_find_module_qualified_function_decl(
                                        module, qualified_name);
                                if (func_decl) {
                                    Type* fn_type = type_checker_build_imported_function_type(
                                        checker, module, func_decl);
                                    if (fn_type &&
                                        vj::TypeView(fn_type).kind() != vj::TypeKindEnum::Error) {
                                        const_cast<ASTExpr*>(expr)->as.scope.checked_binding = chained_sym;
                                        return fn_type;
                                    }
                                }
                            }
                        }
                    }
                }

                VJModuleSymbol const* exported_type =
                    module_get_symbol(module, parent_scope->name, parent_scope->name_length);
                if (exported_type && exported_type->is_type &&
                    exported_type->origin_module_path && checker->module_loader) {
                    VJModule* owner = module_loader_get_semantic_ready_module(
                        static_cast<VJModuleLoader*>(checker->module_loader),
                        exported_type->origin_module_path);
                    const char* owner_type_name = exported_type->link_name
                                                      ? exported_type->link_name
                                                      : exported_type->name;
                    Type* owner_member = type_checker_resolve_imported_type_member_from_module(
                        checker, owner, owner_type_name, name, name_len);
                    if (owner_member) {
                        return owner_member;
                    }
                }

                type_checker_add_error_fmt(
                    checker, TYPE_ERROR_ERROR, TYPE_ERR_UNDEFINED_MEMBER, expr->location, nullptr,
                    nullptr, "Module '%s' type '%.*s' has no member '%.*s'", module_alias,
                    (int)parent_scope->name_length, parent_scope->name, (int)name_len, name);
                return type_error(checker->types);
            }
        }

        // Recursively resolve the left side, then continue for local type chains.
        Type* obj_type = type_check_scope_access(checker, object);
        Type const* resolved = type_resolve(obj_type);
        if (type_is_struct(resolved) && checker->symbols) {
            const char* type_name = type_struct_name(resolved);
            if (type_name) {
                char qualified_name[512];
                int const written = snprintf(qualified_name, sizeof(qualified_name), "%s::%.*s",
                                             type_name, (int)name_len, name);
                if (written > 0 && (size_t)written < sizeof(qualified_name)) {
                    Symbol const* chained_sym =
                        symbol_table_lookup(checker->symbols, qualified_name);
                    if (chained_sym && chained_sym->type) {
                        const_cast<ASTExpr*>(expr)->as.scope.checked_binding = chained_sym;
                        return chained_sym->type;
                    }
                }
            }
        }

        return type_unknown(checker->types);
    }

    type_checker_add_error(checker, TYPE_ERROR_ERROR, TYPE_ERR_INVALID_OPERATION,
                           "Invalid scope resolution target", expr->location, nullptr, nullptr);
    return type_error(checker->types);
}

// ============================================================================
// Assignment Type Checking
// ============================================================================

static void clear_checked_pattern(const ASTPattern* pattern) {
    if (!pattern) return;
    ASTVisitor visitor{};
    visitor.visit_pattern = +[](ASTPattern* node, void*) {
        node->checked_type = nullptr;
        node->checked_binding = nullptr;
        node->checked_variant = nullptr;
        return ASTVisitorResult::AST_VISIT_CONTINUE;
    };
    ast_visitor_visit_pattern(&visitor, const_cast<ASTPattern*>(pattern), nullptr);
}

enum class PatternBindingMode : uint8_t {
    PATTERN_BIND_DECLARE,
    PATTERN_BIND_ASSIGN,
};

// Shorthand fields need persistent checked nodes, just like explicit patterns.
// The checking arena owns normalization; lowering never reconstructs bindings.
static bool type_checker_retain_pattern_fields(TypeChecker* checker, const ASTPattern* pattern) {
    const auto* record = pattern;
    if (record && record->kind == PATTERN_VARIANT) record = record->as.variant.inner;
    if (!record || record->kind != PATTERN_STRUCT) return true;
    const auto count = record->as.struct_pattern.field_count;
    if (count && !record->as.struct_pattern.fields) {
        type_checker_add_error(checker, TYPE_ERROR_ERROR, TYPE_ERR_GENERIC,
            "Struct pattern has no field storage", record->location, nullptr, nullptr);
        return false;
    }
    for (size_t index = 0; index < count; ++index) {
        auto& field = record->as.struct_pattern.fields[index];
        if (field.pattern) continue;
        if (!field.name || !field.name_length) {
            type_checker_add_error(checker, TYPE_ERROR_ERROR, TYPE_ERR_GENERIC,
                "Shorthand pattern has no field name", record->location, nullptr, nullptr);
            return false;
        }
        auto* owned = static_cast<ASTPattern*>(arena_alloc(checker->arena, sizeof(ASTPattern)));
        if (!owned) {
            type_checker_add_error(checker, TYPE_ERROR_ERROR, TYPE_ERR_GENERIC,
                "Unable to retain shorthand pattern binding", record->location, nullptr, nullptr);
            return false;
        }
        *owned = {};
        owned->kind = PATTERN_IDENTIFIER; owned->location = record->location;
        owned->as.identifier.name = field.name; owned->as.identifier.name_length = field.name_length;
        field.pattern = owned;
    }
    return true;
}

static bool type_check_binding_pattern(TypeChecker* checker, const ASTPattern* pattern,
    Type* value_type, const ASTExpr* value_expr, Location loc,
    PatternBindingMode mode, bool declaration_mutable);

static bool type_check_binding_pattern_impl(TypeChecker* checker, const ASTPattern* pattern, // NOLINT(readability-function-size): binding-pattern checking maintains one shared symbol/type environment.
                                       Type* value_type, const ASTExpr* value_expr, Location loc,
                                       PatternBindingMode mode, bool declaration_mutable) {
    if (!checker || !pattern || !value_type) {
        return false;
    }

    if (!type_checker_retain_pattern_fields(checker, pattern)) return false;
    auto* checked_pattern = const_cast<ASTPattern*>(pattern);
    checked_pattern->checked_type = value_type;
    checked_pattern->checked_binding = nullptr;
    checked_pattern->checked_variant = nullptr;
    Type const* resolved = type_resolve(value_type);
    switch (pattern->kind) {
        case PATTERN_WILDCARD:
            return true;

        case PATTERN_IDENTIFIER: {
            const char* source_name = pattern->as.identifier.name;
            const size_t source_len = pattern->as.identifier.name_length;
            if (!source_name || source_len == 0) {
                return false;
            }
            char name[256];
            const size_t name_len =
                source_len < sizeof(name) - 1 ? source_len : sizeof(name) - 1;
            memcpy(name, source_name, name_len);
            name[name_len] = '\0';
            if (mode == PatternBindingMode::PATTERN_BIND_DECLARE) {
                SourceLocation const source_loc = {.filename = nullptr,
                                                   .line = (uint32_t)loc.line,
                                                   .column = (uint32_t)loc.column,
                                                   .offset = 0};
                uint32_t flags = SYMBOL_FLAG_INITIALIZED;
                if (declaration_mutable || pattern->as.identifier.is_mutable) {
                    flags |= SYMBOL_FLAG_MUTABLE;
                }
                Symbol* symbol = symbol_table_define(checker->definitions, name, SYMBOL_VARIABLE,
                                                     flags, source_loc);
                if (!symbol) {
                    return false;
                }
                symbol_set_type(symbol, value_type);
                checked_pattern->checked_binding = symbol;
                return true;
            }

            Symbol const* symbol =
                checker->symbols ? symbol_table_lookup(checker->symbols, name) : nullptr;
            if (!symbol) {
                type_checker_add_error_fmt(checker, TYPE_ERROR_ERROR,
                                           TYPE_ERR_UNDEFINED_VARIABLE, loc, nullptr, nullptr,
                                           "Undefined destructuring assignment target '%s'", name);
                return false;
            }
            checked_pattern->checked_binding = symbol;
            bool valid = true;
            if (!symbol_has_flags(symbol, SYMBOL_FLAG_MUTABLE)) {
                type_checker_add_error_fmt(checker, TYPE_ERROR_ERROR,
                                           TYPE_ERR_CONST_ASSIGNMENT, loc, nullptr, nullptr,
                                           "Cannot assign to immutable binding '%s'", name);
                valid = false;
            }
            if (symbol->type && !type_compatible(symbol->type, value_type)) {
                type_checker_add_error(checker, TYPE_ERROR_ERROR, TYPE_ERR_TYPE_MISMATCH,
                                       "Type mismatch in destructuring assignment", loc,
                                       symbol->type, value_type);
                valid = false;
            }
            return valid;
        }

        case PATTERN_ARRAY:
        case PATTERN_TUPLE: {
            const auto resolved_kind = resolved ? vj::TypeView(resolved).kind()
                                                : vj::TypeKindEnum::Error;
            const bool dynamic_value = resolved &&
                                       (resolved_kind == vj::TypeKindEnum::Object ||
                                        resolved_kind == vj::TypeKindEnum::Unknown);
            const bool tuple_literal = (value_expr != nullptr) && value_expr->type == EXPR_TUPLE;
            if (!dynamic_value && !tuple_literal && !type_is_array(resolved)) {
                char actual_type[128];
                type_to_string(resolved ? resolved : value_type, actual_type, sizeof(actual_type));
                type_checker_add_error_fmt(
                    checker, TYPE_ERROR_ERROR, TYPE_ERR_TYPE_MISMATCH, loc, nullptr, value_type,
                    pattern->kind == PATTERN_TUPLE
                        ? "Cannot apply tuple binding pattern to non-array value (got %s)"
                        : "Cannot apply array binding pattern to non-array value (got %s)",
                    actual_type);
                return false;
            }
            bool valid = true;
            Type* element_type = dynamic_value ? type_any(checker->types)
                                                : type_array_element(resolved);
            for (size_t i = 0; i < pattern->as.array.element_count; i++) {
                const ASTExpr* child_expr = nullptr;
                Type* child_type = element_type;
                if (value_expr && (value_expr->type == EXPR_ARRAY ||
                                   value_expr->type == EXPR_TUPLE) &&
                    i < value_expr->as.array.count) {
                    child_expr = value_expr->as.array.elements[i];
                    child_type = type_check_expr(checker, child_expr);
                }
                if (!type_check_binding_pattern(checker, pattern->as.array.elements[i],
                                                child_type, child_expr, loc, mode,
                                                declaration_mutable)) {
                    valid = false;
                }
            }
            if (pattern->as.array.rest &&
                !type_check_binding_pattern(checker, pattern->as.array.rest,
                                            dynamic_value ? type_any(checker->types) : value_type,
                                            nullptr, loc,
                                            mode, declaration_mutable)) {
                valid = false;
            }
            return valid;
        }

        case PATTERN_STRUCT: {
            const auto resolved_kind = resolved ? vj::TypeView(resolved).kind()
                                                : vj::TypeKindEnum::Error;
            const bool dynamic_value = resolved &&
                                       (resolved_kind == vj::TypeKindEnum::Object ||
                                        resolved_kind == vj::TypeKindEnum::Unknown);
            if (!dynamic_value && !type_is_struct(resolved)) {
                type_checker_add_error(checker, TYPE_ERROR_ERROR, TYPE_ERR_TYPE_MISMATCH,
                                       "Cannot apply struct binding pattern to non-struct value",
                                       loc, nullptr, value_type);
                return false;
            }
            bool valid = true;
            if (!dynamic_value && pattern->as.struct_pattern.type_name &&
                pattern->as.struct_pattern.type_name_length > 0) {
                const char* actual_name = type_struct_name(resolved);
                const size_t actual_length = resolved && actual_name
                                                 ? vj::TypeView(resolved).name().size()
                                                 : 0;
                if (!actual_name || actual_length != pattern->as.struct_pattern.type_name_length ||
                    memcmp(actual_name, pattern->as.struct_pattern.type_name,
                           actual_length) != 0) {
                    type_checker_add_error_fmt(
                        checker, TYPE_ERROR_ERROR, TYPE_ERR_TYPE_MISMATCH, loc, nullptr,
                        value_type, "Struct binding pattern expects '%.*s'",
                        (int)pattern->as.struct_pattern.type_name_length,
                        pattern->as.struct_pattern.type_name);
                    valid = false;
                }
            }
            for (size_t i = 0; i < pattern->as.struct_pattern.field_count; i++) {
                const ASTPatternField* pattern_field =
                    &pattern->as.struct_pattern.fields[i];
                const TypeField* field = dynamic_value
                                             ? nullptr
                                             : type_struct_find_field(
                                                   resolved, pattern_field->name,
                                                   pattern_field->name_length);
                if (dynamic_value) {
                    const ASTPattern* child = pattern_field->pattern;
                    if (!type_check_binding_pattern(checker, child,
                                                    type_any(checker->types), nullptr, loc, mode,
                                                    declaration_mutable)) {
                        valid = false;
                    }
                    continue;
                }
                if (!field) {
                    type_checker_add_error_fmt(checker, TYPE_ERROR_ERROR,
                                               TYPE_ERR_UNDEFINED_MEMBER, loc, nullptr, nullptr,
                                               "No field '%.*s' in struct",
                                               (int)pattern_field->name_length,
                                               pattern_field->name);
                    valid = false;
                    continue;
                }
                const ASTPattern* child = pattern_field->pattern;
                if (!type_check_binding_pattern(checker, child, field->type, nullptr, loc, mode,
                                                declaration_mutable)) {
                    valid = false;
                }
            }
            if (pattern->as.struct_pattern.rest &&
                !type_check_binding_pattern(checker, pattern->as.struct_pattern.rest,
                                            dynamic_value ? type_any(checker->types) : value_type,
                                            nullptr, loc, mode, declaration_mutable)) {
                valid = false;
            }
            return valid;
        }

        case PATTERN_LITERAL:
        case PATTERN_VARIANT:
        case PATTERN_RANGE:
        case PATTERN_OR:
        case PATTERN_GUARD:
            type_checker_add_error(
                checker, TYPE_ERROR_ERROR, TYPE_ERR_INVALID_OPERATION,
                mode == PatternBindingMode::PATTERN_BIND_ASSIGN
                    ? "Refutable patterns are not valid destructuring assignment targets"
                    : "Refutable patterns are not valid destructuring declarations",
                pattern->location, nullptr, value_type);
            return false;
    }
    return false;
}

static bool type_check_binding_pattern(TypeChecker* checker, const ASTPattern* pattern,
    Type* value_type, const ASTExpr* value_expr, Location loc,
    PatternBindingMode mode, bool declaration_mutable) {
    const bool valid = type_check_binding_pattern_impl(checker, pattern, value_type, value_expr, loc, mode, declaration_mutable);
    if (valid) publish_checked_body_fact(checker, CheckedBodyFact::Kind::Pattern, nullptr, nullptr, pattern);
    return valid;
}

static Type* type_check_destruct_assignment(TypeChecker* checker, const ASTExpr* expr) {
    if (!checker) {
        return nullptr;
    }
    if (!expr || expr->type != EXPR_DESTRUCT_ASSIGN) {
        return type_error(checker->types);
    }

    const ASTPattern* invalid = nullptr;
    if (!ast_pattern_allowed_in_context(expr->as.destruct_assign.pattern,
                                        ASTPatternContext::PATTERN_CONTEXT_ASSIGNMENT, &invalid)) {
        type_checker_add_error(
            checker, TYPE_ERROR_ERROR, TYPE_ERR_INVALID_OPERATION,
            "Only identifier, wildcard, array, tuple, and struct patterns are valid assignment targets",
            invalid ? invalid->location : expr->location, nullptr, nullptr);
        return type_error(checker->types);
    }
    const ASTPattern* duplicate = nullptr;
    if (ast_pattern_has_duplicate_bindings(expr->as.destruct_assign.pattern, &duplicate)) {
        type_checker_add_error(checker, TYPE_ERROR_ERROR, TYPE_ERR_INVALID_OPERATION,
                               "Duplicate binding target in destructuring assignment",
                               duplicate ? duplicate->location : expr->location, nullptr,
                               nullptr);
        return type_error(checker->types);
    }
    Type* value_type = type_check_expr(checker, expr->as.destruct_assign.value);
    clear_checked_pattern(expr->as.destruct_assign.pattern);
    if (!type_check_binding_pattern(checker, expr->as.destruct_assign.pattern, value_type,
                                    expr->as.destruct_assign.value, expr->location,
                                    PatternBindingMode::PATTERN_BIND_ASSIGN, false)) {
        return type_error(checker->types);
    }
    return value_type;
}

Type* type_check_assignment(TypeChecker* checker, const ASTExpr* expr) {
    if (!checker || !expr) {
        return checker ? type_error(checker->types) : nullptr;
    }
    if (expr->type != EXPR_ASSIGNMENT) {
        return type_error(checker->types);
    }

    auto& checked_assignment = const_cast<ASTExpr*>(expr)->as.assign;
    checked_assignment.checked_storage_conversion = nullptr;

    // Check target is assignable
    const ASTExpr* target = expr->as.assign.target;
#ifdef VJ_CPP_PRODUCT_EXECUTION
    if (target && target->type == EXPR_MEMBER && expr->as.assign.op == ASTTokenKind::ASSIGN &&
        target->as.member.object->type == EXPR_IDENTIFIER) {
        const auto& object = target->as.member.object->as.identifier;
        const auto* symbol = symbol_table_lookup(checker->symbols, std::string(object.name, object.length).c_str());
        if (symbol && symbol->type) {
            if (auto* call = computed_property_call(checker, type_resolve(symbol->type), target, expr->as.assign.value)) {
                *const_cast<ASTExpr*>(expr) = *call;
                return type_check_call_with_expected(checker, expr, nullptr);
            }
        }
    }
#endif
    Type* target_type = type_check_expr(checker, target);
    // The target supplies inference context, while this assignment owns the
    // final storage conversion and returns the unconverted RHS value.
    Type* value_type = expr->as.assign.op == ASTTokenKind::ASSIGN
        ? type_check_expr_with_expected(checker, expr->as.assign.value, target_type,
            ExpectedConversionOwner::EnclosingUse)
        : type_check_expr(checker, expr->as.assign.value);
    if (type_is_error(target_type) || type_is_error(value_type)) {
        return type_error(checker->types);
    }

    if (expr->as.assign.op != ASTTokenKind::ASSIGN) {
        Type const* resolved_target = target_type ? type_resolve(target_type) : nullptr;
        if (resolved_target &&
            vj::TypeView(resolved_target).kind() == vj::TypeKindEnum::Struct) {
            type_checker_add_error(
                checker, TYPE_ERROR_ERROR, TYPE_ERR_INVALID_OPERATION,
                "Compound assignment is not defined for overloaded struct operators; use an explicit binary expression followed by assignment",
                expr->location, target_type, value_type);
            return type_error(checker->types);
        }
    }

    if (!type_checker_validate_mutation_target(checker, target, value_type)) {
        return type_error(checker->types);
    }

    // Check type compatibility
    if (!type_compatible(target_type, value_type)) {
        type_checker_add_error(checker, TYPE_ERROR_ERROR, TYPE_ERR_TYPE_MISMATCH,
                               "Type mismatch in assignment", expr->location, target_type,
                               value_type);
        return type_error(checker->types);
    }

    // The storage conversion belongs to the assignment target; the expression
    // still returns the original input value and its original checked type.
    if (expr->as.assign.op == ASTTokenKind::ASSIGN &&
        !type_checker_record_conversion(checker, value_type, target_type,
            ASTCheckedConversionKind::Contextual, nullptr,
            checked_assignment.checked_storage_conversion)) {
        type_checker_add_error(checker, TYPE_ERROR_ERROR, TYPE_ERR_GENERIC,
            "Unable to retain checked assignment conversion", expr->location, target_type, value_type);
        return type_error(checker->types);
    }

    return value_type;
}

// ============================================================================
// Lambda Type Checking
// ============================================================================

Type* type_check_lambda(TypeChecker* checker, const ASTExpr* expr) {
    if (!checker || !expr) {
        return checker ? type_error(checker->types) : nullptr;
    }
    if (expr->type != EXPR_LAMBDA) {
        return type_error(checker->types);
    }

    ASTLambdaExpr* lambda = &const_cast<ASTExpr*>(expr)->as.lambda;
    lambda->checked_scope = nullptr;
    lambda->checked_formals = nullptr;
    lambda->checked_formal_count = 0;
    lambda->checked_formals_published = false;
    lambda->captures = nullptr;
    lambda->capture_count = 0;
    for (size_t i = 0; i < lambda->param_count; ++i) {
        lambda->params[i].checked_binding = nullptr;
    }

    // An inferred signature supplies context, not proof that the body was checked.
    Type* inferred = lambda->inferred_type && !type_is_error(lambda->inferred_type)
                         ? type_resolve(lambda->inferred_type) : nullptr;
    bool const has_signature = inferred && type_is_function(inferred);
    auto const inferred_parameters = has_signature
        ? vj::TypeView(inferred).function_parameters()
        : std::span<const Type* const>{};
    Type* callable_return = has_signature ? type_function_return(inferred)
                                         : type_unknown(checker->types);
    Type* expected_return = callable_return;
    if (lambda->is_async) {
        const auto* task = callable_return
            ? vj::TypeView(type_resolve(callable_return)).as_task() : nullptr;
        if (has_signature && !task) {
            type_checker_add_error(checker, TYPE_ERROR_ERROR, TYPE_ERR_RETURN_TYPE,
                                   "Async lambda requires a function type returning Task<T>",
                                   expr->location, callable_return, nullptr);
            return type_error(checker->types);
        }
        if (task) expected_return = const_cast<Type*>(task->result_type);
    }

    // Build parameter types
    Type** param_types = nullptr;
    if (lambda->param_count > 0) {
        param_types =
            static_cast<Type**>(arena_alloc(checker->arena, lambda->param_count * sizeof(Type*)));
        if (!param_types) {
            return type_error(checker->types);
        }

        for (size_t i = 0; i < lambda->param_count; i++) {
            if (lambda->params[i].type_expr) {
                param_types[i] =
                    type_checker_resolve_type_expr(checker, lambda->params[i].type_expr);
            } else if (lambda->params[i].type_name) {
                param_types[i] = type_checker_resolve_type(checker, lambda->params[i].type_name,
                                                           lambda->params[i].type_name_length);
            } else if (i < inferred_parameters.size()) {
                param_types[i] = const_cast<Type*>(inferred_parameters[i]);
            } else {
                param_types[i] = type_unknown(checker->types);
            }
            if (lambda->params[i].default_expr) {
                if (!type_checker_default_expr_is_self_contained(
                        lambda->params[i].default_expr)) {
                    type_checker_add_error(
                        checker, TYPE_ERROR_ERROR, TYPE_ERR_ARGUMENT_TYPE,
                        "Default parameter value must be a self-contained constant expression",
                        lambda->params[i].default_expr->location, param_types[i], nullptr);
                } else {
                    Type const* default_type =
                        type_check_expr(checker, lambda->params[i].default_expr);
                    if (!type_compatible(param_types[i], default_type)) {
                        type_checker_add_error_fmt(
                            checker, TYPE_ERROR_ERROR, TYPE_ERR_ARGUMENT_TYPE,
                            lambda->params[i].default_expr->location, param_types[i], default_type,
                            "Default value for lambda parameter %zu has incompatible type", i + 1);
                    }
                }
            }
        }
    }

    // Enter a new scope for the lambda if we have a symbol table
    Scope* checked_scope = nullptr;
    if (checker->symbols) {
        checked_scope = symbol_table_enter_scope(checker->definitions, SCOPE_FUNCTION, "<lambda>");
        if (!checked_scope) return type_error(checker->types);

        // Define parameters in scope
        for (size_t i = 0; i < lambda->param_count; i++) {
            // Create null-terminated copy of parameter name
            char* param_name =
                static_cast<char*>(arena_alloc(checker->arena, lambda->params[i].name_length + 1));
            if (!param_name) {
                continue;
            }
            memcpy(param_name, lambda->params[i].name, lambda->params[i].name_length);
            param_name[lambda->params[i].name_length] = '\0';

            SourceLocation const loc = {.filename = nullptr,
                                        .line = ((uint32_t)expr->location.line),
                                        .column = ((uint32_t)expr->location.column),
                                        .offset = 0};
            Symbol* sym = symbol_table_define(checker->definitions, param_name, SYMBOL_PARAMETER,
                                              SYMBOL_FLAG_NONE, loc);
            if (sym) {
                symbol_set_type(sym, param_types[i]);
                lambda->params[i].checked_binding = sym;
            }
        }
    }

    // Lambda control flow cannot return from, break, or continue an outer body.
    LoopContext* const enclosing_loop = checker->current_loop;
    checker->current_loop = nullptr;
    Type* return_type = type_unknown(checker->types);

    if (lambda->is_expression && lambda->body_expr) {
        return_type = type_check_expr_with_expected(checker, lambda->body_expr,
                                                   expected_return);
        if (!type_is_unknown(expected_return) &&
            !type_compatible(expected_return, return_type)) {
            type_checker_add_error(checker, TYPE_ERROR_ERROR, TYPE_ERR_RETURN_TYPE,
                                   "Lambda expression has incompatible return type",
                                   lambda->body_expr->location, expected_return, return_type);
        }
    } else if (lambda->body_block) {
        FunctionContext* const enclosing_function = checker->current_function;
        type_checker_enter_function(checker, expected_return, "<lambda>");
        if (checker->current_function == enclosing_function) {
            checker->current_loop = enclosing_loop;
            if (checker->symbols) symbol_table_exit_scope(checker->definitions);
            return type_error(checker->types);
        }
        type_check_stmt(checker, lambda->body_block);
        if (!checker->current_function->has_return &&
            !type_is_unknown(expected_return) && !type_is_error(expected_return) &&
            vj::TypeView(type_resolve(expected_return)).kind() != vj::TypeKindEnum::Void &&
            vj::TypeView(type_resolve(expected_return)).kind() != vj::TypeKindEnum::Any) {
            type_checker_add_error(checker, TYPE_ERROR_ERROR, TYPE_ERR_MISSING_RETURN,
                                   "Non-void lambda must return a value", expr->location,
                                   expected_return, nullptr);
        }
        return_type = checker->current_function->has_return
                          ? checker->current_function->return_type
                          : type_void(checker->types);
        type_checker_exit_function(checker);
    }
    checker->current_loop = enclosing_loop;

    // Exit lambda scope
    if (checker->symbols) {
        symbol_table_exit_scope(checker->definitions);
    }

    // This identifies the checked lexical owner, not proof of semantic success.
    lambda->checked_scope = checked_scope;
    // Capture transport is derived from resolved body bindings, never a second name lookup.
    std::vector<ASTCapture> captures;
    ASTVisitor capture_visitor{};
    ast_visitor_init(&capture_visitor);
    capture_visitor.visit_identifier = [&](ASTExpr* identifier, void*) {
        const auto* binding = identifier->as.identifier.checked_binding;
        if (!binding || (binding->kind != SYMBOL_VARIABLE && binding->kind != SYMBOL_PARAMETER))
            return ASTVisitorResult::AST_VISIT_CONTINUE;
        const Scope* owner = checked_scope ? checked_scope->parent : nullptr;
        while (owner && owner != binding->declaring_scope) owner = owner->parent;
        if (!owner) return ASTVisitorResult::AST_VISIT_CONTINUE;
        for (const auto& capture : captures)
            if (capture.checked_binding == binding) return ASTVisitorResult::AST_VISIT_CONTINUE;
        ASTCapture capture{};
        capture.checked_binding = binding;
        capture.name = identifier->as.identifier.name;
        capture.name_length = identifier->as.identifier.length;
        capture.is_mutable = (binding->flags & SYMBOL_FLAG_MUTABLE) != 0;
        capture.is_local = owner == checked_scope->parent;
        capture.scope_depth = owner->depth;
        capture.index = static_cast<uint32_t>(captures.size());
        captures.push_back(capture);
        return ASTVisitorResult::AST_VISIT_CONTINUE;
    };
    if (lambda->is_expression) ast_visitor_visit_expr(&capture_visitor, lambda->body_expr, nullptr);
    else ast_visitor_visit_stmt(&capture_visitor, lambda->body_block, nullptr);
    if (!captures.empty()) {
        auto* published = static_cast<ASTCapture*>(arena_alloc(checker->arena, captures.size() * sizeof(ASTCapture)));
        if (!published) return type_error(checker->types);
        memcpy(published, captures.data(), captures.size() * sizeof(ASTCapture));
        lambda->captures = published;
        lambda->capture_count = captures.size();
    }

    // Publish the checked parameter types rather than retaining early contextual
    // Unknown placeholders. Preserve the contextual result contract when present.
    // An unused annotated parameter must have the same type in its binding and
    // the callable signature even when no body expression reads that binding.
    if (has_signature && !type_is_unknown(expected_return)) return_type = expected_return;

    // Build function type
    callable_return = lambda->is_async
        ? vj::semantic::type_task(checker->types, return_type) : return_type;
    if (!callable_return) return type_error(checker->types);
    Type* function_type =
        type_function(checker->types, param_types, lambda->param_count, callable_return,
                      lambda->param_count > 0 &&
                          lambda->params[lambda->param_count - 1].is_variadic);
    size_t min_arity = 0;
    while (min_arity < lambda->param_count && !lambda->params[min_arity].default_expr &&
           !lambda->params[min_arity].is_variadic) {
        min_arity++;
    }
    type_function_set_min_arity(function_type, min_arity);
    if (function_type && function_type->kind == TYPE_FUNCTION && min_arity < lambda->param_count)
        function_type->as.function.default_parameters = lambda->params;
    lambda->inferred_type = function_type;
    lambda->checked_formals_published = publish_checked_formals(checker,
        lambda->params, lambda->param_count, function_type, false, nullptr, nullptr,
        lambda->checked_formals, lambda->checked_formal_count);
    if (!lambda->checked_formals_published) {
        type_checker_add_error(checker, TYPE_ERROR_ERROR, TYPE_ERR_INVALID_OPERATION,
            "Cannot publish matching checked lambda parameters", expr->location, nullptr, nullptr);
        return type_error(checker->types);
    }
    return function_type;
}

// ============================================================================
// Struct Literal Type Checking
// ============================================================================

static Type* expected_struct_type_for_literal(Type* expected_type,
                                              const ASTStructLit* literal) {
    if (!expected_type || !literal) return nullptr;

    Type* resolved = type_resolve(expected_type);
    if (!resolved) return nullptr;

    auto matches_literal = [literal](Type* candidate) -> bool {
        Type* resolved_candidate = type_resolve(candidate);
        if (!resolved_candidate || !type_is_struct(resolved_candidate)) return false;
        const char* candidate_name = type_struct_name(resolved_candidate);
        if (!candidate_name) return false;
        size_t candidate_length = strlen(candidate_name);
        const char* generic_open = strchr(candidate_name, '<');
        if (generic_open) candidate_length = static_cast<size_t>(generic_open - candidate_name);
        return candidate_length == literal->type_name_length &&
               strncmp(candidate_name, literal->type_name, literal->type_name_length) == 0;
    };

    if (type_is_struct(resolved)) {
        return matches_literal(resolved) ? resolved : nullptr;
    }
    if (vj::TypeView(resolved).kind() != vj::TypeKindEnum::Union) return nullptr;

    Type* matching_struct = nullptr;
    const TypeUnion* union_data = vj::TypeView(resolved).as_union();
    for (size_t i = 0; union_data && i < union_data->variant_count; ++i) {
        Type* candidate = union_data->variants[i];
        if (!matches_literal(candidate)) continue;
        if (matching_struct && !type_equal(matching_struct, type_resolve(candidate))) {
            return nullptr;
        }
        matching_struct = type_resolve(candidate);
    }
    return matching_struct;
}

static Type* type_check_struct_literal_with_expected(TypeChecker* checker, // NOLINT(readability-function-size): expected-type struct validation is one coupled field/default pass.
                                                     const ASTExpr* expr,
                                                     Type* expected_type) {
    if (!checker || !expr) {
        return checker ? type_error(checker->types) : nullptr;
    }
    if (expr->type != EXPR_STRUCT) {
        return type_error(checker->types);
    }
    const ASTStructLit* lit = &expr->as.struct_lit;

    Type* expected_struct_type = expected_struct_type_for_literal(expected_type, lit);
    Type const* expected_resolved = expected_struct_type
                                        ? type_resolve(expected_struct_type)
                                        : nullptr;
    Type* struct_type = nullptr;
    if (expected_resolved && type_is_struct(expected_resolved)) {
        struct_type = expected_struct_type;
    }
    if (!struct_type) {
        struct_type =
            type_checker_resolve_type(checker, lit->type_name, lit->type_name_length);
    }
    Type* resolved_struct = type_resolve(struct_type);
    if (type_is_error(struct_type)) {
        type_checker_add_error_fmt(checker, TYPE_ERROR_ERROR, TYPE_ERR_UNDEFINED_TYPE,
                                   expr->location, nullptr, nullptr, "Undefined struct type '%.*s'",
                                   (int)lit->type_name_length, lit->type_name);
        return type_error(checker->types);
    }

    // A generic alias literal is source-named as the alias, while the
    // expected Activity parameter is the applied underlying schema. When
    // both resolve to the same struct declaration, use the expected applied
    // schema for field checking; the expected type is the authoritative
    // source of the alias's concrete arguments in this context.
    if (struct_type && vj::TypeView(struct_type).kind() == vj::TypeKindEnum::Alias && expected_type &&
        resolved_struct && type_is_struct(resolved_struct)) {
        Type* alias_target = type_resolve(vj::TypeView(struct_type).as_alias()->aliased_type);
        Type* expected_target = type_resolve(expected_type);
        const char* alias_name = type_struct_name(alias_target);
        const char* expected_name = type_struct_name(expected_target);
        if (alias_target && expected_target && type_is_struct(alias_target) &&
            type_is_struct(expected_target) && alias_name && expected_name &&
            strcmp(alias_name, expected_name) == 0) {
            Type* materialized_expected = expected_type;
            auto const expected_view = vj::TypeView(expected_target);
            auto const alias_view = vj::TypeView(alias_target);
            const auto expected_args = expected_view.struct_applied_arguments();
            if (!expected_args.empty() &&
                alias_view.struct_type_parameters().size() == expected_args.size()) {
                Type* specialized = type_checker_instantiate(
                    checker, alias_target,
                    const_cast<Type**>(expected_args.data()), expected_args.size());
                if (specialized && !type_is_error(specialized) &&
                    !type_has_unresolved_vars(specialized)) {
                    materialized_expected = specialized;
                }
            }
            struct_type = materialized_expected;
            resolved_struct = type_resolve(materialized_expected);
        }
    }

    // Generic aliases can resolve to an applied struct shell whose
    // declaration fields still contain the alias body's type variables. Use
    // the alias target declaration and its applied arguments to materialize
    // the field graph before checking nested literals. This keeps alias
    // literals on the same instantiated schema path as direct generic
    // literals instead of exposing unresolved `$T` fields.
    const auto resolved_struct_args =
        resolved_struct && vj::TypeView(resolved_struct).kind() == vj::TypeKindEnum::Struct
            ? vj::TypeView(resolved_struct).struct_applied_arguments()
            : std::span<const Type* const>{};
    if (struct_type && vj::TypeView(struct_type).kind() == vj::TypeKindEnum::Alias &&
        !resolved_struct_args.empty() &&
        !vj::TypeView(resolved_struct).struct_type_parameters().empty()) {
        bool unresolved_field = false;
        for (const TypeField& field : vj::TypeView(resolved_struct).struct_fields()) {
            if (type_has_unresolved_vars(field.type)) {
                unresolved_field = true;
                break;
            }
        }
        Type* alias_target = type_resolve(vj::TypeView(struct_type).as_alias()->aliased_type);
        Type* expected_applied = expected_type ? type_resolve(expected_type) : nullptr;
        auto applied_args = resolved_struct_args;
        const auto expected_applied_args =
            expected_applied && vj::TypeView(expected_applied).kind() == vj::TypeKindEnum::Struct
                ? vj::TypeView(expected_applied).struct_applied_arguments()
                : std::span<const Type* const>{};
        if (!expected_applied_args.empty()) {
            applied_args = expected_applied_args;
        }
        if ((unresolved_field || expected_applied != nullptr) && alias_target &&
            type_is_struct(alias_target) &&
            vj::TypeView(alias_target).struct_type_parameters().size() == applied_args.size()) {
            Type* repaired = type_checker_instantiate(
                checker, alias_target, const_cast<Type**>(applied_args.data()),
                applied_args.size());
            if (repaired && !type_is_error(repaired)) {
                struct_type = repaired;
                resolved_struct = type_resolve(repaired);
            }
        }
    }

    // Recursive generic substitutions can expose an applied placeholder with
    // no fields for a self-referential child edge. Re-resolve the declaration
    // from the literal name and instantiate that source-owned schema so a
    // nested literal sees the same fields as its outer Tree<T> value.
    if (expected_struct_type && resolved_struct && type_is_struct(resolved_struct) &&
        vj::TypeView(resolved_struct).struct_fields().empty() &&
        !vj::TypeView(resolved_struct).struct_applied_arguments().empty()) {
        Type* generic_decl = type_checker_resolve_type(
            checker, lit->type_name, lit->type_name_length);
        Type* resolved_generic_decl = type_resolve(generic_decl);
        if (resolved_generic_decl && type_is_struct(resolved_generic_decl) &&
            !vj::TypeView(resolved_generic_decl).struct_fields().empty() &&
            vj::TypeView(resolved_generic_decl).struct_type_parameters().size() ==
                vj::TypeView(resolved_struct).struct_applied_arguments().size()) {
            Type* repaired = type_checker_instantiate(
                checker, resolved_generic_decl,
                const_cast<Type**>(vj::TypeView(resolved_struct)
                                       .struct_applied_arguments()
                                       .data()),
                vj::TypeView(resolved_struct).struct_applied_arguments().size());
            if (repaired && !type_is_error(repaired) &&
                type_struct_field_count(repaired) > 0) {
                struct_type = repaired;
                resolved_struct = type_resolve(repaired);
            }
        }
    }

    if (!type_is_struct(resolved_struct)) {
        type_checker_add_error_fmt(
            checker, TYPE_ERROR_ERROR, TYPE_ERR_TYPE_MISMATCH, expr->location, nullptr, struct_type,
            "'%.*s' is not a struct type", (int)lit->type_name_length, lit->type_name);
        return type_error(checker->types);
    }

    // A struct literal may be checked before the declaration pass has copied
    // the explicit impl relationship onto the type object used by the checker.
    // Reconcile that ownership from the current AST before compatibility is
    // evaluated, including imported/re-exported interface names.
    Type* expected_resolved_interface = expected_type ? type_resolve(expected_type) : nullptr;
    if (expected_resolved_interface &&
        vj::TypeView(expected_resolved_interface).kind() == vj::TypeKindEnum::Interface &&
        checker->current_program) {
        const std::string_view expected_interface_name =
            vj::TypeView(expected_resolved_interface).name();
        for (size_t i = 0; i < checker->current_program->decl_count; ++i) {
            ASTDecl const* candidate =
                type_checker_unwrap_export_decl(checker->current_program->declarations[i]);
            if (!candidate || candidate->type != DECL_IMPL) continue;

            const ASTImplDecl* impl = &candidate->as.impl;
            const char* impl_interface_leaf = impl->interface_name;
            size_t impl_interface_leaf_length = impl->interface_name_length;
            if (impl_interface_leaf && impl_interface_leaf_length > 0) {
                for (size_t name_index = impl_interface_leaf_length; name_index > 0;
                     --name_index) {
                    if (impl_interface_leaf[name_index - 1] == '.') {
                        impl_interface_leaf += name_index;
                        impl_interface_leaf_length -= name_index;
                        break;
                    }
                }
            }
            bool const interface_name_matches =
                (impl_interface_leaf != nullptr) &&
                impl_interface_leaf_length == expected_interface_name.size() &&
                strncmp(impl_interface_leaf, expected_interface_name.data(),
                        expected_interface_name.size()) == 0;
            if (!impl->type_name || impl->type_name_length != lit->type_name_length ||
                strncmp(impl->type_name, lit->type_name, lit->type_name_length) != 0 ||
                !interface_name_matches) {
                continue;
            }

            if (!type_struct_add_interface(checker->types, resolved_struct,
                                           expected_resolved_interface)) {
                return type_error(checker->types);
            }
            break;
        }
    }

    // A struct literal used without an expected type, against an expected
    // generic owner with no applied arguments, or through a generic alias
    // must still resolve concrete arguments before field checking. Alias
    // literals retain their source-visible alias name in the AST, while
    // `type_resolve` exposes the underlying generic struct; without this
    // inference path `EnvelopeAlias { value: Order { ... } }` is checked
    // against the unresolved field type `T` and reports a false mismatch.
    const bool expected_is_struct =
        expected_resolved && vj::TypeView(expected_resolved).kind() == vj::TypeKindEnum::Struct;
    const bool resolved_is_struct =
        resolved_struct && vj::TypeView(resolved_struct).kind() == vj::TypeKindEnum::Struct;
    const auto expected_struct_args =
        expected_is_struct ? vj::TypeView(expected_resolved).struct_applied_arguments()
                           : std::span<const Type* const>{};
    const auto resolved_struct_args_for_inference =
        resolved_is_struct ? vj::TypeView(resolved_struct).struct_applied_arguments()
                           : std::span<const Type* const>{};
    const bool expected_generic_without_args =
        expected_is_struct && !vj::TypeView(expected_resolved).struct_type_parameters().empty() &&
        expected_struct_args.empty();
    const bool unresolved_generic_literal =
        resolved_is_struct && (vj::TypeView(resolved_struct).flags() & TYPE_FLAG_GENERIC) != 0 &&
        resolved_struct_args_for_inference.empty();
    if ((!expected_type || expected_generic_without_args || unresolved_generic_literal) &&
        resolved_is_struct &&
        (vj::TypeView(resolved_struct).flags() & TYPE_FLAG_GENERIC)) {
        GenericCallBinding bindings[32] = {};
        size_t binding_count = 0;
        bool inference_ok = true;

        for (size_t i = 0; i < lit->field_count; i++) {
            const ASTStructField* field = &lit->fields[i];
            const TypeField* type_field =
                type_struct_find_field(resolved_struct, field->name, field->name_length);
            if (!type_field) {
                inference_ok = false;
                break;
            }
            Type* value_type = type_check_expr(checker, field->value);
            bool const field_binding_ok = type_checker_bind_generic_call_type(
                checker, type_field->type, value_type, bindings, &binding_count,
                sizeof(bindings) / sizeof(bindings[0]));
            if (!field_binding_ok) {
                type_checker_add_error_fmt(
                    checker, TYPE_ERROR_ERROR, TYPE_ERR_TYPE_MISMATCH, field->value->location,
                    type_field->type, value_type,
                    "Conflicting inferred types for generic struct '%.*s' field '%.*s'",
                    (int)lit->type_name_length, lit->type_name, (int)field->name_length,
                    field->name);
                return type_error(checker->types);
            }
        }

        if (inference_ok) {
            const auto type_params = vj::TypeView(resolved_struct).struct_type_parameters();
            const size_t type_param_count = type_params.size();
            Type** type_args = type_param_count > 0
                                   ? static_cast<Type**>(arena_alloc(
                                         checker->arena, type_param_count * sizeof(Type*)))
                                   : nullptr;
            if (type_param_count == 0 || !type_args) {
                inference_ok = false;
            } else {
                for (size_t i = 0; i < type_param_count; i++) {
                    TypeParam const* param = &type_params[i];
                    type_args[i] = nullptr;
                    for (size_t j = 0; j < binding_count; j++) {
                        if (bindings[j].name_length == param->name_length &&
                            strncmp(bindings[j].name, param->name, param->name_length) == 0) {
                            type_args[i] = bindings[j].type;
                            break;
                        }
                    }
                    if (!type_args[i]) {
                        type_args[i] = param->default_type;
                    }
                    if (!type_args[i]) {
                        inference_ok = false;
                        break;
                    }
                }
            }

            if (inference_ok) {
                Type* specialized = type_checker_instantiate(
                    checker, resolved_struct, type_args, type_param_count);
                if (specialized && !type_is_error(specialized)) {
                    struct_type = specialized;
                    resolved_struct = type_resolve(specialized);
                }
            }
        }
    }

    // Check each field
    for (size_t i = 0; i < lit->field_count; i++) {
        const ASTStructField* field = &lit->fields[i];

        // Look up field in struct type
        const TypeField* type_field =
            type_struct_find_field(resolved_struct, field->name, field->name_length);

        if (!type_field) {
            type_checker_add_error_fmt(
                checker, TYPE_ERROR_ERROR, TYPE_ERR_UNDEFINED_MEMBER, field->value->location,
                nullptr, nullptr, "Unknown field '%.*s' in struct '%.*s'", (int)field->name_length,
                field->name, (int)lit->type_name_length, lit->type_name);
            continue;
        }

        // Check field value type
        Type const* value_type =
            type_check_expr_with_expected(checker, field->value, type_field->type);
        if (!type_compatible(type_field->type, value_type)) {
            char expected_type[256] = {0};
            char actual_type[256] = {0};
            type_to_string(type_field->type, expected_type, sizeof(expected_type));
            type_to_string(value_type, actual_type, sizeof(actual_type));
            type_checker_add_error_fmt(checker, TYPE_ERROR_ERROR, TYPE_ERR_TYPE_MISMATCH,
                                       field->value->location, type_field->type, value_type,
                                       "Field type mismatch: expected %s, got %s", expected_type,
                                       actual_type);
        }
    }

    // A checked record construction must carry every declared field into the
    // immutable body product. Source fields remain first, in source order;
    // omitted defaults follow in declaration order, matching typed-HIR
    // evaluation semantics.
    CheckedBodySummary* summary = active_checked_summary(checker);

    const ASTDecl* definition = resolved_struct->as.structure.definition_declaration;
    const ASTStructDecl* declaration = definition && definition->type == DECL_STRUCT
        ? &definition->as.struct_decl : nullptr;
    const size_t declared_field_count = type_struct_field_count(resolved_struct);
    for (size_t index = 0; index < declared_field_count; ++index) {
        const TypeField* field = type_struct_field(resolved_struct, index);
        if (!field || !field->name) continue;
        bool initialized = false;
        for (size_t source = 0; source < lit->field_count; ++source) {
            const auto& supplied = lit->fields[source];
            if (supplied.name && supplied.name_length == field->name_length &&
                strncmp(supplied.name, field->name, field->name_length) == 0) {
                initialized = true;
                break;
            }
        }
        if (initialized) continue;

        const ASTExpr* default_value = nullptr;
        if (declaration) {
            for (size_t declared = 0; declared < declaration->field_count; ++declared) {
                const auto& candidate = declaration->fields[declared];
                if (candidate.name && candidate.name_length == field->name_length &&
                    strncmp(candidate.name, field->name, field->name_length) == 0) {
                    default_value = candidate.default_value;
                    break;
                }
            }
        }
        if (!default_value) {
            if (field->default_kind == TypeField::DefaultKind::Unsupported) {
                type_checker_add_error_fmt(checker, TYPE_ERROR_ERROR, TYPE_ERR_TYPE_MISMATCH,
                    expr->location, field->type, nullptr,
                    "Default for field '%.*s' in imported struct '%.*s' is not a literal and cannot be restored from its semantic package",
                    static_cast<int>(field->name_length), field->name,
                    static_cast<int>(lit->type_name_length), lit->type_name);
            } else {
                type_checker_add_error_fmt(checker, TYPE_ERROR_ERROR, TYPE_ERR_TYPE_MISMATCH,
                    expr->location, field->type, nullptr,
                    "Missing required field '%.*s' in struct '%.*s'",
                    static_cast<int>(field->name_length), field->name,
                    static_cast<int>(lit->type_name_length), lit->type_name);
            }
            continue;
        }

        const ASTExpr* checked_default = nullptr;
        if (summary) {
            auto& defaults = summary->struct_default_fields[expr];
            const auto existing = std::find_if(defaults.begin(), defaults.end(),
                [&](const CheckedStructDefaultField& value) {
                    return value.name.size() == field->name_length &&
                        value.name == std::string_view(field->name, field->name_length);
                });
            if (existing != defaults.end()) {
                checked_default = existing->value;
            }
        }
        if (!checked_default) {
            ASTExpr* clone = ast_clone_expr(checker->arena, default_value,
                ASTCloneFlags::AST_CLONE_DEFAULT);
            if (!clone) return type_error(checker->types);
            checked_default = clone;
            if (summary) {
                auto& defaults = summary->struct_default_fields[expr];
                defaults.push_back({std::string(field->name, field->name_length), clone});
            }
        }
        Type* default_type = type_check_expr_with_expected(
            checker, checked_default, field->type);
        if (!type_compatible(field->type, default_type)) {
            type_checker_add_error_fmt(checker, TYPE_ERROR_ERROR, TYPE_ERR_TYPE_MISMATCH,
                checked_default->location, field->type, default_type,
                "Default value for field '%.*s' does not match its declared type",
                static_cast<int>(field->name_length), field->name);
        }
    }

    if (type_is_nullable(struct_type) || type_is_nullable(resolved_struct)) {
        Type* present = static_cast<Type*>(arena_alloc(checker->arena, sizeof(Type)));
        if (!present) return type_error(checker->types);
        *present = *resolved_struct;
        present->flags &= ~static_cast<uint32_t>(TypeFlags::TYPE_FLAG_NULLABLE);
        return present;
    }
    return struct_type;
}

Type* type_check_struct_literal(TypeChecker* checker, const ASTExpr* expr) {
    return type_check_struct_literal_with_expected(checker, expr, nullptr);
}

// ============================================================================
// Match Expression Type Checking
// ============================================================================

/**
 * @brief Helper to bind pattern variables to the symbol table
 * Recursively extracts all identifier bindings from a pattern
 * and registers them as local variables with unknown type
 */
static Type* type_checker_resolve_enum_pattern_payload_type(TypeChecker* checker,
                                                            const ASTTypeExpr* type_expr,
                                                            const ASTEnumDecl* enum_decl,
                                                            VJModule* owner_module,
                                                            Type* subject_type) {
    if (!checker || !type_expr) {
        return type_error(checker ? checker->types : nullptr);
    }

    if ((type_expr->kind == AST_TYPE_NAMED || type_expr->kind == AST_TYPE_PRIMITIVE ||
         type_expr->kind == AST_TYPE_GENERIC_PARAM) && enum_decl) {
        Type const* resolved_subject = type_resolve(subject_type);
        if (resolved_subject &&
            vj::TypeView(resolved_subject).kind() == vj::TypeKindEnum::Struct) {
            const auto subject_args = vj::TypeView(resolved_subject).struct_applied_arguments();
            for (size_t i = 0; i < enum_decl->type_param_count; ++i) {
                const ASTTypeParam* param = &enum_decl->type_params[i];
                if (param->name_length == type_expr->as.named.length &&
                    strncmp(param->name, type_expr->as.named.name, param->name_length) == 0 &&
                    i < subject_args.size()) {
                    return const_cast<Type*>(subject_args[i]);
                }
            }
        }
        Type* resolved = type_checker_resolve_type_expr(checker, type_expr);
        if (resolved && !type_is_error(resolved) && !type_is_unknown(resolved)) {
            return resolved;
        }
        return owner_module
                   ? type_checker_resolve_type_expr_from_module(checker, owner_module, type_expr)
                   : resolved;
    }

    if (type_expr->kind == AST_TYPE_APPLIED) {
        Type* base = type_checker_resolve_type_expr(checker, type_expr->as.applied.base);
        if ((!base || type_is_error(base) || type_is_unknown(base)) && owner_module) {
            base = type_checker_resolve_type_expr_from_module(
                checker, owner_module, type_expr->as.applied.base);
        }
        if (!base || type_is_error(base)) {
            return type_error(checker->types);
        }
        size_t const arg_count = type_expr->as.applied.arg_count;
        Type** args = arg_count > 0
                          ? static_cast<Type**>(arena_alloc(checker->arena,
                                                            arg_count * sizeof(Type*)))
                          : nullptr;
        if (arg_count > 0 && !args) {
            return type_error(checker->types);
        }
        for (size_t i = 0; i < arg_count; ++i) {
            args[i] = type_checker_resolve_enum_pattern_payload_type(
                checker, type_expr->as.applied.type_args[i], enum_decl, owner_module,
                subject_type);
            if (!args[i] || type_is_error(args[i])) {
                return type_error(checker->types);
            }
        }
        Type* instantiated = type_checker_instantiate(checker, base, args, arg_count);
        return instantiated;
    }

    if (type_expr->kind == AST_TYPE_ARRAY) {
        Type* element_type = type_checker_resolve_enum_pattern_payload_type(
            checker, type_expr->as.array.element_type, enum_decl, owner_module, subject_type);
        if (!element_type || type_is_error(element_type)) {
            return type_error(checker->types);
        }
        return type_array(checker->types, element_type, type_expr->as.array.size);
    }

    return type_checker_resolve_type_expr(checker, type_expr);
}

static bool type_checker_validate_match_pattern(TypeChecker* checker,
                                                const ASTPattern* pattern,
                                                Type* subject_type) {
    if (!checker || !pattern) return true;

    switch (pattern->kind) {
        case PATTERN_IDENTIFIER:
        case PATTERN_WILDCARD:
            return true;

        case PATTERN_LITERAL: {
            Type* actual = pattern->as.literal.value
                                ? type_check_expr(checker, pattern->as.literal.value)
                                : type_error(checker->types);
            Type* expected = type_resolve(subject_type);
            if (!expected || type_is_error(expected) || type_is_unknown(expected) ||
                !actual || type_is_error(actual) || type_compatible(expected, actual)) {
                return true;
            }
            type_checker_add_error_fmt(
                checker, TYPE_ERROR_ERROR, TYPE_ERR_ARGUMENT_TYPE, pattern->location, expected,
                actual, "Enum pattern literal type mismatch");
            return false;
        }

        case PATTERN_RANGE: {
            bool valid = true;
            Type* expected = type_resolve(subject_type);
            if (expected && !type_is_error(expected) && !type_is_unknown(expected) &&
                vj::TypeView(expected).kind() != vj::TypeKindEnum::Int) {
                type_checker_add_error_fmt(
                    checker, TYPE_ERROR_ERROR, TYPE_ERR_ARGUMENT_TYPE, pattern->location, expected,
                    type_int(checker->types), "Enum range pattern requires int subject");
                valid = false;
            }
            Type* start = pattern->as.range.start
                ? type_check_expr(checker, pattern->as.range.start) : type_error(checker->types);
            Type* end = pattern->as.range.end
                ? type_check_expr(checker, pattern->as.range.end) : type_error(checker->types);
            Type* integer = type_int(checker->types);
            if (!start || type_is_error(start) || !type_compatible(integer, start)) {
                type_checker_add_error_fmt(checker, TYPE_ERROR_ERROR, TYPE_ERR_ARGUMENT_TYPE,
                    pattern->location, integer, start, "Range pattern start must be int");
                valid = false;
            }
            if (!end || type_is_error(end) || !type_compatible(integer, end)) {
                type_checker_add_error_fmt(checker, TYPE_ERROR_ERROR, TYPE_ERR_ARGUMENT_TYPE,
                    pattern->location, integer, end, "Range pattern end must be int");
                valid = false;
            }
            return valid;
        }

        case PATTERN_GUARD:
            return type_checker_validate_match_pattern(
                checker, pattern->as.guard.pattern, subject_type);

        case PATTERN_OR: {
            bool valid = true;
            for (size_t i = 0; i < pattern->as.or_pattern.pattern_count; ++i) {
                valid &= type_checker_validate_match_pattern(
                    checker, pattern->as.or_pattern.patterns[i], subject_type);
            }
            return valid;
        }

        case PATTERN_ARRAY:
        case PATTERN_TUPLE: {
            Type* expected = type_resolve(subject_type);
            Type* element_type = nullptr;
            if (expected && type_is_array(expected)) {
                element_type = type_array_element(expected);
            }
            if (!element_type) return true;
            bool valid = true;
            for (size_t i = 0; i < pattern->as.array.element_count; ++i) {
                valid &= type_checker_validate_match_pattern(
                    checker, pattern->as.array.elements[i], element_type);
            }
            if (pattern->as.array.rest) {
                valid &= type_checker_validate_match_pattern(
                    checker, pattern->as.array.rest, subject_type);
            }
            return valid;
        }

        case PATTERN_STRUCT: {
            Type* expected = type_resolve(subject_type);
            if (!expected || !type_is_struct(expected)) return true;
            bool valid = true;
            for (size_t i = 0; i < pattern->as.struct_pattern.field_count; ++i) {
                const ASTPatternField* field = &pattern->as.struct_pattern.fields[i];
                const TypeField* declared = type_struct_find_field(
                    expected, field->name, field->name_length);
                if (!declared) continue;
                ASTPattern shorthand = {};
                const ASTPattern* child = field->pattern;
                if (!child) {
                    shorthand.kind = PATTERN_IDENTIFIER;
                    shorthand.location = pattern->location;
                    shorthand.as.identifier.name = field->name;
                    shorthand.as.identifier.name_length = field->name_length;
                    child = &shorthand;
                }
                valid &= type_checker_validate_match_pattern(checker, child, declared->type);
            }
            return valid;
        }

        case PATTERN_VARIANT: {
            if (pattern->as.variant.is_type_pattern) return true;
            char variant_name[512];
            if (!pattern->as.variant.name ||
                pattern->as.variant.name_length >= sizeof(variant_name)) {
                return false;
            }
            memcpy(variant_name, pattern->as.variant.name, pattern->as.variant.name_length);
            variant_name[pattern->as.variant.name_length] = '\0';
            Symbol const* variant = symbol_table_lookup(checker->symbols, variant_name);
            ASTEnumVariant const* declaration = variant ? variant->enum_variant : nullptr;
            if (!variant || variant->kind != SYMBOL_ENUM_MEMBER || !declaration ||
                !variant->enum_decl) {
                type_checker_add_error_fmt(
                    checker, TYPE_ERROR_ERROR, TYPE_ERR_UNDEFINED_MEMBER, pattern->location,
                    nullptr, nullptr, "Unknown enum variant pattern '%s'", variant_name);
                return false;
            }

            Type* expected = type_resolve(subject_type);
            if (expected && !type_is_error(expected) && !type_is_unknown(expected) &&
                vj::TypeView(expected).kind() == vj::TypeKindEnum::Struct) {
                std::string_view expected_name = vj::TypeView(expected).name();
                std::string_view owner_name(variant->enum_decl->name,
                                            variant->enum_decl->name_length);
                if (expected_name != owner_name) {
                    type_checker_add_error_fmt(
                        checker, TYPE_ERROR_ERROR, TYPE_ERR_ARGUMENT_TYPE, pattern->location,
                        expected, variant->type, "Enum pattern owner type mismatch");
                    return false;
                }
            }

            const ASTPattern* inner = pattern->as.variant.inner;
            size_t payload_count = declaration->is_struct_variant
                                        ? declaration->field_count
                                        : declaration->tuple_type_count;
            if (payload_count == 0) {
                if (inner) {
                    type_checker_add_error_fmt(
                        checker, TYPE_ERROR_ERROR, TYPE_ERR_ARGUMENT_COUNT, pattern->location,
                        nullptr, nullptr, "Unit enum variant pattern cannot bind a payload");
                    return false;
                }
                return true;
            }
            if (!inner) {
                type_checker_add_error_fmt(
                    checker, TYPE_ERROR_ERROR, TYPE_ERR_ARGUMENT_COUNT, pattern->location, nullptr,
                    nullptr, "Enum variant pattern requires a payload");
                return false;
            }

            VJModule* owner_module = type_checker_resolve_enum_variant_owner(checker, variant);
            bool valid = true;
            if (declaration->is_struct_variant) {
                if (inner->kind != PATTERN_STRUCT) {
                    type_checker_add_error_fmt(
                        checker, TYPE_ERROR_ERROR, TYPE_ERR_ARGUMENT_TYPE, inner->location,
                        nullptr, nullptr, "Struct enum variant pattern requires named fields");
                    return false;
                }
                for (size_t i = 0; i < inner->as.struct_pattern.field_count; ++i) {
                    const ASTPatternField* field = &inner->as.struct_pattern.fields[i];
                    for (size_t declared_index = 0; declared_index < declaration->field_count;
                         ++declared_index) {
                        const ASTStructFieldDecl* declared_field = &declaration->fields[declared_index];
                        if (declared_field->name_length != field->name_length ||
                            strncmp(declared_field->name, field->name, field->name_length) != 0) {
                            continue;
                        }
                        Type* field_type = type_checker_resolve_enum_pattern_payload_type(
                            checker, declared_field->type_expr, variant->enum_decl, owner_module,
                            expected);
                        ASTPattern shorthand = {};
                        const ASTPattern* child = field->pattern;
                        if (!child) {
                            shorthand.kind = PATTERN_IDENTIFIER;
                            shorthand.location = inner->location;
                            shorthand.as.identifier.name = field->name;
                            shorthand.as.identifier.name_length = field->name_length;
                            child = &shorthand;
                        }
                        valid &= type_checker_validate_match_pattern(checker, child, field_type);
                        break;
                    }
                }
            } else if (inner->kind == PATTERN_TUPLE) {
                if (inner->as.array.element_count != payload_count) {
                    type_checker_add_error_fmt(
                        checker, TYPE_ERROR_ERROR, TYPE_ERR_ARGUMENT_COUNT, inner->location,
                        nullptr, nullptr, "Enum variant pattern payload count mismatch");
                    return false;
                }
                for (size_t i = 0; i < payload_count; ++i) {
                    Type* payload_type = type_checker_resolve_enum_pattern_payload_type(
                        checker, declaration->tuple_types[i], variant->enum_decl, owner_module,
                        expected);
                    valid &= type_checker_validate_match_pattern(
                        checker, inner->as.array.elements[i], payload_type);
                }
            } else if (payload_count == 1) {
                Type* payload_type = type_checker_resolve_enum_pattern_payload_type(
                    checker, declaration->tuple_types[0], variant->enum_decl, owner_module, expected);
                valid &= type_checker_validate_match_pattern(checker, inner, payload_type);
            } else {
                type_checker_add_error_fmt(
                    checker, TYPE_ERROR_ERROR, TYPE_ERR_ARGUMENT_COUNT, inner->location, nullptr,
                    nullptr, "Tuple enum variant pattern requires all payloads");
                valid = false;
            }
            return valid;
        }
    }
    return true;
}

static VJModule* type_checker_resolve_enum_variant_owner(TypeChecker* checker,
                                                         const Symbol* variant) {
    if (!checker || !variant || !variant->module_path || !checker->module_loader) {
        return nullptr;
    }
    return module_loader_resolve_imported_symbol_owner(
        static_cast<VJModuleLoader*>(checker->module_loader), variant, checker->source_path,
        nullptr);
}

static bool type_checker_collect_enum_constructor_generic_arg(
    TypeChecker* checker, const ASTTypeExpr* declared_type, Type* actual_type,
    const ASTEnumDecl* enum_decl, Type** enum_args, size_t enum_arg_count) {
    if (!checker || !declared_type || !actual_type || !enum_decl || !enum_args) {
        return false;
    }

    if (declared_type->kind == AST_TYPE_NAMED ||
        declared_type->kind == AST_TYPE_PRIMITIVE ||
        declared_type->kind == AST_TYPE_GENERIC_PARAM) {
        for (size_t i = 0; i < enum_arg_count; ++i) {
            const ASTTypeParam* param = &enum_decl->type_params[i];
            if (param->name_length == declared_type->as.named.length &&
                strncmp(param->name, declared_type->as.named.name,
                        param->name_length) == 0) {
                enum_args[i] = actual_type;
                return true;
            }
        }
        return false;
    }

    if (declared_type->kind == AST_TYPE_ARRAY) {
        Type const* resolved_actual = type_resolve(actual_type);
        if (!resolved_actual ||
            vj::TypeView(resolved_actual).kind() != vj::TypeKindEnum::Array) {
            return false;
        }
        return type_checker_collect_enum_constructor_generic_arg(
            checker, declared_type->as.array.element_type,
            type_array_element(resolved_actual), enum_decl, enum_args, enum_arg_count);
    }

    if (declared_type->kind == AST_TYPE_APPLIED) {
        Type const* resolved_actual = type_resolve(actual_type);
        const auto resolved_actual_args =
            resolved_actual && vj::TypeView(resolved_actual).kind() == vj::TypeKindEnum::Struct
                ? vj::TypeView(resolved_actual).struct_applied_arguments()
                : std::span<const Type* const>{};
        if (resolved_actual_args.empty()) {
            return false;
        }
        size_t const count =
            declared_type->as.applied.arg_count < resolved_actual_args.size()
                ? declared_type->as.applied.arg_count
                : resolved_actual_args.size();
        bool collected = false;
        for (size_t i = 0; i < count; ++i) {
            collected |= type_checker_collect_enum_constructor_generic_arg(
                checker, declared_type->as.applied.type_args[i],
                const_cast<Type*>(resolved_actual_args[i]), enum_decl, enum_args,
                enum_arg_count);
        }
        return collected;
    }

    return false;
}

static void bind_pattern_variables(TypeChecker* checker, const ASTPattern* pattern, Type* inferred_type);
static void bind_pattern_variables_mode(TypeChecker* checker, const ASTPattern* pattern,
                                        Type* inferred_type, bool reuse_existing);

static void bind_pattern_variables_impl(TypeChecker* checker, const ASTPattern* pattern, // NOLINT(readability-function-size): pattern binding updates one recursive symbol environment.
                                   Type* inferred_type, bool reuse_existing) {
    if (!checker || !pattern || !checker->symbols) {
        return;
    }

    if (!type_checker_retain_pattern_fields(checker, pattern)) return;
    auto* checked_pattern = const_cast<ASTPattern*>(pattern);
    checked_pattern->checked_type = inferred_type;
    checked_pattern->checked_binding = nullptr;
    checked_pattern->checked_variant = nullptr;
    switch (pattern->kind) {
        case PATTERN_IDENTIFIER: {
            // Bind the identifier to the symbol table
            const char* name = pattern->as.identifier.name;
            size_t const len = pattern->as.identifier.name_length;

            // Create a null-terminated copy for symbol table
            char* null_term = static_cast<char*>(arena_alloc(checker->arena, len + 1));
            if (null_term) {
                memcpy(null_term, name, len);
                null_term[len] = '\0';

                // Define as a local variable with the inferred type
                SourceLocation const loc = {.filename = nullptr,
                                            .line = (uint32_t)pattern->location.line,
                                            .column = (uint32_t)pattern->location.column,
                                            .offset = 0};
                Symbol* symbol = reuse_existing
                    ? symbol_table_lookup_local(checker->definitions, null_term)
                    : symbol_table_define(checker->definitions, null_term, SYMBOL_VARIABLE,
                                          SYMBOL_FLAG_INITIALIZED, loc);
                if (symbol) {
                    if (reuse_existing) {
                        if (!symbol->type || !type_equal(symbol->type, inferred_type)) {
                            type_checker_add_error(
                                checker, TYPE_ERROR_ERROR, TYPE_ERR_TYPE_MISMATCH,
                                "OR pattern alternatives bind incompatible variable types",
                                pattern->location, symbol->type, inferred_type);
                            break;
                        }
                    } else {
                        symbol_set_type(symbol, inferred_type);
                    }
                    checked_pattern->checked_binding = symbol;
                }
            }
            break;
        }

        case PATTERN_ARRAY:
        case PATTERN_TUPLE: {
            // Bind all elements in array/tuple pattern
            Type* element_type = type_unknown(checker->types);
            Type const* resolved = type_resolve(inferred_type);
            if (resolved && type_is_array(resolved)) {
                element_type = type_array_element(resolved);
            }
            for (size_t i = 0; i < pattern->as.array.element_count; i++) {
                bind_pattern_variables_mode(checker, pattern->as.array.elements[i],
                                            element_type, reuse_existing);
            }
            // Bind rest pattern if present
            if (pattern->as.array.rest) {
                bind_pattern_variables_mode(checker, pattern->as.array.rest,
                                            inferred_type, reuse_existing);
            }
            break;
        }

        case PATTERN_STRUCT: {
            const Type* resolved = type_resolve(inferred_type);
            for (size_t i = 0; i < pattern->as.struct_pattern.field_count; ++i) {
                const auto& selected = pattern->as.struct_pattern.fields[i];
                const TypeField* field = resolved && type_is_struct(resolved)
                    ? type_struct_find_field(resolved, selected.name, selected.name_length) : nullptr;
                bind_pattern_variables_mode(checker, selected.pattern,
                    field ? field->type : type_unknown(checker->types), reuse_existing);
            }
            break;
        }

        case PATTERN_VARIANT: {
            if (pattern->as.variant.is_type_pattern) {
                Type* pattern_type = type_checker_resolve_type(
                    checker, pattern->as.variant.name, pattern->as.variant.name_length);
                if (!pattern_type || type_is_error(pattern_type)) {
                    type_checker_add_error_fmt(
                        checker, TYPE_ERROR_ERROR, TYPE_ERR_UNDEFINED_TYPE,
                        pattern->location, nullptr, nullptr, "Unknown type pattern '%.*s'",
                        (int)pattern->as.variant.name_length, pattern->as.variant.name);
                    break;
                }
                if (pattern->as.variant.inner) {
                    // A generic named pattern has no type arguments in its
                    // surface form. Use the concrete match subject to retain
                    // the instantiated field types for the inner binding.
                    Type* binding_type = pattern_type;
                    Type const* resolved_subject = type_resolve(inferred_type);
                    if (resolved_subject &&
                        vj::TypeView(resolved_subject).kind() == vj::TypeKindEnum::Union) {
                        const TypeUnion* subject_union = vj::TypeView(resolved_subject).as_union();
                        for (size_t variant_index = 0;
                             subject_union && variant_index < subject_union->variant_count;
                             ++variant_index) {
                            Type* variant = type_resolve(
                                subject_union->variants[variant_index]);
                            const std::string_view variant_name =
                                variant ? vj::TypeView(variant).name() : std::string_view{};
                            const std::string_view pattern_name =
                                pattern_type ? vj::TypeView(pattern_type).name()
                                              : std::string_view{};
                            const bool same_named_type =
                                !variant_name.empty() && variant_name == pattern_name;
                            if (same_named_type) {
                                binding_type = variant;
                                break;
                            }
                        }
                    }
                    if (type_is_generic(pattern_type) && resolved_subject &&
                        vj::TypeView(resolved_subject).kind() == vj::TypeKindEnum::Struct &&
                        !vj::TypeView(resolved_subject).struct_applied_arguments().empty()) {
                        binding_type = inferred_type;
                    }
                    bind_pattern_variables_mode(checker, pattern->as.variant.inner,
                                                binding_type, reuse_existing);
                }
                break;
            }
            // Resolve declaration-derived payload types from the qualified enum variant symbol.
            Symbol const* variant = nullptr;
            char variant_name[512];
            if (pattern->as.variant.name && pattern->as.variant.name_length < sizeof(variant_name)) {
                memcpy(variant_name, pattern->as.variant.name, pattern->as.variant.name_length);
                variant_name[pattern->as.variant.name_length] = '\0';
                variant = symbol_table_lookup(checker->symbols, variant_name);
            }
            checked_pattern->checked_variant = variant;
            ASTEnumVariant const* declaration = variant ? variant->enum_variant : nullptr;
            const ASTPattern* inner = pattern->as.variant.inner;
            if (!inner || !declaration) break;
            if (inner->kind == PATTERN_TUPLE || inner->kind == PATTERN_STRUCT) {
                if (!type_checker_retain_pattern_fields(checker, inner)) return;
                auto* checked_inner = const_cast<ASTPattern*>(inner);
                checked_inner->checked_type = inferred_type;
                checked_inner->checked_binding = nullptr;
                checked_inner->checked_variant = nullptr;
                publish_checked_body_fact(checker, CheckedBodyFact::Kind::Pattern,
                                          nullptr, nullptr, inner);
            }
            VJModule* owner_module = type_checker_resolve_enum_variant_owner(checker, variant);
            if (declaration->tuple_type_count > 0) {
                if (inner->kind == PATTERN_TUPLE) {
                    size_t const count =
                        inner->as.array.element_count < declaration->tuple_type_count
                            ? inner->as.array.element_count
                            : declaration->tuple_type_count;
                    for (size_t i = 0; i < count; i++) {
                        Type* payload_type =
                            type_checker_resolve_enum_pattern_payload_type(
                                checker, declaration->tuple_types[i], variant->enum_decl,
                                owner_module, inferred_type);
                        bind_pattern_variables_mode(checker, inner->as.array.elements[i],
                                                    payload_type, reuse_existing);
                    }
                } else if (declaration->tuple_type_count == 1) {
                    Type* payload_type =
                        type_checker_resolve_enum_pattern_payload_type(
                            checker, declaration->tuple_types[0], variant->enum_decl,
                            owner_module, inferred_type);
                        bind_pattern_variables_mode(checker, inner, payload_type, reuse_existing);
                }
            } else {
                if (inner->kind == PATTERN_STRUCT) {
                    Type const* resolved_subject = type_resolve(inferred_type);
                    for (size_t field_index = 0;
                         field_index < inner->as.struct_pattern.field_count; ++field_index) {
                        const ASTPatternField* pattern_field =
                            &inner->as.struct_pattern.fields[field_index];
                        Type* field_type = type_unknown(checker->types);
                        for (size_t declared_index = 0;
                             declared_index < declaration->field_count; ++declared_index) {
                            const ASTStructFieldDecl* declared_field =
                                &declaration->fields[declared_index];
                            if (declared_field->name_length != pattern_field->name_length ||
                                strncmp(declared_field->name, pattern_field->name,
                                        pattern_field->name_length) != 0) {
                                continue;
                            }
                            const ASTTypeExpr* field_expr = declared_field->type_expr;
                            if (field_expr &&
                                (field_expr->kind == AST_TYPE_NAMED ||
                                 field_expr->kind == AST_TYPE_PRIMITIVE) &&
                                resolved_subject &&
                                    vj::TypeView(resolved_subject).kind() ==
                                        vj::TypeKindEnum::Struct &&
                                !vj::TypeView(resolved_subject).struct_applied_arguments().empty() &&
                                variant->enum_decl) {
                                const auto subject_args =
                                    vj::TypeView(resolved_subject).struct_applied_arguments();
                                for (size_t type_param = 0;
                                     type_param < variant->enum_decl->type_param_count;
                                     ++type_param) {
                                    if (field_expr->as.named.length ==
                                            variant->enum_decl->type_params[type_param].name_length &&
                                        strncmp(field_expr->as.named.name,
                                                variant->enum_decl->type_params[type_param].name,
                                                field_expr->as.named.length) == 0 &&
                                        type_param < subject_args.size()) {
                                        field_type = const_cast<Type*>(subject_args[type_param]);
                                        break;
                                    }
                                }
                            }
                            if (field_expr && type_is_unknown(field_type)) {
                                Type* declared_field_type =
                                    type_checker_resolve_enum_pattern_payload_type(
                                        checker, field_expr, variant->enum_decl, owner_module,
                                        inferred_type);
                                if (declared_field_type && !type_is_error(declared_field_type)) {
                                    field_type = declared_field_type;
                                }
                            }
                            break;
                        }
                        const ASTPattern* field_pattern = pattern_field->pattern;
                        bind_pattern_variables_mode(checker, field_pattern, field_type, reuse_existing);
                    }
                } else {
                    bind_pattern_variables_mode(checker, inner, type_unknown(checker->types),
                                                reuse_existing);
                }
            }
            break;
        }

        case PATTERN_GUARD: {
            // Bind the inner pattern
            if (pattern->as.guard.pattern) {
                bind_pattern_variables_mode(checker, pattern->as.guard.pattern, inferred_type,
                                            reuse_existing);
            }
            break;
        }

        case PATTERN_OR: {
            // Bind variables from all alternatives (they should be the same)
            for (size_t i = 0; i < pattern->as.or_pattern.pattern_count; i++) {
                bind_pattern_variables_mode(checker, pattern->as.or_pattern.patterns[i],
                    inferred_type, reuse_existing || i > 0);
            }
            break;
        }

        case PATTERN_WILDCARD:
        case PATTERN_LITERAL:
        case PATTERN_RANGE:
            // These don't bind variables
            break;
    }
}

static void bind_pattern_variables(TypeChecker* checker, const ASTPattern* pattern, Type* inferred_type) {
    bind_pattern_variables_mode(checker, pattern, inferred_type, false);
}

static void bind_pattern_variables_mode(TypeChecker* checker, const ASTPattern* pattern,
                                        Type* inferred_type, bool reuse_existing) {
    bind_pattern_variables_impl(checker, pattern, inferred_type, reuse_existing);
    publish_checked_body_fact(checker, CheckedBodyFact::Kind::Pattern, nullptr, nullptr, pattern);
}

static Type* match_nonnullable_type(TypeChecker* checker, Type* type) {
    if (!checker || !type || !type_is_nullable(type)) return type;
    Type* narrowed = static_cast<Type*>(arena_alloc(checker->arena, sizeof(Type)));
    if (!narrowed) return type;
    *narrowed = *type;
    narrowed->flags &= ~TYPE_FLAG_NULLABLE;
    return narrowed;
}

static void narrow_match_pattern_bindings(TypeChecker* checker, const ASTPattern* pattern, // NOLINT(readability-function-size): match narrowing preserves one recursive refinement environment.
                                          Type* inferred_type) {
    if (!checker || !pattern || !checker->symbols) return;
    switch (pattern->kind) {
        case PATTERN_IDENTIFIER: {
            char name[256];
            size_t const length = pattern->as.identifier.name_length < sizeof(name) - 1
                                      ? pattern->as.identifier.name_length
                                      : sizeof(name) - 1;
            memcpy(name, pattern->as.identifier.name, length);
            name[length] = '\0';
            Symbol* symbol = symbol_table_lookup_local(checker->definitions, name);
            if (symbol) symbol_set_type(symbol, match_nonnullable_type(checker, inferred_type));
            return;
        }
        case PATTERN_ARRAY:
        case PATTERN_TUPLE: {
            Type* element_type = type_unknown(checker->types);
            Type const* resolved = type_resolve(inferred_type);
            if (resolved && type_is_array(resolved)) element_type = type_array_element(resolved);
            for (size_t i = 0; i < pattern->as.array.element_count; i++) {
                narrow_match_pattern_bindings(checker, pattern->as.array.elements[i], element_type);
            }
            if (pattern->as.array.rest) {
                narrow_match_pattern_bindings(checker, pattern->as.array.rest, inferred_type);
            }
            return;
        }
        case PATTERN_STRUCT: {
            Type const* resolved = type_resolve(inferred_type);
            for (size_t i = 0; i < pattern->as.struct_pattern.field_count; i++) {
                const ASTPatternField* field_pattern = &pattern->as.struct_pattern.fields[i];
                Type* field_type = type_unknown(checker->types);
                if (resolved && type_is_struct(resolved)) {
                    const TypeField* field = type_struct_find_field(
                        resolved, field_pattern->name, field_pattern->name_length);
                    if (field) field_type = field->type;
                }
                if (field_pattern->pattern) {
                    narrow_match_pattern_bindings(checker, field_pattern->pattern, field_type);
                } else {
                    ASTPattern shorthand = {};
                    shorthand.kind = PATTERN_IDENTIFIER;
                    shorthand.as.identifier.name = field_pattern->name;
                    shorthand.as.identifier.name_length = field_pattern->name_length;
                    narrow_match_pattern_bindings(checker, &shorthand, field_type);
                }
            }
            return;
        }
        case PATTERN_GUARD:
            narrow_match_pattern_bindings(checker, pattern->as.guard.pattern, inferred_type);
            return;
        case PATTERN_OR:
            for (size_t i = 0; i < pattern->as.or_pattern.pattern_count; i++) {
                narrow_match_pattern_bindings(checker, pattern->as.or_pattern.patterns[i],
                                              inferred_type);
            }
            return;
        case PATTERN_VARIANT:
            if (pattern->as.variant.is_type_pattern) {
                Type* pattern_type = type_checker_resolve_type(
                    checker, pattern->as.variant.name, pattern->as.variant.name_length);
                if (pattern->as.variant.inner && pattern_type && !type_is_error(pattern_type)) {
                    Type* binding_type = pattern_type;
                    Type const* resolved_subject = type_resolve(inferred_type);
                    if (resolved_subject &&
                        vj::TypeView(resolved_subject).kind() == vj::TypeKindEnum::Union) {
                        const TypeUnion* subject_union = vj::TypeView(resolved_subject).as_union();
                        for (size_t variant_index = 0;
                             subject_union && variant_index < subject_union->variant_count;
                             ++variant_index) {
                            Type* variant = type_resolve(
                                subject_union->variants[variant_index]);
                            const std::string_view variant_name =
                                variant ? vj::TypeView(variant).name() : std::string_view{};
                            const std::string_view pattern_name =
                                pattern_type ? vj::TypeView(pattern_type).name()
                                              : std::string_view{};
                            const bool same_named_type =
                                !variant_name.empty() && variant_name == pattern_name;
                            if (same_named_type) {
                                binding_type = variant;
                                break;
                            }
                        }
                    }
                    if (type_is_generic(pattern_type) && resolved_subject &&
                        vj::TypeView(resolved_subject).kind() == vj::TypeKindEnum::Struct &&
                        !vj::TypeView(resolved_subject).struct_applied_arguments().empty()) {
                        binding_type = inferred_type;
                    }
                    narrow_match_pattern_bindings(checker, pattern->as.variant.inner,
                                                  binding_type);
                }
                return;
            }
            if (pattern->as.variant.inner) {
                Symbol const* variant = nullptr;
                char variant_name[512];
                if (pattern->as.variant.name &&
                    pattern->as.variant.name_length < sizeof(variant_name)) {
                    memcpy(variant_name, pattern->as.variant.name,
                           pattern->as.variant.name_length);
                    variant_name[pattern->as.variant.name_length] = '\0';
                    variant = symbol_table_lookup(checker->symbols, variant_name);
                }
                ASTEnumVariant const* declaration = variant ? variant->enum_variant : nullptr;
                VJModule* owner_module = type_checker_resolve_enum_variant_owner(checker, variant);
                if (variant && declaration &&
                    declaration->tuple_type_count > 0) {
                    if (pattern->as.variant.inner->kind == PATTERN_TUPLE) {
                        size_t const count = pattern->as.variant.inner->as.array.element_count <
                                                     declaration->tuple_type_count
                                                 ? pattern->as.variant.inner->as.array.element_count
                                                 : declaration->tuple_type_count;
                        for (size_t i = 0; i < count; ++i) {
                            Type* payload_type =
                                type_checker_resolve_enum_pattern_payload_type(
                                    checker, declaration->tuple_types[i], variant->enum_decl,
                                    owner_module, inferred_type);
                            narrow_match_pattern_bindings(
                                checker, pattern->as.variant.inner->as.array.elements[i],
                                payload_type);
                        }
                    } else if (declaration->tuple_type_count == 1) {
                        Type* payload_type =
                            type_checker_resolve_enum_pattern_payload_type(
                                checker, declaration->tuple_types[0], variant->enum_decl,
                                owner_module, inferred_type);
                        narrow_match_pattern_bindings(checker, pattern->as.variant.inner,
                                                      payload_type);
                    } else {
                        narrow_match_pattern_bindings(checker, pattern->as.variant.inner,
                                                      inferred_type);
                    }
                } else {
                    narrow_match_pattern_bindings(checker, pattern->as.variant.inner,
                                                  inferred_type);
                }
            }
            return;
        case PATTERN_WILDCARD:
        case PATTERN_LITERAL:
        case PATTERN_RANGE:
            return;
    }
}

// Coverage consumes the checked variant identity, independent of import aliases.
static bool checked_pattern_covers_variant(const ASTPattern* pattern,
                                          const ASTEnumVariant* variant) {
    if (!pattern) return false;
    using vj::semantic::match_coverage::pattern_is_irrefutable;
    if (pattern->kind == PATTERN_OR) {
        for (size_t i = 0; i < pattern->as.or_pattern.pattern_count; ++i) {
            if (checked_pattern_covers_variant(pattern->as.or_pattern.patterns[i], variant)) {
                return true;
            }
        }
        return false;
    }
    if (pattern->kind == PATTERN_GUARD) return false;
    if (pattern->kind == PATTERN_WILDCARD || pattern->kind == PATTERN_IDENTIFIER) return true;
    return pattern->kind == PATTERN_VARIANT && pattern->checked_variant &&
           pattern->checked_variant->enum_variant == variant &&
           pattern_is_irrefutable(pattern->as.variant.inner);
}

static void type_checker_validate_match_coverage(TypeChecker* checker,
                                                 const ASTExpr* expr,
                                                 Type* subject_type) {
    using namespace vj::semantic::match_coverage;
    PatternCoverageSet coverage{};
    const auto& match = expr->as.match;
    for (size_t i = 0; i < match.arm_count; ++i) {
        const ASTPattern* pattern = match.arms[i].pattern;
        if (!pattern) continue;
        if (!pattern_bindings_are_consistent(pattern)) {
            type_checker_add_error(checker, TYPE_ERROR_ERROR, TYPE_ERR_TYPE_MISMATCH,
                "Every OR-pattern alternative must bind the same names with the same mutability",
                pattern->location, nullptr, nullptr);
        }
        const ASTPattern* duplicate = nullptr;
        bool duplicate_binding = false;
        if (pattern->kind == PATTERN_OR) {
            for (size_t j = 0; j < pattern->as.or_pattern.pattern_count; ++j) {
                duplicate_binding |= ast_pattern_has_duplicate_bindings(
                    pattern->as.or_pattern.patterns[j], &duplicate);
            }
        } else {
            duplicate_binding = ast_pattern_has_duplicate_bindings(pattern, &duplicate);
        }
        if (duplicate_binding) {
            type_checker_add_error(checker, TYPE_ERROR_ERROR, TYPE_ERR_TYPE_MISMATCH,
                "Duplicate binding name in match pattern",
                duplicate ? duplicate->location : pattern->location, nullptr, nullptr);
        }
        if (check_pattern_covered(&coverage, pattern) == PatternCoverage::Full) {
            type_checker_add_error(checker, TYPE_ERROR_WARNING, TYPE_ERR_TYPE_MISMATCH,
                "Unreachable pattern in match arm", pattern->location, nullptr, nullptr);
        }
        coverage_add(&coverage, pattern);
    }
    Type const* resolved = type_resolve(subject_type);
    const auto* structure = resolved ? vj::TypeView(resolved).as_struct() : nullptr;
    const ASTEnumDecl* declaration = structure ? structure->enum_declaration : nullptr;
    if (declaration) {
        for (size_t v = 0; v < declaration->variant_count; ++v) {
            bool covered = false;
            for (size_t i = 0; i < match.arm_count; ++i) {
                covered |= checked_pattern_covers_variant(match.arms[i].pattern,
                                                          &declaration->variants[v]);
            }
            if (!covered) {
                const auto& variant = declaration->variants[v];
                type_checker_add_error_fmt(checker, TYPE_ERROR_ERROR, TYPE_ERR_TYPE_MISMATCH,
                    expr->location, subject_type, nullptr,
                    "Non-exhaustive match: missing arm for enum variant '%.*s::%.*s'",
                    static_cast<int>(declaration->name_length), declaration->name,
                    static_cast<int>(variant.name_length), variant.name);
                break;
            }
        }
    } else if (!coverage.has_catch_all && match.arm_count > 0) {
        type_checker_add_error(checker, TYPE_ERROR_WARNING, TYPE_ERR_TYPE_MISMATCH,
            "Match expression may not be exhaustive. Consider adding a wildcard '_' pattern.",
            expr->location, nullptr, nullptr);
    }
}

static Type* type_check_match_with_expected(TypeChecker* checker, const ASTExpr* expr,
                                            Type* expected_type) {
    if (!checker || !expr) {
        return checker ? type_error(checker->types) : nullptr;
    }
    if (expr->type != EXPR_MATCH) {
        return type_error(checker->types);
    }

    const ASTMatchExpr* match_expr = &expr->as.match;

    // Type check the subject expression
    Type* subject_type = type_check_expr(checker, match_expr->subject);

    // Empty matches still require coverage validation.
    if (match_expr->arm_count == 0) {
        type_checker_validate_match_coverage(checker, expr, subject_type);
        return type_void(checker->types);
    }

    // Check all arms and find common return type
    Type* common_type = nullptr;

    for (size_t i = 0; i < match_expr->arm_count; i++) {
        const ASTMatchArm* arm = &match_expr->arms[i];
        Type* arm_type = nullptr;

        if (arm->pattern) {
            type_checker_validate_match_pattern(checker, arm->pattern, subject_type);
        }

        // Push a new scope for pattern bindings
        if (checker->symbols) {
            symbol_table_enter_scope(checker->definitions, SCOPE_BLOCK, "match_arm");

            // Bind pattern variables before checking arm value
            if (arm->pattern) {
                clear_checked_pattern(arm->pattern);
                bind_pattern_variables(checker, arm->pattern, subject_type);
            }
        }

        if (arm->pattern && arm->pattern->kind == PATTERN_GUARD &&
            arm->pattern->as.guard.condition) {
            Type* guard_type = type_check_expr(checker, arm->pattern->as.guard.condition);
            Type const* resolved_guard = type_resolve(guard_type);
            if (!resolved_guard ||
                vj::TypeView(resolved_guard).kind() != vj::TypeKindEnum::Bool) {
                type_checker_add_error(
                    checker, TYPE_ERROR_ERROR, TYPE_ERR_TYPE_MISMATCH,
                    "Match guard condition must be boolean",
                    arm->pattern->as.guard.condition->location, type_bool(checker->types),
                    guard_type);
            } else {
                narrow_match_pattern_bindings(checker, arm->pattern, subject_type);
            }
        }

        // Get the type of this arm's result
        if (arm->is_block && arm->body) {
            // Block arms are statements: check their complete bodies in the
            // pattern scope, including enclosing-function returns. They do not
            // produce an implicit expression value.
            type_check_stmt(checker, arm->body);
            arm_type = type_void(checker->types);
        } else if (arm->value) {
            // For expression arms, type check the value
            arm_type = expected_type
                           ? type_check_expr_with_expected(checker, arm->value, expected_type,
                               ExpectedConversionOwner::EnclosingUse)
                           : type_check_expr(checker, arm->value);
        } else {
            arm_type = type_void(checker->types);
        }

        // Pop the pattern scope
        if (checker->symbols) {
            symbol_table_exit_scope(checker->definitions);
        }

        // First arm sets the common type
        if (i == 0) {
            common_type = arm_type;
        } else {
            // Check if this arm's type is compatible with the common type
            if (!type_equal(common_type, arm_type)) {
                // Type unification: try to find a common supertype
                if (arm_type && common_type) {
                    // Skip void/unknown arm types (block arms without explicit value)
                    if (vj::TypeView(arm_type).kind() == vj::TypeKindEnum::Void ||
                        vj::TypeView(arm_type).kind() == vj::TypeKindEnum::Unknown) {
                        // Keep the common type as-is
                    } else if (vj::TypeView(common_type).kind() == vj::TypeKindEnum::Void ||
                               vj::TypeView(common_type).kind() == vj::TypeKindEnum::Unknown) {
                        // Upgrade common type to this arm's type
                        common_type = arm_type;
                    } else {
                        bool const arm_assignable_to_common =
                            type_compatible(common_type, arm_type);
                        bool const common_is_float_and_arm_is_int =
                            vj::TypeView(common_type).kind() == vj::TypeKindEnum::Float &&
                            vj::TypeView(arm_type).kind() == vj::TypeKindEnum::Int;
                        if (arm_assignable_to_common || common_is_float_and_arm_is_int) {
                            // Keep the current common type.
                        } else if (type_compatible(arm_type, common_type) ||
                                   (vj::TypeView(common_type).kind() == vj::TypeKindEnum::Int &&
                                    vj::TypeView(arm_type).kind() == vj::TypeKindEnum::Float)) {
                            // Widen to the arm type for assignment or numeric promotion.
                            common_type = arm_type;
                        } else {
                            // Incompatible types: report a warning and use unknown.
                            type_checker_add_error(checker, TYPE_ERROR_WARNING,
                                                   TYPE_ERR_TYPE_MISMATCH,
                                                   "Match arms have incompatible types",
                                                   expr->location, common_type, arm_type);
                            common_type = type_unknown(checker->types);
                        }
                    }
                }
            }
        }
    }

    // Match owns the join of arm values. The enclosing expected type supplies
    // inference context, but its conversion applies to the completed match.
    if (common_type && !type_is_error(common_type) && !type_is_unknown(common_type) &&
        vj::TypeView(type_resolve(common_type)).kind() != vj::TypeKindEnum::Void) {
        for (size_t i = 0; i < match_expr->arm_count; ++i) {
            const auto& arm = match_expr->arms[i];
            if (arm.is_block || !arm.value) continue;
            const auto* actual = arm.value->checked_conversion
                ? arm.value->checked_conversion->target_type : arm.value->inferred_type;
            if (!actual || type_is_error(actual)) continue;
            if (!type_compatible(common_type, actual)) {
                type_checker_add_error(checker, TYPE_ERROR_ERROR, TYPE_ERR_TYPE_MISMATCH,
                    "Match arm cannot convert to the common result type", arm.value->location,
                    common_type, actual);
            } else if (!type_checker_record_conversion(checker, actual, common_type,
                ASTCheckedConversionKind::Contextual, nullptr,
                arm.value->checked_conversion)) {
                type_checker_add_error(checker, TYPE_ERROR_ERROR, TYPE_ERR_GENERIC,
                    "Unable to retain checked match arm conversion", arm.value->location,
                    common_type, actual);
            }
        }
    }
    type_checker_validate_match_coverage(checker, expr, subject_type);
    return common_type ? common_type : type_unknown(checker->types);
}

Type* type_check_match(TypeChecker* checker, const ASTExpr* expr) {
    return type_check_match_with_expected(checker, expr, nullptr);
}

// ============================================================================
// Type Resolution
// ============================================================================

/**
 * @brief Resolve an ASTTypeExpr to a Type
 *
 * This function converts AST type expressions (from parsing) into
 * actual Type objects used by the type system. It handles:
 * - Primitive types (int, float, bool, string, etc.)
 * - Named types (user-defined types, type parameters)
 * - Applied generic types (List<int>, Map<K, V>)
 * - Nullable types (int?)
 * - Array types ([int])
 * - Function types ((int, int) -> bool)
 * - Union types (int | string)
 */

// Forward declaration for the inner implementation (defined immediately below).
static Type* type_checker_resolve_type_expr_core(TypeChecker* checker,
                                                 const ASTTypeExpr* type_expr);

static Type* type_checker_apply_implicit_type_defaults(TypeChecker* checker, Type* type) {
    if (!checker || !type || !(vj::TypeView(type).flags() & TYPE_FLAG_GENERIC)) {
        return type;
    }

    Type* instantiated = type_checker_instantiate(checker, type, nullptr, 0);
    if (instantiated && vj::TypeView(instantiated).kind() != vj::TypeKindEnum::Error) {
        return instantiated;
    }

    // Keep generic types without defaults unresolved until explicit arguments
    // are supplied by the caller.
    return type;
}

Type* type_checker_resolve_type_expr(TypeChecker* checker, const ASTTypeExpr* type_expr) {
    if (!checker) {
        return nullptr;
    }
    if (!type_expr) {
        return type_error(checker->types);
    }

    // Guard against cyclic type-expression resolution (e.g. mutually-recursive aliases).
    if (checker->type_resolution_depth >= checker->max_type_resolution_depth) {
        type_checker_add_error_fmt(
            checker, TYPE_ERROR_ERROR, TYPE_ERR_UNDEFINED_TYPE, Location{}, nullptr, nullptr,
            "Type resolution depth exceeded - possible cyclic type definition");
        return type_error(checker->types);
    }
    checker->type_resolution_depth++;
    Type* result = type_checker_resolve_type_expr_core(checker, type_expr);
    checker->type_resolution_depth--;
    return result;
}

static Type* type_checker_resolve_type_expr_core(TypeChecker* checker,
                                                 const ASTTypeExpr* type_expr) {
    switch (type_expr->kind) {
        case AST_TYPE_PRIMITIVE:
        case AST_TYPE_NAMED:
            // Resolve by name
            return type_checker_apply_implicit_type_defaults(
                checker, type_checker_resolve_type(checker, type_expr->as.named.name,
                                                   type_expr->as.named.length));

        case AST_TYPE_GENERIC_PARAM: {
            Type* type_param = type_checker_lookup_type_param(
                checker, type_expr->as.named.name, type_expr->as.named.length);
            return type_param ? type_param : type_error(checker->types);
        }

        case AST_TYPE_APPLIED: {
#ifdef VJ_CPP_PRODUCT_EXECUTION
            if (vj_is_source_task_application(type_expr)) {
                if (type_expr->as.applied.arg_count != 1 || !type_expr->as.applied.type_args) {
                    type_checker_add_error(checker, TYPE_ERROR_ERROR, TYPE_ERR_UNDEFINED_TYPE,
                                           "Task requires exactly one result type", type_expr->location,
                                           nullptr, nullptr);
                    return type_error(checker->types);
                }
                Type* result = type_checker_resolve_type_expr(checker, type_expr->as.applied.type_args[0]);
                return type_is_error(result) ? result : vj::semantic::type_task(checker->types, result);
            }
#endif

            // Resolve the base type first
            Type* base = type_checker_resolve_type_expr(checker, type_expr->as.applied.base);
            if (type_is_error(base)) {
                return base;
            }

            // Resolve all type arguments
            Type** type_args = static_cast<Type**>(
                arena_alloc(checker->arena, type_expr->as.applied.arg_count * sizeof(Type*)));
            if (!type_args) {
                return type_error(checker->types);
            }

            for (size_t i = 0; i < type_expr->as.applied.arg_count; i++) {
                type_args[i] =
                    type_checker_resolve_type_expr(checker, type_expr->as.applied.type_args[i]);
                if (type_is_error(type_args[i])) {
                    return type_args[i];
                }
            }

            // Instantiate the generic type with the type arguments
            return type_checker_instantiate(checker, base, type_args,
                                    type_expr->as.applied.arg_count);
        }

        case AST_TYPE_ARRAY: {
            Type* element =
                type_checker_resolve_type_expr(checker, type_expr->as.array.element_type);
            if (type_is_error(element)) {
                return element;
            }
            return type_array(checker->types, element, type_expr->as.array.size);
        }

        case AST_TYPE_FUNCTION: {
            // Resolve parameter types
            Type** param_types = nullptr;
            if (type_expr->as.function.param_count > 0) {
                param_types = static_cast<Type**>(arena_alloc(
                    checker->arena, type_expr->as.function.param_count * sizeof(Type*)));
                if (!param_types) {
                    return type_error(checker->types);
                }

                for (size_t i = 0; i < type_expr->as.function.param_count; i++) {
                    param_types[i] = type_checker_resolve_type_expr(
                        checker, type_expr->as.function.param_types[i]);
                    if (type_is_error(param_types[i])) {
                        return param_types[i];
                    }
                }
            }

            // Resolve return type
            Type* return_type = type_void(checker->types);
            if (type_expr->as.function.return_type) {
                return_type =
                    type_checker_resolve_type_expr(checker, type_expr->as.function.return_type);
                if (type_is_error(return_type)) {
                    return return_type;
                }
            }

            return type_function(checker->types, param_types, type_expr->as.function.param_count,
                                 return_type, type_expr->as.function.is_variadic);
        }

        case AST_TYPE_NULLABLE: {
            Type* inner = type_checker_resolve_type_expr(checker, type_expr->as.nullable.inner);
            if (type_is_error(inner)) {
                return inner;
            }
            // Keep nullable representation aligned with semantic_analyzer:
            // nullable is a modifier on the resolved inner type, not a
            // second union representation that generic substitution cannot
            // compare consistently.
            return type_nullable(checker->types, inner);
        }

        case AST_TYPE_REFERENCE: {
            Type* referenced =
                type_checker_resolve_type_expr(checker, type_expr->as.pointer.pointee);
            if (type_is_error(referenced)) {
                return referenced;
            }
            return type_reference(checker->types, referenced, false);
        }

        case AST_TYPE_POINTER: {
            Type* pointee =
                type_checker_resolve_type_expr(checker, type_expr->as.pointer.pointee);
            if (type_is_error(pointee)) {
                return pointee;
            }
            return type_pointer(checker->types, pointee, true);
        }

        case AST_TYPE_UNION: {
            Type** members = static_cast<Type**>(
                arena_alloc(checker->arena, type_expr->as.union_type.member_count * sizeof(Type*)));
            if (!members) {
                return type_error(checker->types);
            }

            for (size_t i = 0; i < type_expr->as.union_type.member_count; i++) {
                members[i] =
                    type_checker_resolve_type_expr(checker, type_expr->as.union_type.members[i]);
                if (type_is_error(members[i])) {
                    return members[i];
                }
            }

            return type_union(checker->types, members, type_expr->as.union_type.member_count,
                              nullptr, 0);
        }

        default:
            return type_error(checker->types);
    }
}

Type* type_checker_resolve_type(TypeChecker* checker, const char* type_name, size_t name_length) {
    if (!checker) {
        return nullptr;
    }
    if (!type_name) {
        return type_error(checker->types);
    }

    // Generic parameters are lexical type names and shadow builtin spellings.
    Type* type_param = type_checker_lookup_type_param(checker, type_name, name_length);
    if (type_param) {
        return type_param;
    }

    // Check primitive types first
    if (name_length == 3 && strncmp(type_name, "int", 3) == 0) {
        return type_int(checker->types);
    }
    if (name_length == 5 && strncmp(type_name, "float", 5) == 0) {
        return type_float(checker->types);
    }
    if (name_length == 4 && strncmp(type_name, "bool", 4) == 0) {
        return type_bool(checker->types);
    }
    if (name_length == 6 && strncmp(type_name, "string", 6) == 0) {
        return type_string(checker->types);
    }
    if (name_length == 4 && strncmp(type_name, "void", 4) == 0) {
        return type_void(checker->types);
    }
    if (name_length == 4 && strncmp(type_name, "null", 4) == 0) {
        return type_null(checker->types);
    }
    if (name_length == 3 && strncmp(type_name, "any", 3) == 0) {
        return type_any(checker->types);
    }
    if (name_length == 6 && strncmp(type_name, "object", 6) == 0) {
        return type_object(checker->types);
    }
    if (name_length == 5 && strncmp(type_name, "never", 5) == 0) {
        return type_never(checker->types);
    }
    if (name_length == 5 && strncmp(type_name, "array", 5) == 0) {
        return type_array(checker->types, type_any(checker->types), -1);
    }

    Type* qualified_type = type_checker_resolve_qualified_type_name(checker, type_name, name_length);
    if (qualified_type) {
        return qualified_type;
    }

    // Look up in symbol table
    if (checker->symbols) {
        // Create null-terminated string for lookup
        char* name_copy = static_cast<char*>(arena_alloc(checker->arena, name_length + 1));
        if (name_copy) {
            memcpy(name_copy, type_name, name_length);
            name_copy[name_length] = '\0';

            Symbol const* sym = symbol_table_lookup(checker->symbols, name_copy);
            if (sym && sym->kind == SYMBOL_TYPE_ALIAS && sym->type &&
                vj::TypeView(sym->type).kind() == vj::TypeKindEnum::Alias) {
                // Preserve generic alias owners until applied.
                // For ordinary aliases (including recursive `T = ... | [T]`),
                // never re-resolve the AST body on lookup — that re-enters this
                // function through `[T]` and overflows. Callers peel via
                // type_resolve / type_compatible when they need the body.
                return sym->type;
            }
            Type const* resolved_sym_type = sym && sym->type ? type_resolve(sym->type) : nullptr;
            if (sym && sym->declaration) {
                ASTDecl* decl = type_checker_symbol_data_as_decl(sym);
                bool const needs_rebuild = (resolved_sym_type == nullptr) ||
                                           vj::TypeView(resolved_sym_type).kind() ==
                                               vj::TypeKindEnum::Any ||
                                           vj::TypeView(resolved_sym_type).kind() ==
                                               vj::TypeKindEnum::Unknown ||
                                           (vj::TypeView(resolved_sym_type).kind() ==
                                                vj::TypeKindEnum::Struct &&
                                            type_checker_struct_needs_rebuild(resolved_sym_type));
                if (decl && decl->type == DECL_STRUCT && needs_rebuild) {
                    Type* rebuilt = type_checker_build_imported_struct_type(
                        checker, const_cast<VJModule*>(sym->definition_owner), decl);
                    if (rebuilt) {
                        return rebuilt;
                    }
                }
            }
            if (sym && sym->kind == SYMBOL_TYPE && sym->type) {
                // NOLINTNEXTLINE(misc-const-correctness): this helper returns mutable Type* through the checker API.
                Type* resolved = type_resolve(sym->type);
                return resolved ? resolved : sym->type;
            }
            if (sym && sym->kind == SYMBOL_STRUCT && sym->type) {
                // NOLINTNEXTLINE(misc-const-correctness): this helper returns mutable Type* through the checker API.
                Type* resolved = type_resolve(sym->type);
                return resolved ? resolved : sym->type;
            }
            if (sym && sym->kind == SYMBOL_ENUM && sym->type) {
                // NOLINTNEXTLINE(misc-const-correctness): this helper returns mutable Type* through the checker API.
                Type* resolved = type_resolve(sym->type);
                return resolved ? resolved : sym->type;
            }
            if (sym && sym->kind == SYMBOL_INTERFACE && sym->type) {
                // NOLINTNEXTLINE(misc-const-correctness): this helper returns mutable Type* through the checker API.
                Type* resolved = type_resolve(sym->type);
                return resolved ? resolved : sym->type;
            }
            // Also check for type parameters registered in symbol table
            if (sym && sym->kind == SYMBOL_TYPE_PARAM && sym->type) {
                // NOLINTNEXTLINE(misc-const-correctness): this helper returns mutable Type* through the checker API.
                Type* resolved = type_resolve(sym->type);
                return resolved ? resolved : sym->type;
            }
        }
    }

    return type_error(checker->types);
}

// ============================================================================
// Statement Type Checking
// ============================================================================

bool type_check_stmt(TypeChecker* checker, const ASTStmt* stmt) {
    if (!checker || !stmt) {
        return false;
    }

    // Publish structural statement facts at the same boundary that validates
    // the statement. The old completion visitor rebuilt this parent/ordinal
    // index by walking the entire body a second time after checking.
    struct StatementPublication final {
        TypeChecker* checker;
        bool active = false;
        StatementPublication(TypeChecker* value, const ASTStmt* statement) : checker(value) {
            if (!checker->checked_body_summaries || !checker->current_function_decl) return;
            auto& summary = (*checker->checked_body_summaries)[checker->current_function_decl];
            const auto statement_index = static_cast<std::uint32_t>(summary.statements.size());
            if (summary.statement_ids.emplace(statement, statement_index).second) {
                const auto* parent = checker->checked_statement_stack->empty()
                    ? nullptr : checker->checked_statement_stack->back();
                const auto ordinal = parent
                    ? (*checker->checked_statement_child_ordinals)[parent]++ : 0U;
                summary.statements.push_back(statement);
                summary.control_flow.push_back({statement, parent, statement->type, ordinal});
                CheckedStatementStructure structure;
                structure.statement = statement;
                structure.kind = statement->type;
                switch (statement->type) {
                    case ASTStmtType::STMT_BLOCK:
                        for (size_t index = 0; index < statement->as.block.count; ++index)
                            if (statement->as.block.statements && statement->as.block.statements[index])
                                structure.children.push_back(statement->as.block.statements[index]);
                        break;
                    case ASTStmtType::STMT_EXPRESSION:
                        structure.primary_expression = statement->as.expression.expr;
                        break;
                    case ASTStmtType::STMT_DECL:
                        structure.declaration = statement->as.decl_stmt.decl;
                        if (structure.declaration)
                            structure.declaration_kind = structure.declaration->type;
                        if (structure.declaration &&
                            structure.declaration->type == ASTDeclType::DECL_VARIABLE) {
                            const auto& variable = structure.declaration->as.var;
                            structure.declaration_binding = variable.checked_binding;
                            structure.declaration_type = variable.checked_binding
                                ? variable.checked_binding->type : nullptr;
                            structure.declaration_initializer = variable.initializer;
                            structure.declaration_is_mutable = variable.is_mutable;
                            structure.declaration_is_workflow_input = variable.is_workflow_input;
                            structure.primary_expression = variable.initializer;
                        } else if (structure.declaration &&
                                   structure.declaration->type == ASTDeclType::DECL_DESTRUCTURE) {
                            const auto& destruct = structure.declaration->as.destruct;
                            structure.pattern = destruct.pattern;
                            structure.declaration_initializer = destruct.initializer;
                            structure.primary_expression = destruct.initializer;
                            structure.declaration_is_mutable = destruct.is_mutable;
                        }
                        break;
                    case ASTStmtType::STMT_IF:
                        structure.conditional_has_binding = statement->as.if_stmt.binding_name != nullptr;
                        structure.conditional_binding = statement->as.if_stmt.checked_binding;
                        structure.primary_expression = statement->as.if_stmt.condition
                            ? statement->as.if_stmt.condition : statement->as.if_stmt.binding_value;
                        structure.secondary_expression = statement->as.if_stmt.binding_value;
                        if (statement->as.if_stmt.then_branch) structure.children.push_back(statement->as.if_stmt.then_branch);
                        if (statement->as.if_stmt.else_branch) structure.children.push_back(statement->as.if_stmt.else_branch);
                        break;
                    case ASTStmtType::STMT_WHILE:
                        structure.primary_expression = statement->as.while_stmt.condition;
                        if (statement->as.while_stmt.body) structure.children.push_back(statement->as.while_stmt.body);
                        break;
                    case ASTStmtType::STMT_FOR:
                        structure.primary_expression = statement->as.for_stmt.condition;
                        structure.secondary_expression = statement->as.for_stmt.increment;
                        if (statement->as.for_stmt.init) structure.children.push_back(statement->as.for_stmt.init);
                        if (statement->as.for_stmt.body) structure.children.push_back(statement->as.for_stmt.body);
                        break;
                    case ASTStmtType::STMT_FOR_IN:
                        structure.range_inclusive = statement->as.for_in.range_inclusive;
                        structure.range_start = statement->as.for_in.iterable;
                        structure.range_end = statement->as.for_in.range_end;
                        if (!structure.range_end && structure.range_start &&
                            structure.range_start->type == ASTExprType::EXPR_BINARY &&
                            (structure.range_start->as.binary.op == ASTTokenKind::DOT_DOT ||
                             structure.range_start->as.binary.op == ASTTokenKind::DOT_DOT_EQ)) {
                            structure.range_is_explicit = true;
                            structure.range_end = structure.range_start->as.binary.right;
                            structure.range_inclusive = structure.range_start->as.binary.op == ASTTokenKind::DOT_DOT_EQ;
                            structure.range_start = structure.range_start->as.binary.left;
                        } else {
                            structure.range_is_explicit = structure.range_end != nullptr;
                        }
                        structure.primary_expression = structure.range_start;
                        structure.secondary_expression = structure.range_end;
                        structure.pattern = statement->as.for_in.pattern;
                        if (statement->as.for_in.body) structure.children.push_back(statement->as.for_in.body);
                        break;
                    case ASTStmtType::STMT_RETURN:
                        structure.return_is_workflow_output = statement->as.return_stmt.is_workflow_output;
                        structure.return_is_workflow_publish = statement->as.return_stmt.is_workflow_publish;
                        structure.return_is_workflow_artifact = statement->as.return_stmt.is_workflow_artifact;
                        structure.primary_expression = statement->as.return_stmt.value;
                        break;
                    case ASTStmtType::STMT_THROW:
                        structure.primary_expression = statement->as.throw_stmt.value;
                        break;
                    case ASTStmtType::STMT_TRY: {
                        const auto& guard = statement->as.try_catch;
                        structure.children.push_back(guard.try_body);
                        structure.catch_clauses.resize(guard.catch_count);
                        for (size_t index = 0; index < guard.catch_count; ++index)
                            structure.children.push_back(guard.catch_clauses[index].body);
                        structure.has_finally = guard.finally_body != nullptr;
                        if (guard.finally_body) structure.children.push_back(guard.finally_body);
                        structure.failure_diagnostic_type = type_string(checker->types);
                        break;
                    }
                    case ASTStmtType::STMT_DEFER:
                        if (statement->as.defer_stmt.stmt) structure.children.push_back(statement->as.defer_stmt.stmt);
                        break;
                    case ASTStmtType::STMT_COMPTIME:
                        if (statement->as.comptime.body) structure.children.push_back(statement->as.comptime.body);
                        break;
                    default: break;
                }
                summary.statement_structures.push_back(std::move(structure));
            }
            checker->checked_statement_stack->push_back(statement);
            active = true;
        }
        ~StatementPublication() {
            if (active && !checker->checked_statement_stack->empty())
                checker->checked_statement_stack->pop_back();
        }
        void catch_binding(const ASTStmt* statement, size_t index, const Symbol* binding,
                           const Type* type, std::string_view native_type) {
            if (!active) return;
            auto& summary = (*checker->checked_body_summaries)[checker->current_function_decl];
            summary.statement_structures[summary.statement_ids.at(statement)].catch_clauses[index] =
                {binding, type, std::string(native_type)};
        }
    } publication(checker, stmt);

    checker->statements_checked++;

    switch (stmt->type) {
        case STMT_EXPRESSION:
            return type_check_expr_stmt(checker, stmt);

        case STMT_BLOCK:
            return type_check_block_stmt(checker, stmt);

        case STMT_IF:
            return type_check_if_stmt(checker, stmt);

        case STMT_WHILE:
            return type_check_while_stmt(checker, stmt);

        case STMT_FOR:
            return type_check_for_stmt(checker, stmt);

        case STMT_FOR_IN:
            return type_check_for_in_stmt(checker, stmt);

        case STMT_RETURN:
            return type_check_return_stmt(checker, stmt);

        case STMT_THROW:
            // Any runtime value may be thrown. The VM assigns its stable
            // primitive/aggregate type ID when the throw crosses a handler.
            if (stmt->as.throw_stmt.value) {
                type_check_expr(checker, stmt->as.throw_stmt.value);
            }
            // Throw terminates the current execution path. Treat it as a
            // completed non-returning function path so an explicitly declared
            // `never` function does not require an unreachable return value.
            if (checker->current_function) {
                checker->current_function->has_return = true;
                checker->current_function->all_paths_return = true;
            }
            return true;

        case STMT_TRY:
            // Try-catch-finally: check all blocks with proper scoping
            if (stmt->as.try_catch.try_body) {
                type_check_stmt(checker, stmt->as.try_catch.try_body);
            }
            for (size_t i = 0; i < stmt->as.try_catch.catch_count; i++) {
                const ASTCatchClause* catch_clause = &stmt->as.try_catch.catch_clauses[i];
                Type* exception_type = type_any(checker->types);
                const Symbol* binding = nullptr;
                std::string_view native_type;

                // Enter a new scope for the catch clause
                if (checker->symbols) {
                    symbol_table_enter_scope(checker->definitions, SCOPE_BLOCK, "catch");
                }

                // Register the exception variable in scope
                if (catch_clause->var_name && catch_clause->var_name_length > 0) {
                    // If a type annotation is provided, resolve and validate it
                    if (catch_clause->type_expr ||
                        (catch_clause->type_name && catch_clause->type_name_length > 0)) {
                        const bool builtin = is_builtin_exception_type_name(
                            catch_clause->type_name, catch_clause->type_name_length) &&
                            !symbol_table_lookup(checker->symbols, std::string(catch_clause->type_name,
                                catch_clause->type_name_length).c_str());
                        Type* declared_type = builtin ? nullptr : catch_clause->type_expr
                                                  ? type_checker_resolve_type_expr(
                                                        checker, catch_clause->type_expr)
                                                  : type_checker_resolve_type(
                                                        checker, catch_clause->type_name,
                                                        catch_clause->type_name_length);
                        if (declared_type && !type_is_error(declared_type)) {
                            exception_type = declared_type;
                        } else if (builtin) {
                            native_type = {catch_clause->type_name, catch_clause->type_name_length};
                        } else {
                            // Unknown exception type
                            char type_buf[256];
                            size_t const copy_len = catch_clause->type_name_length < 255
                                                        ? catch_clause->type_name_length
                                                        : 255;
                            memcpy(type_buf, catch_clause->type_name, copy_len);
                            type_buf[copy_len] = '\0';
                            type_checker_add_error_fmt(checker, TYPE_ERROR_WARNING,
                                                       TYPE_ERR_UNDEFINED_TYPE, stmt->location,
                                                       nullptr, nullptr,
                                                       "Unknown exception type '%s'", type_buf);
                        }
                    }

                    // Define the catch variable in the current scope
                    char* var_name_copy = static_cast<char*>(
                        arena_alloc(checker->arena, catch_clause->var_name_length + 1));
                    if (var_name_copy) {
                        memcpy(var_name_copy, catch_clause->var_name,
                               catch_clause->var_name_length);
                        var_name_copy[catch_clause->var_name_length] = '\0';

                        SourceLocation const sloc = {.filename = nullptr,
                                                     .line = (uint32_t)stmt->location.line,
                                                     .column = (uint32_t)stmt->location.column,
                                                     .offset = (uint32_t)stmt->location.offset};
                        Symbol* sym =
                            symbol_table_define(checker->definitions, var_name_copy, SYMBOL_VARIABLE,
                                                SYMBOL_FLAG_INITIALIZED, sloc);
                        if (sym) {
                            symbol_set_type(sym, exception_type);
                            binding = sym;
                        }
                    }
                }
                publication.catch_binding(stmt, i, binding, exception_type, native_type);

                // Type-check the catch body
                if (catch_clause->body) {
                    type_check_stmt(checker, catch_clause->body);
                }

                // Exit catch scope
                if (checker->symbols) {
                    symbol_table_exit_scope(checker->definitions);
                }
            }
            if (stmt->as.try_catch.finally_body) {
                type_check_stmt(checker, stmt->as.try_catch.finally_body);
            }
            return true;

        case STMT_BREAK:
            return type_check_break_stmt(checker, stmt);

        case STMT_CONTINUE:
            return type_check_continue_stmt(checker, stmt);

        case STMT_DEFER:
            return stmt->as.defer_stmt.stmt
                       ? type_check_stmt(checker, stmt->as.defer_stmt.stmt)
                       : true;

        case STMT_EMPTY:
            return true;

        case STMT_COMPTIME:
            type_checker_add_error(
                checker, TYPE_ERROR_ERROR, TYPE_ERR_INVALID_OPERATION,
                "comptime statement blocks are not supported; use a pure comptime expression",
                stmt->location, nullptr, nullptr);
            return false;

        case STMT_DECL: {
            const auto* declaration = stmt->as.decl_stmt.decl;
            const bool checked = type_check_decl(checker, declaration);
            if (declaration && declaration->type == DECL_VARIABLE &&
                checker->checked_body_summaries && checker->current_function_decl) {
                auto& summary = checker->checked_body_summaries->at(checker->current_function_decl);
                auto& structure = summary.statement_structures.at(summary.statement_ids.at(stmt));
                const auto& variable = declaration->as.var;
                structure.declaration_binding = variable.checked_binding;
                structure.declaration_type = variable.checked_binding
                    ? variable.checked_binding->type : nullptr;
                structure.declaration_initializer = variable.initializer;
                structure.declaration_is_mutable = variable.is_mutable;
                structure.declaration_is_workflow_input = variable.is_workflow_input;
                structure.primary_expression = variable.initializer;
            }
            return checked;
        }

        default:
            return false;
    }
}

static bool type_is_canonical_result_value(const Type* type) {
    if (!type) return false;
    Type* resolved = type_resolve(const_cast<Type*>(type));
    if (!resolved || !type_is_struct(resolved)) return false;
    const char* name = type_struct_name(resolved);
    return name != nullptr && strcmp(name, "Result") == 0 &&
           vj::TypeView(resolved).struct_applied_arguments().size() == 2;
}

bool type_check_expr_stmt(TypeChecker* checker, const ASTStmt* stmt) {
    if (!checker || !stmt) {
        return false;
    }
    if (stmt->type != STMT_EXPRESSION) {
        return false;
    }

    Type* expression_type = type_check_expr(checker, stmt->as.expression.expr);
    if (type_is_canonical_result_value(expression_type)) {
        type_checker_add_error(
            checker, TYPE_ERROR_ERROR, TYPE_ERR_IGNORED_RESULT,
            "Result value must be handled or explicitly discarded with `let _ = ...`",
            stmt->location, nullptr, expression_type);
        return false;
    }
    return expression_type != nullptr && !type_is_error(expression_type);
}

bool type_check_block_stmt(TypeChecker* checker, const ASTStmt* stmt) {
    if (!checker || !stmt) {
        return false;
    }
    if (stmt->type != STMT_BLOCK) {
        return false;
    }

    if (stmt->as.block.workflow_control == AST_WORKFLOW_CONTROL_CHOOSE) {
        bool result = true;
        for (size_t i = 0; i < stmt->as.block.workflow_choice_arm_count; ++i) {
            const ASTWorkflowChoiceArm& arm = stmt->as.block.workflow_choice_arms[i];
            if (!arm.is_else) {
                Type const* condition_type = type_check_expr(checker, arm.condition);
                if (!type_is_logical(condition_type)) {
                    type_checker_add_error(checker, TYPE_ERROR_ERROR, TYPE_ERR_TYPE_MISMATCH,
                                           "Choose condition must be boolean", arm.condition->location,
                                           type_bool(checker->types), condition_type);
                    result = false;
                }
            }
            if (arm.body != nullptr && !type_check_stmt(checker, arm.body)) {
                result = false;
            }
        }
        if (result && checker->symbols != nullptr &&
            stmt->as.block.workflow_result_name != nullptr &&
            stmt->as.block.workflow_result_name_length != 0) {
            const size_t result_length = stmt->as.block.workflow_result_name_length;
            if (result_length >= 256) {
                result = false;
            } else {
                char result_name[256];
                memcpy(result_name, stmt->as.block.workflow_result_name, result_length);
                result_name[result_length] = '\0';
                SourceLocation const location = {
                    .filename = nullptr,
                    .line = static_cast<uint32_t>(stmt->location.line),
                    .column = static_cast<uint32_t>(stmt->location.column),
                    .offset = 0,
                };
                Symbol* binding = symbol_table_define(
                    checker->definitions, result_name, SYMBOL_VARIABLE, SYMBOL_FLAG_INITIALIZED,
                    location);
                if (binding == nullptr) {
                    result = false;
                } else {
                    symbol_set_type(binding, type_any(checker->types));
                }
            }
        }
        return result;
    }

    // Enter a new scope
    if (checker->symbols) {
        symbol_table_enter_scope(checker->definitions, SCOPE_BLOCK, nullptr);
    }

    bool result = true;
    Type* workflow_map_result_type = nullptr;
    const char* workflow_map_result_name = nullptr;
    size_t workflow_map_result_name_length = 0;
    Type* workflow_reduce_result_type = nullptr;
    const char* workflow_reduce_result_name = nullptr;
    size_t workflow_reduce_result_name_length = 0;
    if (stmt->as.block.workflow_control == AST_WORKFLOW_CONTROL_MAP ||
        stmt->as.block.workflow_control == AST_WORKFLOW_CONTROL_FOR_EACH) {
        const size_t item_length = stmt->as.block.workflow_item_name_length;
        if (checker->symbols == nullptr || stmt->as.block.workflow_item_name == nullptr ||
            item_length == 0 || item_length >= 256) {
            result = false;
        } else {
            char item_name[256];
            memcpy(item_name, stmt->as.block.workflow_item_name, item_length);
            item_name[item_length] = '\0';
            SourceLocation const location = {
                .filename = nullptr,
                .line = static_cast<uint32_t>(stmt->location.line),
                .column = static_cast<uint32_t>(stmt->location.column),
                .offset = 0,
            };
            Symbol* item = symbol_table_define(checker->definitions, item_name, SYMBOL_VARIABLE,
                                               SYMBOL_FLAG_INITIALIZED, location);
            if (item == nullptr) {
                result = false;
            } else {
                symbol_set_type(item, type_any(checker->types));
            }
        }
    }
    for (size_t i = 0; i < stmt->as.block.count; i++) {
        if (!type_check_stmt(checker, stmt->as.block.statements[i])) {
            result = false;
        }
    }

    if (stmt->as.block.workflow_control == AST_WORKFLOW_CONTROL_MAP &&
        stmt->as.block.count == 1 && stmt->as.block.statements[0] != nullptr &&
        stmt->as.block.statements[0]->type == STMT_EXPRESSION) {
        const ASTExpr* activity = stmt->as.block.statements[0]->as.expression.expr;
        if (activity != nullptr && activity->type == EXPR_CALL && activity->inferred_type != nullptr &&
            !type_is_error(activity->inferred_type) &&
            !type_is_workflow_serializable(activity->inferred_type)) {
            type_checker_add_error(
                checker, TYPE_ERROR_ERROR, TYPE_ERR_TYPE_MISMATCH,
                "Workflow map Activity must return a JSON-serializable value",
                activity->location, nullptr, activity->inferred_type);
            result = false;
        } else if (activity != nullptr && activity->inferred_type != nullptr) {
            workflow_map_result_type = type_array(
                checker->types, const_cast<Type*>(activity->inferred_type), -1);
            workflow_map_result_name = stmt->as.block.workflow_result_name;
            workflow_map_result_name_length = stmt->as.block.workflow_result_name_length;
        }
    }

    if (stmt->as.block.workflow_control == AST_WORKFLOW_CONTROL_REDUCE &&
        stmt->as.block.count == 0 && stmt->as.block.workflow_reducer_name != nullptr &&
        stmt->as.block.workflow_reducer_name_length > 0 && checker->symbols != nullptr) {
        const size_t reducer_length = stmt->as.block.workflow_reducer_name_length;
        if (reducer_length >= 256) {
            type_checker_add_error(checker, TYPE_ERROR_ERROR, TYPE_ERR_INVALID_OPERATION,
                                   "Workflow reduce reducer name is too long", stmt->location,
                                   nullptr, nullptr);
            result = false;
        } else {
            char reducer_name[256];
            memcpy(reducer_name, stmt->as.block.workflow_reducer_name, reducer_length);
            reducer_name[reducer_length] = '\0';
            Symbol const* reducer = symbol_table_lookup(checker->symbols, reducer_name);
            Type const* reducer_type = reducer && reducer->type ? type_resolve(reducer->type) : nullptr;
            const bool valid_function = reducer_type != nullptr &&
                vj::TypeView(reducer_type).kind() == vj::TypeKindEnum::Function &&
                !type_function_is_variadic(reducer_type) &&
                type_function_param_count(reducer_type) == 2;
            if (!valid_function) {
                type_checker_add_error(
                    checker, TYPE_ERROR_ERROR, TYPE_ERR_INVALID_OPERATION,
                    "Workflow reduce requires a declared two-input reducer Activity",
                    stmt->location, nullptr, reducer_type);
                result = false;
            } else {
                const Type* first = type_function_param(reducer_type, 0);
                const Type* second = type_function_param(reducer_type, 1);
                const Type* returned = type_function_return(reducer_type);
                if (!type_is_workflow_serializable(first) ||
                    !type_is_workflow_serializable(second) ||
                    !type_is_workflow_serializable(returned)) {
                    type_checker_add_error(
                        checker, TYPE_ERROR_ERROR, TYPE_ERR_TYPE_MISMATCH,
                        "Workflow reduce reducer parameters and result must use JSON-serializable values",
                        stmt->location, nullptr, returned);
                    result = false;
                } else {
                    const Type* collection_type = nullptr;
                    if (stmt->as.block.workflow_collection != nullptr &&
                        stmt->as.block.workflow_collection->type == EXPR_IDENTIFIER) {
                        const ASTExpr& collection_expression =
                            *stmt->as.block.workflow_collection;
                        const auto& collection = collection_expression.as.identifier;
                        if (collection.name != nullptr && collection.length != 0 &&
                            collection.length < 256) {
                            char collection_name[256];
                            memcpy(collection_name, collection.name, collection.length);
                            collection_name[collection.length] = '\0';
                            Symbol const* collection_symbol =
                                symbol_table_lookup(checker->symbols, collection_name);
                            collection_type = collection_symbol != nullptr &&
                                              (collection_symbol->flags & SYMBOL_FLAG_WORKFLOW_MAP_RESULT) != 0 &&
                                              collection_symbol->type != nullptr
                                ? type_resolve(collection_symbol->type)
                                : nullptr;
                        }
                    }
                    const Type* map_element_type = collection_type != nullptr &&
                                                   vj::TypeView(collection_type).kind() ==
                                                       vj::TypeKindEnum::Array
                        ? type_resolve(vj::TypeView(collection_type).as_array()->element_type)
                        : nullptr;
                    bool reducer_contract_valid = true;
                    if (map_element_type == nullptr ||
                        !type_equal(first, map_element_type) ||
                        !type_equal(second, map_element_type) ||
                        !type_equal(returned, map_element_type)) {
                        type_checker_add_error(
                            checker, TYPE_ERROR_ERROR, TYPE_ERR_TYPE_MISMATCH,
                            "Workflow reduce reducer parameters and result must match the MAP element type",
                            stmt->location, nullptr, returned);
                        result = false;
                        reducer_contract_valid = false;
                    }
                    if (reducer_contract_valid && stmt->as.block.workflow_result_name != nullptr &&
                        stmt->as.block.workflow_result_name_length != 0) {
                        workflow_reduce_result_type = const_cast<Type*>(returned);
                        workflow_reduce_result_name = stmt->as.block.workflow_result_name;
                        workflow_reduce_result_name_length =
                            stmt->as.block.workflow_result_name_length;
                    }
                }
            }
        }
    }

    // Exit the scope
    if (checker->symbols) {
        symbol_table_exit_scope(checker->definitions);
    }

    if (result && checker->symbols != nullptr && workflow_map_result_type != nullptr &&
        workflow_map_result_name != nullptr && workflow_map_result_name_length != 0) {
        char result_name[256];
        if (workflow_map_result_name_length >= sizeof(result_name)) {
            result = false;
        } else {
            memcpy(result_name, workflow_map_result_name, workflow_map_result_name_length);
            result_name[workflow_map_result_name_length] = '\0';
            SourceLocation const location = {
                .filename = nullptr,
                .line = static_cast<uint32_t>(stmt->location.line),
                .column = static_cast<uint32_t>(stmt->location.column),
                .offset = 0,
            };
            Symbol* binding = symbol_table_define(
                checker->definitions, result_name, SYMBOL_VARIABLE,
                SYMBOL_FLAG_INITIALIZED | SYMBOL_FLAG_WORKFLOW_MAP_RESULT, location);
            if (binding == nullptr) {
                result = false;
            } else {
                symbol_set_type(binding, workflow_map_result_type);
            }
        }
    }

    if (result && checker->symbols != nullptr && workflow_reduce_result_type != nullptr &&
        workflow_reduce_result_name != nullptr && workflow_reduce_result_name_length != 0) {
        char result_name[256];
        if (workflow_reduce_result_name_length >= sizeof(result_name)) {
            result = false;
        } else {
            memcpy(result_name, workflow_reduce_result_name, workflow_reduce_result_name_length);
            result_name[workflow_reduce_result_name_length] = '\0';
            SourceLocation const location = {
                .filename = nullptr,
                .line = static_cast<uint32_t>(stmt->location.line),
                .column = static_cast<uint32_t>(stmt->location.column),
                .offset = 0,
            };
            Symbol* binding = symbol_table_define(
                checker->definitions, result_name, SYMBOL_VARIABLE, SYMBOL_FLAG_INITIALIZED, location);
            if (binding == nullptr) {
                result = false;
            } else {
                symbol_set_type(binding, workflow_reduce_result_type);
            }
        }
    }

    return result;
}

// Resolve `subject.field == N` against a union whose variants all expose a
// common int discriminant field. N selects the zero-based variant index.
static Type* type_checker_resolve_tag_comparison_narrowing(TypeChecker* checker,
                                                           TypeGuard const* guard) {
    if (!checker || !guard || guard->kind != GUARD_COMPARISON || !guard->var_name ||
        guard->var_name_len == 0 || !guard->field_name || guard->field_name_len == 0 ||
        guard->comparison_value < 0) {
        return nullptr;
    }

    Type* subject = nullptr;
    if (checker->symbols) {
        char name_buf[256];
        size_t const copy =
            guard->var_name_len < sizeof(name_buf) - 1 ? guard->var_name_len : sizeof(name_buf) - 1;
        memcpy(name_buf, guard->var_name, copy);
        name_buf[copy] = '\0';
        Symbol const* sym = symbol_table_lookup(checker->symbols, name_buf);
        if (sym && sym->type) {
            subject = type_resolve(sym->type);
        }
    }
    Type* narrowed_existing =
        type_guard_lookup_narrowed(&checker->guard_context, guard->var_name, guard->var_name_len);
    if (narrowed_existing) {
        subject = type_resolve(narrowed_existing);
    }
    if (!subject || vj::TypeView(subject).kind() != vj::TypeKindEnum::Union) {
        return nullptr;
    }

    size_t const variant_count = type_union_variant_count(subject);
    if (variant_count == 0 ||
        static_cast<uint64_t>(guard->comparison_value) >= variant_count) {
        return nullptr;
    }

    Type* int_type = type_int(checker->types);
    for (size_t i = 0; i < variant_count; ++i) {
        Type* variant = type_resolve(type_union_variant(subject, i));
        if (!variant || !type_is_struct(variant)) {
            return nullptr;
        }
        const TypeField* field =
            type_struct_find_field(variant, guard->field_name, guard->field_name_len);
        if (!field || !field->type) {
            return nullptr;
        }
        Type* field_type =
            type_checker_substitute_struct_field_type(checker, variant, field->type);
        if (!field_type || !type_equal(type_resolve(field_type), int_type)) {
            return nullptr;
        }
    }

    return type_resolve(
        type_union_variant(subject, static_cast<size_t>(guard->comparison_value)));
}

bool type_check_if_stmt(TypeChecker* checker, const ASTStmt* stmt) {
    if (!checker || !stmt) {
        return false;
    }
    if (stmt->type != STMT_IF) {
        return false;
    }

    // Check for if-let binding: if (let x = expr) { ... }
    if (stmt->as.if_stmt.binding_name != nullptr) {
        // Type-check the binding value expression
        Type* value_type = type_check_expr(checker, stmt->as.if_stmt.condition);

        // The binding variable gets the non-nullable inner type
        Type* binding_type = value_type;
        if (binding_type && (vj::TypeView(binding_type).flags() & TYPE_FLAG_NULLABLE)) {
            // Unwrap nullable - create a non-nullable copy
            Type* unwrapped = static_cast<Type*>(arena_alloc(checker->arena, sizeof(Type)));
            if (unwrapped) {
                *unwrapped = *binding_type;
                unwrapped->flags &= ~TYPE_FLAG_NULLABLE;
                binding_type = unwrapped;
            }
        }

        // Enter a new scope for the then-branch with the binding variable
        symbol_table_enter_scope(checker->definitions, SCOPE_BLOCK, "if_let");

        // Register the binding variable
        char binding_buf[256];
        size_t const blen = stmt->as.if_stmt.binding_name_length < sizeof(binding_buf) - 1
                                ? stmt->as.if_stmt.binding_name_length
                                : sizeof(binding_buf) - 1;
        memcpy(binding_buf, stmt->as.if_stmt.binding_name, blen);
        binding_buf[blen] = '\0';

        SourceLocation const loc = {.filename = nullptr,
                                    .line = ((uint32_t)stmt->location.line),
                                    .column = ((uint32_t)stmt->location.column),
                                    .offset = 0};
        Symbol* binding_sym = symbol_table_define(checker->definitions, binding_buf, SYMBOL_VARIABLE,
                                                  SYMBOL_FLAG_NONE, loc);
        if (binding_sym && binding_type) {
            symbol_set_type(binding_sym, binding_type);
        }
        const_cast<ASTStmt*>(stmt)->as.if_stmt.checked_binding = binding_sym;
        if (checker->checked_body_summaries && checker->current_function_decl) {
            auto& summary = (*checker->checked_body_summaries)[checker->current_function_decl];
            if (const auto position = summary.statement_ids.find(stmt);
                position != summary.statement_ids.end()) {
                summary.statement_structures.at(position->second).conditional_binding = binding_sym;
            }
        }

        // Check then branch (binding is in scope)
        bool result = type_check_stmt(checker, stmt->as.if_stmt.then_branch);

        symbol_table_exit_scope(checker->definitions);

        // Check else branch if present (binding NOT in scope)
        if (stmt->as.if_stmt.else_branch) {
            result = type_check_stmt(checker, stmt->as.if_stmt.else_branch) && result;
        }

        return result;
    }

    // Check condition is boolean
    const size_t errors_before_condition = checker->error_count;
    Type const* cond_type = type_check_expr(checker, stmt->as.if_stmt.condition);
    if (!type_is_logical(cond_type)) {
        type_checker_add_error(checker, TYPE_ERROR_ERROR, TYPE_ERR_TYPE_MISMATCH,
                               "If condition must be boolean", stmt->as.if_stmt.condition->location,
                               type_bool(checker->types), cond_type);
    }

    TypeGuard const* guard = type_guard_extract(
        &checker->guard_context, const_cast<ASTExpr*>(stmt->as.if_stmt.condition), checker->arena);
    Type* then_narrowed = nullptr;
    Type* else_narrowed = nullptr;
    Type* comparison_subject = nullptr;
    if (guard && (guard->kind == GUARD_NULL_CHECK || guard->kind == GUARD_TRUTHINESS) &&
        guard->var_name) {
        const ASTExpr* guarded_expr = nullptr;
        const ASTExpr* condition = stmt->as.if_stmt.condition;
        if (guard->kind == GUARD_TRUTHINESS) {
            guarded_expr = condition->type == EXPR_UNARY
                               ? condition->as.unary.operand
                               : condition;
        } else if (condition->type == EXPR_BINARY) {
            guarded_expr = condition->as.binary.left->type == EXPR_NULL
                               ? condition->as.binary.right
                               : condition->as.binary.left;
        }
        Type* original = nullptr;
        if (guarded_expr) {
            const bool direct_null_comparison =
                guard->kind == GUARD_NULL_CHECK && condition->type == EXPR_BINARY &&
                (condition->as.binary.op == ASTTokenKind::EQUAL ||
                 condition->as.binary.op == ASTTokenKind::NOT_EQUAL) &&
                (condition->as.binary.left->type == EXPR_NULL ||
                 condition->as.binary.right->type == EXPR_NULL);
            // A successful direct comparison has already checked both operands
            // without an expected type in the current narrowing scope.
            const bool reuse_operand = direct_null_comparison &&
                !type_is_error(cond_type) && type_is_logical(cond_type) &&
                checker->error_count == errors_before_condition &&
                guarded_expr->inferred_type && !guarded_expr->checked_conversion;
            original = type_resolve(reuse_operand ? guarded_expr->inferred_type
                                                  : type_check_expr(checker, guarded_expr));
        }
        if (original && type_is_nullable(original)) {
            then_narrowed = match_nonnullable_type(checker, original);
            else_narrowed = type_null(checker->types);
            if (guard->dir == GUARD_NEGATIVE) {
                Type* swapped = then_narrowed;
                then_narrowed = else_narrowed;
                else_narrowed = swapped;
            }
        } else {
            guard = nullptr;
        }
    } else if (guard && guard->kind == GUARD_COMPARISON && guard->var_name) {
        then_narrowed = type_checker_resolve_tag_comparison_narrowing(checker, guard);
        if (then_narrowed) {
            if (checker->symbols) {
                char name_buf[256];
                size_t const copy = guard->var_name_len < sizeof(name_buf) - 1
                                        ? guard->var_name_len
                                        : sizeof(name_buf) - 1;
                memcpy(name_buf, guard->var_name, copy);
                name_buf[copy] = '\0';
                Symbol const* sym = symbol_table_lookup(checker->symbols, name_buf);
                if (sym && sym->type) {
                    comparison_subject = type_resolve(sym->type);
                }
            }
            Type* existing = type_guard_lookup_narrowed(&checker->guard_context, guard->var_name,
                                                        guard->var_name_len);
            if (existing) {
                comparison_subject = type_resolve(existing);
            }
            if (comparison_subject &&
                vj::TypeView(comparison_subject).kind() == vj::TypeKindEnum::Union) {
                else_narrowed = type_narrow_exclude(checker->types, comparison_subject,
                                                    then_narrowed, checker->arena);
            }
        } else {
            guard = nullptr;
        }
    }

    // Check then branch
    if (guard && then_narrowed) {
        TypeGuard branch_guard = *guard;
        branch_guard.narrowed_type = then_narrowed;
        type_guard_enter_scope(&checker->guard_context);
        type_guard_apply(&checker->guard_context, &branch_guard);
    }
    bool result = type_check_stmt(checker, stmt->as.if_stmt.then_branch);
    if (guard && then_narrowed) {
        type_guard_exit_scope(&checker->guard_context);
    }

    // Check else branch if present
    if (stmt->as.if_stmt.else_branch) {
        if (guard && else_narrowed) {
            TypeGuard branch_guard = *guard;
            branch_guard.narrowed_type = else_narrowed;
            type_guard_enter_scope(&checker->guard_context);
            type_guard_apply(&checker->guard_context, &branch_guard);
        }
        result = type_check_stmt(checker, stmt->as.if_stmt.else_branch) && result;
        if (guard && else_narrowed) {
            type_guard_exit_scope(&checker->guard_context);
        }
    }

    return result;
}

bool type_check_while_stmt(TypeChecker* checker, const ASTStmt* stmt) {
    if (!checker || !stmt) {
        return false;
    }
    if (stmt->type != STMT_WHILE) {
        return false;
    }

    // Check condition is boolean
    Type const* cond_type = type_check_expr(checker, stmt->as.while_stmt.condition);
    if (!type_is_logical(cond_type)) {
        type_checker_add_error(
            checker, TYPE_ERROR_ERROR, TYPE_ERR_TYPE_MISMATCH, "While condition must be boolean",
            stmt->as.while_stmt.condition->location, type_bool(checker->types), cond_type);
    }

    // Infinite loop detection: Check if condition is constant true
    bool const is_infinite = is_condition_always_true(stmt->as.while_stmt.condition);

    // For non-constant conditions, check if condition variables are modified
    if (!is_infinite &&
        !expr_has_condition_progress(stmt->as.while_stmt.condition, stmt->as.while_stmt.body)) {
        ConditionVar unique_vars[MAX_COND_VARS];
        size_t const unique_count = extract_unique_condition_variables(
            stmt->as.while_stmt.condition, unique_vars, MAX_COND_VARS);
        if (unique_count > 0) {
            type_checker_add_error(checker, TYPE_ERROR_WARNING, TYPE_WARN_INFINITE_LOOP_COND,
                                   "Loop condition variable is not modified in the loop body",
                                   stmt->location, nullptr, nullptr);
        }
    }

    // Enter loop context
    if (checker->symbols) {
        symbol_table_enter_scope(checker->definitions, SCOPE_LOOP, "while");
    }
    type_checker_enter_loop(checker);

    // Check body
    bool const result = type_check_stmt(checker, stmt->as.while_stmt.body);

    // Check for exit points in constant-true loops
    if (is_infinite && checker->current_loop && !checker->current_loop->has_break &&
        !checker->current_loop->has_return) {
        type_checker_add_error(checker, TYPE_ERROR_WARNING, TYPE_WARN_INFINITE_LOOP_TRUE,
                               "Loop with constant true condition has no break or return",
                               stmt->location, nullptr, nullptr);
    }

    // Exit loop context
    type_checker_exit_loop(checker);
    if (checker->symbols) {
        symbol_table_exit_scope(checker->definitions);
    }

    return result;
}

bool type_check_for_stmt(TypeChecker* checker, const ASTStmt* stmt) {
    if (!checker || !stmt) {
        return false;
    }
    if (stmt->type != STMT_FOR) {
        return false;
    }

    // Enter a new scope for the for loop
    if (checker->symbols) {
        symbol_table_enter_scope(checker->definitions, SCOPE_LOOP, nullptr);
    }

    // Check initializer
    if (stmt->as.for_stmt.init) {
        type_check_stmt(checker, stmt->as.for_stmt.init);
    }

    // Check condition is boolean (if present)
    if (stmt->as.for_stmt.condition) {
        Type const* cond_type = type_check_expr(checker, stmt->as.for_stmt.condition);
        if (!type_is_logical(cond_type)) {
            type_checker_add_error(
                checker, TYPE_ERROR_ERROR, TYPE_ERR_TYPE_MISMATCH, "For condition must be boolean",
                stmt->as.for_stmt.condition->location, type_bool(checker->types), cond_type);
        }
    }

    // Check increment
    if (stmt->as.for_stmt.increment) {
        type_check_expr(checker, stmt->as.for_stmt.increment);
    }

    // Infinite loop detection: Check if condition is nullptr or constant true
    bool const is_infinite = (stmt->as.for_stmt.condition == nullptr) ||
                             is_condition_always_true(stmt->as.for_stmt.condition);

    // For non-constant conditions, check if condition variables are modified
    if (!is_infinite && stmt->as.for_stmt.condition &&
        !expr_has_condition_progress_with_increment(stmt->as.for_stmt.condition,
                                                    stmt->as.for_stmt.body,
                                                    stmt->as.for_stmt.increment)) {
        ConditionVar unique_vars[MAX_COND_VARS];
        size_t const unique_count = extract_unique_condition_variables(stmt->as.for_stmt.condition,
                                                                       unique_vars, MAX_COND_VARS);
        if (unique_count > 0) {
            type_checker_add_error(
                checker, TYPE_ERROR_WARNING, TYPE_WARN_INFINITE_LOOP_COND,
                "Loop condition variable is not modified in the loop body or increment",
                stmt->location, nullptr, nullptr);
        }
    }

    // Enter loop context
    type_checker_enter_loop(checker);

    // Check body
    bool const result = type_check_stmt(checker, stmt->as.for_stmt.body);

    // Check for exit points in constant-true loops
    if (is_infinite && checker->current_loop && !checker->current_loop->has_break &&
        !checker->current_loop->has_return) {
        type_checker_add_error(
            checker, TYPE_ERROR_WARNING, TYPE_WARN_INFINITE_LOOP_TRUE,
            "For loop with no condition or constant true condition has no break or return",
            stmt->location, nullptr, nullptr);
    }

    // Exit loop context
    type_checker_exit_loop(checker);

    // Exit the for loop scope
    if (checker->symbols) {
        symbol_table_exit_scope(checker->definitions);
    }

    return result;
}

bool type_check_for_in_stmt(TypeChecker* checker, const ASTStmt* stmt) {
    if (stmt && stmt->type == STMT_FOR_IN) clear_checked_pattern(stmt->as.for_in.pattern);
    if (!checker || !stmt || stmt->type != STMT_FOR_IN) {
        return false;
    }

    const ASTForInStmt* for_in = &stmt->as.for_in;
    bool valid = true;
    const ASTPattern* invalid = nullptr;
    if (!ast_pattern_allowed_in_context(for_in->pattern, ASTPatternContext::PATTERN_CONTEXT_ITERATION,
                                        &invalid)) {
        type_checker_add_error(checker, TYPE_ERROR_ERROR, TYPE_ERR_INVALID_OPERATION,
                               "Refutable patterns are not valid for-in bindings",
                               invalid ? invalid->location : stmt->location, nullptr, nullptr);
        valid = false;
    }
    const ASTPattern* duplicate = nullptr;
    if (ast_pattern_has_duplicate_bindings(for_in->pattern, &duplicate)) {
        type_checker_add_error(checker, TYPE_ERROR_ERROR, TYPE_ERR_INVALID_OPERATION,
                               "Duplicate binding name in for-in pattern",
                               duplicate ? duplicate->location : stmt->location, nullptr,
                               nullptr);
        valid = false;
    }

    Type* iterable_type = for_in->iterable
                              ? type_check_expr(checker, for_in->iterable)
                              : type_error(checker->types);
    Type* binding_type = type_any(checker->types);
    if (for_in->range_end) {
        Type const* end_type = type_check_expr(checker, for_in->range_end);
        if (!type_is_numeric(iterable_type) || !type_is_numeric(end_type) ||
            !type_compatible(iterable_type, end_type)) {
            type_checker_add_error(checker, TYPE_ERROR_ERROR, TYPE_ERR_TYPE_MISMATCH,
                                   "For-in range bounds must have compatible numeric types",
                                   stmt->location, iterable_type, end_type);
            valid = false;
        }
        binding_type = iterable_type;
    } else {
        Type const* resolved = type_resolve(iterable_type);
        if (resolved && vj::TypeView(resolved).kind() == vj::TypeKindEnum::Array) {
            binding_type = type_array_element(resolved);
        } else if (resolved && vj::TypeView(resolved).kind() == vj::TypeKindEnum::String) {
            binding_type = type_string(checker->types);
        }
    }

    if (checker->symbols) {
        symbol_table_enter_scope(checker->definitions, SCOPE_LOOP, "for_in");
    }
    if (valid) clear_checked_pattern(for_in->pattern);
    if (valid && !type_check_binding_pattern(checker, for_in->pattern, binding_type, nullptr,
                                             stmt->location, PatternBindingMode::PATTERN_BIND_DECLARE, false)) {
        valid = false;
    }

    type_checker_enter_loop(checker);
    if (for_in->body && !type_check_stmt(checker, for_in->body)) {
        valid = false;
    }
    type_checker_exit_loop(checker);
    if (checker->symbols) {
        symbol_table_exit_scope(checker->definitions);
    }
    return valid;
}

bool type_check_return_stmt(TypeChecker* checker, const ASTStmt* stmt) {
    if (!checker || !stmt) {
        return false;
    }
    if (stmt->type != STMT_RETURN) {
        return false;
    }

    // Check if we're in a function
    if (!type_checker_in_function(checker)) {
        type_checker_add_error(checker, TYPE_ERROR_ERROR, TYPE_ERR_INVALID_OPERATION,
                               "Return statement outside of function", stmt->location, nullptr,
                               nullptr);
        return false;
    }

    // Workflow data statements use the return-statement AST shape for parser
    // compatibility, but they are emissions, not function returns.  Their
    // expressions must be checked independently so one output type cannot
    // freeze the enclosing workflow entry function's inferred return type.
    bool const is_workflow_data_statement =
        stmt->as.return_stmt.is_workflow_output || stmt->as.return_stmt.is_workflow_publish ||
        stmt->as.return_stmt.is_workflow_artifact;
    if (is_workflow_data_statement) {
        if (stmt->as.return_stmt.value != nullptr) {
            (void)type_check_expr(checker, stmt->as.return_stmt.value);
        }
        return true;
    }

    // Mark that this function has a return
    if (checker->current_function) {
        checker->current_function->has_return = true;
    }

    // Mark enclosing loops as having a return statement
    // (a return exits all enclosing loops too)
    if (checker->current_loop) {
        checker->current_loop->has_return = true;
    }

    Type* expected = type_checker_current_return_type(checker);

    if (stmt->as.return_stmt.value) {
        // Return with value
        // The lowered body of an async function may return a child async
        // wrapper directly at a pure tail boundary.  The wrapper's declared
        // async result is the value adopted by the outer Promise; the raw
        // transport expression itself is intentionally `any`.
        Type* actual = nullptr;
        const char* function_name = checker->current_function
            ? checker->current_function->name : nullptr;
        const size_t function_name_length = function_name
            ? strlen(function_name) : 0;
        const bool lowered_async_body = function_name &&
            function_name_length >= 10 &&
            strcmp(function_name + function_name_length - 10, "$asyncBody") == 0;
        if (lowered_async_body) {
            actual = type_checker_async_result_type(
                checker, stmt->as.return_stmt.value);
        }
        if (!actual) {
            actual = expected
                ? type_check_expr_with_expected(
                      checker, stmt->as.return_stmt.value, expected)
                : type_check_expr(checker, stmt->as.return_stmt.value);
        }

        // A completed unit result cannot return a known non-unit value.
        if (expected && vj::TypeView(expected).kind() == vj::TypeKindEnum::Void) {
            Type const* resolved_actual = type_resolve(actual);
            if (resolved_actual && !type_is_unknown(resolved_actual) && !type_is_error(resolved_actual) &&
                vj::TypeView(resolved_actual).kind() != vj::TypeKindEnum::Void) {
                type_checker_add_error(checker, TYPE_ERROR_ERROR, TYPE_ERR_RETURN_TYPE,
                                       "Returning value from void function", stmt->location, expected,
                                       actual);
            }
        } else if (expected && !type_is_unknown(expected)) {
            // Check type compatibility
            if (!type_compatible(expected, actual)) {
                type_checker_debug_mismatch("return", expected, actual, stmt->location);
                char expected_type[256] = {0};
                char actual_type[256] = {0};
                type_to_string(expected, expected_type, sizeof(expected_type));
                type_to_string(actual, actual_type, sizeof(actual_type));
                type_checker_add_error_fmt(
                    checker, TYPE_ERROR_ERROR, TYPE_ERR_RETURN_TYPE, stmt->location, expected,
                    actual, "Return type mismatch: expected %s, got %s (%s)", expected_type,
                    actual_type, checker->source_path ? checker->source_path : "<unknown>");
            }
        }

        // Update inferred return type if unknown
        if (checker->current_function && type_is_unknown(checker->current_function->return_type)) {
            checker->current_function->return_type = actual;
        } else if (checker->current_function && expected && actual) {
            Type const* resolved_expected = type_resolve(expected);
            Type* resolved_actual = type_resolve(actual);
            if (resolved_actual && vj::TypeView(resolved_actual).kind() != vj::TypeKindEnum::Error &&
                vj::TypeView(resolved_actual).kind() != vj::TypeKindEnum::Unknown &&
                vj::TypeView(resolved_actual).kind() != vj::TypeKindEnum::Any) {
                if (!resolved_expected ||
                    vj::TypeView(resolved_expected).kind() == vj::TypeKindEnum::Unknown ||
                    (vj::TypeView(resolved_expected).kind() == vj::TypeKindEnum::Struct &&
                     type_checker_struct_needs_rebuild(resolved_expected) &&
                     type_equal(expected, resolved_actual))) {
                    // A rebuilt nominal must retain the declared return identity and qualifiers.
                    checker->current_function->return_type = resolved_actual;
                }
            }
        }
    } else {
        // Return without value
        if (checker->current_function && type_is_unknown(expected)) {
            checker->current_function->return_type = type_void(checker->types);
        }
        if (expected && vj::TypeView(expected).kind() != vj::TypeKindEnum::Void &&
            !type_is_unknown(expected)) {
            type_checker_add_error(checker, TYPE_ERROR_ERROR, TYPE_ERR_RETURN_TYPE,
                                   "Non-void function must return a value", stmt->location,
                                   expected, type_void(checker->types));
        }
    }

    return true;
}

bool type_check_break_stmt(TypeChecker* checker, const ASTStmt* stmt) {
    if (!checker || !stmt) {
        return false;
    }
    if (stmt->type != STMT_BREAK) {
        return false;
    }

    if (!type_checker_in_loop(checker)) {
        type_checker_add_error(checker, TYPE_ERROR_ERROR, TYPE_ERR_BREAK_OUTSIDE_LOOP,
                               "Break statement outside of loop", stmt->location, nullptr, nullptr);
        return false;
    }

    // Mark current loop as having a break statement
    if (checker->current_loop) {
        checker->current_loop->has_break = true;
    }

    return true;
}

bool type_check_continue_stmt(TypeChecker* checker, const ASTStmt* stmt) {
    if (!checker || !stmt) {
        return false;
    }
    if (stmt->type != STMT_CONTINUE) {
        return false;
    }

    if (!type_checker_in_loop(checker)) {
        type_checker_add_error(checker, TYPE_ERROR_ERROR, TYPE_ERR_CONTINUE_OUTSIDE_LOOP,
                               "Continue statement outside of loop", stmt->location, nullptr,
                               nullptr);
        return false;
    }

    return true;
}

// ============================================================================
// Declaration Type Checking
// ============================================================================

static GenericContext* make_generic_context(TypeChecker* checker, const char** names,
    const size_t* lengths, Type** constraints, size_t count, Type* const* variables);

class CheckedMethodParameterScope final {
public:
    explicit CheckedMethodParameterScope(TypeChecker* checker)
        : checker_(checker), previous_scope_(checker->definitions ? checker->definitions->current_scope : nullptr),
          previous_generic_(checker->current_generic) {}
    CheckedMethodParameterScope(const CheckedMethodParameterScope&) = delete;
    CheckedMethodParameterScope& operator=(const CheckedMethodParameterScope&) = delete;
    ~CheckedMethodParameterScope() {
        checker_->current_generic = previous_generic_;
        if (checker_->definitions) checker_->definitions->current_scope = previous_scope_;
    }
    bool enter(const ASTTypeParam* parameters, size_t count, std::string_view owner, Location location) {
        if (!count) return true;
        const auto fail = [&](const char* message) {
            type_checker_add_error(checker_, TYPE_ERROR_ERROR, TYPE_ERR_INVALID_OPERATION,
                                   message, location, nullptr, nullptr);
            return false;
        };
        if (!parameters || !checker_->definitions || !checker_->declarations)
            return fail("Method parameters lack their checked declaration owner");
        std::vector<const char*> names(count);
        std::vector<size_t> lengths(count);
        std::vector<Type*> variables(count);
        std::unordered_set<Type*> distinct;
        for (size_t index = 0; index < count; ++index) {
            const auto& parameter = parameters[index];
            auto* variable = checker_->declarations->parameter_variable(&parameter);
            if (!parameter.name || !parameter.name_length || !variable ||
                variable->kind != TYPE_VAR || variable->as.var.origin != variable ||
                !distinct.insert(variable).second)
                return fail("Method parameter lacks a distinct canonical declaration variable");
            names[index] = parameter.name;
            lengths[index] = parameter.name_length;
            variables[index] = variable;
        }
        const std::string scope_name(owner);
        if (!symbol_table_enter_scope(checker_->definitions, SCOPE_BLOCK, scope_name.c_str()))
            return fail("Cannot establish checked method parameter scope");
        for (size_t index = 0; index < count; ++index) {
            const std::string name(names[index], lengths[index]);
            const auto at = source_location_create(nullptr, static_cast<uint32_t>(location.line),
                static_cast<uint32_t>(location.column), static_cast<uint32_t>(location.offset));
            auto* symbol = symbol_table_define(checker_->definitions, name.c_str(),
                SYMBOL_TYPE_PARAM, SYMBOL_FLAG_NONE, at);
            if (!symbol) return fail("Cannot bind checked method parameter");
            symbol_set_type(symbol, variables[index]);
        }
        auto* context = make_generic_context(checker_, names.data(), lengths.data(), nullptr,
                                             count, variables.data());
        if (!context) return fail("Cannot establish checked method generic context");
        for (size_t index = 0; index < count; ++index) {
            if (!parameters[index].constraint) continue;
            auto* constraint = type_checker_resolve_type_expr(checker_, parameters[index].constraint);
            if (!constraint || type_is_error(constraint))
                return fail("Checked method parameter constraint is invalid");
            context->param_constraints[index] = constraint;
        }
        return true;
    }
private:
    TypeChecker* checker_;
    Scope* previous_scope_;
    GenericContext* previous_generic_;
};

static bool check_declaration_body(TypeChecker*, const ASTDecl*);
bool type_check_decl(TypeChecker* checker, const ASTDecl* decl) {
    if (!checker || !decl) return false;
    publish_checked_body_fact(checker, CheckedBodyFact::Kind::Declaration, nullptr, decl, nullptr);
    auto* function_owner = checker->declarations &&
        (decl->type == DECL_FUNCTION || decl->type == DECL_STRUCT || decl->type == DECL_IMPL)
        ? checker->declarations->find(decl) : nullptr;
    using State = vj::semantic::SemanticDeclarationCatalogue::BodyCheckState;
    if (function_owner) {
        if (function_owner->body_check_state == State::Complete) return true;
        if (function_owner->body_check_state != State::Unchecked) {
            type_checker_add_error(checker, TYPE_ERROR_ERROR, TYPE_ERR_RETURN_TYPE,
                "Function body checking cannot reenter an active or failed definition",
                decl->location, nullptr, nullptr);
            return false;
        }
        function_owner->body_check_state = State::Checking;
    }
    struct Completion {
        vj::semantic::SemanticDeclarationCatalogue::Entry* owner;
        ~Completion() {
            if (owner) {
                owner->body_check_state = owner->body_checked ? State::Complete : State::Failed;
                owner->active_method_scope = nullptr;
                owner->active_method_receiver = nullptr;
                owner->active_method_generic = nullptr;
            }
        }
    } completion{function_owner};
    const auto before = checker->error_count;
    const bool checked = check_declaration_body(checker, decl);
    if (checker->declarations) {
        auto* record = checker->declarations->find(decl);
        // Local value declarations are checked within their owning function body.
        if (!record && decl->type != DECL_FUNCTION) return checked;
        auto* lexical = checker->symbols ? checker->symbols->current_scope : nullptr;
        while (lexical && record && lexical != record->lexical_scope) lexical = lexical->parent;
        if (!record || !lexical) {
            type_checker_add_error(checker, TYPE_ERROR_ERROR, TYPE_ERR_INVALID_OPERATION,
                "Function checking lacks its collected lexical owner", decl->location, nullptr, nullptr);
            return false;
        }
        bool fatal_error = false;
        for (size_t index = before; index < checker->error_count; ++index)
            fatal_error = fatal_error || checker->errors[index].severity == TYPE_ERROR_ERROR;
        record->body_checked = checked && !fatal_error;
    }
    return checked;
}

static bool check_declaration_body(TypeChecker* checker, const ASTDecl* decl) {
    if (!checker || !decl) {
        return false;
    }

    checker->declarations_checked++;

    switch (decl->type) {
        case DECL_MODULE: {
            if (!checker->symbols) return false;
            const auto& module = decl->as.module;
            const std::string name(module.name, module.name_length);
            auto* symbol = symbol_table_lookup_local(checker->definitions, name.c_str());
            if (!symbol || symbol->declaration != decl || !symbol->namespace_scope) {
                type_checker_add_error(checker, TYPE_ERROR_ERROR, TYPE_ERR_INVALID_OPERATION,
                    "Module checking lacks its collected lexical scope", decl->location, nullptr, nullptr);
                return false;
            }
            auto* previous = checker->symbols->current_scope;
            checker->definitions->current_scope = symbol->namespace_scope;
            bool success = true;
            for (size_t index = 0; index < module.decl_count; ++index)
                success = type_check_decl(checker, module.declarations[index]) && success;
            checker->definitions->current_scope = previous;
            return success;
        }
        case DECL_ENUM:
        case DECL_INTERFACE:
        case DECL_TYPE_ALIAS:
        case DECL_IMPORT:
            // Their signatures and relationships are checked by semantic resolution.
            return true;
        case DECL_VARIABLE:
        {
            const ASTDecl* const previous_global_decl = checker->current_global_decl;
            checker->current_global_decl = decl;
            if (checker->checked_global_summaries)
                (*checker->checked_global_summaries)[decl] = CheckedBodySummary{};
            const size_t type_errors_before_initializer = checker->type_errors;
            const bool valid = type_check_var_decl(checker, &decl->as.var, decl->location);
            // Variable binding/type facts are only final after declaration
            // checking defines or updates the symbol. Republish the same
            // declaration identity with its completed checked binding.
            publish_checked_body_fact(checker, CheckedBodyFact::Kind::Declaration,
                                      nullptr, decl, nullptr);
            if (checker->checked_global_summaries) {
                auto& summary = (*checker->checked_global_summaries)[decl];
                const auto& initializer = decl->as.var.initializer;
                if (initializer) {
                    const auto found = std::find(summary.expression_order.begin(),
                                                 summary.expression_order.end(), initializer);
                    if (found != summary.expression_order.end()) {
                        summary.initializer_owner = decl;
                        summary.root_expression = initializer;
                        summary.root_expression_index = static_cast<std::uint32_t>(
                            std::distance(summary.expression_order.begin(), found));
                    }
                }
                finalize_checked_body_execution_metadata(summary, nullptr);
                summary.execution_structure_validated = valid &&
                    checker->type_errors == type_errors_before_initializer;
            }
            checker->current_global_decl = previous_global_decl;
            return valid;
        }

        case DECL_FUNCTION:
            return type_check_func_decl(checker, &decl->as.func, decl->location);

        case DECL_EXPORT: {
            // Exported wrappers must still validate the underlying declaration
            // (VLDD-002/003 honesty: `export func` cannot bypass body checks).
            const ASTDecl* inner = type_checker_unwrap_export_decl(const_cast<ASTDecl*>(decl));
            if (inner && inner != decl) {
                return type_check_decl(checker, inner);
            }
            return true;
        }

        case DECL_DESTRUCTURE:
            return type_check_destruct_decl(checker, &decl->as.destruct, decl->location);

        case DECL_STRUCT: {
            const auto& structure = decl->as.struct_decl;
            const std::string name(structure.name, structure.name_length);
            CheckedMethodParameterScope parameters(checker);
            if (!parameters.enter(structure.type_params, structure.type_param_count, name, decl->location))
                return false;
            auto* owner = checker->symbols ? symbol_table_lookup(checker->symbols, name.c_str()) : nullptr;
            auto* previous_receiver = checker->current_method_receiver;
            const bool previous_context = checker->in_method_context;
            checker->current_method_receiver = owner ? owner->type : nullptr;
            checker->in_method_context = checker->current_method_receiver != nullptr;
            if (auto* record = checker->declarations ? checker->declarations->find(decl) : nullptr) {
                record->active_method_scope = checker->definitions->current_scope;
                record->active_method_receiver = checker->current_method_receiver;
                record->active_method_generic = checker->current_generic;
            }
            bool success = true;
            for (size_t index = 0; index < structure.method_count; ++index)
                success = type_check_decl(checker, structure.methods[index]) && success;
            checker->current_method_receiver = previous_receiver;
            checker->in_method_context = previous_context;
            return success;
        }

        case DECL_IMPL: {
            // Type check all methods in the impl block
            const ASTImplDecl* impl = &decl->as.impl;
            bool all_valid = true;

            // The semantic analyzer validates impl conformance, but the type
            // checker owns the Type objects used by initializer compatibility.
            // Publish the same relationship here so a struct literal can be
            // assigned to the implemented interface across module boundaries.
            if (checker->symbols && impl->type_name && impl->interface_name) {
                char target_name[256];
                char interface_name[256];
                size_t const target_length = impl->type_name_length < sizeof(target_name) - 1
                                                 ? impl->type_name_length
                                                 : sizeof(target_name) - 1;
                size_t const interface_length =
                    impl->interface_name_length < sizeof(interface_name) - 1
                        ? impl->interface_name_length
                        : sizeof(interface_name) - 1;
                memcpy(target_name, impl->type_name, target_length);
                target_name[target_length] = '\0';
                memcpy(interface_name, impl->interface_name, interface_length);
                interface_name[interface_length] = '\0';

                Symbol const* target_symbol = symbol_table_lookup(checker->symbols, target_name);
                char normalized_interface_name[256];
                size_t normalized_interface_length = 0;
                for (size_t i = 0; i < interface_length &&
                                    normalized_interface_length + 1 < sizeof(normalized_interface_name);
                     ++i) {
                    if (interface_name[i] == '.' &&
                        normalized_interface_length + 2 < sizeof(normalized_interface_name)) {
                        normalized_interface_name[normalized_interface_length++] = ':';
                        normalized_interface_name[normalized_interface_length++] = ':';
                    } else {
                        normalized_interface_name[normalized_interface_length++] = interface_name[i];
                    }
                }
                normalized_interface_name[normalized_interface_length] = '\0';
                Symbol const* interface_symbol =
                    symbol_table_lookup(checker->symbols, normalized_interface_name);
                if (!interface_symbol) {
                    interface_symbol = symbol_table_lookup(checker->symbols, interface_name);
                }
                Type* target_type = target_symbol ? type_resolve(target_symbol->type) : nullptr;
                Type* interface_type = interface_symbol ? type_resolve(interface_symbol->type) : nullptr;
                if (target_type && interface_type &&
                    vj::TypeView(target_type).kind() == vj::TypeKindEnum::Struct &&
                    vj::TypeView(interface_type).kind() == vj::TypeKindEnum::Interface) {
                    if (!type_struct_add_interface(checker->types, target_type, interface_type)) {
                        all_valid = false;
                    }
                }
            }

            CheckedMethodParameterScope parameters(checker);
            if (!parameters.enter(impl->type_params, impl->type_param_count,
                    std::string_view(impl->type_name, impl->type_name_length), decl->location))
                return false;
            Type* saved_method_receiver = checker->current_method_receiver;
            bool const saved_method_context = checker->in_method_context;
            checker->current_method_receiver = nullptr;
            checker->in_method_context = false;
            if (checker->symbols && impl->type_name && impl->type_name_length > 0) {
                char owner_name[256];
                size_t const owner_length = impl->type_name_length < sizeof(owner_name) - 1
                                                ? impl->type_name_length
                                                : sizeof(owner_name) - 1;
                memcpy(owner_name, impl->type_name, owner_length);
                owner_name[owner_length] = '\0';
                Symbol const* owner_symbol = symbol_table_lookup(checker->symbols, owner_name);
                if (owner_symbol && owner_symbol->type) {
                    checker->current_method_receiver = type_resolve(owner_symbol->type);
                    if (impl->target_type) {
                        checker->current_method_receiver =
                            type_checker_resolve_type_expr(checker, impl->target_type);
                    }
                    if (!checker->current_method_receiver ||
                        type_is_error(checker->current_method_receiver)) {
                        type_checker_add_error(checker, TYPE_ERROR_ERROR, TYPE_ERR_INVALID_OPERATION,
                            "Impl target type is invalid", decl->location, nullptr, nullptr);
                        checker->current_method_receiver = nullptr;
                        all_valid = false;
                    }
                    checker->in_method_context = checker->current_method_receiver != nullptr;
                }
            }

            if (auto* record = checker->declarations ? checker->declarations->find(decl) : nullptr) {
                record->active_method_scope = checker->definitions->current_scope;
                record->active_method_receiver = checker->current_method_receiver;
                record->active_method_generic = checker->current_generic;
            }
            for (size_t i = 0; i < impl->method_count; i++) {
                if (!type_check_decl(checker, impl->methods[i])) {
                    all_valid = false;
                }
            }
            checker->current_method_receiver = saved_method_receiver;
            checker->in_method_context = saved_method_context;
            return all_valid;
        }

        case DECL_MACRO:
            // Macro declarations are handled at compile-time
            return true;

        default:
            return false;
    }
}

static bool type_checker_is_const_initializer(TypeChecker* checker, const ASTExpr* expr,
                                              size_t depth) {
    if (!checker || !expr || depth > 64) return false;
    if (expr->type == EXPR_INTEGER || expr->type == EXPR_FLOAT ||
        expr->type == EXPR_STRING || expr->type == EXPR_BOOL ||
        expr->type == EXPR_NULL) {
        return true;
    }
    if (expr->type == EXPR_UNARY) {
        return type_checker_is_const_initializer(checker, expr->as.unary.operand, depth + 1);
    }
    if (expr->type == EXPR_BINARY) {
        return type_checker_is_const_initializer(checker, expr->as.binary.left, depth + 1) &&
               type_checker_is_const_initializer(checker, expr->as.binary.right, depth + 1);
    }
    if (expr->type == EXPR_GROUPING) {
        return type_checker_is_const_initializer(checker, expr->as.grouping.expr, depth + 1);
    }
    if (expr->type == EXPR_COMPTIME) {
        if (expr->as.comptime.is_block || !expr->as.comptime.expr) return false;
        ComptimeContext context = comptime_context_init(checker->arena);
        comptime_context_set_program(&context, checker->current_program);
        comptime_context_set_module_loader(&context, checker->module_loader);
        ComptimeValue const value = comptime_eval_expr(&context, expr->as.comptime.expr);
        return value.kind != COMPTIME_ERROR;
    }
    if (expr->type == EXPR_ARRAY || expr->type == EXPR_TUPLE) {
        for (size_t i = 0; i < expr->as.array.count; i++) {
            if (!type_checker_is_const_initializer(checker, expr->as.array.elements[i],
                                                   depth + 1)) {
                return false;
            }
        }
        return true;
    }
    if (expr->type == EXPR_OBJECT) {
        for (size_t i = 0; i < expr->as.object_lit.field_count; i++) {
            if (!type_checker_is_const_initializer(
                    checker, expr->as.object_lit.fields[i].value, depth + 1)) {
                return false;
            }
        }
        return true;
    }
    if (expr->type != EXPR_IDENTIFIER || !checker->symbols) return false;

    char name[256];
    size_t const length = expr->as.identifier.length < sizeof(name) - 1 ? expr->as.identifier.length
                                                                        : sizeof(name) - 1;
    memcpy(name, expr->as.identifier.name, length);
    name[length] = '\0';
    Symbol const* symbol = symbol_table_lookup(checker->symbols, name);
    ASTDecl const* declaration = symbol ? symbol->declaration : nullptr;
    return (declaration != nullptr) && declaration->type == DECL_VARIABLE &&
           declaration->as.var.binding_kind == ASTBindingKind::AST_BINDING_CONST &&
           type_checker_is_const_initializer(checker, declaration->as.var.initializer, depth + 1);
}

bool type_check_var_decl(TypeChecker* checker, const ASTVarDecl* decl, Location loc) {
    if (!checker || !decl) {
        return false;
    }

    auto& checked_decl = *const_cast<ASTVarDecl*>(decl);
    checked_decl.checked_binding = nullptr;

    if (decl->binding_kind == ASTBindingKind::AST_BINDING_CONST &&
        !type_checker_is_const_initializer(checker, decl->initializer, 0)) {
        type_checker_add_error(checker, TYPE_ERROR_ERROR, TYPE_ERR_TYPE_MISMATCH,
                               "const initializer must be compile-time constant", loc,
                               nullptr, nullptr);
        return false;
    }

    Type* var_type = nullptr;

    // If type expression provided (e.g., Box<int>), resolve it
    if (decl->type_expr) {
        var_type = type_checker_resolve_type_expr(checker, decl->type_expr);
        if (type_is_error(var_type)) {
            type_checker_add_error(checker, TYPE_ERROR_ERROR, TYPE_ERR_UNDEFINED_TYPE,
                                   "Cannot resolve type expression", loc, nullptr, nullptr);
            // Recover with TYPE_UNKNOWN to prevent cascading errors
            var_type = type_unknown(checker->types);
        }
    }
    // Else if simple type annotation provided (e.g., int, string), resolve it
    else if (decl->type_name) {
        var_type = type_checker_resolve_type(checker, decl->type_name, decl->type_name_length);
        if (type_is_error(var_type)) {
            type_checker_add_error_fmt(checker, TYPE_ERROR_ERROR, TYPE_ERR_UNDEFINED_TYPE, loc,
                                       nullptr, nullptr, "Unknown type '%.*s'",
                                       (int)decl->type_name_length, decl->type_name);
            // Recover with TYPE_UNKNOWN to prevent cascading errors
            var_type = type_unknown(checker->types);
        }
    }

    // If initializer provided, check its type
    Type* init_type = nullptr;
    if (decl->initializer) {
        init_type = var_type
                        ? type_check_expr_with_expected(checker, decl->initializer, var_type)
                        : type_check_expr(checker, decl->initializer);
        // Preserve the checked inferred type, including qualifiers carried by
        // transparent aliases. Consumers resolve its shape without erasing those
        // qualifiers from the variable's semantic storage contract.
    }

    // Determine final type
    if (var_type && !type_is_error(var_type)) {
        // Type annotation provided
        bool const fixed_array_literal_mismatch =
            vj::TypeView(var_type).kind() == vj::TypeKindEnum::Array &&
            vj::TypeView(var_type).as_array()->size >= 0 &&
            (decl->initializer != nullptr) && decl->initializer->type == EXPR_ARRAY &&
            (int64_t)decl->initializer->as.array.count != vj::TypeView(var_type).as_array()->size;
        if (fixed_array_literal_mismatch || (init_type && !type_compatible(var_type, init_type))) {
            type_checker_add_error(checker, TYPE_ERROR_ERROR, TYPE_ERR_TYPE_MISMATCH,
                                   "Initializer type does not match declared type", loc, var_type,
                                   init_type);
        }
    } else if (init_type) {
        // Infer type from initializer
        var_type = init_type;
    } else {
        // No type and no initializer
        type_checker_add_error(
            checker, TYPE_ERROR_ERROR, TYPE_ERR_TYPE_MISMATCH,
            "Cannot determine type of variable without type annotation or initializer", loc,
            nullptr, nullptr);
        var_type = type_unknown(checker->types);
    }
    // Define the symbol
    if (checker->symbols) {
        // Create null-terminated copy of name for symbol table operations
        char* null_term_name =
            static_cast<char*>(arena_alloc(checker->arena, decl->name_length + 1));
        if (!null_term_name) {
            return false;
        }
        memcpy(null_term_name, decl->name, decl->name_length);
        null_term_name[decl->name_length] = '\0';

        // Check only current scope to avoid accidentally updating outer/global symbols.
        Symbol* existing = symbol_table_lookup_local(checker->definitions, null_term_name);
        if (existing) {
            checked_decl.checked_binding = existing;
            // Update the type of the existing symbol
            symbol_set_type(existing, var_type);
            type_checker_record_var_initializer(checker, existing, decl->initializer);
            if (decl->is_mutable) {
                symbol_add_flags(existing, SYMBOL_FLAG_MUTABLE);
            }
            symbol_add_flags(existing, SYMBOL_FLAG_INITIALIZED);
        } else {
            // Define new symbol (for variables declared in inner scopes)
            SourceLocation const sloc = {.filename = nullptr,
                                         .line = ((uint32_t)loc.line),
                                         .column = ((uint32_t)loc.column),
                                         .offset = 0};

            uint32_t flags = SYMBOL_FLAG_INITIALIZED;
            if (decl->is_mutable) {
                flags |= SYMBOL_FLAG_MUTABLE;
            }

            Symbol* sym =
                symbol_table_define(checker->definitions, null_term_name, SYMBOL_VARIABLE, flags, sloc);
            if (sym) {
                checked_decl.checked_binding = sym;
                symbol_set_type(sym, var_type);
                type_checker_record_var_initializer(checker, sym, decl->initializer);
            }
        }
    }

    return true;
}

static bool type_checker_default_expr_is_self_contained(const ASTExpr* expr) {
    if (!expr) return false;
    switch (expr->type) {
        case EXPR_INTEGER:
        case EXPR_FLOAT:
        case EXPR_STRING:
        case EXPR_BOOL:
        case EXPR_NULL:
            return true;
        case EXPR_GROUPING:
            return type_checker_default_expr_is_self_contained(expr->as.grouping.expr);
        case EXPR_ARRAY:
        case EXPR_TUPLE:
            for (size_t i = 0; i < expr->as.array.count; ++i) {
                if (!type_checker_default_expr_is_self_contained(expr->as.array.elements[i])) {
                    return false;
                }
            }
            return true;
        case EXPR_OBJECT:
            for (size_t i = 0; i < expr->as.object_lit.field_count; ++i) {
                if (!type_checker_default_expr_is_self_contained(
                        expr->as.object_lit.fields[i].value)) return false;
            }
            return true;
        case EXPR_STRUCT:
            for (size_t i = 0; i < expr->as.struct_lit.field_count; ++i) {
                if (!type_checker_default_expr_is_self_contained(
                        expr->as.struct_lit.fields[i].value)) return false;
            }
            return true;
        default:
            return false;
    }
}

bool type_check_func_decl(TypeChecker* checker, const ASTFuncDecl* decl, Location loc) { // NOLINT(readability-function-size): function checking keeps parameters, body, generics, and diagnostics in one pass.
    if (!checker || !decl) {
        return false;
    }

    for (size_t i = 0; i < decl->param_count; ++i) {
        decl->params[i].checked_binding = nullptr;
    }

    // Enter generic context if function has type parameters
    GenericContext const* gen_ctx = nullptr;
    if (decl->type_param_count > 0 && decl->type_params != nullptr) {
        const char** param_names = static_cast<const char**>(
            arena_alloc(checker->arena, decl->type_param_count * sizeof(const char*)));
        size_t* param_lengths = static_cast<size_t*>(
            arena_alloc(checker->arena, decl->type_param_count * sizeof(size_t)));
        Type** param_constraints = static_cast<Type**>(
            arena_alloc(checker->arena, decl->type_param_count * sizeof(Type*)));

        if (param_names && param_lengths && param_constraints) {
            for (size_t i = 0; i < decl->type_param_count; i++) {
                param_names[i] = decl->type_params[i].name;
                param_lengths[i] = decl->type_params[i].name_length;

                param_constraints[i] = nullptr;
            }

            gen_ctx = type_checker_enter_generic(checker, param_names, param_lengths,
                                                 param_constraints, decl->type_param_count);
            if (gen_ctx && checker->declarations) {
                for (size_t index = 0; index < decl->type_param_count; ++index) {
                    Type* variable = checker->declarations->parameter_variable(&decl->type_params[index]);
                    auto* owner = checker->declarations->function(decl);
                    if (!variable && owner) {
                        type_checker_add_error(checker, TYPE_ERROR_ERROR, TYPE_ERR_INVALID_OPERATION,
                            "Function parameter lacks its declaration identity", loc, nullptr, nullptr);
                        type_checker_exit_generic(checker);
                        return false;
                    }
                    if (variable) gen_ctx->param_types[index] = variable;
                }
            }
            if (!gen_ctx) return false;
            for (size_t index = 0; index < decl->type_param_count; ++index) {
                if (!decl->type_params[index].constraint) continue;
                const auto* constraint_expr = decl->type_params[index].constraint;
                Type* constraint = nullptr;
                if (constraint_expr->kind == AST_TYPE_NAMED && constraint_expr->as.named.name) {
                    const auto* name = constraint_expr->as.named.name;
                    const auto length = constraint_expr->as.named.length;
                    if ((length == 10 && std::memcmp(name, "Comparable", length) == 0) ||
                        (length == 8 && std::memcmp(name, "Hashable", length) == 0) ||
                        (length == 9 && std::memcmp(name, "Equatable", length) == 0)) {
                        constraint = type_interface(checker->types, name, length,
                                                    nullptr, 0, nullptr, 0, nullptr, 0, nullptr);
                    }
                }
                if (!constraint)
                    constraint = type_checker_resolve_type_expr(checker, constraint_expr);
                if (!constraint || type_is_error(constraint)) {
                    type_checker_add_error(checker, TYPE_ERROR_ERROR, TYPE_ERR_UNDEFINED_TYPE,
                        "Invalid generic parameter constraint", loc, nullptr, nullptr);
                    type_checker_exit_generic(checker);
                    return false;
                }
                gen_ctx->param_constraints[index] = constraint;
            }
        } else {
            return false;
        }
    }

    // Resolve return type - prefer return_type_expr (structured) over return_type (string)
    Type* return_type = type_unknown(checker->types);
    if (decl->return_type_expr) {
        return_type = type_checker_resolve_type_expr(checker, decl->return_type_expr);
        if (type_is_error(return_type)) {
            type_checker_add_error(checker, TYPE_ERROR_ERROR, TYPE_ERR_UNDEFINED_TYPE,
                                   "Unknown return type", loc, nullptr, nullptr);
            // Recover with TYPE_UNKNOWN to prevent cascading errors on call sites
            return_type = type_unknown(checker->types);
        }
    } else if (decl->return_type) {
        return_type =
            type_checker_resolve_type(checker, decl->return_type, decl->return_type_length);
        if (type_is_error(return_type)) {
            type_checker_add_error_fmt(checker, TYPE_ERROR_ERROR, TYPE_ERR_UNDEFINED_TYPE, loc,
                                       nullptr, nullptr, "Unknown return type '%.*s'",
                                       (int)decl->return_type_length, decl->return_type);
            // Recover with TYPE_UNKNOWN to prevent cascading errors on call sites
            return_type = type_unknown(checker->types);
        }
    }

    // Build parameter types
    Type** param_types = nullptr;
    Type const* existing_func_type = nullptr;
    if (decl->param_count > 0) {
        if (checker->symbols && decl->name && decl->name_length > 0) {
            char* func_name = static_cast<char*>(arena_alloc(checker->arena, decl->name_length + 1));
            if (func_name) {
                memcpy(func_name, decl->name, decl->name_length);
                func_name[decl->name_length] = '\0';
                Symbol const* existing_func_sym = symbol_table_lookup(checker->symbols, func_name);
                while (existing_func_sym &&
                       (existing_func_sym->declaration == nullptr ||
                        &existing_func_sym->declaration->as.func != decl) &&
                       (!existing_func_sym->declaration ||
                        type_checker_decl_as_function(
                            existing_func_sym->declaration) != decl)) {
                    existing_func_sym = symbol_table_overload_next(existing_func_sym);
                }
                if (existing_func_sym && existing_func_sym->type) {
                    Type const* resolved_existing = type_resolve(existing_func_sym->type);
                    if (resolved_existing &&
                        vj::TypeView(resolved_existing).kind() == vj::TypeKindEnum::Function &&
                        vj::TypeView(resolved_existing).function_parameters().size() ==
                            decl->param_count) {
                        existing_func_type = resolved_existing;
                    }
                }
            }
        }
        param_types =
            static_cast<Type**>(arena_alloc(checker->arena, decl->param_count * sizeof(Type*)));
        if (!param_types) {
            if (gen_ctx) {
                type_checker_exit_generic(checker);
            }
            return false;
        }

        for (size_t i = 0; i < decl->param_count; i++) {
            // Prefer type_expr (structured type) over type_name (simple string)
            if (decl->params[i].type_expr) {
                param_types[i] = type_checker_resolve_type_expr(checker, decl->params[i].type_expr);
                if (type_is_error(param_types[i])) {
                    ASTTypeExpr const* type_expr = decl->params[i].type_expr;
                    if (type_expr->kind == AST_TYPE_NAMED && type_expr->as.named.name &&
                        type_expr->as.named.length > 0) {
                        type_checker_add_error_fmt(
                            checker, TYPE_ERROR_ERROR, TYPE_ERR_UNDEFINED_TYPE, loc,
                            nullptr, nullptr, "Unknown parameter type '%.*s'",
                            static_cast<int>(type_expr->as.named.length),
                            type_expr->as.named.name);
                    } else {
                        type_checker_add_error(checker, TYPE_ERROR_ERROR,
                                               TYPE_ERR_UNDEFINED_TYPE,
                                               "Unknown parameter type", loc,
                                               nullptr, nullptr);
                    }
                    // Recover with TYPE_UNKNOWN to prevent cascading errors
                    param_types[i] = type_unknown(checker->types);
                }
            } else if (decl->params[i].type_name) {
                param_types[i] = type_checker_resolve_type(checker, decl->params[i].type_name,
                                                           decl->params[i].type_name_length);
                if (type_is_error(param_types[i])) {
                    type_checker_add_error_fmt(
                        checker, TYPE_ERROR_ERROR, TYPE_ERR_UNDEFINED_TYPE, loc, nullptr, nullptr,
                        "Unknown parameter type '%.*s'", (int)decl->params[i].type_name_length,
                        decl->params[i].type_name);
                    // Recover with TYPE_UNKNOWN to prevent cascading errors
                    param_types[i] = type_unknown(checker->types);
                } else {
                    // Ensure the parameter type is resolved
                    param_types[i] = type_resolve(param_types[i]);
                }
            } else {
                Type* inferred_param_type = nullptr;
                if (existing_func_type &&
                    i < vj::TypeView(existing_func_type).function_parameters().size() &&
                    vj::TypeView(existing_func_type).function_parameters()[i]) {
                    Type* existing_param = const_cast<Type*>(static_cast<const Type*>(
                        vj::TypeView(existing_func_type).function_parameters()[i]));
                    Type* resolved_existing_param = type_resolve(existing_param);
                    if (resolved_existing_param &&
                        vj::TypeView(resolved_existing_param).kind() !=
                            vj::TypeKindEnum::Unknown &&
                        vj::TypeView(resolved_existing_param).kind() !=
                            vj::TypeKindEnum::Error) {
                        inferred_param_type = resolved_existing_param;
                    }
                }
                param_types[i] =
                    inferred_param_type ? inferred_param_type : type_unknown(checker->types);
            }

            if (decl->params[i].default_expr) {
                if (!type_checker_default_expr_is_self_contained(
                        decl->params[i].default_expr)) {
                    type_checker_add_error(
                        checker, TYPE_ERROR_ERROR, TYPE_ERR_ARGUMENT_TYPE,
                        "Default parameter value must be a self-contained constant expression",
                        decl->params[i].default_expr->location, param_types[i], nullptr);
                } else {
                    Type const* default_type =
                        type_check_expr(checker, decl->params[i].default_expr);
                    bool const dependent_on_generic_param =
                        decl->type_param_count > 0 && (decl->params[i].type_expr != nullptr) &&
                        decl->params[i].type_expr->kind == AST_TYPE_GENERIC_PARAM;
                    if (!dependent_on_generic_param && param_types[i] &&
                        vj::TypeView(param_types[i]).kind() != vj::TypeKindEnum::Var &&
                        !type_compatible(param_types[i], default_type)) {
                        type_checker_add_error_fmt(
                            checker, TYPE_ERROR_ERROR, TYPE_ERR_ARGUMENT_TYPE,
                            decl->params[i].default_expr->location, param_types[i], default_type,
                            "Default value for parameter %zu has incompatible type", i + 1);
                    }
                }
            }
        }
    }

    Type* callable_return_type = return_type;
#ifdef VJ_CPP_PRODUCT_EXECUTION
    if (decl->is_async) callable_return_type = vj::semantic::type_task(checker->types, return_type);
#endif
    Type* func_type = nullptr;
    if (decl->type_param_count > 0 && gen_ctx) {
        TypeParam* generic_params = static_cast<TypeParam*>(
            arena_alloc(checker->arena, decl->type_param_count * sizeof(TypeParam)));
        if (!generic_params) {
            type_checker_exit_generic(checker);
            return false;
        }
        for (size_t i = 0; i < decl->type_param_count; ++i) {
            generic_params[i].name = gen_ctx->param_names[i];
            generic_params[i].name_length = gen_ctx->param_name_lengths[i];
            generic_params[i].constraint = gen_ctx->param_constraints[i];
            generic_params[i].default_type =
                decl->type_params[i].default_type
                    ? type_checker_resolve_type_expr(checker, decl->type_params[i].default_type)
                    : nullptr;
        }
        func_type = type_function_generic(checker->types, generic_params,
                                          decl->type_param_count, param_types,
                                          decl->param_count, callable_return_type, decl->is_variadic);
        if (!func_type || !vj::semantic::bind_function_parameter_variables(*checker->types,
                *func_type, {gen_ctx->param_types, decl->type_param_count})) {
            type_checker_exit_generic(checker);
            return false;
        }
    } else {
        func_type = type_function(checker->types, param_types, decl->param_count, callable_return_type,
                                  decl->is_variadic);
    }
    size_t min_arity = 0;
    while (min_arity < decl->param_count && !decl->params[min_arity].default_expr &&
           !decl->params[min_arity].is_variadic) {
        min_arity++;
    }
    type_function_set_min_arity(func_type, min_arity);
    if (func_type && func_type->kind == TYPE_FUNCTION && min_arity < decl->param_count)
        func_type->as.function.default_parameters = decl->params;

    // Body checking publishes the entire normalized signature in one lexical
    // owner. The impl receiver was resolved before any method-level generic
    // scope; explicit parameter/return annotations use the method's scope.
    // Reusing a collected receiver with freshly resolved annotations would mix
    // distinct variables that happen to have the same printed name.
    auto* method_owner = checker->declarations ? checker->declarations->function(decl) : nullptr;
    const bool explicit_method_self = decl->param_count > 0 && decl->params[0].name &&
        decl->params[0].name_length == 4 && memcmp(decl->params[0].name, "self", 4) == 0;
    if (method_owner && method_owner->enclosing_declaration && method_owner->symbol &&
        !explicit_method_self && checker->in_method_context && checker->current_method_receiver) {
        if (decl->param_count == SIZE_MAX || decl->param_count + 1 > SIZE_MAX / sizeof(Type*)) {
            type_checker_add_error(checker, TYPE_ERROR_ERROR, TYPE_ERR_INVALID_OPERATION,
                "Normalized method parameters exceed checking limits", loc, nullptr, nullptr);
            if (gen_ctx) type_checker_exit_generic(checker);
            return false;
        }
        std::vector<Type*> normalized_parameters;
        normalized_parameters.reserve(decl->param_count + 1);
        normalized_parameters.push_back(checker->current_method_receiver);
        for (size_t index = 0; index < decl->param_count; ++index)
            normalized_parameters.push_back(param_types[index]);
        auto* generic_params = func_type->as.function.type_params;
        auto* generic_variables = func_type->as.function.type_param_variables;
        const size_t generic_count = func_type->as.function.type_param_count;
        func_type = generic_count ? type_function_generic(checker->types,
            generic_params, generic_count, normalized_parameters.data(),
            normalized_parameters.size(), callable_return_type, decl->is_variadic) :
            type_function(checker->types, normalized_parameters.data(), normalized_parameters.size(),
                callable_return_type, decl->is_variadic);
        if (generic_count && (!func_type ||
            !vj::semantic::bind_function_parameter_variables(*checker->types, *func_type,
                {generic_variables, generic_count}))) {
            if (gen_ctx) type_checker_exit_generic(checker);
            return false;
        }
        type_function_set_min_arity(func_type, min_arity + 1);
    }

    // Define or lookup the function symbol
    if (checker->symbols) {
        // Create null-terminated function name
        char* func_name = static_cast<char*>(arena_alloc(checker->arena, decl->name_length + 1));
        if (!func_name) {
            return false;
        }
        memcpy(func_name, decl->name, decl->name_length);
        func_name[decl->name_length] = '\0';

        // First try to look up the symbol (it may have been defined in an earlier pass)
        auto* recorded_function = checker->declarations ? checker->declarations->function(decl) : nullptr;
        Symbol* sym = recorded_function ? recorded_function->symbol : symbol_table_lookup(checker->definitions, func_name);
        while (sym && (sym->declaration == nullptr || &sym->declaration->as.func != decl) &&
               (!sym->declaration ||
                type_checker_decl_as_function(sym->declaration) != decl)) {
            sym = const_cast<Symbol*>(symbol_table_overload_next(sym));
        }

        // If not found, define it
        if (!sym) {
            SourceLocation const sloc = {.filename = nullptr,
                                         .line = ((uint32_t)loc.line),
                                         .column = ((uint32_t)loc.column),
                                         .offset = 0};

            sym = symbol_table_define(checker->definitions, func_name, SYMBOL_FUNCTION,
                                      SYMBOL_FLAG_NONE, sloc);
        }

        // Set or update the type
        if (sym) {
            symbol_set_type(sym, func_type);
        }
    }

    Scope* saved_symbol_scope = nullptr;
    bool entered_new_func_scope = false;

    // Enter function scope
    if (checker->symbols) {
        // Create null-terminated function name for scope
        char* func_name_scope =
            static_cast<char*>(arena_alloc(checker->arena, decl->name_length + 1));
        if (!func_name_scope) {
            return false;
        }
        memcpy(func_name_scope, decl->name, decl->name_length);
        func_name_scope[decl->name_length] = '\0';

        saved_symbol_scope = checker->symbols->current_scope;
        Scope* global_scope = saved_symbol_scope;
        auto* declaration_owner = checker->declarations ? checker->declarations->function(decl) : nullptr;
        Scope* func_scope = declaration_owner ? declaration_owner->body_scope : nullptr;

        // Reuse an existing function scope if one was already created in earlier passes.
        // If multiple scopes with the same name exist, use the oldest one.
        if (!checker->declarations && global_scope) {
            for (Scope* child = global_scope->children; child; child = child->next_sibling) {
                if (child->type == SCOPE_FUNCTION && child->name &&
                    strcmp(child->name, func_name_scope) == 0) {
                    func_scope = child;
                    break;
                }
            }
        }

        if (func_scope) {
            // Navigate to the existing scope (no enter_scope call, so no exit_scope needed later).
            checker->definitions->current_scope = func_scope;
        } else {
            checker->definitions->current_scope = global_scope ? global_scope : saved_symbol_scope;
            auto* created_scope = symbol_table_enter_scope(checker->definitions, SCOPE_FUNCTION, func_name_scope);
            if (!created_scope) {
                type_checker_add_error(checker, TYPE_ERROR_ERROR, TYPE_ERR_INVALID_OPERATION,
                    "Cannot allocate checked function scope", loc, nullptr, nullptr);
                return false;
            }
            if (declaration_owner) declaration_owner->body_scope = created_scope;
            entered_new_func_scope = true;
        }

        // Define parameters
        for (size_t i = 0; i < decl->param_count; i++) {
            // Create null-terminated parameter name
            const char* param_name_ptr = decl->params[i].name;
            size_t const param_name_len = decl->params[i].name_length;
            char* param_name = static_cast<char*>(arena_alloc(checker->arena, param_name_len + 1));
            if (!param_name) {
                continue;
            }
            memcpy(param_name, param_name_ptr, param_name_len);
            param_name[param_name_len] = '\0';

            SourceLocation const sloc = {.filename = nullptr,
                                         .line = ((uint32_t)loc.line),
                                         .column = ((uint32_t)loc.column),
                                         .offset = 0};

            Symbol* param_sym = symbol_table_define(checker->definitions, param_name, SYMBOL_PARAMETER,
                                                    SYMBOL_FLAG_NONE, sloc);
            if (!param_sym) {
                param_sym = symbol_table_lookup_local(checker->definitions, param_name);
            }
            if (param_sym) {
                symbol_set_type(param_sym, param_types[i]);
                decl->params[i].checked_binding = param_sym;
            }
        }

        // Publish aliases of one checked receiver storage slot.
        bool const explicit_self = decl->param_count > 0 && decl->params[0].name &&
                                   decl->params[0].name_length == 4 &&
                                   memcmp(decl->params[0].name, "self", 4) == 0;
        Symbol* receiver_binding = explicit_self ? decl->params[0].checked_binding : nullptr;
        Symbol* receiver_alias = nullptr;
        const bool implicit_receiver = !explicit_self && checker->in_method_context &&
                                       checker->current_method_receiver;
        if (explicit_self || implicit_receiver) {
            Type* receiver_type = explicit_self ? param_types[0] : type_function_param(func_type, 0);
            Symbol* self_sym = nullptr;
            if (!explicit_self) {
                self_sym = symbol_table_define(checker->definitions, "self", SYMBOL_PARAMETER,
                                               SYMBOL_FLAG_NONE, SourceLocation{});
                if (!self_sym) {
                    self_sym = symbol_table_lookup_local(checker->definitions, "self");
                }
                if (self_sym) {
                    self_sym->location.line = (uint32_t)loc.line;
                    self_sym->location.column = (uint32_t)loc.column;
                    symbol_set_type(self_sym, receiver_type);
                    receiver_binding = self_sym;
                }
            }
            Symbol* this_sym = symbol_table_define(checker->definitions, "this", SYMBOL_PARAMETER,
                                                   SYMBOL_FLAG_NONE, SourceLocation{});
            if (this_sym) {
                this_sym->location.line = (uint32_t)loc.line;
                this_sym->location.column = (uint32_t)loc.column;
            }
            if (!this_sym) {
                this_sym = symbol_table_lookup_local(checker->definitions, "this");
            }
            if (this_sym) {
                symbol_set_type(this_sym, receiver_type);
                receiver_alias = this_sym;
            }
        }

        auto& checked_function = *const_cast<ASTFuncDecl*>(decl);
        checked_function.checked_formals = nullptr;
        checked_function.checked_formal_count = 0;
        checked_function.checked_formals_published = false;
        checked_function.checked_formals_published = publish_checked_formals(checker,
            decl->params, decl->param_count, func_type, implicit_receiver,
            receiver_binding, receiver_alias, checked_function.checked_formals,
            checked_function.checked_formal_count);
        if (!checked_function.checked_formals_published) {
            type_checker_add_error(checker, TYPE_ERROR_ERROR, TYPE_ERR_INVALID_OPERATION,
                "Cannot publish matching checked function parameters", loc, nullptr, nullptr);
        }

        // Keep current scope at function scope for body checking.
    }

    // Create null-terminated function name for function context
    char* func_name_ctx = static_cast<char*>(arena_alloc(checker->arena, decl->name_length + 1));
    if (!func_name_ctx) {
        if (checker->symbols) {
            if (entered_new_func_scope) {
                symbol_table_exit_scope(checker->definitions);
            }
            checker->definitions->current_scope = saved_symbol_scope;
        }
        if (gen_ctx) {
            type_checker_exit_generic(checker);
        }
        return false;
    }
    memcpy(func_name_ctx, decl->name, decl->name_length);
    func_name_ctx[decl->name_length] = '\0';

    // Publish the semantic owner while checking this body so successful call
    // sites can be indexed without another source walk.
    const ASTFuncDecl* const saved_function_decl = checker->current_function_decl;
    const std::size_t type_errors_before_body = checker->type_errors;
    clear_checked_function_publication(checker, decl);
    checker->current_function_decl = decl;

    // Nested function declarations use the same checker instance. Move the
    // outer publication context aside while checking the nested owner, then
    // restore it after completion so parent/ordinal facts remain stable.
    auto saved_statement_stack = std::move(*checker->checked_statement_stack);
    auto saved_statement_child_ordinals =
        std::move(*checker->checked_statement_child_ordinals);

    if (checker->checked_body_summaries) {
        checker->checked_statement_stack->clear();
        checker->checked_statement_child_ordinals->clear();
    }

    // Enter function context for return type checking
    type_checker_enter_function(checker, return_type, func_name_ctx);

    // Type check the body
    if (decl->body) {
        type_check_stmt(checker, decl->body);
    }

    // Expression facts are published by type_check_expr and
    // type_check_expr_with_expected at their owning semantic boundaries.
    // Statement order was published by type_check_stmt above, so no second
    // AST traversal is needed here.

    // Finalize the lowering summary from authenticated facts after the body
    // has been checked. Publishing at expression entry is intentionally early
    // for call indexing, so its inferred type can still be unset there.
    if (checker->checked_body_summaries) {
        auto& summary = (*checker->checked_body_summaries)[decl];
        summary.execution_structure_validated = false;
        const auto* function = checker->current_function_decl;
        finalize_checked_body_execution_metadata(summary, decl,
            checker->current_function ? checker->current_function->return_type : nullptr,
            function ? function->checked_formals : nullptr,
            function ? function->checked_formal_count : 0);
    }

    if (checker->current_function && func_type && type_is_unknown(return_type)) {
        // Complete an omitted result at the body-checking owner, as for block
        // lambdas. A body with no return produces unit, not an unresolved type.
        Type* inferred_return = decl->body && !checker->current_function->has_return
            ? type_void(checker->types)
            : type_resolve(checker->current_function->return_type);
        if (inferred_return && vj::TypeView(inferred_return).kind() != vj::TypeKindEnum::Unknown &&
            vj::TypeView(inferred_return).kind() != vj::TypeKindEnum::Error &&
            vj::TypeView(inferred_return).kind() != vj::TypeKindEnum::Any) {
            // Explicit construction-time writeback; readers use TypeView.
#ifdef VJ_CPP_PRODUCT_EXECUTION
            func_type->as.function.return_type = decl->is_async
                ? vj::semantic::type_task(checker->types, inferred_return) : inferred_return;
#else
            func_type->as.function.return_type = inferred_return;
#endif
            return_type = inferred_return;
        }
    }

    // Check if non-void function has return
    if (decl->body && vj::TypeView(return_type).kind() != vj::TypeKindEnum::Void &&
        !type_is_unknown(return_type)) {
        if (!checker->current_function || !checker->current_function->has_return) {
            type_checker_add_error_fmt(checker, TYPE_ERROR_ERROR, TYPE_ERR_MISSING_RETURN, loc,
                                       return_type, nullptr,
                                       "Non-void function '%s' must return a value", func_name_ctx);
        }
    }

    // The summary is complete only after all owner-level checks, including
    // inferred return validation, have passed. External/persisted summaries
    // never receive this in-process certificate.
    if (checker->checked_body_summaries) {
        auto& summary = (*checker->checked_body_summaries)[decl];
        // Warnings are valid semantic output.  A body certificate may fail
        // only when this body introduced an actual type error; using the
        // aggregate diagnostic count here incorrectly rejected legal
        // long-lived loops because their liveness warning was counted too.
        summary.execution_structure_validated = checker->type_errors == type_errors_before_body;
        summary.function_entry = {};
        if (summary.execution_structure_validated && decl->body && decl->checked_formals_published &&
            (!decl->checked_formal_count || decl->checked_formals)) {
            auto& entry = summary.function_entry;
            entry.owner = decl;
            entry.signature = func_type;
            entry.root = decl->body;
            entry.is_async = decl->is_async;
            entry.is_variadic = decl->is_variadic;
            entry.is_activity = decl->is_activity;
            for (size_t index = 0; index < decl->checked_formal_count; ++index) {
                const auto& formal = decl->checked_formals[index];
                entry.formals.push_back({formal.binding, formal.type, formal.alias});
            }
            entry.published = true;
        }
    }

    // Exit function context
    type_checker_exit_function(checker);

    // Exit function scope (symmetrically for both cases)
    if (checker->symbols) {
        if (entered_new_func_scope) {
            symbol_table_exit_scope(checker->definitions);
        }
        checker->definitions->current_scope = saved_symbol_scope;
    }

    // Exit generic context if we entered one
    if (gen_ctx) {
        type_checker_exit_generic(checker);
    }

    *checker->checked_statement_stack = std::move(saved_statement_stack);
    *checker->checked_statement_child_ordinals = std::move(saved_statement_child_ordinals);
    checker->current_function_decl = saved_function_decl;

    return true;
}

bool type_check_destruct_decl(TypeChecker* checker, const ASTDestructDecl* decl, Location loc) {
    if (!checker || !decl) {
        return false;
    }

    if (decl->binding_kind == ASTBindingKind::AST_BINDING_CONST &&
        !type_checker_is_const_initializer(checker, decl->initializer, 0)) {
        type_checker_add_error(checker, TYPE_ERROR_ERROR, TYPE_ERR_TYPE_MISMATCH,
                               "const initializer must be compile-time constant", loc,
                               nullptr, nullptr);
        return false;
    }

    const ASTPattern* invalid = nullptr;
    if (!ast_pattern_allowed_in_context(decl->pattern, ASTPatternContext::PATTERN_CONTEXT_DECLARATION, &invalid)) {
        type_checker_add_error(
            checker, TYPE_ERROR_ERROR, TYPE_ERR_INVALID_OPERATION,
            "Refutable patterns are not valid destructuring declarations",
            invalid ? invalid->location : loc, nullptr, nullptr);
        return false;
    }
    const ASTPattern* duplicate = nullptr;
    if (ast_pattern_has_duplicate_bindings(decl->pattern, &duplicate)) {
        type_checker_add_error(checker, TYPE_ERROR_ERROR, TYPE_ERR_INVALID_OPERATION,
                               "Duplicate binding name in destructuring declaration",
                               duplicate ? duplicate->location : loc, nullptr, nullptr);
        return false;
    }

    // Check initializer type
    Type* init_type = type_check_expr(checker, decl->initializer);
    clear_checked_pattern(decl->pattern);
    return type_check_binding_pattern(checker, decl->pattern, init_type, decl->initializer, loc,
                                      PatternBindingMode::PATTERN_BIND_DECLARE, decl->is_mutable);
}

// ============================================================================
// Program Type Checking
// ============================================================================

bool type_check_program(TypeChecker* checker, const ASTProgram* program) {
    if (!checker || !program) {
        return false;
    }

    bool success = true;
    checker->current_program = program;

    // First pass: register all declarations (forward declarations)
    // This allows functions to call each other regardless of order

    // Second pass: type check all declarations
    for (size_t i = 0; i < program->decl_count; i++) {
        if (!type_check_decl(checker, program->declarations[i])) {
            success = false;
        }
    }

    // Type check top-level statements
    for (size_t i = 0; i < program->stmt_count; i++) {
        if (!type_check_stmt(checker, program->statements[i])) {
            success = false;
        }
    }

    return success && !type_checker_has_errors(checker);
}

// ============================================================================
// Performance Optimization - Type Comparison Cache
// ============================================================================

/**
 * @brief Look up type pair in cache
 */
static TypeCacheEntry* type_cache_lookup(TypeChecker* checker, uint32_t id1, uint32_t id2) {
    if (!checker || !checker->type_cache) {
        return nullptr;
    }

    // Ensure consistent ordering
    if (id1 > id2) {
        uint32_t const tmp = id1;
        id1 = id2;
        id2 = tmp;
    }

    // Linear search (good for small caches, could use hash table for larger)
    for (size_t i = 0; i < checker->type_cache_size; i++) {
        TypeCacheEntry* entry = &checker->type_cache[i];
        if (entry->type1_id == id1 && entry->type2_id == id2) {
            entry->access_count++;
            return entry;
        }
    }

    return nullptr;
}

/**
 * @brief Add type pair to cache
 */
static void type_cache_add(TypeChecker* checker, uint32_t id1, uint32_t id2, bool compatible) {
    if (!checker || !checker->type_cache) {
        return;
    }

    // Ensure consistent ordering
    if (id1 > id2) {
        uint32_t const tmp = id1;
        id1 = id2;
        id2 = tmp;
    }

    // Check if we need to grow the cache
    if (checker->type_cache_size >= checker->type_cache_capacity) {
        // Don't grow beyond a reasonable limit (prevent unbounded growth)
        if (checker->type_cache_capacity >= 1024) {
            // Cache is full, evict least accessed entry
            size_t min_access_idx = 0;
            uint32_t min_access = checker->type_cache[0].access_count;
            for (size_t i = 1; i < checker->type_cache_size; i++) {
                if (checker->type_cache[i].access_count < min_access) {
                    min_access = checker->type_cache[i].access_count;
                    min_access_idx = i;
                }
            }
            // Replace least accessed entry
            checker->type_cache[min_access_idx].type1_id = id1;
            checker->type_cache[min_access_idx].type2_id = id2;
            checker->type_cache[min_access_idx].compatible = compatible;
            checker->type_cache[min_access_idx].access_count = 0;
            return;
        }

        // Grow the cache
        size_t const new_capacity = checker->type_cache_capacity * 2;
        TypeCacheEntry* new_cache = static_cast<TypeCacheEntry*>(
            arena_alloc(checker->arena, new_capacity * sizeof(TypeCacheEntry)));
        if (!new_cache) {
            return;  // Out of memory, skip caching
        }

        memcpy(new_cache, checker->type_cache, checker->type_cache_size * sizeof(TypeCacheEntry));
        checker->type_cache = new_cache;
        checker->type_cache_capacity = new_capacity;
    }

    // Add new entry
    TypeCacheEntry* entry = &checker->type_cache[checker->type_cache_size++];
    entry->type1_id = id1;
    entry->type2_id = id2;
    entry->compatible = compatible;
    entry->access_count = 0;
}

bool type_checker_types_compatible_cached(TypeChecker* checker, const Type* type1,
                                          const Type* type2) {
    if (!checker || !type1 || !type2) {
        return false;
    }

    checker->perf_stats.total_checks++;

    // Fast path: identical types
    if (type1 == type2) {
        checker->perf_stats.fast_path_hits++;
        return true;
    }

    // Fast path: primitive types (no need to cache these)
    Type const* resolved1 = type_resolve((Type*)type1);
    Type const* resolved2 = type_resolve((Type*)type2);

    auto const resolved1_kind = vj::TypeView(resolved1).kind();
    auto const resolved2_kind = vj::TypeView(resolved2).kind();
    if (static_cast<int>(resolved1_kind) <= static_cast<int>(vj::TypeKindEnum::String) &&
        static_cast<int>(resolved2_kind) <= static_cast<int>(vj::TypeKindEnum::String)) {
        checker->perf_stats.fast_path_hits++;
        return resolved1_kind == resolved2_kind;
    }

    // Check cache
    TypeCacheEntry const* cached = type_cache_lookup(checker, resolved1->id, resolved2->id);
    if (cached) {
        checker->perf_stats.cache_hits++;
        return cached->compatible;
    }

    checker->perf_stats.cache_misses++;

    // Perform actual compatibility check
    // Use type assignability check (from type_compat.c)
    bool const compatible = (resolved1_kind == resolved2_kind);

    // Cache the result
    type_cache_add(checker, resolved1->id, resolved2->id, compatible);

    return compatible;
}

// ============================================================================
// Performance Statistics and Utilities
// ============================================================================

const TypeCheckerStats* type_checker_get_stats(const TypeChecker* checker) {
    return checker ? &checker->perf_stats : nullptr;
}

void type_checker_print_stats(const TypeChecker* checker) {
    if (!checker) {
        return;
    }

    const TypeCheckerStats* stats = &checker->perf_stats;

    printf("\n=== Type Checker Performance Statistics ===\n");
    printf("Total checks: %zu\n", stats->total_checks);
    printf("Fast path hits: %zu (%.1f%%)\n", stats->fast_path_hits,
           stats->total_checks > 0
               ? (100.0 * static_cast<double>(stats->fast_path_hits) /
                  static_cast<double>(stats->total_checks))
               : 0);
    printf("Cache hits: %zu (%.1f%%)\n", stats->cache_hits,
           stats->total_checks > 0
               ? (100.0 * static_cast<double>(stats->cache_hits) /
                  static_cast<double>(stats->total_checks))
               : 0);
    printf("Cache misses: %zu\n", stats->cache_misses);
    printf("\nExpressions checked: %zu\n", checker->expressions_checked);
    printf("Statements checked: %zu\n", checker->statements_checked);
    printf("Declarations checked: %zu\n", checker->declarations_checked);
    printf("Literals checked: %zu\n", checker->literals_checked);
    printf("\nType cache entries: %zu / %zu\n", checker->type_cache_size,
           checker->type_cache_capacity);
    printf("==========================================\n\n");
}

void type_checker_clear_caches(TypeChecker* checker) {
    if (!checker) {
        return;
    }
    checker->type_cache_size = 0;
    memset(&checker->perf_stats, 0, sizeof(TypeCheckerStats));
}

// ============================================================================
// Generic Type Checking
// ============================================================================

static GenericContext* make_generic_context(TypeChecker* checker, const char** param_names,
                                           const size_t* param_name_lengths, Type** param_constraints,
                                           size_t param_count, Type* const* variables) {
    if (!checker || !param_names || param_count == 0 ||
        param_count > std::numeric_limits<size_t>::max() / sizeof(Type*)) {
        return nullptr;
    }

    GenericContext* ctx =
        static_cast<GenericContext*>(arena_alloc(checker->arena, sizeof(GenericContext)));
    if (!ctx) {
        return nullptr;
    }

    ctx->param_names =
        static_cast<const char**>(arena_alloc(checker->arena, param_count * sizeof(const char*)));
    ctx->param_name_lengths =
        static_cast<size_t*>(arena_alloc(checker->arena, param_count * sizeof(size_t)));
    ctx->param_types =
        static_cast<Type**>(arena_alloc(checker->arena, param_count * sizeof(Type*)));
    ctx->param_constraints =
        static_cast<Type**>(arena_alloc(checker->arena, param_count * sizeof(Type*)));

    if (!ctx->param_names || !ctx->param_name_lengths || !ctx->param_types ||
        !ctx->param_constraints) {
        return nullptr;
    }

    // Publish only a complete context; checked callers supply exact owner variables.
    for (size_t i = 0; i < param_count; i++) {
        if (!param_names[i] || (variables && !variables[i])) return nullptr;
        size_t const name_length =
            param_name_lengths ? param_name_lengths[i] : strlen(param_names[i]);
        if (name_length == std::numeric_limits<size_t>::max()) return nullptr;
        char* stable_name = static_cast<char*>(arena_alloc(checker->arena, name_length + 1));
        if (!stable_name) {
            return nullptr;
        }
        memcpy(stable_name, param_names[i], name_length);
        stable_name[name_length] = '\0';
        ctx->param_names[i] = stable_name;
        ctx->param_name_lengths[i] = name_length;
        ctx->param_types[i] = variables ? variables[i] : type_var_new(checker->types, stable_name);
        if (!ctx->param_types[i]) return nullptr;
        ctx->param_constraints[i] = param_constraints ? param_constraints[i] : nullptr;
    }

    ctx->param_count = param_count;
    ctx->parent = checker->current_generic;
    checker->current_generic = ctx;

    return ctx;
}

GenericContext* type_checker_enter_generic(TypeChecker* checker, const char** param_names,
                                           const size_t* param_name_lengths, Type** param_constraints,
                                           size_t param_count) {
    return make_generic_context(checker, param_names, param_name_lengths, param_constraints,
                                param_count, nullptr);
}

void type_checker_exit_generic(TypeChecker* checker) {
    if (!checker || !checker->current_generic) {
        return;
    }
    checker->current_generic = checker->current_generic->parent;
}

Type* type_checker_lookup_type_param(TypeChecker* checker, const char* name, size_t name_length) {
    if (!checker || !name) {
        return nullptr;
    }

    // Search through generic context stack
    GenericContext const* ctx = checker->current_generic;
    while (ctx) {
        for (size_t i = 0; i < ctx->param_count; i++) {
            if (ctx->param_name_lengths[i] == name_length &&
                strncmp(ctx->param_names[i], name, name_length) == 0) {
                return ctx->param_types[i];
            }
        }
        ctx = ctx->parent;
    }

    return nullptr;
}

bool type_checker_in_generic_context(const TypeChecker* checker) {
    return (checker != nullptr) && checker->current_generic != nullptr;
}

size_t type_checker_infer_type_args(TypeChecker* checker, Type* generic_func, Type** arg_types,
                                    size_t arg_count, Type** out_type_args,
                                    size_t type_arg_capacity) {
    if (!checker || !generic_func || !out_type_args || type_arg_capacity == 0) {
        return 0;
    }

    // Only handle function types with generic flag
    if (vj::TypeView(generic_func).kind() != vj::TypeKindEnum::Function) {
        return 0;
    }
    if (!(vj::TypeView(generic_func).flags() & TYPE_FLAG_GENERIC)) {
        return 0;
    }

    // Get the function's parameter types
    size_t const param_count = type_function_param_count(generic_func);
    if (param_count == 0 || !arg_types) {
        return 0;
    }

    // Track inferred type arguments
    // We'll use a simple approach: look for TYPE_VAR in parameter types
    // and match them against argument types
    size_t inferred_count = 0;

    // Iterate through parameters and arguments
    size_t const match_count = (arg_count < param_count) ? arg_count : param_count;

    for (size_t i = 0; i < match_count && inferred_count < type_arg_capacity; i++) {
        Type const* param_type = type_function_param(generic_func, i);
        Type* arg_type = arg_types[i];

        if (!param_type || !arg_type) {
            continue;
        }

        // If param is a type variable, infer from argument
        if (vj::TypeView(param_type).kind() == vj::TypeKindEnum::Var) {
            // Check if we've already inferred this type variable
            bool already_inferred = false;
            for (size_t j = 0; j < inferred_count; j++) {
                // Simple check - if same id, already handled
                if (out_type_args[j] && vj::TypeView(param_type).var_id() ==
                                             vj::TypeView(out_type_args[j]).var_id()) {
                    already_inferred = true;
                    break;
                }
            }

            if (!already_inferred) {
                // Infer this type argument from the actual argument type
                out_type_args[inferred_count++] = arg_type;
            }
        }
        // If param is an array type with a type variable element, infer from argument
        else if (vj::TypeView(param_type).kind() == vj::TypeKindEnum::Array &&
                 vj::TypeView(arg_type).kind() == vj::TypeKindEnum::Array) {
            Type const* elem_param = vj::TypeView(param_type).as_array()->element_type;
            Type* elem_arg = vj::TypeView(arg_type).as_array()->element_type;

            if (elem_param && vj::TypeView(elem_param).kind() == vj::TypeKindEnum::Var &&
                elem_arg) {
                bool already_inferred = false;
                for (size_t j = 0; j < inferred_count; j++) {
                    if (out_type_args[j] && vj::TypeView(elem_param).var_id() ==
                                                 vj::TypeView(out_type_args[j]).var_id()) {
                        already_inferred = true;
                        break;
                    }
                }

                if (!already_inferred && inferred_count < type_arg_capacity) {
                    out_type_args[inferred_count++] = elem_arg;
                }
            }
        }
    }

    // Also check return type for inference opportunities (if it contains type vars)
    // This is useful for cases like: fn identity<T>(x: T) -> T
    // The return type inference is handled by the caller if needed

    return inferred_count;
}

void type_checker_generic_error_v_impl(TypeChecker* checker, TypeErrorCode code,
                                       Location location, const char* message, va_list args) {
    if (!checker || !message) {
        return;
    }

    // Format the message
    char buffer[512];
    vsnprintf(buffer, sizeof(buffer), message, args);
    // Use existing error mechanism
    type_checker_add_error(checker, TYPE_ERROR_ERROR, code, buffer, location, nullptr, nullptr);
}

void type_checker_generic_error(TypeChecker* checker, TypeErrorCode code, Location location,
                                const char* message, ...) {
    if (!checker || !message) {
        return;
    }

    va_list args;
    va_start(args, message);
    type_checker_generic_error_v_impl(checker, code, location, message, args);
    va_end(args);
}

}  // namespace vj::semantic
#include "vj/ast.hpp"
